// SPDX-License-Identifier: MIT
// Nebenan demo: walls that break into polygon fragments on Box3D, built for speed. Flat shading, no shadows, no
// particles: every millisecond goes to the destruction.

#include "renderer.h"
#include "system_info.h"

#include "imgui.h"
#include "sokol_app.h"
#include "sokol_gfx.h"
#include "sokol_glue.h"
#include "sokol_imgui.h"
#include "sokol_log.h"

#include "box3d/box3d.h"
#include "nebenan/nebenan.h"

#include "aggro_idle.h"
#include "fight_idle.h"
#include "kick.h"
#include "normal_walk.h"
#include "recorded_run.h"
#include "recorded_walk.h"
#include "style_walk.h"
// Clips that are not part of the repository, see demo/CMakeLists.txt and tools/mannequin/README.md: of the gait, and
// an idle clip
#if defined( NEBENAN_PRIVATE_GAIT )
#include "private/private_run.h"
#include "private/private_walk.h"
#endif
#if defined( NEBENAN_PRIVATE_IDLE )
#include "private/private_idle.h"
#endif

#include "gamepad.h"

#include <algorithm>
#include <filesystem>
#include <float.h>
#include <fstream>
#include <initializer_list>
#include <iterator>
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <string>
#include <memory>
#include <vector>

extern "C" bool DemoSaveScreenshot( const char* path, int width, int height );
extern "C" bool DemoSetVsync( bool enabled );
extern "C" int DemoRefreshRate( void );
extern "C" bool DemoUnthrottled( void );

enum Tool
{
	ToolRifle,
	ToolGrenade,
	ToolCannon,
	ToolStick,
	ToolCount
};

enum SceneKind
{
	SceneWall,
	SceneStress,
	SceneTown,
	SceneCity,
	SceneFigures,
	SceneFigureTown,
	SceneFight,
	ScenePlayer,
	SceneTrack,
	SceneCount
};

static const char* s_sceneNames[SceneCount] = { "Mauern",  "Stresstest",		"Stadt", "Große Stadt",
												"Figuren", "Stadt mit Figuren", "Kampf", "Spielfigur",
												"Gelerntes Netz" };
static const char* s_toolNames[ToolCount] = { "Gewehr", "Granate", "Kanone", "Stock" };

// The scenes whose figures the menu, the overlay and the reports show
static bool HasFigures( SceneKind scene )
{
	return scene == SceneFigures || scene == SceneFigureTown || scene == SceneFight || scene == ScenePlayer ||
		   scene == SceneTrack;
}

struct ToolSettings
{
	float radius;
	float damage;
	float ejectSpeed;
	int fragments;
	float rate;
};

struct ChunkVisual
{
	nbChunkId id = {};
	uint16_t generation = 0;
	int slot = -1;
	int mesh = -1;
	b3BodyId body = b3_nullBodyId;

	// Frame the mesh was built in. It already shows the faces exposed in that frame.
	int builtFrame = -1;
	bool alive = false;
};

struct Ball
{
	b3BodyId body;
	int slot;
	int mesh;
	float age;
};

// The stick of the tool Stock, to try pushes and blows on the figures by hand: a dynamic capsule held like a staff in both
// hands, a third of its length from its rear end, so that third reaches back past the eye and two thirds point ahead to
// the middle of the view. A motor joint pulls the point between the hands with a bounded force to where the hands should
// be, below and to the right of the eye, and turns the stick with a bounded torque, see StickTarget. Like a weapon in a
// game it goes with the eye: turning the view swings it about the hands, slowly to push and fast to strike, see
// UpdateStick. What it does to a figure comes from the physics and the library alone.
struct Stick
{
	b3BodyId body = {};
	b3BodyId anchor = {};
	b3JointId joint = {};
	int slot = -1;
	int mesh = -1;

	// What the menu sets, and what the body was built with. The hands hold the grip and push the stick with the force,
	// and turn it with the force times 0.4 m, see StickTorque.
	float length = 2.0f;
	float radius = 0.025f;
	float mass = 1.5f;
	float force = 600.0f;
	float builtLength = 0.0f;
	float builtRadius = 0.0f;
	float builtMass = 0.0f;

	// How far ahead of the eye the hands hold it, and how much farther the held left button pushes them
	float handDistance = 0.25f;
	float push = 0.0f;

	// Where the hands are, from frame to frame to lead the joint by their speed, and where they were for the steps that
	// ran last, to draw the stick off the hands of now as far as those steps left it off theirs, see UpdateStick and
	// StartPhysics
	b3Transform target = b3Transform_identity;
	b3Transform stepTarget = b3Transform_identity;
	bool tracking = false;
	bool stepped = false;
};

// A figure of the library and the meshes of its bones, each on a slot of its own on the body of its bone, see nbCreateFigure.
// What the overlay shows of it is read while no step runs, see TakeWorldView: what the figure does and the pose it goes for.
struct FigureVisual
{
	nbFigureId id = {};
	std::vector<b3BodyId> bodies;
	std::vector<int> slots;
	std::vector<int> meshes;
	nbFigureInfo info = {};
	std::vector<b3WorldTransform> targets;

	// The mannequin after the model, the skin of the library: one mesh over all bodies, a slot for each of its poses, and
	// how many times as large the figure is as the skin, see PoseFigureSkin
	int skinMesh = -1;
	float skinScale = 1.0f;
	std::vector<int> skinSlots;
	std::vector<b3WorldTransform> skinPoses;
};

// The slots of the chunks of a body, by the index of the body in Box3D, so the poses of a frame find them quickly, and
// the pose the body was last drawn at, for a chunk that comes to it
struct BodySlots
{
	uint16_t generation = 0;
	std::vector<int> slots;
	b3WorldTransform pose = {};
	bool posed = false;
};


// What the menu and the report show of the worlds and the city, read on the main thread while no job runs
struct WorldView
{
	nbStats stats = {};
	nbFigureStats figures = {};
	b3Counters counters = {};
	int awakeBodies = 0;
	int loadedHouses = 0;
	int damagedHouses = 0;
	float streamTime = 0.0f;
	int loads = 0;
	int unloads = 0;
	int saves = 0;
	int restores = 0;
	size_t savedBytes = 0;

	// The pose check of the player figure, see nbFigure_CheckPose: the joint farthest past its limits and the bones
	// deepest in each other over the last two seconds, so the lines in the menu can be read, and the frames they are from
	nbPoseCheck playerPose = { -1, 0.0f, nb_limitNone, -1, -1, 0.0f, 0, 0 };
	int playerPastFrame = 0;
	int playerDepthFrame = 0;
};

// The town taken down house by house, see RunDemolition
struct Demolition
{
	// The house under fire, its passes, the next shot of the pass, the frames to wait before the house is checked, and
	// where it still stands for a pass after the first
	int house = 0;
	int pass = 0;
	int shot = 0;
	int wait = 0;
	std::vector<b3Vec3> targets;

	// Grenades so far, the frame the last house came down, -1 before, and the most debris moving at once
	int shots = 0;
	int doneFrame = -1;
	int maxMoving = 0;
};

// Parallel against serial physics on this PC with one click: the town taken down house by house, see RunDemolition,
// alternately with and without parallel physics, each with the threads the library picks for it. Every run takes one
// step per frame like an automated run, so all do the same work and end in the same world. The same runs measure the
// threads the library takes against one fewer, with and without parallel physics, see nbGetRecommendedWorkerCount, and
// how the physics scales with the threads: the town taken down with 1, 2, 4 and so on threads, see
// nbGetScalingWorkerCounts, all with serial physics, and the profile of the library fitted over them, see
// nbFormatScalingReport. From the town with figures they take that down. The town with figures also comes under fire with
// and without the joints of its ragdolls in the packs of islands, see b3WorldDef::enableJointPacks, what step F8 of the
// roadmap gains. Without them the debris comes to rest differently, so the demolition, which fires while little of it
// flies, would fire more grenades one way than the other. That fire takes its shots at a fixed pace instead, the same in
// every run, see RunBarrage.
struct Comparison
{
	enum Kind
	{
		ParallelAgainstSerial,
		ThreadCounts,
		Scaling,
		JointPacks,
	};

	// A first, shorter run warms up and does not count. Then come two runs with and two without parallel physics, with
	// first and last, so a slow drift of the machine falls on both alike, and the same with and without the joints in the
	// packs. The thread counts take both ways with both counts, and then the same runs the other way round. A counted run
	// ends when the debris had time to settle after the last house came down, under the fixed fire after 40 s.
	// The scaling warms up with the most threads and then counts a run for each number of threads.
	static const int RunCount = 5;
	static const int MaxRuns = 9;
	static const int WarmupFrames = 300;
	static const int SettleFrames = 300;
	static const int MaxRunFrames = 4000;
	static const int BarrageFrames = 2400;

	Kind kind = ParallelAgainstSerial;
	int runCount = RunCount;

	// Whether every run steps the physics on a thread of its own, with how many threads, zero for those the library picks,
	// and whether Box3D solves the joints in the packs, and the profile of the library over every run
	bool runParallel[MaxRuns] = {};
	int runWorkers[MaxRuns] = {};
	bool runJointPacks[MaxRuns] = {};
	nbProfile profiles[MaxRuns] = {};

	// The town it takes down, with or without figures
	SceneKind town = SceneTown;

	// The button asks for it, and it starts at the end of the frame, so its first run gets all its steps like the others
	bool requested = false;
	bool active = false;
	int run = 0;
	int frame = 0;

	// What to go back to afterwards
	SceneKind scene = SceneWall;
	Tool tool = ToolRifle;
	int maxDebrisBodies = 0;
	bool parallelPhysics = true;
	bool jointPacks = true;
	bool vsync = false;
	bool paused = false;
	bool slowMotion = false;

	// Per run: its threads and frames, the frame times, the CPU time of the simulation, the graphics and the wait for the
	// physics, the longest simulation and wait in a frame, where the chunks and the figures ended up and what the figures
	// did. Its grenades the profile counts, see nbProfile::impactCount.
	int threads[MaxRuns] = {};
	int frames[MaxRuns] = {};
	std::vector<float> frameTimes[MaxRuns];
	double simulationTime[MaxRuns] = {};
	double graphicsTime[MaxRuns] = {};
	double waitTime[MaxRuns] = {};
	float longestSimulation[MaxRuns] = {};
	float longestWait[MaxRuns] = {};
	uint64_t hashes[MaxRuns] = {};
	nbFigureStats figures[MaxRuns] = {};

	// What is left of the town at the end, and how the demolition went
	nbStats stats = {};
	Demolition demolition;

	// The report of the last comparison, and its short form for the menu
	std::string report;
	std::string summary;
};

// Whether a run of the comparison steps the physics on a thread of its own. The scaling runs all without.
static bool RunIsParallel( const Comparison& comparison, int run )
{
	return comparison.runParallel[run];
}

// Which run is on, for the menu and the corner
static void DescribeComparisonRun( const Comparison& comparison, char* text, size_t size )
{
	const char* kind = comparison.kind == Comparison::Scaling ? "Skalierung" : "Vergleich";
	kind = comparison.kind == Comparison::JointPacks ? "Gelenke" : kind;
	if ( comparison.run == 0 )
	{
		snprintf( text, size, "%s, Aufwärmen", kind );
		return;
	}
	if ( comparison.kind == Comparison::JointPacks )
	{
		snprintf( text, size, "%s, Lauf %d von %d, %s", kind, comparison.run, comparison.runCount - 1,
				  comparison.runJointPacks[comparison.run] ? "mit F8" : "ohne F8" );
		return;
	}
	if ( comparison.kind == Comparison::Scaling )
	{
		snprintf( text, size, "%s, Lauf %d von %d, %d Threads", kind, comparison.run, comparison.runCount - 1,
				  comparison.runWorkers[comparison.run] );
		return;
	}
	const char* way = RunIsParallel( comparison, comparison.run ) ? "parallel" : "nacheinander";
	if ( comparison.kind == Comparison::ThreadCounts )
	{
		snprintf( text, size, "%s, Lauf %d von %d, %s, %d Threads", kind, comparison.run, comparison.runCount - 1, way,
				  comparison.runWorkers[comparison.run] );
		return;
	}
	snprintf( text, size, "%s, Lauf %d von %d, %s", kind, comparison.run, comparison.runCount - 1, way );
}

struct Automation
{
	int frameLimit = 0;
	const char* screenshotPath = nullptr;
	bool script = false;
	int scene = -1;

	// The script leads the stick instead of the mouse, by the seconds since the start, see RunStickScript
	bool stick = false;
	float stickTime = 0.0f;

	// The script steers the figure of the player over its course instead of the keys, see RunWalkScript, if asked seen
	// from its right side
	bool walk = false;
	bool walkSide = false;
	float walkTime = 0.0f;
	bool look = false;
	float lookYaw = 0.0f;
	float lookDistance = 0.0f;
	float lookPitch = 0.0f;

	// Run the comparison, the one of the thread counts, the scaling or the one with and without the joints in the packs,
	// print it and quit, or take the town down like the comparison does
	bool compare = false;
	bool threadCounts = false;
	bool scaling = false;
	bool jointPacks = false;
	bool demolition = false;

	// Threads for Box3D and Nebenan, zero for one per performance core
	int threads = 0;

	// Samples per pixel and whether to render at the full resolution of high density displays. Both cost fill rate.
	int msaa = 1;
	bool highDpi = false;

	// Per frame: time from frame to frame, CPU time of the simulation, of the main thread and of the graphics, the time
	// the main thread waited for the physics, bytes sent to the GPU, triangles drawn
	std::vector<float> realFrameTimes;
	std::vector<float> simulationTimes;
	std::vector<float> frameTimes;
	std::vector<float> graphicsTimes;
	std::vector<float> waitTimes;
	std::vector<float> uploadTimes;
	std::vector<float> uploadedBytes;
	std::vector<float> triangles;
};

// The real frame rate over the last two seconds: frames per second, the average frame time and the 1 % low, the
// rate at which the slowest 1 % of the frames come. The numbers change four times a second so they stay readable.
struct FpsMeter
{
	static const int Capacity = 1 << 14;
	float times[Capacity] = {};
	int first = 0;
	int count = 0;
	float windowTime = 0.0f;
	float sinceUpdate = 0.0f;
	std::vector<float> scratch;

	float fps = 0.0f;
	float frameTime = 0.0f;
	float lowFps = 0.0f;

	void Add( float milliseconds )
	{
		if ( count == Capacity )
		{
			windowTime -= times[first];
			first = ( first + 1 ) % Capacity;
			count -= 1;
		}
		times[( first + count ) % Capacity] = milliseconds;
		count += 1;
		windowTime += milliseconds;
		while ( count > 1 && windowTime - times[first] >= 2000.0f )
		{
			windowTime -= times[first];
			first = ( first + 1 ) % Capacity;
			count -= 1;
		}

		sinceUpdate += milliseconds;
		if ( sinceUpdate < 250.0f )
		{
			return;
		}
		sinceUpdate = 0.0f;

		scratch.resize( (size_t)count );
		float total = 0.0f;
		for ( int i = 0; i < count; ++i )
		{
			scratch[(size_t)i] = times[( first + i ) % Capacity];
			total += scratch[(size_t)i];
		}
		windowTime = total;
		frameTime = total / (float)count;
		fps = 1000.0f / b3MaxFloat( frameTime, 0.001f );

		size_t k = (size_t)count * 99 / 100;
		std::nth_element( scratch.begin(), scratch.begin() + (ptrdiff_t)k, scratch.end() );
		lowFps = 1000.0f / b3MaxFloat( scratch[k], 0.001f );
	}
};

struct PendingStructure;

// The large city, see BuildCityScene: the stream of the library that loads and unloads its houses, and the houses the
// stream builds right now, by site
struct City
{
	nbStreamId stream = {};
	std::vector<std::unique_ptr<PendingStructure>> building;
};

struct App
{
	b3WorldId physics = b3_nullWorldId;
	nbWorldId destruction = nb_nullWorldId;
	Renderer renderer;
	Camera camera = {};

	std::vector<ChunkVisual> chunks;
	std::vector<BodySlots> bodySlots;
	std::vector<Ball> balls;
	Stick stick;
	std::vector<GpuVertex> ballVertices;
	std::vector<uint16_t> ballIndices;
	std::vector<GpuVertex> vertexScratch;
	std::vector<uint16_t> indexScratch;
	int groundSlot = -1;
	int groundMesh = -1;

	// The fixed blocks of a scene that are neither ground nor structure, as the course of the figure of the player, and
	// that figure, steered by the keys, with the point the camera looks at, see ScenePlayer
	std::vector<int> staticMeshes;
	std::vector<int> staticSlots;
	nbFigureId player = nb_nullFigureId;
	b3Vec3 playerPivot = b3Vec3_zero;

	SceneKind scene = SceneWall;
	Tool tool = ToolRifle;
	ToolSettings tools[ToolCount];

	bool paused = false;

	// Size of the fragments relative to the materials. The main lever of the cost of destruction: larger
	// fragments mean fewer pieces, bodies, contacts and meshes.
	float fragmentScale = 2.0f;

	// Debris bodies Box3D moves at the same time, the lever of the physics cost
	int maxDebrisBodies = nbDefaultWorldDef().maxDebrisBodies;

	// How long debris keeps still before it freezes into rubble
	float debrisRestTime = nbDefaultWorldDef().debrisRestTime;

	// How the storeys give way, the others and the top one, see nbStoreyCollapse: with "Zufall je Etage" the ranges of
	// the library, from which every storey picks its values, and the sliders are off, without it every storey takes the
	// values of the sliders
	bool storeyRandom = true;
	const nbStoreyCollapse randomCollapse[2] = { nbDefaultWorldDef().storeyCollapse, nbDefaultWorldDef().topStoreyCollapse };
	nbStoreyCollapse fixedCollapse[2] = { { 0.24f, 0.24f, 1.0f, 1.0f }, { 0.22f, 0.22f, 1.0f, 1.0f } };

	// Load check for structures without floors, like the walls, off by default
	float supportScale = nbDefaultWorldDef().supportScale;

	// The large city and the radius around the camera within which its houses are loaded
	City city;
	float cityRadius = 100.0f;

	int workerCount = 1;

	// The threads a run of the scaling takes, zero otherwise, see PreferredWorkers
	int forcedWorkers = 0;

	bool keys[SAPP_MAX_KEYCODES] = {};
	bool mouseLook = false;
	bool mouseDown = false;
	float mouseX = 0.0f;
	float mouseY = 0.0f;
	float fireCooldown = 0.0f;
	bool showUi = true;

	float physicsTime = 0.0f;
	float destructionTime = 0.0f;
	nbImpactResult lastImpact = {};

	// The physics on the thread of Nebenan while the frame is drawn, see nbWorldDef::asyncStep. The steps started last and
	// the time they simulate, whether they are not applied yet, the poses to draw the bodies at, and in this frame the CPU
	// time of the physics and how long the main thread waited for it.
	bool parallelPhysics = true;
	int physicsSteps = 0;
	float physicsStepTime = 0.0f;
	bool physicsPending = false;
	nbDrawPoses poses = {};

	// The fraction between the last two steps these poses are drawn at, for the skins of the figures, see PoseFigureSkin
	float drawFraction = 1.0f;

	// Draw the bodies between the poses before and after the last step, see nbWorld_GetDrawPoses, else at the poses after
	// it. Slow motion gives the physics a quarter of the time, so the difference shows on any monitor.
	bool interpolate = true;
	bool slowMotion = false;

	// Steps per second of the physics, chosen in the menu, see nbWorldDef::stepRate
	float stepRate = 60.0f;

	// Whether Box3D solves the joints of the ragdolls in the packs of islands, off only in the runs of a comparison, see
	// b3WorldDef::enableJointPacks
	bool jointPacks = true;

	float simulationTime = 0.0f;
	float waitTime = 0.0f;
	WorldView view;
	Demolition demolition;
	Comparison comparison;

	// The houses of the town in the order of TownHousePosition, for the demolition
	std::vector<nbDestructibleId> townHouses;

	// The figures of the scene with figures and the bones of their rig, to draw them, how hard the rifle hits a figure,
	// what the overlay shows of them: what each does, and the pose each goes for, and whether they pull with muscles, see
	// nbFigureMotors::muscles, and hold their pelvis against their legs instead of the world while they catch themselves,
	// see nbFigureMotors::uprightAgainstWorld, from the next load of the scene
	std::vector<FigureVisual> figures;
	nbBoneDef figureBones[nb_humanoidBoneCount] = {};
	float figureHitImpulse = 60.0f;
	bool showFigureStates = true;
	bool showFigureTargets = false;
	bool figureMuscles = false;
	bool figureLegHold = false;

	// The scene of the learned network, see BuildTrackScene: the folder of its two files, the network while its figure
	// tracks, the mesh of its ground, what the menu says of it, and where the pelvis of the figure was the frame before,
	// for the camera that goes along
	std::string trackFolder = "protomotions/";
	nbTracker* tracker = nullptr;
	b3MeshData* trackGround = nullptr;
	std::string trackMessage;

	// The banks of recorded motions the player can walk after instead of its gait, see nbFigure_SetMotionBank: the
	// folder of the files that tools/protomotions/export_bank.py writes, their names without the ending, the one the
	// player walks after or -1 for its gait, the bank that is loaded and which one it is. And how often the figure the
	// network drives fell since the scene started, whether it was driven the frame before, and whether a gamepad is
	// plugged in.
	std::string bankFolder = "banks/";
	std::vector<std::string> bankNames;
	int playerBank = -1;
	nbMotionBank* bank = nullptr;
	int bankLoaded = -1;
	int playerFalls = 0;
	bool playerTracked = false;
	// The bank the figure of the player gets up after when it fell, see nbFigure_SetGetUp, E11 in the roadmap:
	// getup.nbbank in the folder of the banks, as tools/protomotions/export_cmu.py --bank writes it from the recordings
	// of CMU, loaded once when first asked for; whether the player gets up after it, and whether the file was looked
	// for. Without a network for now: the networks so far never learnt to get up, see the README of tools/protomotions.
	nbMotionBank* getUpBank = nullptr;
	bool playerGetUpBank = true;
	bool getUpLooked = false;
	// The buttons of the gamepad the frame before; Y switches the mode of the player as N does, see playerNetwork
	unsigned padButtonsBefore = 0;
	bool switchPlayerMode = false;
	// Why the network does not drive the figure of the player now, asked of the library every frame it does not, see
	// nbFigure_CheckTracker; nb_trackFits while it does
	nbTrackFit trackFit = nb_trackFits;
	bool gamepad = false;
	b3Vec3 trackPelvis = b3Vec3_zero;
	bool trackFollow = false;

	// Whether the figure of the player walks and runs after clips of its gait, see nbFigure_SetGaitClips, and the clips:
	// the gait of the library recorded at the speeds of the keys, see nbMakeHumanoidGaitClip, as they are and with the
	// upper arms held forward, so a program sees the figure follow its clips. Recorded once, when first asked for.
	// From the start from round 240 to 243, with the recorded gait, on the user's choice. Since round 245 from the start
	// only with clips of demo/private, see NEBENAN_PRIVATE_GAIT, on the user's word of 6 December 2026: the recordings
	// of the project are no longer what the figure moves after unless they are chosen. Since round 246 from the start
	// again, with the walk of 100STYLE, see playerStyleWalk.
	bool playerGaitClips = true;
	// With playerGaitClips and without playerRecordedGait, it walks after the clip of style_walk.h, a walk of the neutral
	// style of the 100STYLE dataset at 0.94 m/s, and runs after the gait of the library recorded: trunk, arms and head
	// as the clip has them, the legs of a swinging foot as it has them, the pelvis as the gait of the library moves
	// it. The run of that style, style_run.h, is a jog at 1.9 m/s: as the clip of a run at 4.8 m/s it had the figure
	// step 218 times a minute instead of 183 and its ankle jolt 71 mm landing, 25 at most after the gait of the library,
	// so the run stays that of the library. From the start since round 246, on the user's word of 7 December 2026.
	bool playerStyleWalk = true;
	// Whether the network of tracker.bin in trackFolder drives the figure of the player, see nbFigure_TrackAnimation: the
	// keys steer its animation as before, which runs as a ghost a decision ahead of the bones, and the network moves the
	// bones after it. Standing again after a fall it follows its animation again. Round 251, F99 in the roadmap. Since
	// 15 December 2026 one of two modes of the player, apart in the menu on the user's word: the network with a style
	// (bank) and the get-up after recordings, or the computed gait of the library with its clips, stances and kick and
	// no network. N or Y switches between them, and the scene starts again.
	bool playerNetwork = false;
	// With playerGaitClips, it walks after the clip of normal_walk.h and runs after the gait of the library recorded
	bool playerNormalWalk = false;
	// With playerGaitClips, it walks and runs after the clips of recorded_walk.h and recorded_run.h, two recordings,
	// the project's own material: trunk, arms and head as the clips have them, fitted into the limits of the joints by
	// the library, the pelvis as the gait of the library moves it. With the root of the clips the pelvis jolted 28.7
	// instead of 7.1 mm running at 4.8 m/s: the run was recorded at 3 m/s, and its pelvis flies higher than the legs
	// reach the ground from. From the start only where clips of demo/private take their place, since round 245.
#if defined( NEBENAN_PRIVATE_GAIT )
	bool playerRecordedGait = true;
#else
	bool playerRecordedGait = false;
#endif
	// The stance of the figure of the player, its idle clip: 0 that of the library, 1 the stance of a fighter of
	// fight_idle.h, 2 the aggressive stance of aggro_idle.h. The fighter from the start from round 205 to 235: with the
	// library, a user looking for the animation saw the idle clip of the library, which moves 6 mm. From round 236 to
	// 239 that of the library, on the user's choice. Since round 240 the fighter again, on the user's choice of 6
	// December 2026: the fighting stance is the idle animation, and the figure walked and ran after the recordings until
	// round 243, see playerRecordedGait. 3 is the idle clip of demo/private where there is one, and then it is the one
	// from the start.
#if defined( NEBENAN_PRIVATE_IDLE )
	int playerStance = 3;
#else
	int playerStance = 1;
#endif
	// The figure of the player plays the clip of kick.h, a high kick: whether it still plays, see nbFigure_GetClipLeft,
	// the impulse of its strike in newton seconds, see nbFigure_Strike, and whether the key or the button just asked
	// for it
	bool playerKicks = false;
	float playerKickImpulse = 60.0f;
	float playerKickSpeed = 2.0f;
	bool playerKickAsked = false;
	bool playerClipArms = false;

	// Whether the figure of the player faces where the camera looks instead of where it goes, as with Ctrl held, see
	// UpdatePlayer
	bool playerFacesCamera = false;
	// How fast the player gets faster, and from standing, see nbFigureSteering: zero leaves the start to the first
	float playerAcceleration = 10.0f;
	float playerStartAcceleration = 4.0f;
	float playerStopBraking = 4.0f;
	bool gaitClipsMade = false;
	nbKeyframe gaitKeyframes[2][2][128];
	b3Quat gaitRotations[2][2][128 * nb_humanoidBoneCount];
	nbGaitClipDef gaitClips[2][2];
	// The walk of normal_walk.h and the run of gaitClips, see playerNormalWalk
	nbGaitClipDef normalClips[2];
	// The walk and the run of the recordings without their root, see playerRecordedGait
	nbGaitClipDef recordedClips[2];
	// The walk of style_walk.h and the run of gaitClips without their root, see playerStyleWalk
	nbGaitClipDef styleClips[2];

	// Every part of the body of a figure in its own color, or each figure in one. The menu asks for the figures to be
	// drawn again, and the next frame does it before the steps start.
	bool figurePartColors = true;
	bool figureHuman = false;
	bool figureModel = true;
	bool rebuildFigures = false;

	// The collisions of figures with walls the library reported, see nbEvents::collisions, and the last of them
	int figureCollisions = 0;
	int figureBreakThroughs = 0;
	nbCollisionEvent lastFigureCollision = {};

	// Vertical sync is off, so the frame rate shows what the machine can do. Metal always syncs.
	bool vsync = false;
	bool vsyncAvailable = true;

	// Refresh rate of the monitor in Hz, zero if unknown, and whether frames may come faster than that
	int refreshRate = 0;
	bool unthrottled = true;

	// Time between two frames, with the wait for the display or the graphics card
	uint64_t frameTicks = 0;
	FpsMeter fpsMeter;

	Automation automation;
	int frame = 0;

	// The last frames for the performance panel: frame time, CPU time for impacts, simulation and graphics, and the wait
	// of the main thread for the physics
	static const int HistorySize = 300;
	float historyFrame[HistorySize] = {};
	float historyImpacts[HistorySize] = {};
	float historySimulation[HistorySize] = {};
	float historyGraphics[HistorySize] = {};
	float historyWait[HistorySize] = {};
	int historyCount = 0;
	int historyNext = 0;

	std::string cpuName;
	std::string gpuName;
	int performanceCores = 0;
	int copiedFrame = -1000;
};

#ifdef NDEBUG
static const char* s_buildType = "Release";
#else
static const char* s_buildType = "Debug";
#endif

static App* s_app = nullptr;

// The slots of a body, null if it has none. A body that took the index of one that went has none until it gets its own.
static BodySlots* FindBodySlots( App& app, b3BodyId body )
{
	size_t index = (size_t)( body.index1 - 1 );
	if ( index >= app.bodySlots.size() || app.bodySlots[index].generation != body.generation )
	{
		return nullptr;
	}
	return &app.bodySlots[index];
}

static void AttachSlot( App& app, b3BodyId body, int slot )
{
	size_t index = (size_t)( body.index1 - 1 );
	if ( index >= app.bodySlots.size() )
	{
		app.bodySlots.resize( index + 1 );
	}

	// The slots of the body that had the index before are detached or go to other bodies with the events
	BodySlots& entry = app.bodySlots[index];
	if ( entry.generation != body.generation )
	{
		entry.generation = body.generation;
		entry.slots.clear();
		entry.posed = false;
	}
	entry.slots.push_back( slot );

	b3WorldTransform transform = entry.posed ? entry.pose : b3Body_GetTransform( body );
	app.renderer.SetSlot( slot, b3ToVec3( transform.p ), transform.q );
}

static void DetachSlot( App& app, b3BodyId body, int slot )
{
	BodySlots* entry = FindBodySlots( app, body );
	if ( entry == nullptr )
	{
		return;
	}

	std::vector<int>& slots = entry->slots;
	for ( size_t i = 0; i < slots.size(); ++i )
	{
		if ( slots[i] == slot )
		{
			slots[i] = slots.back();
			slots.pop_back();
			break;
		}
	}
}

//----------------------------------------------------------------------------------------------------------------------
// Chunk visuals follow the destruction events

// Only the faces that can be seen: a face covered by the bonds to its neighbors lies inside the structure. Every
// face is a convex polygon with its own vertices for the flat normal, drawn as an indexed fan.
static void BuildChunkMesh( App& app, ChunkVisual& visual )
{
	nbGeometry geometry = nbChunk_GetGeometry( visual.id );
	bool visible[256];
	int faceCount = nbChunk_GetVisibleFaces( visual.id, visible, 256 );

	app.vertexScratch.clear();
	app.indexScratch.clear();
	for ( int f = 0; f < faceCount; ++f )
	{
		if ( visible[f] == false )
		{
			continue;
		}

		const nbFace& face = geometry.faces[f];
		uint16_t first = (uint16_t)app.vertexScratch.size();
		for ( int k = 0; k < face.indexCount; ++k )
		{
			b3Vec3 position = geometry.vertices[geometry.indices[face.firstIndex + k]];
			app.vertexScratch.push_back(
				Renderer::MakeVertex( position, geometry.planes[f].normal, (int)face.material, visual.slot ) );
		}
		for ( int k = 1; k + 1 < face.indexCount; ++k )
		{
			uint16_t triangle[3] = { first, (uint16_t)( first + k ), (uint16_t)( first + k + 1 ) };
			app.indexScratch.insert( app.indexScratch.end(), triangle, triangle + 3 );
		}
	}

	// A chunk inside the structure has no mesh until a neighbor goes
	visual.mesh = app.renderer.AddMesh( app.vertexScratch.data(), (int)app.vertexScratch.size(), app.indexScratch.data(),
										(int)app.indexScratch.size(), visual.slot );
	visual.builtFrame = app.frame;
}

static void AddChunkVisual( App& app, nbChunkId id )
{
	if ( nbChunk_GetGeometry( id ).faceCount == 0 )
	{
		return;
	}

	if ( (int)app.chunks.size() <= id.index1 )
	{
		app.chunks.resize( (size_t)id.index1 * 2 + 16 );
	}

	ChunkVisual& visual = app.chunks[id.index1];
	visual.id = id;
	visual.generation = id.generation;
	visual.slot = app.renderer.AllocSlot();
	visual.body = nbChunk_GetBody( id );
	visual.alive = true;
	AttachSlot( app, visual.body, visual.slot );
	BuildChunkMesh( app, visual );
}

// A chunk that lost a bond may show more faces. The old mesh stays on the GPU until its page is compacted, so it
// keeps the old slot, which is freed to hide it, and the new mesh gets a slot of its own.
static void RebuildChunkVisual( App& app, ChunkVisual& visual )
{
	if ( visual.builtFrame == app.frame )
	{
		return;
	}

	app.renderer.RemoveMesh( visual.mesh );
	DetachSlot( app, visual.body, visual.slot );
	app.renderer.FreeSlot( visual.slot );
	visual.slot = app.renderer.AllocSlot();
	AttachSlot( app, visual.body, visual.slot );
	BuildChunkMesh( app, visual );
}

static void RemoveChunkVisual( App& app, int index )
{
	ChunkVisual& visual = app.chunks[index];
	DetachSlot( app, visual.body, visual.slot );
	app.renderer.RemoveMesh( visual.mesh );
	app.renderer.FreeSlot( visual.slot );
	visual = ChunkVisual();
}

static void SyncChunks( App& app )
{
	nbEvents events = nbWorld_GetEvents( app.destruction );

	for ( int i = 0; i < events.destroyedCount; ++i )
	{
		nbChunkId id = events.destroyedChunks[i];
		if ( id.index1 < (int)app.chunks.size() && app.chunks[id.index1].alive && app.chunks[id.index1].generation == id.generation )
		{
			RemoveChunkVisual( app, id.index1 );
		}
	}

	for ( int i = 0; i < events.createdCount; ++i )
	{
		nbChunkId id = events.createdChunks[i];
		if ( nbChunk_IsValid( id ) )
		{
			AddChunkVisual( app, id );
		}
	}

	for ( int i = 0; i < events.movedCount; ++i )
	{
		nbChunkId id = events.movedChunks[i];
		if ( nbChunk_IsValid( id ) == false || id.index1 >= (int)app.chunks.size() )
		{
			continue;
		}

		ChunkVisual& visual = app.chunks[id.index1];
		if ( visual.alive == false || visual.generation != id.generation )
		{
			continue;
		}

		DetachSlot( app, visual.body, visual.slot );
		visual.body = nbChunk_GetBody( id );
		AttachSlot( app, visual.body, visual.slot );
	}

	for ( int i = 0; i < events.exposedCount; ++i )
	{
		nbChunkId id = events.exposedChunks[i];
		if ( nbChunk_IsValid( id ) && id.index1 < (int)app.chunks.size() )
		{
			ChunkVisual& visual = app.chunks[id.index1];
			if ( visual.alive && visual.generation == id.generation )
			{
				RebuildChunkVisual( app, visual );
			}
		}
	}

	// What the figures hit, for the menu
	for ( int i = 0; i < events.collisionCount; ++i )
	{
		const nbCollisionEvent& collision = events.collisions[i];
		if ( NB_IS_NON_NULL( collision.figureId ) )
		{
			app.figureCollisions += 1;
			app.figureBreakThroughs += collision.passThrough > 0.0f ? 1 : 0;
			app.lastFigureCollision = collision;
		}
	}
}


//----------------------------------------------------------------------------------------------------------------------
// Static meshes

static void BuildGround( App& app, float h )
{
	if ( app.groundMesh >= 0 )
	{
		app.renderer.RemoveMesh( app.groundMesh );
		app.renderer.FreeSlot( app.groundSlot );
	}

	app.groundSlot = app.renderer.AllocSlot();
	app.renderer.SetSlot( app.groundSlot, b3Vec3_zero, b3Quat_identity );

	b3Vec3 up = { 0.0f, 1.0f, 0.0f };
	GpuVertex vertices[4] = {
		Renderer::MakeVertex( { -h, 0.0f, h }, up, MaterialGround, app.groundSlot ),
		Renderer::MakeVertex( { h, 0.0f, h }, up, MaterialGround, app.groundSlot ),
		Renderer::MakeVertex( { h, 0.0f, -h }, up, MaterialGround, app.groundSlot ),
		Renderer::MakeVertex( { -h, 0.0f, -h }, up, MaterialGround, app.groundSlot ),
	};
	uint16_t indices[6] = { 0, 1, 2, 0, 2, 3 };
	app.groundMesh = app.renderer.AddMesh( vertices, 4, indices, 6, app.groundSlot );
}

// Icosphere with smooth normals, built for slot zero and re-slotted per ball
static void BuildBallMesh( App& app, float radius )
{
	const float t = 1.6180339f;
	std::vector<b3Vec3> vertices = {
		{ -1, t, 0 }, { 1, t, 0 }, { -1, -t, 0 }, { 1, -t, 0 }, { 0, -1, t }, { 0, 1, t },
		{ 0, -1, -t }, { 0, 1, -t }, { t, 0, -1 }, { t, 0, 1 }, { -t, 0, -1 }, { -t, 0, 1 },
	};
	std::vector<int> triangles = { 0, 11, 5, 0, 5, 1, 0, 1, 7, 0, 7, 10, 0, 10, 11, 1, 5, 9, 5, 11, 4, 11, 10, 2, 10, 7, 6, 7, 1, 8,
								   3, 9, 4, 3, 4, 2, 3, 2, 6, 3, 6, 8, 3, 8, 9, 4, 9, 5, 2, 4, 11, 6, 2, 10, 8, 6, 7, 9, 8, 1 };
	for ( b3Vec3& v : vertices )
	{
		v = b3Normalize( v );
	}

	for ( int level = 0; level < 2; ++level )
	{
		std::vector<int> refined;
		for ( size_t i = 0; i < triangles.size(); i += 3 )
		{
			int a = triangles[i], b = triangles[i + 1], c = triangles[i + 2];
			int ab = (int)vertices.size();
			vertices.push_back( b3Normalize( b3Add( vertices[a], vertices[b] ) ) );
			int bc = (int)vertices.size();
			vertices.push_back( b3Normalize( b3Add( vertices[b], vertices[c] ) ) );
			int ca = (int)vertices.size();
			vertices.push_back( b3Normalize( b3Add( vertices[c], vertices[a] ) ) );
			int next[12] = { a, ab, ca, b, bc, ab, c, ca, bc, ab, bc, ca };
			refined.insert( refined.end(), next, next + 12 );
		}
		triangles = refined;
	}

	// Shared midpoints are not merged, the ball is small enough either way
	app.ballVertices.clear();
	for ( b3Vec3 n : vertices )
	{
		app.ballVertices.push_back( Renderer::MakeVertex( b3MulSV( radius, n ), n, MaterialSteel, 0 ) );
	}
	app.ballIndices.clear();
	for ( int index : triangles )
	{
		app.ballIndices.push_back( (uint16_t)index );
	}
}

//----------------------------------------------------------------------------------------------------------------------
// Figures

// A capsule from one point to the other with smooth normals: a half sphere at each end and the tube between them, a
// sphere when both ends meet. Sides around and rings over each half sphere.
static void AppendCapsule( App& app, b3Vec3 start, b3Vec3 end, float radius, int material, int slot, int sides = 16,
						   int rings = 5 )
{
	b3Vec3 axis = b3Sub( end, start );
	float length = b3Length( axis );
	b3Vec3 y = length > 1.0e-6f ? b3MulSV( 1.0f / length, axis ) : b3Vec3_axisY;
	b3Vec3 x = b3Normalize( b3Cross( fabsf( y.y ) < 0.9f ? b3Vec3_axisY : b3Vec3_axisX, y ) );
	b3Vec3 z = b3Cross( x, y );

	// Rows from the pole at the start to the pole at the end, the half sphere at the start up to its equator first
	uint16_t first = (uint16_t)app.vertexScratch.size();
	int rows = 2 * ( rings + 1 );
	for ( int row = 0; row < rows; ++row )
	{
		bool top = row > rings;
		float angle = 0.5f * B3_PI * (float)( top ? row - rings - 1 : row - rings ) / (float)rings;
		float c = cosf( angle );
		float s = sinf( angle );
		b3Vec3 center = top ? end : start;
		for ( int side = 0; side <= sides; ++side )
		{
			float phi = 2.0f * B3_PI * (float)side / (float)sides;
			b3Vec3 radial = b3Add( b3MulSV( cosf( phi ), x ), b3MulSV( sinf( phi ), z ) );
			b3Vec3 normal = b3Add( b3MulSV( c, radial ), b3MulSV( s, y ) );
			app.vertexScratch.push_back( Renderer::MakeVertex( b3MulAdd( center, radius, normal ), normal, material, slot ) );
		}
	}
	for ( int row = 0; row + 1 < rows; ++row )
	{
		for ( int side = 0; side < sides; ++side )
		{
			uint16_t a = (uint16_t)( first + row * ( sides + 1 ) + side );
			uint16_t b = (uint16_t)( a + sides + 1 );
			uint16_t triangles[6] = { a, b, (uint16_t)( a + 1 ), (uint16_t)( a + 1 ), b, (uint16_t)( b + 1 ) };
			app.indexScratch.insert( app.indexScratch.end(), triangles, triangles + 6 );
		}
	}
}

// A tube from one point to the other with smooth normals: round across, its ends flat with rims rounded by a radius, its
// radius going from one at the start to one at the end. Sides around and rings over each rim.
static void AppendTube( App& app, b3Vec3 start, b3Vec3 end, float startRadius, float endRadius, float rim, int material, int slot,
						int sides = 20, int rings = 3 )
{
	b3Vec3 axis = b3Sub( end, start );
	float length = b3Length( axis );
	b3Vec3 y = length > 1.0e-6f ? b3MulSV( 1.0f / length, axis ) : b3Vec3_axisY;
	b3Vec3 x = b3Normalize( b3Cross( fabsf( y.y ) < 0.9f ? b3Vec3_axisY : b3Vec3_axisX, y ) );
	b3Vec3 z = b3Cross( x, y );
	rim = b3ClampFloat( rim, 1.0e-4f, 0.95f * b3MinFloat( 0.5f * length, b3MinFloat( startRadius, endRadius ) ) );

	// Rows from the middle of the flat end at the start over its rim, up the side and over the rim at the end to the middle
	// of the flat end there: along the axis, out from it, and the normal in both
	uint16_t first = (uint16_t)app.vertexScratch.size();
	int rows = 2 * ( rings + 1 ) + 2;
	for ( int row = 0; row < rows; ++row )
	{
		bool top = row >= rows / 2;
		float along, out, normalOut, normalAlong;
		if ( row == 0 || row == rows - 1 )
		{
			along = top ? length : 0.0f;
			out = 0.0f;
			normalOut = 0.0f;
			normalAlong = top ? 1.0f : -1.0f;
		}
		else
		{
			// Over the rim from the flat end to the side at the start, from the side to the flat end at the end
			int k = top ? row - rows / 2 : row - 1;
			float angle = 0.5f * B3_PI * (float)k / (float)rings;
			angle = top ? angle : angle - 0.5f * B3_PI;
			float radius = top ? endRadius : startRadius;
			normalOut = cosf( angle );
			normalAlong = sinf( angle );
			out = radius - rim + rim * normalOut;
			along = ( top ? length - rim : rim ) + rim * normalAlong;
		}
		for ( int side = 0; side <= sides; ++side )
		{
			float phi = 2.0f * B3_PI * (float)side / (float)sides;
			b3Vec3 radial = b3Add( b3MulSV( cosf( phi ), x ), b3MulSV( sinf( phi ), z ) );
			b3Vec3 normal = b3Add( b3MulSV( normalOut, radial ), b3MulSV( normalAlong, y ) );
			b3Vec3 position = b3Add( b3MulAdd( start, along, y ), b3MulSV( out, radial ) );
			app.vertexScratch.push_back( Renderer::MakeVertex( position, normal, material, slot ) );
		}
	}
	for ( int row = 0; row + 1 < rows; ++row )
	{
		for ( int side = 0; side < sides; ++side )
		{
			uint16_t a = (uint16_t)( first + row * ( sides + 1 ) + side );
			uint16_t b = (uint16_t)( a + sides + 1 );
			uint16_t triangles[6] = { a, b, (uint16_t)( a + 1 ), (uint16_t)( a + 1 ), b, (uint16_t)( b + 1 ) };
			app.indexScratch.insert( app.indexScratch.end(), triangles, triangles + 6 );
		}
	}
}

// A part of the trunk like a tire, as on the mannequin of the reference pictures: around an ellipse of half widths a along
// x and b along z, twice hy high, its edges rounded all the way round by the radius r and its side straight between the
// roundings. The surface is the ellipse of half widths a - r and b - r swept by a circle of radius r, so the rounding is
// even all round and the part has no flat sides. Its widths scale from low at the bottom to high at the top.
static void AppendTire( App& app, b3Vec3 center, float a, float hy, float b, float r, int material, int slot, float low = 1.0f,
						float high = 1.0f, int sides = 32, int rings = 4 )
{
	r = b3ClampFloat( r, 1.0e-4f, 0.98f * b3MinFloat( hy, b3MinFloat( a, b ) ) );
	float coreA = a - r;
	float coreB = b - r;

	// Rows from the middle of the flat bottom over the rounding at the bottom, up the side and over the rounding at the top
	// to the middle of the flat top, as AppendTube has them
	uint16_t first = (uint16_t)app.vertexScratch.size();
	int rows = 2 * ( rings + 1 ) + 2;
	for ( int row = 0; row < rows; ++row )
	{
		bool top = row >= rows / 2;
		bool middle = row == 0 || row == rows - 1;
		float angle = top ? 0.5f * B3_PI : -0.5f * B3_PI;
		if ( middle == false )
		{
			int k = top ? row - rows / 2 : row - 1;
			angle = 0.5f * B3_PI * (float)k / (float)rings + ( top ? 0.0f : -0.5f * B3_PI );
		}
		float normalOut = middle ? 0.0f : cosf( angle );
		float normalUp = sinf( angle );
		float y = ( top ? hy - r : r - hy ) + r * normalUp;
		float scale = low + ( high - low ) * ( 0.5f + 0.5f * y / hy );
		float ring = middle ? 0.0f : 1.0f;
		for ( int side = 0; side <= sides; ++side )
		{
			float phi = 2.0f * B3_PI * (float)side / (float)sides;
			float cosine = cosf( phi );
			float sine = sinf( phi );
			b3Vec3 across = { b3MaxFloat( coreB, 1.0e-3f ) * cosine, 0.0f, b3MaxFloat( coreA, 1.0e-3f ) * sine };
			b3Vec3 out = b3Normalize( across );
			b3Vec3 position = { center.x + scale * ( ring * coreA * cosine + r * normalOut * out.x ), center.y + y,
								center.z + scale * ( ring * coreB * sine + r * normalOut * out.z ) };
			b3Vec3 normal = { normalOut * out.x, normalUp, normalOut * out.z };
			app.vertexScratch.push_back( Renderer::MakeVertex( position, normal, material, slot ) );
		}
	}
	for ( int row = 0; row + 1 < rows; ++row )
	{
		for ( int side = 0; side < sides; ++side )
		{
			uint16_t i = (uint16_t)( first + row * ( sides + 1 ) + side );
			uint16_t j = (uint16_t)( i + sides + 1 );
			uint16_t triangles[6] = { i, j, (uint16_t)( i + 1 ), (uint16_t)( i + 1 ), j, (uint16_t)( j + 1 ) };
			app.indexScratch.insert( app.indexScratch.end(), triangles, triangles + 6 );
		}
	}
}

// How a rounded box changes along its y axis, see AppendRoundedBox: the scale of its width across x and of its depth
// across z at its lowest and at its highest y, and in its middle, where a negative scale means halfway between. The
// scale runs as a curve of the second degree through the three.
struct Taper
{
	float lowX = 1.0f;
	float highX = 1.0f;
	float lowZ = 1.0f;
	float highZ = 1.0f;
	float midX = -1.0f;
	float midZ = -1.0f;
};

// A scale of a taper at a share of the height and how fast it changes per share
static float TaperScale( float low, float mid, float high, float t, float* slope )
{
	// The control point of the curve that passes through the scale in the middle
	float control = mid < 0.0f ? 0.5f * ( low + high ) : 2.0f * mid - 0.5f * ( low + high );
	*slope = 2.0f * ( control - low ) * ( 1.0f - t ) + 2.0f * ( high - control ) * t;
	return low * ( 1.0f - t ) * ( 1.0f - t ) + 2.0f * control * t * ( 1.0f - t ) + high * t * t;
}

// A box around a center with its edges and corners rounded by the radius, smooth, as nb_roundedBoxBone has it: the
// faces of a box smaller by the radius on every side pushed out by the radius, cylinders along its edges and spheres at
// its corners. Each of the six faces is a grid that reaches halfway round its edges and corners, where it meets the
// grid of the next face, in steps of even angles, so the normals turn smoothly from one face to the next. A taper
// narrows the box along y, like a limb toward its end.
static void AppendRoundedBox( App& app, b3Vec3 center, b3Vec3 halfExtents, float radius, int material, int slot, int steps = 3,
							  Taper taper = Taper() )
{
	const int maxSteps = 4;
	steps = steps < 1 ? 1 : ( steps > maxSteps ? maxSteps : steps );
	const int count = 2 * ( steps + 1 );
	float h[3] = { halfExtents.x, halfExtents.y, halfExtents.z };
	float r = b3ClampFloat( radius, 1.0e-4f, 0.95f * b3MinFloat( h[0], b3MinFloat( h[1], h[2] ) ) );
	float core[3] = { h[0] - r, h[1] - r, h[2] - r };
	float c[3] = { center.x, center.y, center.z };

	// Along each axis: the flat part of the face and on either side of it the round out to 45 degrees, at the reach
	// over the radius that turns the normal by each step
	float grid[3][2 * ( maxSteps + 1 )];
	for ( int a = 0; a < 3; ++a )
	{
		for ( int k = 0; k <= steps; ++k )
		{
			float reach = core[a] + r * tanf( 0.25f * B3_PI * (float)k / (float)steps );
			grid[a][steps - k] = -reach;
			grid[a][steps + 1 + k] = reach;
		}
	}

	for ( int a = 0; a < 3; ++a )
	{
		int u = ( a + 1 ) % 3;
		int v = ( a + 2 ) % 3;
		for ( int side = 0; side < 2; ++side )
		{
			// A point on the box grown by the radius goes to the nearest point of the inner box and out from it by the
			// radius. Both faces at an edge compute the points they share the same way.
			uint16_t first = (uint16_t)app.vertexScratch.size();
			for ( int i = 0; i < count; ++i )
			{
				for ( int j = 0; j < count; ++j )
				{
					float g[3];
					g[a] = side == 0 ? grid[a][0] : grid[a][count - 1];
					g[u] = grid[u][i];
					g[v] = grid[v][j];
					float inner[3];
					for ( int k = 0; k < 3; ++k )
					{
						inner[k] = b3ClampFloat( g[k], -core[k], core[k] );
					}
					b3Vec3 normal = b3Normalize( { g[0] - inner[0], g[1] - inner[1], g[2] - inner[2] } );
					b3Vec3 p = b3MulAdd( { inner[0], inner[1], inner[2] }, r, normal );

					// Shaped by the taper, the normal turned by the inverse transpose of the shaping
					float t = ( p.y + h[1] ) / ( 2.0f * h[1] );
					float dx, dz;
					float sx = TaperScale( taper.lowX, taper.midX, taper.highX, t, &dx );
					float sz = TaperScale( taper.lowZ, taper.midZ, taper.highZ, t, &dz );
					dx /= 2.0f * h[1];
					dz /= 2.0f * h[1];
					b3Vec3 turned = { normal.x / sx, normal.y - dx * p.x / sx * normal.x - dz * p.z / sz * normal.z,
									  normal.z / sz };
					b3Vec3 position = { c[0] + sx * p.x, c[1] + p.y, c[2] + sz * p.z };
					app.vertexScratch.push_back( Renderer::MakeVertex( position, b3Normalize( turned ), material, slot ) );
				}
			}

			// Counterclockwise seen from outside: u, v and the outward axis turn like x, y and z
			for ( int i = 0; i + 1 < count; ++i )
			{
				for ( int j = 0; j + 1 < count; ++j )
				{
					uint16_t q00 = (uint16_t)( first + i * count + j );
					uint16_t q10 = (uint16_t)( q00 + count );
					uint16_t q01 = (uint16_t)( q00 + 1 );
					uint16_t q11 = (uint16_t)( q10 + 1 );
					uint16_t outward[6] = { q00, q10, q11, q00, q11, q01 };
					uint16_t inward[6] = { q00, q11, q10, q00, q01, q11 };
					const uint16_t* triangles = side == 1 ? outward : inward;
					app.indexScratch.insert( app.indexScratch.end(), triangles, triangles + 6 );
				}
			}
		}
	}
}

// A cross section of a loft, see AppendLoft: where it lies along the y axis of its bone, its half width along x and its
// half depth along z, and where its middle lies in x and z
struct LoftRing
{
	float y;
	float a;
	float b;
	float x;
	float z;
};

// The y, a, b, x or z of a cross section by its place in that order
static float LoftValue( const LoftRing& ring, int k )
{
	const float values[5] = { ring.y, ring.a, ring.b, ring.x, ring.z };
	return values[k];
}

// A part of a body as a loft: cross sections along the y axis of its bone, each round like an ellipse or squarer, by the
// exponent of a superellipse, 2 for an ellipse, joined by a skin that runs smoothly through them, a curve of the third
// degree from each to the next, and closed at both ends by a dome as high as a share of the smaller half axis of the
// section there. So a thigh is thick at the hip and narrow at the knee, a calf swells, and a chest slopes to the neck,
// as tubes and boxes cannot. Sides around, rows between two sections, smooth normals from the skin itself.
static void AppendLoft( App& app, const LoftRing* rings, int count, int material, int slot, float square = 2.0f,
						float capLow = 0.5f, float capHigh = 0.5f, int sides = 20, int between = 3 )
{
	const int capRows = 3;
	std::vector<LoftRing> rows;
	rows.reserve( (size_t)( ( count - 1 ) * between + 1 + 2 * capRows ) );

	// The dome at the low end, from its pole
	const LoftRing& low = rings[0];
	float lowHeight = capLow * b3MinFloat( low.a, low.b );
	for ( int k = capRows; k >= 1; --k )
	{
		float angle = 0.5f * B3_PI * (float)k / (float)capRows;
		float c = k == capRows ? 0.0f : cosf( angle );
		rows.push_back( { low.y - lowHeight * sinf( angle ), c * low.a, c * low.b, low.x, low.z } );
	}

	// The sections and the skin between them: each value with the slope per meter that the sections on either side give
	// it, one-sided at the ends
	for ( int i = 0; i + 1 < count; ++i )
	{
		int before = i > 0 ? i - 1 : 0;
		int after = i + 2 < count ? i + 2 : count - 1;
		float dy = rings[i + 1].y - rings[i].y;
		for ( int step = 0; step < between; ++step )
		{
			float t = (float)step / (float)between;
			float t2 = t * t;
			float t3 = t2 * t;
			float v[5];
			v[0] = rings[i].y + t * dy;
			for ( int k = 1; k < 5; ++k )
			{
				float p1 = LoftValue( rings[i], k );
				float p2 = LoftValue( rings[i + 1], k );
				float m1 = ( p2 - LoftValue( rings[before], k ) ) / ( rings[i + 1].y - rings[before].y );
				float m2 = ( LoftValue( rings[after], k ) - p1 ) / ( rings[after].y - rings[i].y );
				v[k] = ( 2.0f * t3 - 3.0f * t2 + 1.0f ) * p1 + ( t3 - 2.0f * t2 + t ) * dy * m1 + ( 3.0f * t2 - 2.0f * t3 ) * p2 +
					   ( t3 - t2 ) * dy * m2;
			}
			rows.push_back( { v[0], v[1], v[2], v[3], v[4] } );
		}
	}
	rows.push_back( rings[count - 1] );

	// The dome at the high end, to its pole
	const LoftRing& high = rings[count - 1];
	float highHeight = capHigh * b3MinFloat( high.a, high.b );
	for ( int k = 1; k <= capRows; ++k )
	{
		float angle = 0.5f * B3_PI * (float)k / (float)capRows;
		float c = k == capRows ? 0.0f : cosf( angle );
		rows.push_back( { high.y + highHeight * sinf( angle ), c * high.a, c * high.b, high.x, high.z } );
	}

	// The points of the skin, row by row from the low pole to the high one
	int rowCount = (int)rows.size();
	int ringSize = sides + 1;
	float exponent = 2.0f / square;
	std::vector<b3Vec3> points( (size_t)( rowCount * ringSize ) );
	for ( int row = 0; row < rowCount; ++row )
	{
		const LoftRing& ring = rows[row];
		for ( int side = 0; side <= sides; ++side )
		{
			float phi = 2.0f * B3_PI * (float)( side % sides ) / (float)sides;
			float cosine = cosf( phi );
			float sine = sinf( phi );
			float px = ( cosine < 0.0f ? -1.0f : 1.0f ) * powf( fabsf( cosine ), exponent );
			float pz = ( sine < 0.0f ? -1.0f : 1.0f ) * powf( fabsf( sine ), exponent );
			points[row * ringSize + side] = { ring.x + ring.a * px, ring.y, ring.z + ring.b * pz };
		}
	}

	// The normal of a point from its neighbours along the loft and around it
	uint16_t first = (uint16_t)app.vertexScratch.size();
	for ( int row = 0; row < rowCount; ++row )
	{
		for ( int side = 0; side <= sides; ++side )
		{
			b3Vec3 normal = { 0.0f, row == 0 ? -1.0f : 1.0f, 0.0f };
			if ( row > 0 && row + 1 < rowCount )
			{
				int next = ( side % sides + 1 ) % sides;
				int last = ( side % sides + sides - 1 ) % sides;
				b3Vec3 around = b3Sub( points[row * ringSize + next], points[row * ringSize + last] );
				b3Vec3 along = b3Sub( points[( row + 1 ) * ringSize + side], points[( row - 1 ) * ringSize + side] );
				b3Vec3 across = b3Cross( along, around );
				normal = b3Length( across ) > 1.0e-9f ? b3Normalize( across ) : normal;
			}
			app.vertexScratch.push_back( Renderer::MakeVertex( points[row * ringSize + side], normal, material, slot ) );
		}
	}
	for ( int row = 0; row + 1 < rowCount; ++row )
	{
		for ( int side = 0; side < sides; ++side )
		{
			uint16_t a = (uint16_t)( first + row * ringSize + side );
			uint16_t b = (uint16_t)( a + ringSize );
			uint16_t triangles[6] = { a, b, (uint16_t)( a + 1 ), (uint16_t)( a + 1 ), b, (uint16_t)( b + 1 ) };
			app.indexScratch.insert( app.indexScratch.end(), triangles, triangles + 6 );
		}
	}
}

// The color of every bone of the humanoid of the library, each part of the body in its own, the two parts of the chest in
// one, see scene.glsl
static const int s_boneMaterials[nb_humanoidBoneCount] = {
	MaterialFigurePink,	 MaterialFigureYellow, MaterialFigureOrange, MaterialFigureRed,	 MaterialFigureRed,
	MaterialFigureBrown, MaterialFigureSkin,   MaterialFigureGreen,	 MaterialFigureTeal, MaterialFigureLime,
	MaterialFigureGreen, MaterialFigureTeal,   MaterialFigureLime,	 MaterialFigureBlue, MaterialFigureViolet,
	MaterialFigureDark,	 MaterialFigureBlue,   MaterialFigureViolet, MaterialFigureDark,
};

// The colors of whole figures, one after the other, when a figure has one color like a mannequin of a game, and of
// their shirts when they are drawn as people
static const int s_figureMaterials[] = { MaterialFigureRed,	 MaterialFigureTeal, MaterialFigureYellow, MaterialFigureLime,
										 MaterialFigureBlue, MaterialFigurePink, MaterialFigureOrange, MaterialFigureViolet };

// A limb of the humanoid as a box with rounded edges along its local y axis, from one joint to the next and reaching on
// past a joint by a share of its radius into the wider bone it meets there, so a bent joint shows no gap. The radius is
// that of the box, its thickness across its x axis and the round of its edges are shares of it. The taper narrows it from
// the joint near the body, at its lowest y, to the far one.
static void AppendLimb( App& app, const nbBoneDef& bone, float radius, float before, float after, float thickness, float round,
						Taper taper, int material, int slot )
{
	float low = bone.start.y - bone.radius - before * radius;
	float high = bone.end.y + bone.radius + after * radius;
	b3Vec3 center = { bone.start.x, 0.5f * ( low + high ), bone.start.z };
	b3Vec3 half = { thickness * radius, 0.5f * ( high - low ), radius };
	AppendRoundedBox( app, center, half, round * b3MinFloat( half.x, half.z ), material, slot, radius > 0.05f ? 3 : 2, taper );
}

// A limb of the humanoid as a tube along its local y axis, from one joint to the next and reaching on past a joint by a
// share of its radius into the wider bone it meets there, so a bent joint shows no gap. Its radius at the joint near the
// body and at the far one, and the rims of its flat ends rounded by a share of the smaller.
static void AppendLimbTube( App& app, const nbBoneDef& bone, float nearRadius, float farRadius, float before, float after,
							float rim, int material, int slot )
{
	float low = bone.start.y - bone.radius - before * nearRadius;
	float high = bone.end.y + bone.radius + after * farRadius;
	AppendTube( app, { bone.start.x, low, bone.start.z }, { bone.start.x, high, bone.start.z }, nearRadius, farRadius,
				rim * b3MinFloat( nearRadius, farRadius ), material, slot );
}

// A bone of the humanoid of the library like the mannequin of a game, chunkier than the shapes the physics has, as a
// game draws a body over its ragdoll. The limbs are round tubes with rounded rims, 1.05 to 1.3 times as thick as their
// capsules and narrowing a little from the body out, so a limb that lies on a side sinks one to two centimeters into
// the ground, the head up to two. The trunk is stacked like tires, one for each of its bones, round all round without
// flat sides, as on the mannequin of the reference pictures: the chest in its two parts with a crease between them, the
// upper one the broadest part of the trunk and standing out in front, below it the ribs and the belly, narrower down to
// the waist, and the pelvis as the largest, as wide as the thighs reach, with their tops inside it. The arms hang from
// balls around the shoulder joints at the upper corners of the chest, the hands are flat like mittens, the feet are
// shoes wider than the shins, and the head is a large egg on a short, thick neck, with two small round eyes that show
// where the figure looks. This is the look of the figures until round 112 and the one the demo starts with, see
// AppendBodyPart for the figure drawn as a person. The bones under it have the dimensions of a person since round 113,
// see nbMakeHumanoidBones, so its hips are narrower and its arms shorter than they were.
static void AppendMannequinPart( App& app, int index, const nbBoneDef& bone, int material, int slot )
{
	const float limb = 1.2f;
	if ( bone.shape == nb_boxBone )
	{
		// A shoe, wider than the shin above it, its toes a little rounder
		b3Vec3 h = { 1.5f * bone.halfExtents.x, bone.halfExtents.y, bone.halfExtents.z };
		AppendRoundedBox( app, bone.center, h, 0.5f * b3MinFloat( h.x, b3MinFloat( h.y, h.z ) ), material, slot, 2 );
		return;
	}
	if ( bone.shape == nb_roundedBoxBone )
	{
		// Widths and depths after those of the chest, each part narrower toward the waist from above and below
		const nbBoneDef& chest = app.figureBones[nb_humanoidChest];
		float w = chest.halfExtents.x;
		float d = chest.halfExtents.z;
		b3Vec3 c = bone.center;
		b3Vec3 h = bone.halfExtents;
		switch ( index )
		{
			case nb_humanoidChest:
				// The upper part of the chest, round like the cushions below it, the broadest part of the trunk, taller and
				// deeper than the cushions and standing out in front of them: its top as wide as the shoulders, the neck
				// coming out of its middle and the balls of the shoulders at its upper corners
				AppendTire( app, { c.x, c.y, c.z + 0.05f * d }, 1.02f * w, h.y, 1.05f * d, 0.85f * h.y, material, slot, 0.95f,
							1.0f );
				return;

			case nb_humanoidLowerChest:
			{
				// The lower part of the chest under a crease, reaching a little down into the ribs
				float half = 1.2f * h.y;
				AppendTire( app, { c.x, c.y - 0.25f * h.y, c.z }, 0.95f * w, half, 0.95f * d, 0.9f * half, material, slot, 0.94f,
							1.0f );
				return;
			}

			case nb_humanoidRibs:
				// Round like tires stacked on each other, with no flat sides, and taller than the physics has them, so they
				// overlap a little and meet in a deep crease with no gap
				AppendTire( app, c, 0.93f * w, 1.3f * h.y, 0.9f * d, 1.17f * h.y, material, slot, 0.95f, 1.0f );
				return;

			case nb_humanoidBelly:
				AppendTire( app, c, 0.91f * w, 1.3f * h.y, 0.86f * d, 1.17f * h.y, material, slot, 0.97f, 1.0f );
				return;

			case nb_humanoidPelvis:
			{
				// The largest tire under the belly, wider than it, as wide as the thighs reach out in its middle, so they
				// come out from under it with their tops hidden in it, as wide at the top as at the bottom so the tops stay
				// inside. Its bottom round like a U between the thighs, its back round over the seat.
				const nbBoneDef& thigh = app.figureBones[nb_humanoidThighLeft];
				float hips = fabsf( thigh.restTransform.p.x ) + 1.3f * thigh.radius + 0.005f;
				AppendTire( app, { c.x, c.y - 0.12f * h.y, c.z }, hips, 1.12f * h.y, 0.94f * d, 1.0f * h.y, material, slot );
				return;
			}

			case nb_humanoidHead:
			{
				// The egg of the mannequin, as large as it was on the capsule the head had until round 112, 1.2 times as
				// wide as that capsule and 1.5 times as high: larger than the box the head has since round 113, which has
				// the size of the head of a person. Taller than wide and deep, its sides and face flat, its crown round and
				// its chin narrower, a little ahead of the neck so the neck shows under the back of the head.
				float capsule = 1.24f * h.x;
				b3Vec3 middle = { c.x, c.y + 0.25f * h.y, c.z + 0.11f * h.z };
				b3Vec3 half = { 1.2f * capsule, 1.5f * capsule, 1.3f * capsule };
				float round = 0.9f * half.x;
				Taper egg = { 0.84f, 0.97f, 0.9f, 0.97f, 1.0f, 1.0f };
				AppendRoundedBox( app, middle, half, round, material, slot, 4, egg );

				// Two small round eyes standing out of the face, in its color
				b3Vec3 core = { half.x - round, half.y - round, half.z - round };
				for ( int side = -1; side <= 1; side += 2 )
				{
					float x = 0.3f * half.x * (float)side;
					float y = 0.12f * half.y;
					float dx = b3MaxFloat( fabsf( x ) - core.x, 0.0f );
					float dy = b3MaxFloat( fabsf( y ) - core.y, 0.0f );
					float z = core.z + sqrtf( b3MaxFloat( round * round - dx * dx - dy * dy, 0.0f ) ) - 0.03f * capsule;
					float t = ( y + half.y ) / ( 2.0f * half.y );
					float slope;
					float sx = TaperScale( egg.lowX, egg.midX, egg.highX, t, &slope );
					float sz = TaperScale( egg.lowZ, egg.midZ, egg.highZ, t, &slope );
					b3Vec3 eye = { middle.x + sx * x, middle.y + y, middle.z + sz * z };
					AppendCapsule( app, eye, eye, 0.14f * capsule, material, slot, 10, 3 );
				}
				return;
			}

			default:
				AppendRoundedBox( app, c, h, bone.radius, material, slot );
				return;
		}
	}

	float r = limb * bone.radius;
	switch ( index )
	{
		case nb_humanoidNeck:
			AppendLimb( app, bone, 1.1f * bone.radius, 0.4f, 0.2f, 1.0f, 0.6f, { 1.08f, 1.0f, 1.0f, 1.0f }, material, slot );
			return;

		case nb_humanoidUpperArmLeft:
		case nb_humanoidUpperArmRight:
			AppendLimbTube( app, bone, 1.25f * bone.radius, 1.2f * bone.radius, -0.2f, 0.4f, 0.3f, material, slot );
			{
				// The ball of the shoulder around the joint, so it stays where it is as the arm turns, 1.7 times as thick
				// as the arm, partly in the chest below its upper corner, the arm coming out of it wherever it points
				float arm = 1.25f * bone.radius;
				b3Vec3 ball = { 1.7f * arm, 1.7f * arm, 1.6f * arm };
				AppendRoundedBox( app, { bone.start.x, bone.start.y - bone.radius, bone.start.z }, ball, 0.95f * ball.z, material,
								  slot, 3 );
			}
			return;

		case nb_humanoidForearmLeft:
		case nb_humanoidForearmRight:
			AppendLimbTube( app, bone, 1.12f * bone.radius, 1.05f * bone.radius, 0.4f, 0.1f, 0.3f, material, slot );
			return;

		case nb_humanoidHandLeft:
		case nb_humanoidHandRight:
			AppendLimb( app, bone, r, 0.3f, 0.0f, 0.7f, 0.6f, { 0.95f, 1.0f, 0.95f, 0.95f }, material, slot );
			return;

		case nb_humanoidThighLeft:
		case nb_humanoidThighRight:
			// From a little below the hip, so the top of the thigh stays inside the pelvis where it is widest
			AppendLimbTube( app, bone, 1.3f * bone.radius, 1.2f * bone.radius, -0.3f, 0.4f, 0.3f, material, slot );
			return;

		case nb_humanoidShinLeft:
		case nb_humanoidShinRight:
			AppendLimbTube( app, bone, 1.2f * bone.radius, 1.17f * bone.radius, 0.4f, 0.0f, 0.3f, material, slot );
			return;

		default:
			AppendCapsule( app, bone.start, bone.end, bone.radius, material, slot );
			return;
	}
}

// A cross section of a part of the body, see AppendBodyPart: for a limb, how far along it lies from the joint near
// the body as a share of the length of the bone, and its half width, half depth and middle as shares of the radius of
// the capsule. For a part of the trunk or the head, how far above the middle of its box as a share of the half height,
// and its half width, half depth and middle as shares of the half width and the half depth of the box.
struct BodySection
{
	float t;
	float a;
	float b;
	float x;
	float z;
};

// A bone of the humanoid of the library as a part of the body of a person, the second look of the figures, chosen with
// "Als Mensch" in the menu or --human: drawn over the shape the physics has, as a game draws a
// body over its ragdoll: each a loft shaped like that part of a person, see AppendLoft, mostly within a centimeter and
// a half of the shape that collides for it and nowhere more than about two. The trunk runs smoothly from the hips to
// a chest that stands out in front and slopes to the neck, each of its parts reaching into the next, so the back shows
// no gap as it bends. A thigh is thick at the hip and narrow at the knee, a shin has its calf at the back, an upper
// arm its shoulder on top, a forearm narrows to a flat wrist, a hand is flat with a thumb in front, a foot is a shoe,
// and the head has a jaw narrower than its skull, eyes, a nose, ears and hair. The sizes come from the bones, which
// since round 113 have the dimensions of a person, see nbMakeHumanoidBones. The hair is drawn in its own material,
// negative for none.
static void AppendBodyPart( App& app, int index, const nbBoneDef& bone, int material, int hair, int slot )
{
	// A limb hangs along its local y, +z ahead, and its local x points to the right of the figure: out for a right limb
	bool left = index == nb_humanoidUpperArmLeft || index == nb_humanoidForearmLeft || index == nb_humanoidHandLeft ||
				index == nb_humanoidThighLeft || index == nb_humanoidShinLeft || index == nb_humanoidFootLeft;
	float out = left ? -1.0f : 1.0f;
	float from = bone.start.y - bone.radius;
	float length = bone.end.y + bone.radius - from;
	float r = bone.radius;
	b3Vec3 c = bone.center;
	b3Vec3 h = bone.halfExtents;
	LoftRing rings[8];
	auto limb = [&]( std::initializer_list<BodySection> sections, float square, float capLow, float capHigh ) {
		int count = 0;
		for ( const BodySection& section : sections )
		{
			rings[count++] = { from + section.t * length, section.a * r, section.b * r, bone.start.x + section.x * r,
							   bone.start.z + section.z * r };
		}
		AppendLoft( app, rings, count, material, slot, square, capLow, capHigh );
	};
	auto block = [&]( std::initializer_list<BodySection> sections, float square, float capLow, float capHigh, int color ) {
		int count = 0;
		for ( const BodySection& section : sections )
		{
			rings[count++] = { c.y + section.t * h.y, section.a * h.x, section.b * h.z, c.x + section.x * h.x,
							   c.z + section.z * h.z };
		}
		AppendLoft( app, rings, count, color, slot, square, capLow, capHigh, 24 );
	};

	switch ( index )
	{
		case nb_humanoidPelvis:
			// From between the thighs out to the hips, as wide as the thighs reach so their tops stay inside, the seat
			// round at the back, and in to the waist
			block( { { -0.7f, 0.6f, 0.76f, 0.0f, 0.0f },
					 { -0.2f, 1.08f, 1.04f, 0.0f, -0.08f },
					 { 0.35f, 1.06f, 1.0f, 0.0f, -0.05f },
					 { 1.0f, 0.93f, 0.92f, 0.0f, 0.0f } },
				   2.4f, 0.4f, 0.3f, material );
			return;

		case nb_humanoidBelly:
			block(
				{ { -1.4f, 1.03f, 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 1.02f, 0.0f, 0.03f }, { 1.4f, 0.99f, 1.03f, 0.0f, 0.03f } },
				2.4f, 0.3f, 0.3f, material );
			return;

		case nb_humanoidRibs:
			block(
				{ { -1.4f, 1.01f, 0.98f, 0.0f, 0.02f }, { 0.0f, 1.01f, 1.0f, 0.0f, 0.03f }, { 1.4f, 1.03f, 1.05f, 0.0f, 0.06f } },
				2.4f, 0.3f, 0.3f, material );
			return;

		case nb_humanoidLowerChest:
			block( { { -1.3f, 1.06f, 0.93f, 0.0f, 0.0f }, { 0.0f, 1.08f, 1.0f, 0.0f, 0.0f }, { 1.3f, 1.12f, 1.03f, 0.0f, 0.0f } },
				   2.5f, 0.3f, 0.3f, material );
			return;

		case nb_humanoidChest:
			// The widest part of the trunk, between the shoulders, and from them sloping up to the neck
			block( { { -1.2f, 0.86f, 0.96f, 0.0f, 0.0f },
					 { -0.3f, 0.98f, 1.0f, 0.0f, 0.0f },
					 { 0.15f, 0.86f, 0.95f, 0.0f, -0.03f },
					 { 0.5f, 0.66f, 0.8f, 0.0f, -0.08f },
					 { 0.85f, 0.44f, 0.62f, 0.0f, -0.12f } },
				   2.5f, 0.3f, 0.3f, material );
			return;

		case nb_humanoidNeck:
			// Wider where it comes out of the chest, up into the head
			limb( { { 0.16f, 1.3f, 1.15f, 0.0f, 0.0f }, { 0.47f, 0.98f, 1.0f, 0.0f, 0.0f }, { 0.84f, 0.92f, 0.97f, 0.0f, 0.0f } },
				  2.0f, 0.3f, 0.3f );
			return;

		case nb_humanoidHead:
		{
			// The chin ahead and narrow, the jaw, the cheeks, the skull at its widest over the ears, and the crown
			block( { { -0.78f, 0.55f, 0.56f, 0.0f, 0.2f },
					 { -0.5f, 0.8f, 0.8f, 0.0f, 0.12f },
					 { -0.05f, 0.95f, 0.93f, 0.0f, 0.04f },
					 { 0.45f, 1.0f, 1.0f, 0.0f, 0.0f },
					 { 0.72f, 0.86f, 0.88f, 0.0f, -0.03f } },
				   2.3f, 0.6f, 0.5f, material );

			// Two eyes and a nose, which show where the figure looks, and ears
			for ( int side = -1; side <= 1; side += 2 )
			{
				b3Vec3 eye = { c.x + 0.42f * h.x * (float)side, c.y + 0.05f * h.y, c.z + 0.89f * h.z };
				AppendCapsule( app, eye, eye, 0.13f * h.x, MaterialFigureDark, slot, 10, 3 );
				b3Vec3 lobe = { c.x + 0.96f * h.x * (float)side, c.y - 0.2f * h.y, c.z - 0.06f * h.z };
				b3Vec3 tip = { c.x + 1.0f * h.x * (float)side, c.y + 0.1f * h.y, c.z - 0.14f * h.z };
				AppendCapsule( app, lobe, tip, 0.15f * h.x, material, slot, 8, 2 );
			}
			AppendCapsule( app, { c.x, c.y + 0.08f * h.y, c.z + 0.93f * h.z }, { c.x, c.y - 0.2f * h.y, c.z + 1.04f * h.z },
						   0.14f * h.x, material, slot, 8, 2 );

			// The hair over the skull, behind the forehead and above the ears
			if ( hair >= 0 )
			{
				block( { { -0.05f, 1.02f, 0.98f, 0.0f, -0.1f },
						 { 0.45f, 1.06f, 1.03f, 0.0f, -0.06f },
						 { 0.75f, 0.9f, 0.93f, 0.0f, -0.03f } },
					   2.3f, 0.15f, 0.55f, hair );
			}
			return;
		}

		case nb_humanoidUpperArmLeft:
		case nb_humanoidUpperArmRight:
			// The shoulder round over the joint and a little out, then the arm down to the elbow
			limb( { { -0.02f, 1.2f, 1.24f, 0.06f * out, 0.0f },
					{ 0.3f, 1.06f, 1.12f, 0.0f, 0.0f },
					{ 0.65f, 0.94f, 1.04f, 0.0f, 0.0f },
					{ 1.0f, 0.84f, 0.88f, 0.0f, 0.0f } },
				  2.0f, 0.9f, 0.6f );
			return;

		case nb_humanoidForearmLeft:
		case nb_humanoidForearmRight:
			// Thickest below the elbow, down to a wrist that is flat as the hand
			limb( { { 0.0f, 1.02f, 1.08f, 0.0f, 0.0f },
					{ 0.25f, 1.12f, 1.18f, 0.0f, 0.0f },
					{ 0.7f, 0.8f, 0.86f, 0.0f, 0.0f },
					{ 1.0f, 0.62f, 0.78f, 0.0f, 0.0f } },
				  2.0f, 0.6f, 0.5f );
			return;

		case nb_humanoidHandLeft:
		case nb_humanoidHandRight:
			// Flat, its palm toward the thigh, widest at the knuckles, with the thumb in front
			limb( { { -0.03f, 0.66f, 0.86f, 0.0f, 0.0f },
					{ 0.25f, 0.55f, 1.22f, 0.0f, 0.0f },
					{ 0.55f, 0.48f, 1.18f, 0.0f, 0.0f },
					{ 0.9f, 0.36f, 0.92f, 0.0f, 0.0f } },
				  2.6f, 0.5f, 1.0f );
			AppendCapsule( app, { bone.start.x, from + 0.2f * length, bone.start.z + 0.8f * r },
						   { bone.start.x, from + 0.5f * length, bone.start.z + 1.5f * r }, 0.32f * r, material, slot, 8, 2 );
			return;

		case nb_humanoidThighLeft:
		case nb_humanoidThighRight:
			// Thick below the hip, its top inside the pelvis, narrow at the knee
			limb( { { -0.03f, 1.1f, 1.15f, 0.0f, 0.0f },
					{ 0.22f, 1.2f, 1.26f, 0.0f, -0.06f },
					{ 0.55f, 1.06f, 1.12f, 0.0f, 0.0f },
					{ 0.85f, 0.88f, 0.93f, 0.0f, 0.03f },
					{ 1.0f, 0.83f, 0.88f, 0.0f, 0.05f } },
				  2.0f, 0.5f, 0.6f );
			return;

		case nb_humanoidShinLeft:
		case nb_humanoidShinRight:
			// The knee, the calf at the back, and down to the ankle
			limb( { { 0.0f, 0.93f, 0.98f, 0.0f, 0.05f },
					{ 0.27f, 0.95f, 1.07f, 0.0f, -0.13f },
					{ 0.65f, 0.75f, 0.82f, 0.0f, -0.05f },
					{ 0.95f, 0.7f, 0.78f, 0.0f, 0.0f } },
				  2.0f, 0.6f, 0.5f );
			return;

		case nb_humanoidFootLeft:
		case nb_humanoidFootRight:
			// A shoe along the foot, its sole flat on the bottom of the box: a narrow heel, highest over the ankle, widest
			// at the ball and low at the toes
			block( { { -0.93f, 0.66f, 1.13f, 0.0f, 0.13f },
					 { -0.52f, 0.92f, 1.4f, 0.0f, 0.4f },
					 { 0.44f, 1.06f, 0.87f, 0.0f, -0.13f },
					 { 0.85f, 0.9f, 0.67f, 0.0f, -0.33f } },
				   3.5f, 0.6f, 0.7f, material );
			return;

		default:
			break;
	}

	if ( bone.shape == nb_boxBone )
	{
		AppendRoundedBox( app, c, h, 0.5f * b3MinFloat( h.x, b3MinFloat( h.y, h.z ) ), material, slot );
	}
	else if ( bone.shape == nb_roundedBoxBone )
	{
		AppendRoundedBox( app, c, h, bone.radius, material, slot );
	}
	else
	{
		AppendCapsule( app, bone.start, bone.end, bone.radius, material, slot );
	}
}

// What a bone of the humanoid wears when the figure is drawn as a person: skin on head, neck, forearms and hands, a
// shirt in the color of the figure over the trunk and the upper arms, trousers and shoes
static int ClothesMaterial( int bone, int shirt )
{
	switch ( bone )
	{
		case nb_humanoidNeck:
		case nb_humanoidHead:
		case nb_humanoidForearmLeft:
		case nb_humanoidForearmRight:
		case nb_humanoidHandLeft:
		case nb_humanoidHandRight:
			return MaterialFigureSkin;

		case nb_humanoidPelvis:
		case nb_humanoidThighLeft:
		case nb_humanoidThighRight:
		case nb_humanoidShinLeft:
		case nb_humanoidShinRight:
			return MaterialFigureDark;

		case nb_humanoidFootLeft:
		case nb_humanoidFootRight:
			return MaterialSteel;

		default:
			return shirt;
	}
}

// The slots of the skin of a figure in the poses the library gives, see nbFigure_PoseSkin: a pose for every slot, that
// of a bone or one between two bones, so the shells of the model bend at a joint the way its skin does, in steps,
// without a shader that blends. The bodies are drawn between two steps of the physics, and so is the skin, for the same
// fraction. Called while no step runs, see FinishPhysics.
static void PoseFigureSkin( App& app, FigureVisual& visual )
{
	if ( visual.skinMesh < 0 )
	{
		return;
	}

	int count = nbFigure_PoseSkin( visual.id, nbGetHumanoidSkin(), app.drawFraction, visual.skinPoses.data(),
								   (int)visual.skinPoses.size() );
	for ( int i = 0; i < count; ++i )
	{
		app.renderer.SetSlot( visual.skinSlots[i], b3ToVec3( visual.skinPoses[i].p ), visual.skinPoses[i].q );
	}
}

// The mannequin after the model as one skin over the bodies of a figure, the skin of the library, see nbGetHumanoidSkin
// and tools/mannequin: the shells of the model of Quaternius, the body in one material and the joints in another. Every
// vertex carries the slot of its pose, the pose of one bone or a pose between two, so the shells stay one piece where a
// joint bends.
static void BuildFigureSkin( App& app, FigureVisual& visual, int body, int joints )
{
	const nbSkin* skin = nbGetHumanoidSkin();
	visual.skinSlots.resize( (size_t)skin->poseCount );
	visual.skinPoses.resize( (size_t)skin->poseCount );
	for ( int i = 0; i < skin->poseCount; ++i )
	{
		visual.skinSlots[i] = app.renderer.AllocSlot();
	}

	app.vertexScratch.clear();
	for ( int i = 0; i < skin->vertexCount; ++i )
	{
		const nbSkinVertex& v = skin->vertices[i];
		b3Vec3 position = b3MulSV( visual.skinScale, { v.position[0], v.position[1], v.position[2] } );
		b3Vec3 normal = { (float)v.normal[0] / 127.0f, (float)v.normal[1] / 127.0f, (float)v.normal[2] / 127.0f };
		app.vertexScratch.push_back(
			Renderer::MakeVertex( position, normal, v.material == 0 ? body : joints, visual.skinSlots[v.pose] ) );
	}
	app.indexScratch.assign( skin->indices, skin->indices + skin->indexCount );
	visual.skinMesh = app.renderer.AddSkin( app.vertexScratch.data(), skin->vertexCount, app.indexScratch.data(),
											skin->indexCount, visual.skinSlots.data(), skin->poseCount );
	PoseFigureSkin( app, visual );
}

static void RemoveFigureSkin( App& app, FigureVisual& visual )
{
	if ( visual.skinMesh < 0 )
	{
		return;
	}

	app.renderer.RemoveMesh( visual.skinMesh );
	for ( int slot : visual.skinSlots )
	{
		app.renderer.FreeSlot( slot );
	}
	visual.skinMesh = -1;
	visual.skinSlots.clear();
}

// The meshes of the bones of a figure, each on a new slot on the body of its bone, so the poses of the frames move it.
// As the mannequin after the model one skin over all bones instead, see BuildFigureSkin. As the mannequin from the
// shapes of the physics each part of the body in its own color, or the whole figure in one after its place in the list
// of figures. As a person the figure in clothes, its shirt in that color.
static void BuildFigureMeshes( App& app, FigureVisual& visual, int figure )
{
	int count = (int)sizeof( s_figureMaterials ) / (int)sizeof( s_figureMaterials[0] );
	// The skin of the library, if it is written for the bones of this figure
	visual.skinScale = nbFigure_GetSkinScale( visual.id, nbGetHumanoidSkin() );
	bool skin = app.figureHuman == false && app.figureModel && visual.skinScale > 0.0f;
	for ( size_t i = 0; i < visual.bodies.size(); ++i )
	{
		int bone = (int)i;
		int material = MaterialPlaster;
		if ( app.figureHuman || app.figurePartColors == false )
		{
			material = s_figureMaterials[figure % count];
		}
		else if ( bone < nb_humanoidBoneCount )
		{
			material = s_boneMaterials[bone];
		}
		int slot = app.renderer.AllocSlot();
		app.vertexScratch.clear();
		app.indexScratch.clear();
		if ( app.figureHuman )
		{
			int clothes = bone < nb_humanoidBoneCount ? ClothesMaterial( bone, material ) : material;
			AppendBodyPart( app, bone, app.figureBones[bone], clothes, MaterialFigureDark, slot );
		}
		else if ( skin == false )
		{
			AppendMannequinPart( app, bone, app.figureBones[bone], material, slot );
		}

		// Under the skin a bone has a slot and no mesh
		visual.slots[i] = slot;
		visual.meshes[i] = app.renderer.AddMesh( app.vertexScratch.data(), (int)app.vertexScratch.size(), app.indexScratch.data(),
												 (int)app.indexScratch.size(), slot );
		AttachSlot( app, visual.bodies[i], slot );
	}

	if ( skin )
	{
		// With its parts in colors the mannequin as its model has it, orange with violet joints, else in the color of the
		// figure with dark joints
		int body = app.figurePartColors ? MaterialFigureOrange : s_figureMaterials[figure % count];
		int joints = app.figurePartColors ? MaterialFigureViolet : MaterialFigureDark;
		BuildFigureSkin( app, visual, body, joints );
	}
}

static void AddFigureVisual( App& app, nbFigureId id )
{
	FigureVisual visual;
	visual.id = id;
	int boneCount = nbFigure_GetBoneCount( id );
	for ( int i = 0; i < boneCount; ++i )
	{
		visual.bodies.push_back( nbFigure_GetBody( id, i ) );
	}
	visual.slots.resize( visual.bodies.size(), -1 );
	visual.meshes.resize( visual.bodies.size(), -1 );
	visual.targets.resize( visual.bodies.size() );
	BuildFigureMeshes( app, visual, (int)app.figures.size() );
	app.figures.push_back( visual );
}

// The figures drawn again in the colors the menu chose, where they are now
static void RebuildFigureVisuals( App& app )
{
	for ( size_t f = 0; f < app.figures.size(); ++f )
	{
		FigureVisual& visual = app.figures[f];
		for ( size_t i = 0; i < visual.bodies.size(); ++i )
		{
			DetachSlot( app, visual.bodies[i], visual.slots[i] );
			app.renderer.RemoveMesh( visual.meshes[i] );
			app.renderer.FreeSlot( visual.slots[i] );
		}
		RemoveFigureSkin( app, visual );
		BuildFigureMeshes( app, visual, (int)f );
	}
}

//----------------------------------------------------------------------------------------------------------------------
// Scenes

struct MaterialPreset
{
	nbMaterial material;
	uint8_t surface;
	uint8_t interior;
};

static MaterialPreset BrickPreset()
{
	MaterialPreset preset;
	preset.material = nbDefaultMaterial();
	preset.material.density = 1900.0f;
	preset.material.strength = 6.0e5f;
	preset.material.fragmentSize = 0.1f;
	preset.material.friction = 0.8f;
	preset.surface = MaterialBrick;
	preset.interior = MaterialBrickInterior;
	return preset;
}

// Boards of wood: light, and a tenth as strong as concrete. Drawn plain like plaster.
static MaterialPreset BoardPreset()
{
	MaterialPreset preset;
	preset.material = nbDefaultMaterial();
	preset.material.density = 600.0f;
	preset.material.strength = 1.0e5f;
	preset.material.fragmentSize = 0.15f;
	preset.material.friction = 0.6f;
	preset.surface = MaterialPlaster;
	preset.interior = MaterialPlaster;
	return preset;
}

static MaterialPreset ConcretePreset()
{
	MaterialPreset preset;
	preset.material = nbDefaultMaterial();
	preset.material.density = 2400.0f;
	preset.material.strength = 1.1e6f;
	preset.material.fragmentSize = 0.13f;
	preset.surface = MaterialConcrete;
	preset.interior = MaterialConcreteInterior;
	return preset;
}

static nbPieceDef MakePiece( b3Vec3 center, b3Vec3 halfExtents, const MaterialPreset& preset, uint8_t surface )
{
	nbPieceDef piece = nbDefaultPieceDef();
	piece.halfExtents = halfExtents;
	piece.transform.p = center;
	piece.surfaceMaterial = surface;
	piece.interiorMaterial = preset.interior;
	return piece;
}

static nbDestructibleDef MakeStructureDef( b3Vec3 position, float yaw, const MaterialPreset& preset, uint32_t seed,
											float cellSize )
{
	nbDestructibleDef def = nbDefaultDestructibleDef();
	def.cellSize = cellSize;
	def.position = b3ToPos( position );
	def.rotation = b3MakeQuatFromAxisAngle( b3Vec3_axisY, yaw );
	def.material = preset.material;
	def.seed = seed;
	return def;
}

static nbDestructibleId AddStructure( App& app, b3Vec3 position, float yaw, const MaterialPreset& preset,
									  const std::vector<nbPieceDef>& pieces, uint32_t seed, float cellSize = 0.0f )
{
	nbDestructibleDef def = MakeStructureDef( position, yaw, preset, seed, cellSize );
	return nbCreateDestructible( app.destruction, &def, pieces.data(), (int)pieces.size() );
}

// A structure waiting to be created, with everything its pieces point to
struct PendingStructure
{
	nbDestructibleDef def;
	std::vector<nbPieceDef> pieces;
	std::vector<nbOpening> openings[4];
	nbMaterial floorMaterial;
};

// Create the structures at once: while the calling thread builds one into the world, the workers already fracture the
// next, see nbCreateDestructibles
static std::vector<nbDestructibleId> CreateStructures( App& app, const std::vector<std::unique_ptr<PendingStructure>>& pending )
{
	std::vector<nbDestructibleDef> defs;
	std::vector<const nbPieceDef*> pieceLists;
	std::vector<int> pieceCounts;
	for ( const std::unique_ptr<PendingStructure>& structure : pending )
	{
		defs.push_back( structure->def );
		pieceLists.push_back( structure->pieces.data() );
		pieceCounts.push_back( (int)structure->pieces.size() );
	}

	std::vector<nbDestructibleId> ids( pending.size() );
	nbCreateDestructibles( app.destruction, defs.data(), pieceLists.data(), pieceCounts.data(), (int)pending.size(), ids.data() );
	return ids;
}

static void AddWall( App& app, b3Vec3 base, float yaw, b3Vec3 size, const MaterialPreset& preset, uint32_t seed )
{
	std::vector<nbPieceDef> pieces = { MakePiece( { 0.0f, 0.5f * size.y, 0.0f }, b3MulSV( 0.5f, size ), preset, preset.surface ) };
	AddStructure( app, base, yaw, preset, pieces, seed );
}

// Cut the doors and windows of one floor out of a wall that runs through all floors. The corners are along the wall
// and up from the floor. A door reaches below the wall, so it opens it to the ground.
static void AddOpenings( std::vector<nbOpening>& openings, const std::vector<b3Vec2>& corners, float length, float height,
						 float floorY, float thickness )
{
	for ( size_t i = 0; i + 1 < corners.size(); i += 2 )
	{
		b3Vec2 lower = corners[i], upper = corners[i + 1];
		float y0 = lower.y > 0.0f ? floorY + lower.y : floorY - 0.1f;
		float y1 = floorY + upper.y;
		nbOpening opening;
		opening.center = { 0.5f * ( lower.x + upper.x - length ), 0.5f * ( y0 + y1 - height ), 0.0f };
		opening.halfExtents = { 0.5f * ( upper.x - lower.x ), 0.5f * ( y1 - y0 ), thickness };
		openings.push_back( opening );
	}
}

static void BuildWallScene( App& app )
{
	MaterialPreset brick = BrickPreset();
	MaterialPreset concrete = ConcretePreset();
	AddWall( app, { 0.0f, 0.0f, 0.0f }, 0.0f, { 9.0f, 3.2f, 0.3f }, brick, 1 );
	AddWall( app, { 0.0f, 0.0f, -6.0f }, 0.0f, { 11.0f, 4.5f, 0.4f }, concrete, 2 );
	AddWall( app, { -6.5f, 0.0f, -2.5f }, 0.5f * B3_PI, { 5.0f, 2.2f, 0.25f }, brick, 3 );

	app.camera.position = { 0.0f, 1.8f, 9.0f };
	app.camera.yaw = 0.0f;
	app.camera.pitch = -0.05f;
}

// Brick walls through all floors with their doors and windows cut out, and concrete floors inside them. The walls are
// pre-fractured into cells, so a wall that gives way cracks along the cells and not along the floors.
static std::unique_ptr<PendingStructure> PrepareHouse( b3Vec3 position, float yaw, int floors, uint32_t seed )
{
	std::unique_ptr<PendingStructure> house = std::make_unique<PendingStructure>();
	MaterialPreset brick = BrickPreset();
	MaterialPreset concrete = ConcretePreset();

	float width = 9.0f, depth = 6.5f, story = 3.0f, t = 0.3f, slab = 0.25f;
	float level = story + slab;
	float height = (float)floors * level;
	float inner = depth - 2.0f * t;

	std::vector<b3Vec2> front0 = { { 3.9f, 0.0f }, { 5.1f, 2.2f }, { 1.0f, 1.0f },
								   { 2.6f, 2.2f }, { 6.4f, 1.0f }, { 8.0f, 2.2f } };
	std::vector<b3Vec2> front1 = { { 1.0f, 0.9f }, { 2.6f, 2.2f }, { 3.7f, 0.9f },
								   { 5.3f, 2.2f }, { 6.4f, 0.9f }, { 8.0f, 2.2f } };
	std::vector<b3Vec2> back = { { 1.5f, 0.9f }, { 3.0f, 2.2f }, { 6.0f, 0.9f }, { 7.5f, 2.2f } };
	std::vector<b3Vec2> side = { { 2.4f, 0.9f }, { 3.6f, 2.2f } };

	std::vector<nbOpening>* openings = house->openings;
	for ( int floor = 0; floor < floors; ++floor )
	{
		float y = (float)floor * level;
		AddOpenings( openings[0], floor == 0 ? front0 : front1, width, height, y, t );
		AddOpenings( openings[1], back, width, height, y, t );
		AddOpenings( openings[2], side, inner, height, y, t );
		AddOpenings( openings[3], side, inner, height, y, t );
	}

	// The front and back walls run along x, the end walls between them along z
	b3Quat alongZ = b3MakeQuatFromAxisAngle( b3Vec3_axisY, -0.5f * B3_PI );
	b3Vec3 centers[4] = {
		{ 0.0f, 0.5f * height, 0.5f * ( depth - t ) },
		{ 0.0f, 0.5f * height, -0.5f * ( depth - t ) },
		{ -0.5f * ( width - t ), 0.5f * height, 0.0f },
		{ 0.5f * ( width - t ), 0.5f * height, 0.0f },
	};

	std::vector<nbPieceDef>& pieces = house->pieces;
	for ( int w = 0; w < 4; ++w )
	{
		float length = w < 2 ? width : inner;
		nbPieceDef wall = MakePiece( centers[w], { 0.5f * length, 0.5f * height, 0.5f * t }, brick, MaterialPlaster );
		wall.transform.q = w < 2 ? b3Quat_identity : alongZ;
		wall.openings = openings[w].data();
		wall.openingCount = (int)openings[w].size();
		pieces.push_back( wall );
	}

	// The floors stay whole until something hits them, cells would only cost
	house->floorMaterial = concrete.material;
	for ( int floor = 0; floor < floors; ++floor )
	{
		nbPieceDef floorSlab = MakePiece( { 0.0f, (float)floor * level + story + 0.5f * slab, 0.0f },
										  { 0.5f * width - t, 0.5f * slab, 0.5f * depth - t }, concrete, MaterialConcrete );
		floorSlab.material = &house->floorMaterial;
		floorSlab.cellSize = -1.0f;
		pieces.push_back( floorSlab );
	}

	house->def = MakeStructureDef( position, yaw, brick, seed, 1.2f );
	return house;
}

static void BuildStressScene( App& app )
{
	MaterialPreset brick = BrickPreset();
	MaterialPreset concrete = ConcretePreset();
	uint32_t seed = 100;
	for ( int row = 0; row < 4; ++row )
	{
		for ( int column = 0; column < 4; ++column )
		{
			b3Vec3 base = { ( (float)column - 1.5f ) * 5.5f, 0.0f, -(float)row * 4.0f };
			AddWall( app, base, 0.0f, { 4.5f, 3.0f, 0.3f }, ( row + column ) & 1 ? concrete : brick, seed++ );
		}
	}

	app.camera.position = { 0.0f, 4.0f, 12.0f };
	app.camera.yaw = 0.0f;
	app.camera.pitch = -0.18f;
}

// A town of houses along two streets, to wreck as fast as you can
static const int TownRows = 4;
static const int TownColumns = 5;

static b3Vec3 TownHousePosition( int row, int column )
{
	return { 14.0f * ( (float)column - 0.5f * (float)( TownColumns - 1 ) ), 0.0f, -12.0f * (float)row };
}

// Every third house has a third floor
static int TownHouseFloors( int house )
{
	return house % 3 == 1 ? 3 : 2;
}

static void BuildTownScene( App& app )
{
	std::vector<std::unique_ptr<PendingStructure>> houses;
	uint32_t seed = 200;
	for ( int row = 0; row < TownRows; ++row )
	{
		for ( int column = 0; column < TownColumns; ++column )
		{
			// Every other row faces the other street
			int floors = TownHouseFloors( row * TownColumns + column );
			float yaw = ( row & 1 ) != 0 ? B3_PI : 0.0f;
			houses.push_back( PrepareHouse( TownHousePosition( row, column ), yaw, floors, seed++ ) );
		}
	}
	app.townHouses = CreateStructures( app, houses );

	app.camera.position = { 0.0f, 16.0f, 34.0f };
	app.camera.yaw = 0.0f;
	app.camera.pitch = -0.38f;
}

// The large city: 256 x 256 houses like the ones of the town on 3.6 x 3.1 km, 65 536 of them. Held at once they would
// take some 24 GB, so the stream of the library keeps only the houses within the load radius of the camera and the ones
// near anything that moves, see nbCreateStream. Damaged houses at rest go with their rubble and come back to the bit as
// they were.
static const int CitySide = 256;

static b3Vec3 CityHousePosition( int index )
{
	float half = 0.5f * (float)( CitySide - 1 );
	return { 14.0f * ( (float)( index % CitySide ) - half ), 0.0f, 12.0f * ( (float)( index / CitySide ) - half ) };
}

// Every third house has a third floor
static int CityHouseFloors( int index )
{
	return index % 3 == 1 ? 3 : 2;
}

// Every other row faces the other street
static std::unique_ptr<PendingStructure> PrepareCityHouse( int index )
{
	float yaw = ( ( index / CitySide ) & 1 ) != 0 ? B3_PI : 0.0f;
	return PrepareHouse( CityHousePosition( index ), yaw, CityHouseFloors( index ), (uint32_t)( 1000 + index ) );
}

// The stream asks for a house as it loads it, on the thread of the steps, and gives it back once it is built in
static void PrepareCitySite( int site, nbSiteDef* siteDef, void* context )
{
	City& city = *(City*)context;
	std::unique_ptr<PendingStructure>& house = city.building[(size_t)site];
	house = PrepareCityHouse( site );
	siteDef->def = house->def;
	siteDef->pieces = house->pieces.data();
	siteDef->pieceCount = (int)house->pieces.size();
}

static void ReleaseCitySite( int site, void* context )
{
	City& city = *(City*)context;
	city.building[(size_t)site].reset();
}

static void BuildCityScene( App& app )
{
	City& city = app.city;
	city = City();
	city.building.resize( (size_t)CitySide * CitySide );

	nbStreamDef def = nbDefaultStreamDef();
	def.loadRadius = app.cityRadius;
	def.prepareFcn = PrepareCitySite;
	def.releaseFcn = ReleaseCitySite;
	def.userContext = &city;
	city.stream = nbCreateStream( app.destruction, &def );
	for ( int index = 0; index < CitySide * CitySide; ++index )
	{
		// 9 x 6.5 m, 3.25 m per storey
		b3Vec3 p = CityHousePosition( index );
		float height = 3.25f * (float)CityHouseFloors( index );
		nbStream_AddSite( city.stream, { { p.x - 4.5f, 0.0f, p.z - 3.25f }, { p.x + 4.5f, height, p.z + 3.25f } } );
	}

	// On a street between two rows, looking along it, with the houses around at once
	app.camera.position = { 0.0f, 2.5f, 0.0f };
	app.camera.yaw = 0.5f * B3_PI;
	app.camera.pitch = -0.05f;
	nbStream_LoadAround( city.stream, &app.camera.position, 1 );
}

// A row of figures in front of a brick wall, two more on a block of concrete that the tools can take from under them, and
// one on the wall itself. They stand animated until something knocks them down, see nbCreateFigure, and get up again.
static const int FigureRow = 5;

// The figures of the demo: humanoids of 1.8 m and 74 kg on the rig of the library, whose bones the app keeps to draw them,
// see AddFigureVisual. The definition points to the rig.
static nbFigureDef MakeFigureDef( App& app, nbRigDef* rig )
{
	*rig = nbDefaultRigDef();
	float standHeight = nbMakeHumanoidBones( 1.8f, 74.0f, app.figureBones, nb_humanoidBoneCount );
	rig->bones = app.figureBones;
	rig->boneCount = nb_humanoidBoneCount;

	nbFigureDef def = nbDefaultFigureDef();
	def.rig = rig;
	def.standHeight = standHeight;
	def.motors.muscles = app.figureMuscles;
	def.motors.uprightAgainstWorld = app.figureLegHold == false;
	return def;
}

static void BuildFigureScene( App& app )
{
	MaterialPreset brick = BrickPreset();
	MaterialPreset concrete = ConcretePreset();
	AddWall( app, { 6.0f, 0.0f, -3.0f }, 0.0f, { 14.0f, 2.6f, 0.3f }, brick, 11 );
	AddWall( app, { 11.5f, 0.0f, -0.5f }, 0.0f, { 3.2f, 1.2f, 1.6f }, concrete, 12 );

	// A thin wall of boards behind the middle three, 3 cm, that a hard shot sends them through, see the roadmap of the
	// game, 26.16. The brick wall behind it holds them.
	AddWall( app, { 6.0f, 0.0f, -1.6f }, 0.0f, { 6.4f, 2.4f, 0.03f }, BoardPreset(), 13 );

	nbRigDef rig;
	nbFigureDef def = MakeFigureDef( app, &rig );
	for ( int k = 0; k < FigureRow + 3; ++k )
	{
		b3Vec3 position = { 2.0f * (float)k, 0.0f, 0.0f };
		def.heading = 0.15f * (float)( k - FigureRow / 2 );
		if ( k >= FigureRow && k < FigureRow + 2 )
		{
			// On the concrete block
			position = { 10.9f + 1.2f * (float)( k - FigureRow ), 1.2f, -0.5f };
			def.heading = -0.4f;
		}
		else if ( k == FigureRow + 2 )
		{
			// On top of the brick wall, facing along it
			position = { 2.5f, 2.6f, -3.0f };
			def.heading = 0.5f * B3_PI;
		}
		def.position = b3ToPos( position );
		nbFigureId figure = nbCreateFigure( app.destruction, &def );
		if ( nbFigure_IsValid( figure ) )
		{
			AddFigureVisual( app, figure );
		}
	}

	// Right of the menu
	app.camera.position = { 4.4f, 2.6f, 11.0f };
	app.camera.yaw = 0.0f;
	app.camera.pitch = -0.14f;
}

// The clips of the fight: a straight punch of the right arm every two seconds, from the guard at the chin out in 0.12 s,
// and a guard with the left forearm across the face, both on the first pose of the idle clip of the library. A game
// brings its own clips, see nbFigure_PlayClip.
struct FightClips
{
	nbKeyframe idleKeys[NB_HUMANOID_CLIP_KEYFRAMES];
	b3Quat idlePoses[NB_HUMANOID_CLIP_KEYFRAMES * nb_humanoidBoneCount];
	nbKeyframe punchKeys[6];
	b3Quat punchPoses[6 * nb_humanoidBoneCount];
	nbKeyframe guardKeys[2];
	b3Quat guardPoses[2 * nb_humanoidBoneCount];
	nbClipDef punch;
	nbClipDef guard;
};

static void MakeFightClips( FightClips& clips )
{
	nbClipDef idle;
	nbMakeHumanoidClip( nb_clipIdle, 1.8f, clips.idleKeys, clips.idlePoses, NB_HUMANOID_CLIP_KEYFRAMES, &idle );

	// Rest, at the chin, out, held, at the chin, rest
	const float times[6] = { 0.0f, 0.8f, 0.92f, 1.07f, 1.35f, 2.0f };
	for ( int k = 0; k < 6; ++k )
	{
		b3Quat* pose = clips.punchPoses + k * nb_humanoidBoneCount;
		memcpy( pose, clips.idlePoses, sizeof( b3Quat ) * nb_humanoidBoneCount );
		if ( k == 1 || k == 4 )
		{
			pose[nb_humanoidUpperArmRight] = b3MakeQuatFromAxisAngle( b3Vec3_axisX, 1.0f );
			pose[nb_humanoidForearmRight] = b3MakeQuatFromAxisAngle( b3Vec3_axisX, 2.3f );
		}
		else if ( k == 2 || k == 3 )
		{
			pose[nb_humanoidUpperArmRight] = b3MakeQuatFromAxisAngle( b3Vec3_axisX, 1.5f );
			pose[nb_humanoidForearmRight] = b3Quat_identity;
		}
		clips.punchKeys[k] = { times[k], pose, b3Transform_identity };
	}
	clips.punch = { clips.punchKeys, 6, nb_humanoidBoneCount, true, false };

	// The left upper arm ahead and turned in, the forearm bent across before the face
	for ( int k = 0; k < 2; ++k )
	{
		b3Quat* pose = clips.guardPoses + k * nb_humanoidBoneCount;
		memcpy( pose, clips.idlePoses, sizeof( b3Quat ) * nb_humanoidBoneCount );
		pose[nb_humanoidUpperArmLeft] =
			b3MulQuat( b3MakeQuatFromAxisAngle( b3Vec3_axisX, 1.5f ), b3MakeQuatFromAxisAngle( b3Vec3_axisY, 1.3f ) );
		pose[nb_humanoidForearmLeft] = b3MakeQuatFromAxisAngle( b3Vec3_axisX, 1.6f );
		clips.guardKeys[k] = { 0.5f * (float)k, pose, b3Transform_identity };
	}
	clips.guard = { clips.guardKeys, 2, nb_humanoidBoneCount, true, false };
}

// Two pairs of fighters, see nbFigureDef::engageRadius: near each other they follow their clips with dynamic bones, so
// the punch of the left one in each pair meets the guard of the other on the left and its open chest on the right, with
// the force the clip takes behind it. The stick meets them as any body does.
static void BuildFightScene( App& app )
{
	static FightClips clips;
	MakeFightClips( clips );
	nbRigDef rig;
	nbFigureDef def = MakeFigureDef( app, &rig );
	def.engageRadius = 2.0f;
	for ( int pair = 0; pair < 2; ++pair )
	{
		float z = -3.0f * (float)pair;
		def.position = b3ToPos( { 0.0f, 0.0f, z } );
		def.heading = 0.0f;
		nbFigureId puncher = nbCreateFigure( app.destruction, &def );
		def.position = b3ToPos( { -0.2f, 0.0f, z + ( pair == 0 ? 0.77f : 0.72f ) } );
		def.heading = B3_PI;
		nbFigureId other = nbCreateFigure( app.destruction, &def );
		if ( nbFigure_IsValid( puncher ) && nbFigure_IsValid( other ) )
		{
			AddFigureVisual( app, puncher );
			AddFigureVisual( app, other );
			nbFigure_PlayClip( puncher, &clips.punch, 1.0f );
			if ( pair == 0 )
			{
				nbFigure_PlayClip( other, &clips.guard, 1.0f );
			}
		}
	}

	// From the side of the punching arms
	app.camera.position = { -3.4f, 1.5f, -1.1f };
	app.camera.yaw = 0.5f * B3_PI;
	app.camera.pitch = -0.08f;
}

// The town with two figures in the streets beside every house, like the town with figures of the benchmark: one a metre
// before an end wall and one before a long wall, turned with the house, where the grenades, their debris and the storeys
// that come down knock them over and bury them
static void AddTownFigures( App& app )
{
	nbRigDef rig;
	nbFigureDef def = MakeFigureDef( app, &rig );
	for ( int k = 0; k < 2 * TownRows * TownColumns; ++k )
	{
		int house = k / 2;
		int row = house / TownColumns;
		b3Vec3 local = k % 2 == 0 ? b3Vec3{ 5.7f, 0.0f, 1.5f } : b3Vec3{ -1.5f, 0.0f, -4.4f };
		local = ( row & 1 ) != 0 ? b3Vec3{ -local.x, local.y, -local.z } : local;
		def.position = b3ToPos( b3Add( TownHousePosition( row, house % TownColumns ), local ) );
		def.heading = 0.5f * B3_PI * (float)( k % 4 );
		nbFigureId figure = nbCreateFigure( app.destruction, &def );
		if ( nbFigure_IsValid( figure ) )
		{
			AddFigureVisual( app, figure );
		}
	}
}

// A fixed block of a course: a box in the physics and its mesh
static void AddStaticBox( App& app, b3Vec3 center, b3Vec3 half, b3Quat rotation, int material )
{
	b3BodyDef bodyDef = b3DefaultBodyDef();
	bodyDef.position = b3ToPos( center );
	bodyDef.rotation = rotation;
	b3BodyId body = b3CreateBody( app.physics, &bodyDef );
	b3BoxHull box = b3MakeBoxHull( half.x, half.y, half.z );
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	shapeDef.baseMaterial.friction = 0.8f;
	b3CreateHullShape( body, &shapeDef, &box.base );

	int slot = app.renderer.AllocSlot();
	app.renderer.SetSlot( slot, center, rotation );
	const b3Vec3 axes[3] = { b3Vec3_axisX, b3Vec3_axisY, b3Vec3_axisZ };
	const float extents[3] = { half.x, half.y, half.z };
	GpuVertex vertices[24];
	uint16_t indices[36];
	int count = 0;
	for ( int a = 0; a < 3; ++a )
	{
		for ( int s = -1; s <= 1; s += 2 )
		{
			// The corners of a face, counterclockwise seen from outside
			int u = ( a + 1 ) % 3;
			int w = ( a + 2 ) % 3;
			b3Vec3 normal = b3MulSV( (float)s, axes[a] );
			int first = count;
			for ( int c = 0; c < 4; ++c )
			{
				float cu = c == 1 || c == 2 ? 1.0f : -1.0f;
				float cw = c >= 2 ? 1.0f : -1.0f;
				b3Vec3 p = b3MulSV( (float)s * extents[a], axes[a] );
				p = b3MulAdd( p, cu * extents[u], axes[u] );
				p = b3MulAdd( p, cw * extents[w], axes[w] );
				vertices[count++] = Renderer::MakeVertex( p, normal, material, slot );
			}
			const int order[2][6] = { { 0, 2, 1, 0, 3, 2 }, { 0, 1, 2, 0, 2, 3 } };
			for ( int k = 0; k < 6; ++k )
			{
				indices[( first / 4 ) * 6 + k] = (uint16_t)( first + order[s > 0 ? 1 : 0][k] );
			}
		}
	}
	app.staticMeshes.push_back( app.renderer.AddMesh( vertices, 24, indices, 36, slot ) );
	app.staticSlots.push_back( slot );
}

// A slab whose top rises at an angle toward -z, from a line across the ground at a z up to a height, between x0 and x1
static void AddRamp( App& app, float x0, float x1, float z, float angle, float height )
{
	float length = height / sinf( angle );
	float thickness = 0.3f;
	b3Vec3 normal = { 0.0f, cosf( angle ), sinf( angle ) };
	b3Vec3 top = { 0.5f * ( x0 + x1 ), 0.5f * height, z - 0.5f * length * cosf( angle ) };
	b3Vec3 center = b3MulSub( top, 0.5f * thickness, normal );
	AddStaticBox( app, center, { 0.5f * ( x1 - x0 ), 0.5f * thickness, 0.5f * length },
				  b3MakeQuatFromAxisAngle( b3Vec3_axisX, angle ), MaterialConcrete );
}

// The course of the figure of the player: a ramp of 20 degrees and stairs of 15 cm up to a platform of 1.5 m, a slope of
// 60 degrees it does not climb, a block of 30 cm it steps onto and one of 60 cm it does not, a brick wall and three
// figures to run into. The figure of the player is a figure of the library made with nbFigureDef::steered: the keys give
// it the velocity it wants and the library moves it on its own feet, see UpdatePlayer.
static void ApplyPlayerGaitClips( App& app );
static std::vector<unsigned char> ReadWholeFile( const std::string& path );
static void ApplyPlayerBank( App& app );
static void ApplyPlayerGetUp( App& app );
static int DefaultBank( const App& app );
static bool PlayerMayKick( const App& app );

// In a stance of its own it walks this fast in that stance, up to the speed it walks in it at most, since round 223
static const float PlayerStanceSpeed = 1.0f;
static const float PlayerStanceLimit = 1.1f;

static void BuildPlayerScene( App& app )
{
	const float platform = 1.5f;
	const float rampAngle = 20.0f * B3_PI / 180.0f;
	const float steepAngle = 60.0f * B3_PI / 180.0f;
	const float edge = -4.2f;
	AddStaticBox( app, { 0.0f, 0.5f * platform, edge - 2.9f }, { 6.0f, 0.5f * platform, 2.9f }, b3Quat_identity,
				  MaterialConcrete );
	AddRamp( app, -6.0f, -2.0f, edge + platform / tanf( rampAngle ), rampAngle, platform );
	for ( int i = 0; i < 10; ++i )
	{
		float top = 0.15f * (float)( i + 1 );
		float z = edge + 0.3f * (float)( 9 - i );
		AddStaticBox( app, { 0.0f, 0.5f * top, z + 0.15f }, { 1.5f, 0.5f * top, 0.15f }, b3Quat_identity, MaterialConcrete );
	}
	AddRamp( app, 2.5f, 5.5f, edge + platform / tanf( steepAngle ), steepAngle, platform );
	AddStaticBox( app, { 8.5f, 0.15f, -1.5f }, { 1.5f, 0.15f, 1.5f }, b3Quat_identity, MaterialConcrete );
	AddStaticBox( app, { 8.5f, 0.3f, -5.0f }, { 1.5f, 0.3f, 1.5f }, b3Quat_identity, MaterialConcrete );
	AddWall( app, { -10.0f, 0.0f, 0.0f }, 0.5f * B3_PI, { 8.0f, 2.2f, 0.3f }, BrickPreset(), 21 );

	nbRigDef rig;
	nbFigureDef def = MakeFigureDef( app, &rig );
	// Near each other the figures follow their clips with dynamic bones, so a kick meets a body and not a shape that
	// is only moved, see nbFigureDef::engageRadius
	def.engageRadius = 2.0f;
	// The last one stands two steps from the figure of the player and looks at it, for the kick
	const b3Vec3 others[4] = { { 4.0f, 0.0f, 2.0f }, { 6.5f, 0.0f, 3.5f }, { -4.0f, 0.0f, 3.0f }, { -1.2f, 0.0f, 3.4f } };
	for ( int k = 0; k < 4; ++k )
	{
		def.position = b3ToPos( others[k] );
		def.heading = k < 3 ? 0.6f * (float)( k - 1 ) : 0.64f;
		nbFigureId figure = nbCreateFigure( app.destruction, &def );
		if ( nbFigure_IsValid( figure ) )
		{
			AddFigureVisual( app, figure );
		}
	}

	// With "Kampfstand" and "Aggro" its idle clip is an animation, made by tools/mannequin/make_clip.py: the library
	// walks it from the stance of its own gait and steps back into the stance of the clip as it stops
	static const nbClipDef fightIdle = { fightIdleKeyframes, FIGHTIDLE_KEYFRAMES, nb_humanoidBoneCount, true, true };
	static const nbClipDef aggroIdle = { aggroIdleKeyframes, AGGROIDLE_KEYFRAMES, nb_humanoidBoneCount, true, true };
	// The stances and the clips of the gait belong to the mode of the computed gait: the network follows its bank only
	int stance = app.playerNetwork ? 0 : app.playerStance;
	if ( stance > 0 )
	{
		def.clips[nb_clipIdle] = stance == 1 ? &fightIdle : &aggroIdle;
	}
#if defined( NEBENAN_PRIVATE_IDLE )
	static const nbClipDef privateIdle = { privateIdleKeyframes, PRIVATEIDLE_KEYFRAMES, nb_humanoidBoneCount, true, true };
	if ( stance == 3 )
	{
		def.clips[nb_clipIdle] = &privateIdle;
	}
#endif
	def.position = b3ToPos( { 0.0f, 0.0f, 5.0f } );
	def.heading = B3_PI;
	def.steered = true;
	def.steering.acceleration = app.playerAcceleration;
	def.steering.startAcceleration = app.playerStartAcceleration;
	def.steering.stopBraking = app.playerStopBraking;
	// In a stance of its own it walks in that stance up to PlayerStanceLimit, see nbFigureSteering::stanceWalkSpeed. With
	// the recorded gait the stance is its idle animation only: it walks after the recording at any speed, and the
	// library keeps its legs within the limits of hip and ankle as it leaves the stance and steps back into it.
	if ( stance > 0 )
	{
		bool recorded = app.playerRecordedGait || app.playerStyleWalk;
		def.steering.stanceWalkSpeed = app.playerGaitClips && recorded ? 0.0f : PlayerStanceLimit;
	}
	app.player = nbCreateFigure( app.destruction, &def );
	if ( nbFigure_IsValid( app.player ) )
	{
		AddFigureVisual( app, app.player );
		if ( app.playerGaitClips && app.playerNetwork == false )
		{
			ApplyPlayerGaitClips( app );
		}
		// The network follows a bank, not the gait the library computes: without a style chosen the neutral one
		if ( app.playerNetwork && app.playerBank < 0 )
		{
			app.playerBank = DefaultBank( app );
		}
		ApplyPlayerBank( app );
		ApplyPlayerGetUp( app );
	}
	app.playerFalls = 0;
	app.playerTracked = false;
	app.trackFit = app.playerNetwork ? nb_trackNoNetwork : nb_trackFits;
	if ( app.playerNetwork && nbFigure_IsValid( app.player ) )
	{
		std::vector<unsigned char> network = ReadWholeFile( app.trackFolder + "tracker.bin" );
		app.tracker = network.empty() ? nullptr : nbCreateTracker( network.data(), network.size() );
		app.trackFit = nbFigure_CheckTracker( app.player, app.tracker );
		if ( app.trackFit == nb_trackFits )
		{
			nbFigure_TrackAnimation( app.player, app.tracker );
		}
	}
	app.playerPivot = { 0.0f, 1.56f, 5.0f };
	app.camera.yaw = 0.0f;
	app.camera.pitch = -0.25f;
	app.camera.position = { 0.45f, 2.55f, 8.9f };
}

static std::vector<unsigned char> ReadWholeFile( const std::string& path )
{
	std::ifstream in( path, std::ios::binary );
	return std::vector<unsigned char>( std::istreambuf_iterator<char>( in ), std::istreambuf_iterator<char>() );
}

// The names of the banks in the folder of the demo, in the order of the alphabet
static void FindBanks( App& app )
{
	app.bankNames.clear();
	std::error_code error;
	for ( const auto& entry : std::filesystem::directory_iterator( SystemPath( app.bankFolder ), error ) )
	{
		// The bank to get up after is no style to walk after, see ApplyPlayerGetUp
		if ( entry.path().extension() == ".nbbank" && entry.path().stem() != "getup" )
		{
			app.bankNames.push_back( SystemText( entry.path().stem() ) );
		}
	}
	std::sort( app.bankNames.begin(), app.bankNames.end() );
}

// Whether the figure of the player may kick: in the mode of the computed gait only, the network never learnt a kick
static bool PlayerMayKick( const App& app )
{
	return app.playerNetwork == false && nbFigure_IsValid( app.player ) &&
		   nbFigure_GetState( app.player ) != nb_figureTracked;
}

// The bank of the neutral style, or the first one there is, -1 without banks
static int DefaultBank( const App& app )
{
	for ( int i = 0; i < (int)app.bankNames.size(); ++i )
	{
		if ( app.bankNames[i] == "Neutral" )
		{
			return i;
		}
	}
	return app.bankNames.empty() ? -1 : 0;
}

// The player walks after the bank the menu chose, or after its gait: the library copies what it needs of the file,
// and a bank goes only after the figure walks after another
static void ApplyPlayerBank( App& app )
{
	if ( nbFigure_IsValid( app.player ) == false )
	{
		return;
	}
	if ( app.playerNetwork == false || app.playerBank < 0 || app.playerBank >= (int)app.bankNames.size() )
	{
		// Driven by the network the figure keeps its bank, see nbFigure_SetMotionBank, and so does the menu
		if ( nbFigure_GetState( app.player ) == nb_figureTracked && app.bank != nullptr )
		{
			app.playerBank = app.bankLoaded;
			return;
		}
		nbFigure_SetMotionBank( app.player, nullptr );
		return;
	}
	if ( app.bankLoaded != app.playerBank )
	{
		std::vector<unsigned char> file = ReadWholeFile( app.bankFolder + app.bankNames[app.playerBank] + ".nbbank" );
		nbMotionBank* bank = file.empty() ? nullptr : nbCreateMotionBank( file.data(), file.size() );
		// A file that does not load leaves the figure the bank it has: driven by the network it keeps it anyway, see
		// nbFigure_SetMotionBank, and freeing it under the figure would leave the library reading freed memory
		if ( bank == nullptr && app.bank != nullptr )
		{
			app.playerBank = app.bankLoaded;
			return;
		}
		nbFigure_SetMotionBank( app.player, bank );
		if ( app.bank != nullptr )
		{
			nbDestroyMotionBank( app.bank );
		}
		app.bank = bank;
		app.bankLoaded = bank != nullptr ? app.playerBank : -1;
		return;
	}
	nbFigure_SetMotionBank( app.player, app.bank );
}

// The player gets up after the bank to get up after when it fell, or with the clips of the library, see
// nbFigure_SetGetUp: the file is read once, and stays for the figures of later scenes
static void ApplyPlayerGetUp( App& app )
{
	if ( nbFigure_IsValid( app.player ) == false )
	{
		return;
	}
	if ( app.playerGetUpBank && app.getUpLooked == false )
	{
		app.getUpLooked = true;
		std::vector<unsigned char> file = ReadWholeFile( app.bankFolder + "getup.nbbank" );
		app.getUpBank = file.empty() ? nullptr : nbCreateMotionBank( file.data(), file.size() );
	}
	nbFigure_SetGetUp( app.player, app.playerNetwork && app.playerGetUpBank ? app.getUpBank : nullptr, nullptr );
}

// The scene of the learned network, F99 in the roadmap: one figure follows a motion of its training as the network
// trained with ProtoMotions drives it, see nbFigure_TrackMotion. tools/protomotions/export_tracker.py writes both files,
// tracker.bin and motion.bin, here into the folder protomotions next to the demo or into the one of --track. The motion
// begins over the middle on a ground of triangles as the terrain of the training; on a box the figure loses it sooner.
// What hits the figure pushes its bones, the network answers what it sees.
static void BuildTrackScene( App& app )
{
	// Right of the menu, going along with the figure
	app.camera.position = { -2.5f, 1.6f, 6.0f };
	app.camera.yaw = 0.0f;
	app.camera.pitch = -0.12f;
	app.trackFollow = false;

	// A ground of 200 m of triangles of 5 m, counter-clockwise from above, with the friction of the training
	const int grid = 40;
	const float cell = 5.0f;
	std::vector<b3Vec3> points( ( grid + 1 ) * ( grid + 1 ) );
	std::vector<int32_t> corners( grid * grid * 6 );
	for ( int j = 0; j <= grid; ++j )
	{
		for ( int i = 0; i <= grid; ++i )
		{
			points[j * ( grid + 1 ) + i] = { cell * (float)( i - grid / 2 ), 0.0f, cell * (float)( j - grid / 2 ) };
		}
	}
	for ( int j = 0; j < grid; ++j )
	{
		for ( int i = 0; i < grid; ++i )
		{
			int a = j * ( grid + 1 ) + i, b = a + 1, c = a + grid + 1, d = c + 1;
			int32_t* t = corners.data() + 6 * ( j * grid + i );
			t[0] = a, t[1] = c, t[2] = d;
			t[3] = a, t[4] = d, t[5] = b;
		}
	}
	b3MeshDef meshDef = {};
	meshDef.vertices = points.data();
	meshDef.indices = corners.data();
	meshDef.vertexCount = (int)points.size();
	meshDef.triangleCount = grid * grid * 2;
	meshDef.identifyEdges = true;
	app.trackGround = b3CreateMesh( &meshDef, nullptr, 0 );
	b3BodyDef groundDef = b3DefaultBodyDef();
	b3ShapeDef groundShape = b3DefaultShapeDef();
	groundShape.baseMaterial.friction = 1.0f;
	b3CreateMeshShape( b3CreateBody( app.physics, &groundDef ), &groundShape, app.trackGround, { 1.0f, 1.0f, 1.0f } );

	std::vector<unsigned char> network = ReadWholeFile( app.trackFolder + "tracker.bin" );
	std::vector<unsigned char> file = ReadWholeFile( app.trackFolder + "motion.bin" );
	app.tracker = network.empty() ? nullptr : nbCreateTracker( network.data(), network.size() );

	// The motion: its frames of all bones, of each its place, rotation, velocity and angular velocity in the axes of the
	// library, see export_tracker.py
	const int body = 13;
	int head[3] = {};
	float rate = 0.0f, groundHeight = 0.0f;
	if ( file.size() >= 28 && memcmp( file.data(), "NBMOTION", 8 ) == 0 )
	{
		memcpy( head, file.data() + 8, sizeof( head ) );
		memcpy( &rate, file.data() + 20, sizeof( float ) );
		memcpy( &groundHeight, file.data() + 24, sizeof( float ) );
	}
	int frames = head[0] == 1 && head[1] == nb_humanoidBoneCount && rate > 0.0f ? head[2] : 0;
	size_t count = (size_t)( frames > 0 ? frames : 0 ) * nb_humanoidBoneCount;
	if ( app.tracker == nullptr || count == 0 || file.size() != 28 + count * body * sizeof( float ) )
	{
		app.trackMessage = "Kein Netz in " + app.trackFolder + ":\ntracker.bin und motion.bin schreibt\n"
							"tools/protomotions/export_tracker.py,\nder Ordner geht auch mit --track";
		return;
	}

	// Moved over the middle of the scene and onto its ground
	std::vector<float> raw( count * body );
	memcpy( raw.data(), file.data() + 28, raw.size() * sizeof( float ) );
	float startX = raw[0], startZ = raw[2];
	std::vector<b3WorldTransform> transforms( count );
	std::vector<b3Vec3> velocities( count ), spins( count );
	for ( size_t k = 0; k < count; ++k )
	{
		const float* b = raw.data() + body * k;
		transforms[k].p = b3ToPos( { b[0] - startX, b[1] - groundHeight, b[2] - startZ } );
		transforms[k].q = b3NormalizeQuat( b3Quat{ { b[3], b[4], b[5] }, b[6] } );
		velocities[k] = { b[7], b[8], b[9] };
		spins[k] = { b[10], b[11], b[12] };
	}

	// The figure of the training: the humanoid of the library with the motors it was trained with, not those of the menu
	nbRigDef rig;
	nbFigureDef def = MakeFigureDef( app, &rig );
	def.motors = nbDefaultFigureDef().motors;
	nbFigureId figure = nbCreateFigure( app.destruction, &def );
	nbTrackMotion motion = { transforms.data(), velocities.data(), spins.data(), frames, rate, 0.0f };
	if ( nbFigure_IsValid( figure ) == false || nbFigure_TrackMotion( figure, app.tracker, &motion ) == false )
	{
		app.trackMessage = "Das Netz passt nicht zur Figur der Bibliothek";
		return;
	}
	AddFigureVisual( app, figure );
	char text[160];
	snprintf( text, sizeof( text ), "Das Netz führt die Figur durch %.1f s Bewegung,\ndanach steht sie im letzten Bild. Neu laden (R)\nfängt von vorn an.",
			  (double)( (float)( frames - 1 ) / rate ) );
	app.trackMessage = text;
}

static void DestroyScene( App& app )
{
	// The worlds wait for their last steps by themselves, and their poses go with them
	app.poses = {};
	app.physicsPending = false;
	app.physicsStepTime = 0.0f;

	if ( nbWorld_IsValid( app.destruction ) )
	{
		nbDestroyWorld( app.destruction );
	}
	if ( b3World_IsValid( app.physics ) )
	{
		b3DestroyWorld( app.physics );
	}

	// The figure that tracked went with the world, its network and the mesh of its ground go after it
	nbDestroyTracker( app.tracker );
	app.tracker = nullptr;
	if ( app.trackGround != nullptr )
	{
		b3DestroyMesh( app.trackGround );
		app.trackGround = nullptr;
	}

	for ( size_t i = 0; i < app.chunks.size(); ++i )
	{
		if ( app.chunks[i].alive )
		{
			app.renderer.RemoveMesh( app.chunks[i].mesh );
			app.renderer.FreeSlot( app.chunks[i].slot );
		}
	}
	app.chunks.clear();

	for ( Ball& ball : app.balls )
	{
		app.renderer.RemoveMesh( ball.mesh );
		app.renderer.FreeSlot( ball.slot );
	}
	app.balls.clear();

	// The stick went with the world, the next frame builds it again
	if ( app.stick.slot >= 0 )
	{
		app.renderer.RemoveMesh( app.stick.mesh );
		app.renderer.FreeSlot( app.stick.slot );
	}
	app.stick.body = {};
	app.stick.anchor = {};
	app.stick.joint = {};
	app.stick.slot = -1;
	app.stick.mesh = -1;

	// The figures went with the world
	for ( FigureVisual& visual : app.figures )
	{
		for ( size_t i = 0; i < visual.meshes.size(); ++i )
		{
			app.renderer.RemoveMesh( visual.meshes[i] );
			app.renderer.FreeSlot( visual.slots[i] );
		}
		RemoveFigureSkin( app, visual );
	}
	app.figures.clear();
	app.bodySlots.clear();
	app.player = nb_nullFigureId;
	app.playerKicks = false;
	for ( size_t i = 0; i < app.staticMeshes.size(); ++i )
	{
		app.renderer.RemoveMesh( app.staticMeshes[i] );
		app.renderer.FreeSlot( app.staticSlots[i] );
	}
	app.staticMeshes.clear();
	app.staticSlots.clear();
	app.lastImpact = {};
	app.figureCollisions = 0;
	app.figureBreakThroughs = 0;
	app.lastFigureCollision = {};
	app.city = City();
	app.townHouses.clear();
}

// The threads a game would take on this machine, see nbGetRecommendedWorkerCount, unless the command line or a run of the
// scaling sets them
static int PreferredWorkers( const App& app, bool parallelPhysics )
{
	if ( app.forcedWorkers > 0 )
	{
		return app.forcedWorkers;
	}
	return app.automation.threads > 0 ? app.automation.threads : nbGetRecommendedWorkerCount( parallelPhysics );
}

// How every storey gives way: the fixed ranges it picks from with "Zufall je Etage", the values of the sliders without
static const nbStoreyCollapse* ActiveCollapse( const App& app )
{
	return app.storeyRandom ? app.randomCollapse : app.fixedCollapse;
}

static void LoadScene( App& app, SceneKind scene )
{
	DestroyScene( app );
	app.scene = scene;
	app.workerCount = PreferredWorkers( app, app.parallelPhysics );

	b3WorldDef worldDef = b3DefaultWorldDef();
	worldDef.workerCount = (uint32_t)app.workerCount;
	worldDef.enableJointPacks = app.jointPacks;
	app.physics = b3CreateWorld( &worldDef );

	// The ground of the large city reaches 100 m beyond its houses
	float groundSize = scene == SceneCity ? 7.0f * (float)CitySide + 100.0f : 150.0f;
	BuildGround( app, groundSize );
	if ( scene != SceneTrack )
	{
		// The figure of the learned network stands on a mesh as in its training instead, see BuildTrackScene
		b3BodyDef groundDef = b3DefaultBodyDef();
		groundDef.position = b3ToPos( { 0.0f, -1.0f, 0.0f } );
		b3BodyId ground = b3CreateBody( app.physics, &groundDef );
		b3BoxHull box = b3MakeBoxHull( groundSize, 1.0f, groundSize );
		b3ShapeDef groundShape = b3DefaultShapeDef();
		groundShape.baseMaterial.friction = 0.8f;
		b3CreateHullShape( ground, &groundShape, &box.base );
	}

	nbWorldDef def = nbDefaultWorldDef();
	def.physicsWorld = app.physics;
	def.collisionRadiusScale = 0.02f;
	def.workerCount = app.workerCount;
	def.maxDebrisBodies = app.maxDebrisBodies;
	def.debrisRestTime = app.debrisRestTime;
	def.fragmentScale = app.fragmentScale;
	def.supportScale = app.supportScale;
	def.storeyCollapse = ActiveCollapse( app )[0];
	def.topStoreyCollapse = ActiveCollapse( app )[1];
	def.asyncStep = app.parallelPhysics;
	def.stepRate = app.stepRate;
	app.destruction = nbCreateWorld( &def );
	app.stepRate = nbWorld_GetStepRate( app.destruction );

	switch ( scene )
	{
		case SceneWall:
			BuildWallScene( app );
			break;
		case SceneStress:
			BuildStressScene( app );
			break;
		case SceneCity:
			BuildCityScene( app );
			break;
		case SceneFigures:
			BuildFigureScene( app );
			break;
		case SceneFigureTown:
			BuildTownScene( app );
			AddTownFigures( app );
			break;
		case SceneFight:
			BuildFightScene( app );
			break;
		case ScenePlayer:
			BuildPlayerScene( app );
			break;
		case SceneTrack:
			BuildTrackScene( app );
			break;
		default:
			BuildTownScene( app );
			break;
	}

	SyncChunks( app );
}

//----------------------------------------------------------------------------------------------------------------------
// Tools

static void AimRay( const App& app, float screenX, float screenY, b3Vec3* origin, b3Vec3* direction )
{
	float width = sapp_widthf();
	float height = sapp_heightf();
	float ndcX = 2.0f * screenX / width - 1.0f;
	float ndcY = 1.0f - 2.0f * screenY / height;
	float tanY = tanf( 0.5f * app.camera.fovY );
	float tanX = tanY * width / height;

	*origin = app.camera.position;
	b3Vec3 d = app.camera.Forward();
	d = b3MulAdd( d, ndcX * tanX, app.camera.Right() );
	d = b3MulAdd( d, ndcY * tanY, app.camera.Up() );
	*direction = b3Normalize( d );
}

static nbImpactDef MakeImpact( const ToolSettings& settings )
{
	nbImpactDef impact = {};
	impact.radius = settings.radius;
	impact.damage = settings.damage;
	impact.ejectSpeed = settings.ejectSpeed;
	impact.fragmentCount = settings.fragments;
	return impact;
}

// Grenade explosion at a point: damage to the structures around it and a push for all bodies nearby
static void Detonate( App& app, b3Pos point )
{
	const ToolSettings& settings = app.tools[ToolGrenade];
	nbImpactDef impact = MakeImpact( settings );
	impact.point = point;
	impact.direction = b3Vec3_zero;
	impact.explosionImpulse = 40.0f * settings.ejectSpeed;
	app.lastImpact = nbWorld_ApplyImpact( app.destruction, &impact );
}

static void FireRay( App& app, b3Vec3 origin, b3Vec3 direction )
{
	const ToolSettings& settings = app.tools[app.tool];

	if ( app.tool == ToolRifle )
	{
		nbImpactDef impact = MakeImpact( settings );
		nbImpactResult result;
		if ( nbWorld_CastImpact( app.destruction, b3ToPos( origin ), b3MulSV( 250.0f, direction ), &impact, &result ) )
		{
			app.lastImpact = result;
		}
		else
		{
			// Push anything else that was hit
			b3RayResult ray = b3World_CastRayClosest( app.physics, b3ToPos( origin ), b3MulSV( 250.0f, direction ),
													  b3DefaultQueryFilter() );
			if ( ray.hit )
			{
				// A figure takes the hit itself: it flinches, or it falls and gets up again, see nbFigure_ApplyHit
				b3BodyId body = b3Shape_GetBody( ray.shapeId );
				int bone = 0;
				nbFigureId figure = nbWorld_GetFigureFromBody( app.destruction, body, &bone );
				if ( nbFigure_IsValid( figure ) )
				{
					nbHitDef hit = { 0, bone, b3MulSV( app.figureHitImpulse, direction ), ray.point };
					nbFigure_ApplyHit( figure, &hit );
				}
				else if ( b3Body_GetType( body ) == b3_dynamicBody )
				{
					b3Body_ApplyLinearImpulse( body, b3MulSV( 60.0f, direction ), ray.point, true );
				}
			}
		}
	}
	else if ( app.tool == ToolGrenade )
	{
		b3RayResult ray =
			b3World_CastRayClosest( app.physics, b3ToPos( origin ), b3MulSV( 250.0f, direction ), b3DefaultQueryFilter() );
		if ( ray.hit )
		{
			// Detonate slightly in front of the surface
			Detonate( app, b3OffsetPos( ray.point, b3MulSV( 0.15f, ray.normal ) ) );
		}
	}
	else
	{
		b3BodyDef bodyDef = b3DefaultBodyDef();
		bodyDef.type = b3_dynamicBody;
		bodyDef.position = b3ToPos( b3MulAdd( origin, 0.8f, direction ) );
		bodyDef.linearVelocity = b3MulSV( settings.ejectSpeed, direction );
		bodyDef.isBullet = true;
		b3BodyId body = b3CreateBody( app.physics, &bodyDef );

		b3ShapeDef shapeDef = b3DefaultShapeDef();
		shapeDef.density = 7800.0f;
		shapeDef.enableHitEvents = true;
		shapeDef.baseMaterial.friction = 0.6f;
		b3Sphere sphere = { b3Vec3_zero, settings.radius };
		b3CreateSphereShape( body, &shapeDef, &sphere );

		BuildBallMesh( app, settings.radius );
		Ball ball;
		ball.body = body;
		ball.slot = app.renderer.AllocSlot();
		for ( GpuVertex& v : app.ballVertices )
		{
			v.slot = (float)ball.slot;
		}
		ball.mesh = app.renderer.AddMesh( app.ballVertices.data(), (int)app.ballVertices.size(), app.ballIndices.data(),
										  (int)app.ballIndices.size(), ball.slot );
		ball.age = 0.0f;
		AttachSlot( app, body, ball.slot );
		app.balls.push_back( ball );
	}
}

static void Fire( App& app, float screenX, float screenY )
{
	// The stick follows the mouse instead, see UpdateStick
	if ( app.tool == ToolStick )
	{
		return;
	}

	b3Vec3 origin, direction;
	AimRay( app, screenX, screenY, &origin, &direction );
	FireRay( app, origin, direction );
}

static void FireAt( App& app, Tool tool, b3Vec3 target )
{
	app.tool = tool;
	if ( tool == ToolGrenade )
	{
		// A scripted grenade goes off at its target, whatever debris flies through the line of sight
		Detonate( app, b3ToPos( target ) );
		return;
	}
	FireRay( app, app.camera.position, b3Normalize( b3Sub( target, app.camera.position ) ) );
}

// A ball goes after 20 seconds or when there are too many
static void UpdateBalls( App& app, float dt )
{
	for ( size_t i = 0; i < app.balls.size(); )
	{
		Ball& ball = app.balls[i];
		ball.age += dt;
		if ( ball.age > 20.0f || app.balls.size() > 24 )
		{
			b3DestroyBody( ball.body );
			DetachSlot( app, ball.body, ball.slot );
			app.renderer.RemoveMesh( ball.mesh );
			app.renderer.FreeSlot( ball.slot );
			app.balls[i] = app.balls.back();
			app.balls.pop_back();
			continue;
		}
		++i;
	}
}

// Where the hands hold the stick in the view: the point between them 0.22 m to the right of the eye and 0.35 m below it,
// and the part of the stick behind that point
static const float StickHandRight = 0.22f;
static const float StickHandBelow = 0.35f;
static const float StickRearPart = 1.0f / 3.0f;

// Where the hands should hold the stick: the point between them below and to the right of the eye and as far ahead as the
// menu, the wheel and a push say, and the stick through it to the middle of the view, two thirds of it ahead of the hands
// and a third behind them, past the eye. It moves and turns with the eye, also about its own length, so it never flips
// over. The point between the hands is the local origin of the stick, its tip lies along +z.
static b3Transform StickTarget( const App& app )
{
	const Stick& stick = app.stick;
	b3Vec3 forward = app.camera.Forward();
	b3Vec3 right = app.camera.Right();
	b3Vec3 up = app.camera.Up();
	b3Vec3 hand = b3MulAdd( app.camera.position, stick.handDistance + stick.push, forward );
	hand = b3MulSub( b3MulAdd( hand, StickHandRight, right ), StickHandBelow, up );

	// The tip on the line of sight, or as close to it as a short stick reaches
	float front = ( 1.0f - StickRearPart ) * stick.length;
	float across = StickHandRight * StickHandRight + StickHandBelow * StickHandBelow;
	float ahead = sqrtf( b3MaxFloat( front * front - across, 0.25f * front * front ) );
	b3Vec3 axis = b3MulSub( b3MulSV( ahead, forward ), StickHandRight, right );
	axis = b3Normalize( b3MulAdd( axis, StickHandBelow, up ) );

	b3Vec3 side = b3Normalize( b3Cross( up, axis ) );
	b3Matrix3 rotation = { side, b3Cross( axis, side ), axis };
	return { hand, b3MakeQuatFromMatrix( &rotation ) };
}

// How far the eye turns for a pixel of the mouse, in radians
static const float LookPerPixel = 0.0025f;

// Looking around with the mouse is turned on and off, so the right button need not be held
static void SetMouseLook( App& app, bool on )
{
	app.mouseLook = on;
	sapp_lock_mouse( on );
}

// The springs of the hands, critically damped: the grip at 30 Hz, the turn at 20 Hz. Measured with a flick of the view by
// 1.5 rad in 0.15 s and a stick of 2 m and 1.5 kg: with 12 Hz in the turn the stick fell 9 degrees behind the view and
// swung 5 degrees past it where it stopped, with 20 Hz 6 and 1.5 degrees.
static const float StickLinearHertz = 30.0f;
static const float StickAngularHertz = 20.0f;

// How far the frame of the joint goes ahead of the moving hands: half the way the damping of the springs holds the stick
// back, see UpdateStick. Without it the flick fell 12 degrees behind and swung 6 past, with the whole way 3.5 behind but
// 3.4 past.
static const float StickLead = 0.5f;

// How hard the hands turn the stick, in newton meters: the force times 0.4 m. With a quarter of the force the flick
// outran them, the stick fell 11 degrees behind and swung 17 past.
static float StickTorque( const Stick& stick )
{
	return 0.4f * stick.force;
}

// The stick goes with its joint and the anchor it hangs from
static void DestroyStick( App& app )
{
	Stick& stick = app.stick;
	if ( stick.slot < 0 )
	{
		return;
	}
	if ( b3Body_IsValid( stick.body ) )
	{
		b3DestroyBody( stick.body );
	}
	if ( b3Body_IsValid( stick.anchor ) )
	{
		b3DestroyBody( stick.anchor );
	}
	app.renderer.RemoveMesh( stick.mesh );
	app.renderer.FreeSlot( stick.slot );
	stick.body = {};
	stick.anchor = {};
	stick.joint = {};
	stick.slot = -1;
	stick.mesh = -1;
}

// A capsule of the length, radius and mass of the menu, a bullet so a fast swing does not pass through a thin arm, held
// by a motor joint to an anchor without shapes at the origin. Its springs hold the point between the hands with up to the
// force of the menu and turn the stick about it with up to StickTorque. Its slot is not one of a body, UpdateStick puts it
// where the stick is drawn.
static void BuildStick( App& app )
{
	DestroyStick( app );
	Stick& stick = app.stick;
	b3Transform target = StickTarget( app );

	b3BodyDef bodyDef = b3DefaultBodyDef();
	stick.anchor = b3CreateBody( app.physics, &bodyDef );

	bodyDef.type = b3_dynamicBody;
	bodyDef.position = b3ToPos( target.p );
	bodyDef.rotation = target.q;
	bodyDef.enableSleep = false;
	bodyDef.isBullet = true;
	stick.body = b3CreateBody( app.physics, &bodyDef );

	b3ShapeDef shapeDef = b3DefaultShapeDef();
	float r = stick.radius;
	float volume = B3_PI * r * r * stick.length + 4.0f / 3.0f * B3_PI * r * r * r;
	shapeDef.density = stick.mass / volume;
	shapeDef.enableHitEvents = true;
	shapeDef.baseMaterial.friction = 0.6f;
	b3Vec3 rear = { 0.0f, 0.0f, -StickRearPart * stick.length };
	b3Vec3 tip = { 0.0f, 0.0f, ( 1.0f - StickRearPart ) * stick.length };
	b3Capsule capsule = { rear, tip, r };
	b3CreateCapsuleShape( stick.body, &shapeDef, &capsule );

	// A stick 5 cm thick turns 700 times more easily about its length than across it. The motor joint springs all three
	// turns, and with that ratio a stick that circles its aim on a cone gains energy and circles on: in a probe 20 rad/s
	// became 22 in 10 s, and in the demo it spun about the hand for good after it lost the figure it pressed. A quarter of
	// the inertia across it about its length stops it within a second, and it strikes as before.
	b3MassData massData = b3Body_GetMassData( stick.body );
	massData.inertia.cz.z = b3MaxFloat( massData.inertia.cz.z, 0.25f * massData.inertia.cx.x );
	b3Body_SetMassData( stick.body, massData );

	b3MotorJointDef motor = b3DefaultMotorJointDef();
	motor.base.bodyIdA = stick.anchor;
	motor.base.bodyIdB = stick.body;
	motor.base.localFrameA = target;
	motor.linearHertz = StickLinearHertz;
	motor.linearDampingRatio = 1.0f;
	motor.maxSpringForce = stick.force;
	motor.angularHertz = StickAngularHertz;
	motor.angularDampingRatio = 1.0f;
	motor.maxSpringTorque = StickTorque( stick );
	stick.joint = b3CreateMotorJoint( app.physics, &motor );

	stick.slot = app.renderer.AllocSlot();
	app.vertexScratch.clear();
	app.indexScratch.clear();
	AppendCapsule( app, rear, tip, r, MaterialSteel, stick.slot );
	stick.mesh = app.renderer.AddMesh( app.vertexScratch.data(), (int)app.vertexScratch.size(), app.indexScratch.data(),
									   (int)app.indexScratch.size(), stick.slot );
	app.renderer.SetSlot( stick.slot, target.p, target.q );
	stick.builtLength = stick.length;
	stick.builtRadius = stick.radius;
	stick.builtMass = stick.mass;
	stick.tracking = false;
	stick.stepped = false;
}

// With the tool Stock the stick is in the hands. The frame of its joint goes where the hands are, and ahead of them by
// StickLead of the way the damping of the springs holds a moving stick back, so the stick keeps up with a turning view,
// and the springs pull it there with the force of the menu. The held left button pushes the hands forward at 2 m/s, up to
// 0.6 m. Any other tool puts the stick away.
//
// The steps that run while a frame is drawn went for the hands of the frame before, see StartPhysics, so the stick is
// drawn where the hands are now, off them as far as those steps left it off theirs: it hangs on the view without falling a
// frame behind, and it shows what a figure does to it. While the simulation pauses, and after that until the next step,
// it is drawn where it is.
static void UpdateStick( App& app, float dt, bool uiWantsMouse )
{
	Stick& stick = app.stick;
	if ( app.tool != ToolStick || app.comparison.active )
	{
		DestroyStick( app );
		return;
	}
	if ( stick.slot < 0 || stick.builtLength != stick.length || stick.builtRadius != stick.radius || stick.builtMass != stick.mass )
	{
		BuildStick( app );
	}

	float push = app.mouseDown && uiWantsMouse == false ? 0.6f : 0.0f;
	stick.push = push > stick.push ? b3MinFloat( push, stick.push + 2.0f * dt ) : b3MaxFloat( push, stick.push - 3.0f * dt );
	b3Transform target = StickTarget( app );

	// The lead goes by the speed of the hands in the simulated time, also in slow motion
	float simulated = app.paused ? 0.0f : ( app.slowMotion ? 0.25f : 1.0f ) * dt;
	b3Transform frame = target;
	if ( stick.tracking && simulated > 0.0f )
	{
		float linearLead = StickLead * 2.0f / ( 2.0f * B3_PI * StickLinearHertz );
		b3Vec3 lead = b3MulSV( linearLead / simulated, b3Sub( target.p, stick.target.p ) );
		float leadLength = b3Length( lead );
		if ( leadLength > 0.2f )
		{
			lead = b3MulSV( 0.2f / leadLength, lead );
		}
		frame.p = b3Add( target.p, lead );

		b3Quat turn = b3MulQuat( target.q, b3Conjugate( stick.target.q ) );
		if ( turn.s < 0.0f )
		{
			turn = b3NegateQuat( turn );
		}
		float angle;
		b3Vec3 axis = b3GetAxisAngle( &angle, turn );
		float angularLead = StickLead * 2.0f / ( 2.0f * B3_PI * StickAngularHertz );
		float leadAngle = b3MinFloat( angularLead * angle / simulated, 0.3f );
		frame.q = b3MulQuat( b3MakeQuatFromAxisAngle( axis, leadAngle ), target.q );
	}
	stick.target = target;
	stick.tracking = true;
	b3Joint_SetLocalFrameA( stick.joint, frame );
	b3MotorJoint_SetMaxSpringForce( stick.joint, stick.force );
	b3MotorJoint_SetMaxSpringTorque( stick.joint, StickTorque( stick ) );

	b3WorldTransform pose = b3Body_GetTransform( stick.body );
	b3Transform drawn = { b3ToVec3( pose.p ), pose.q };
	if ( app.paused )
	{
		stick.stepped = false;
	}
	else if ( stick.stepped )
	{
		drawn = b3MulTransforms( target, b3InvMulTransforms( stick.stepTarget, drawn ) );
	}
	app.renderer.SetSlot( stick.slot, drawn.p, drawn.q );
}

//----------------------------------------------------------------------------------------------------------------------
// Simulation

// Start the steps this frame needs at the step rate of the world, see nbWorld_Advance. With parallel physics they run on
// the thread of Nebenan while the frame is drawn, else right here. Either way the main thread does not touch the worlds
// again before it waits for them, see FinishPhysics.
static void StartPhysics( App& app, float frameDt )
{
	// The balls age by the time the steps of the frame before simulated, which are done by now
	UpdateBalls( app, app.physicsStepTime );
	float physicsDt = app.slowMotion ? 0.25f * frameDt : frameDt;
	int steps = app.paused ? 0 : nbWorld_Advance( app.destruction, physicsDt );
	app.physicsSteps = steps;
	app.physicsStepTime = (float)steps / app.stepRate;
	app.physicsPending = steps > 0 || app.scene == SceneCity;

	// The steps go for where the hands hold the stick in this frame, see UpdateStick
	if ( steps > 0 && app.stick.slot >= 0 )
	{
		app.stick.stepTarget = app.stick.target;
		app.stick.stepped = true;
	}

	// The city streams after the steps on their thread, also while the simulation pauses
	if ( app.scene == SceneCity )
	{
		nbStream_Update( app.city.stream, &app.camera.position, 1 );
	}
}

// Wait for the steps of the frame before and take the poses to draw the bodies at. Everything that touches the worlds or
// the city on the main thread comes after this, or waits for the steps by itself.
static void FinishPhysics( App& app )
{
	uint64_t ticks = b3GetTicks();
	float fraction = app.interpolate ? nbWorld_GetStepFraction( app.destruction ) : 1.0f;
	app.poses = nbWorld_GetDrawPoses( app.destruction, fraction );
	app.drawFraction = fraction;
	app.waitTime += b3GetMilliseconds( ticks );
}

// Hand the poses of the bodies to the renderer
static void ApplyPhysics( App& app )
{
	for ( int i = 0; i < app.poses.count; ++i )
	{
		const nbDrawPose& pose = app.poses.poses[i];
		BodySlots* entry = FindBodySlots( app, pose.bodyId );
		if ( entry == nullptr )
		{
			continue;
		}

		entry->pose = pose.transform;
		entry->posed = true;
		b3Vec3 position = b3ToVec3( pose.transform.p );
		for ( int slot : entry->slots )
		{
			app.renderer.SetSlot( slot, position, pose.transform.q );
		}
	}
	app.poses = {};

	// The skins of the figures follow the poses of their bodies
	for ( FigureVisual& visual : app.figures )
	{
		PoseFigureSkin( app, visual );
	}

	// The CPU time of the steps with their updates, and of the streaming after them
	if ( app.physicsPending == false )
	{
		return;
	}
	app.physicsPending = false;

	nbStats stats = nbWorld_GetStats( app.destruction );
	if ( app.physicsSteps > 0 )
	{
		app.physicsTime = stats.stepTime;
		app.destructionTime = stats.updateTime;
	}
	app.simulationTime += (float)app.physicsSteps * ( stats.stepTime + stats.updateTime );
	app.simulationTime += app.scene == SceneCity ? nbStream_GetStats( app.city.stream ).updateTime : 0.0f;
}

// What the menu shows of the worlds, copied while no job runs
static void TakeWorldView( App& app )
{
	WorldView& view = app.view;
	view.stats = nbWorld_GetStats( app.destruction );
	view.counters = b3World_GetCounters( app.physics );
	view.awakeBodies = b3World_GetAwakeBodyCount( app.physics );

	if ( HasFigures( app.scene ) )
	{
		view.figures = nbWorld_GetFigureStats( app.destruction );
		for ( FigureVisual& visual : app.figures )
		{
			visual.info = nbFigure_GetInfo( visual.id );
			if ( app.showFigureTargets )
			{
				nbFigure_GetTargetTransforms( visual.id, visual.targets.data(), (int)visual.targets.size() );
			}
		}
	}

	if ( app.scene == ScenePlayer && nbFigure_IsValid( app.player ) )
	{
		nbPoseCheck check = nbFigure_CheckPose( app.player, nullptr, 0 );
		if ( check.past >= view.playerPose.past || app.frame - view.playerPastFrame > 120 || app.frame < view.playerPastFrame )
		{
			view.playerPose.bone = check.bone;
			view.playerPose.past = check.past;
			view.playerPose.limit = check.limit;
			view.playerPastFrame = app.frame;
		}
		if ( check.depth >= view.playerPose.depth || app.frame - view.playerDepthFrame > 120 ||
			 app.frame < view.playerDepthFrame )
		{
			view.playerPose.boneA = check.boneA;
			view.playerPose.boneB = check.boneB;
			view.playerPose.depth = check.depth;
			view.playerDepthFrame = app.frame;
		}
	}

	if ( app.scene == SceneCity )
	{
		nbStreamStats stream = nbStream_GetStats( app.city.stream );
		view.loadedHouses = stream.loadedCount;
		view.damagedHouses = stream.damagedCount;
		view.streamTime = stream.updateTime + stream.markTime;
		view.loads = stream.loads;
		view.unloads = stream.unloads;
		view.saves = stream.saves;
		view.restores = stream.restores;
		view.savedBytes = stream.savedBytes;
	}
}

static void UpdateCamera( App& app, float dt )
{
	if ( ImGui::GetIO().WantCaptureKeyboard )
	{
		return;
	}

	float speed = app.keys[SAPP_KEYCODE_LEFT_SHIFT] ? 16.0f : 6.0f;
	b3Vec3 forward = app.camera.Forward();
	b3Vec3 flat = b3Normalize( b3Vec3{ forward.x, 0.0f, forward.z } );
	b3Vec3 right = app.camera.Right();
	b3Vec3 move = b3Vec3_zero;

	if ( app.keys[SAPP_KEYCODE_W] )
	{
		move = b3Add( move, flat );
	}
	if ( app.keys[SAPP_KEYCODE_S] )
	{
		move = b3Sub( move, flat );
	}
	if ( app.keys[SAPP_KEYCODE_D] )
	{
		move = b3Add( move, right );
	}
	if ( app.keys[SAPP_KEYCODE_A] )
	{
		move = b3Sub( move, right );
	}
	if ( app.keys[SAPP_KEYCODE_E] || app.keys[SAPP_KEYCODE_SPACE] )
	{
		move.y += 1.0f;
	}
	if ( app.keys[SAPP_KEYCODE_Q] || app.keys[SAPP_KEYCODE_LEFT_CONTROL] )
	{
		move.y -= 1.0f;
	}

	if ( b3LengthSquared( move ) > 0.0f )
	{
		app.camera.position = b3MulAdd( app.camera.position, speed * dt, b3Normalize( move ) );
		app.camera.position.y = b3MaxFloat( app.camera.position.y, 0.3f );
	}
}

// How fast the figure of the player walks and runs, in meters per second, how far the camera stays behind it and right of
// it, how high over its pelvis it looks, how fast it follows, and how fast Q and E turn it, in radians per second
static const float PlayerWalkSpeed = 1.6f;
// With Alt held the figure of the player walks this slowly: in a stance of its own it steps up in it, see
// nbFigureSteering::stanceWalkSpeed
static const float PlayerSlowSpeed = 0.45f;
static const float PlayerRunSpeed = 4.8f;
// With the network the figure of the player runs this fast at most, as fast as the gait the network learned on, see
// tools/protomotions/sim/gait_check.c
static const float PlayerNetworkRunSpeed = 3.0f;
static const float PlayerCameraDistance = 4.0f;
static const float PlayerCameraShoulder = 0.45f;
static const float PlayerCameraHeight = 0.6f;
static const float PlayerCameraFollow = 12.0f;
static const float PlayerCameraTurn = 2.0f;

// How far the clips of the gait of the player hold the upper arms forward with "Arme im Clip vorn", in radians
static const float PlayerClipArmRaise = 60.0f * B3_PI / 180.0f;

// The clips of the gait of the figure of the player, see App::gaitClips: the gait of the library at the speeds of the
// keys for the humanoid of MakeFigureDef, as it is and with the upper arms turned forward in every keyframe. Each clip
// steps a world of its own for a few seconds of its time, so they are made once, when the menu first asks for them.
// Until round 240 the turn went back, 40.5 degrees farther than the shoulder lets an upper arm go; the library fits a
// clip into the limits of the joints since, see nbGaitClipDef, and the arms would have stayed down.
static void MakePlayerGaitClips( App& app )
{
	if ( app.gaitClipsMade )
	{
		return;
	}

	const float speeds[2] = { PlayerWalkSpeed, PlayerRunSpeed };
	b3Quat raise = b3MakeQuatFromAxisAngle( b3Vec3_axisX, PlayerClipArmRaise );
	for ( int c = 0; c < 2; ++c )
	{
		int count = nbMakeHumanoidGaitClip( speeds[c], 1.8f, app.gaitKeyframes[0][c], app.gaitRotations[0][c], 128,
											app.gaitClips[0] + c );
		app.gaitClips[1][c] = app.gaitClips[0][c];
		app.gaitClips[1][c].clip.keyframes = app.gaitKeyframes[1][c];
		memcpy( app.gaitRotations[1][c], app.gaitRotations[0][c], sizeof( app.gaitRotations[1][c] ) );
		for ( int k = 0; k < count; ++k )
		{
			b3Quat* pose = app.gaitRotations[1][c] + k * nb_humanoidBoneCount;
			pose[nb_humanoidUpperArmLeft] = b3MulQuat( pose[nb_humanoidUpperArmLeft], raise );
			pose[nb_humanoidUpperArmRight] = b3MulQuat( pose[nb_humanoidUpperArmRight], raise );
			app.gaitKeyframes[1][c][k] = app.gaitKeyframes[0][c][k];
			app.gaitKeyframes[1][c][k].rotations = pose;
		}
	}
	app.gaitClipsMade = true;
}

// Give the figure of the player the clips of its gait the menu chose, or none, see nbFigure_SetGaitClips. Its body
// blends over from what it does.
static void ApplyPlayerGaitClips( App& app )
{
	if ( nbFigure_IsValid( app.player ) == false )
	{
		return;
	}

	if ( app.playerGaitClips == false )
	{
		nbFigure_SetGaitClips( app.player, nullptr, 0 );
		return;
	}

	if ( app.playerRecordedGait )
	{
#if defined( NEBENAN_PRIVATE_GAIT )
		app.recordedClips[0] = privateWalkGait;
		app.recordedClips[1] = privateRunGait;
#else
		app.recordedClips[0] = recordedWalkGait;
		app.recordedClips[1] = recordedRunGait;
#endif
		app.recordedClips[0].clip.moveRoot = false;
		app.recordedClips[1].clip.moveRoot = false;
		nbFigure_SetGaitClips( app.player, app.recordedClips, 2 );
		return;
	}

	MakePlayerGaitClips( app );
	if ( app.playerStyleWalk )
	{
		app.styleClips[0] = styleWalkGait;
		app.styleClips[1] = app.gaitClips[0][1];
		app.styleClips[0].clip.moveRoot = false;
		app.styleClips[1].clip.moveRoot = false;
		nbFigure_SetGaitClips( app.player, app.styleClips, 2 );
		return;
	}
	if ( app.playerNormalWalk )
	{
		app.normalClips[0] = normalWalkGait;
		app.normalClips[1] = app.gaitClips[app.playerClipArms ? 1 : 0][1];
		nbFigure_SetGaitClips( app.player, app.normalClips, 2 );
		return;
	}
	nbFigure_SetGaitClips( app.player, app.gaitClips[app.playerClipArms ? 1 : 0], 2 );
}

// The figure of the player: the keys give it the velocity it wants over the ground, relative to where the camera looks,
// and the library moves it on its own feet, see nbFigure_Steer. It faces where it goes, or with Ctrl held or "Blick zur
// Kamera" on where the camera looks, and goes to the side and backward with its legs turned there, see
// nbSteer::faceVelocity. The camera follows its pelvis from behind its right shoulder. Called between the steps of the
// world.
static void UpdatePlayer( App& app, float dt )
{
	if ( nbFigure_IsValid( app.player ) == false )
	{
		UpdateCamera( app, dt );
		return;
	}

	b3Vec3 move = b3Vec3_zero;
	float speed = PlayerWalkSpeed;
	if ( ImGui::GetIO().WantCaptureKeyboard == false )
	{
		b3Vec3 forward = app.camera.Forward();
		b3Vec3 flat = b3Normalize( b3Vec3{ forward.x, 0.0f, forward.z } );
		b3Vec3 right = app.camera.Right();
		if ( app.keys[SAPP_KEYCODE_W] )
		{
			move = b3Add( move, flat );
		}
		if ( app.keys[SAPP_KEYCODE_S] )
		{
			move = b3Sub( move, flat );
		}
		if ( app.keys[SAPP_KEYCODE_D] )
		{
			move = b3Add( move, right );
		}
		if ( app.keys[SAPP_KEYCODE_A] )
		{
			move = b3Sub( move, right );
		}
		if ( app.keys[SAPP_KEYCODE_Q] )
		{
			app.camera.yaw -= PlayerCameraTurn * dt;
		}
		if ( app.keys[SAPP_KEYCODE_E] )
		{
			app.camera.yaw += PlayerCameraTurn * dt;
		}
		// In the stance of a fighter it walks at the speed of its steps there; out of an idle clip of demo/private as out
		// of that of the library
		bool fighter = app.playerNetwork == false && ( app.playerStance == 1 || app.playerStance == 2 );
		speed = app.keys[SAPP_KEYCODE_LEFT_SHIFT] ? PlayerRunSpeed : fighter ? PlayerStanceSpeed : PlayerWalkSpeed;
		if ( app.playerNetwork )
		{
			speed = b3MinFloat( speed, PlayerNetworkRunSpeed );
		}
		if ( app.keys[SAPP_KEYCODE_LEFT_ALT] )
		{
			speed = PlayerSlowSpeed;
		}
	}
	// A gamepad: the left stick steers the figure, as far as it is pushed as fast, pushed through at a run; the right
	// stick turns the camera about the figure and tilts it
	DemoGamepad pad;
	app.gamepad = DemoReadGamepad( &pad ) != 0;
	float push = 0.0f;
	// Y, XINPUT_GAMEPAD_Y, as N
	unsigned buttons = app.gamepad ? pad.buttons : 0u;
	if ( ( buttons & 0x8000u ) != 0u && ( app.padButtonsBefore & 0x8000u ) == 0u )
	{
		app.switchPlayerMode = true;
	}
	app.padButtonsBefore = buttons;
	if ( app.gamepad )
	{
		app.camera.yaw += PlayerCameraTurn * pad.rightX * dt;
		app.camera.pitch = b3ClampFloat( app.camera.pitch + 1.2f * pad.rightY * dt, -1.2f, 0.4f );
		push = sqrtf( pad.leftX * pad.leftX + pad.leftY * pad.leftY );
		if ( push > 0.0f )
		{
			b3Vec3 forward = app.camera.Forward();
			b3Vec3 flat = b3Normalize( b3Vec3{ forward.x, 0.0f, forward.z } );
			move = b3Add( b3MulSV( pad.leftY, flat ), b3MulSV( pad.leftX, app.camera.Right() ) );
			float most = app.tracker != nullptr || app.playerBank >= 0 ? PlayerNetworkRunSpeed : PlayerRunSpeed;
			speed = b3MinFloat( push, 1.0f ) * most;
		}
	}
	nbSteer steer = { b3Vec3_zero, 0.0f, true };
	if ( b3LengthSquared( move ) > 0.0f )
	{
		steer.velocity = b3MulSV( speed, b3Normalize( move ) );
	}
	// With Alt held it also catches itself in its own stance after a hit, else in the stance of the gait
	steer.keepStance = ImGui::GetIO().WantCaptureKeyboard == false && app.keys[SAPP_KEYCODE_LEFT_ALT];
	bool ctrl = ImGui::GetIO().WantCaptureKeyboard == false && app.keys[SAPP_KEYCODE_LEFT_CONTROL];
	if ( app.playerFacesCamera || ctrl )
	{
		b3Vec3 forward = app.camera.Forward();
		steer.heading = b3Atan2( forward.x, forward.z );
		steer.faceVelocity = false;
	}
	nbFigure_Steer( app.player, &steer );

	// Standing again after a fall, the network drives it again; a fall is counted where it stops driving and the figure
	// did not go back to its animation. In the mode of the network the demo hands the figure to it wherever it does not
	// drive it, and asks the library why where it does not take it, for the menu, see nbFigure_CheckTracker
	int state = nbFigure_GetState( app.player );
	bool tracked = state == nb_figureTracked;
	app.playerFalls += app.playerTracked && tracked == false && state != nb_figureAnimated ? 1 : 0;
	app.playerTracked = tracked;
	app.trackFit = nb_trackFits;
	if ( app.playerNetwork && tracked == false )
	{
		app.trackFit = nbFigure_CheckTracker( app.player, app.tracker );
		if ( app.trackFit == nb_trackFits )
		{
			nbFigure_TrackAnimation( app.player, app.tracker );
		}
	}

	// The kick: the library plays the clip once, see nbFigure_PlayClip, and says when it is over, see
	// nbFigure_GetClipLeft: then the figure goes back to the idle clip. Until round 232 a clock of the demo timed the
	// clip by the time of the frames, and paused or in slow motion the kick ended before its clip did. While the right
	// foot is on its way out and back, it lands a hit on the first other figure it touches, see nbFigure_Strike: the
	// game says which bone, when and how hard, the library finds whom it meets and where
	static const nbClipDef kick = { kickKeyframes, KICK_KEYFRAMES, nb_humanoidBoneCount, false, true };
	// Only where the network does not drive the figure: it never learnt a kick. Measured on 14 December 2026 with the
	// network of training 6 after the neutral bank, a second figure 1 m ahead: its right foot came up 0.38 m instead of
	// the 1.53 of the kick, a bone 0.70 m off its animation, the figure fell, and the other was not hit
	bool mayKick = PlayerMayKick( app );
	if ( app.playerKickAsked && app.playerKicks == false && mayKick )
	{
		// The times of the strike are seconds of the clip, whatever its speed
		nbFigure_PlayClip( app.player, &kick, app.playerKickSpeed );
		nbStrikeDef strike = { nb_humanoidFootRight, 1.0f, 2.6f, app.playerKickImpulse, 0.05f };
		nbFigure_Strike( app.player, &strike );
		app.playerKicks = true;
	}
	else if ( app.playerKicks && nbFigure_GetClipLeft( app.player ) <= 0.0f )
	{
		nbFigure_PlayClip( app.player, nullptr, 1.0f );
		app.playerKicks = false;
	}
	app.playerKickAsked = false;

	b3Vec3 pelvis = b3ToVec3( b3Body_GetPosition( nbFigure_GetBody( app.player, nb_humanoidPelvis ) ) );
	// With --look the camera looks straight at the pelvis from its distance, for pictures of the whole figure
	bool look = app.automation.look;
	b3Vec3 pivot = { pelvis.x, pelvis.y + ( look ? 0.0f : PlayerCameraHeight ), pelvis.z };
	app.playerPivot = b3Lerp( app.playerPivot, pivot, b3MinFloat( 1.0f, PlayerCameraFollow * dt ) );
	b3Vec3 eye = b3MulSub( app.playerPivot, look ? app.automation.lookDistance : PlayerCameraDistance, app.camera.Forward() );
	app.camera.position = b3MulAdd( eye, look ? 0.0f : PlayerCameraShoulder, app.camera.Right() );
	app.camera.position.y = b3MaxFloat( app.camera.position.y, 0.3f );
}

// The walk of --walk over the course of the figure of the player, by the seconds since the start: it stands, walks up the
// stairs, runs over the platform and off its edge, and stops, as the keys would make it
static void RunWalkScript( App& app, float time )
{
	bool go = time >= 1.5f && time < 11.0f;
	app.keys[SAPP_KEYCODE_LEFT_SHIFT] = time >= 8.0f && time < 11.0f;
	if ( app.automation.walkSide )
	{
		// Seen from the side, the camera looks toward -x and its right is the -z of the course
		app.camera.yaw = -0.5f * B3_PI;
		app.camera.pitch = -0.1f;
		app.keys[SAPP_KEYCODE_D] = go;
	}
	else
	{
		app.keys[SAPP_KEYCODE_W] = go;
	}
}

//----------------------------------------------------------------------------------------------------------------------
// User interface

// Average and maximum over the frame history
static void HistoryStats( const App& app, const float* values, float* average, float* maximum )
{
	float total = 0.0f;
	float peak = 0.0f;
	for ( int i = 0; i < app.historyCount; ++i )
	{
		total += values[i];
		peak = b3MaxFloat( peak, values[i] );
	}
	*average = app.historyCount > 0 ? total / (float)app.historyCount : 0.0f;
	*maximum = peak;
}

static void Appendf( std::string& text, const char* format, ... )
{
	char buffer[512];
	va_list args;
	va_start( args, format );
	vsnprintf( buffer, sizeof( buffer ), format, args );
	va_end( args );
	text += buffer;
}

// The step rate of the physics for the reports, like "30 Hz mit 8 Teilschritten"
// A fraction in percent, or a range of them
static void AppendRange( std::string& text, float low, float high )
{
	if ( low == high )
	{
		Appendf( text, "%.0f %%", 100.0f * low );
	}
	else
	{
		Appendf( text, "%.0f bis %.0f %%", 100.0f * low, 100.0f * high );
	}
}

static void AppendStepRate( std::string& text, const App& app )
{
	int subStepCount = nbGetSubStepCount( app.stepRate );
	Appendf( text, "%.0f Hz mit %d %s", app.stepRate, subStepCount, subStepCount == 1 ? "Teilschritt" : "Teilschritten" );
}

// Everything it takes to tell where the time of a frame goes, to paste into a message
static std::string BuildReport( const App& app )
{
	const WorldView& view = app.view;
	const nbStats& stats = view.stats;
	RenderStats rs = app.renderer.GetStats();
	b3Version version = b3GetVersion();

	float frameAvg, frameMax, impactAvg, impactMax, simulationAvg, simulationMax, graphicsAvg, graphicsMax, waitAvg, waitMax;
	HistoryStats( app, app.historyFrame, &frameAvg, &frameMax );
	HistoryStats( app, app.historyImpacts, &impactAvg, &impactMax );
	HistoryStats( app, app.historySimulation, &simulationAvg, &simulationMax );
	HistoryStats( app, app.historyGraphics, &graphicsAvg, &graphicsMax );
	HistoryStats( app, app.historyWait, &waitAvg, &waitMax );

	std::string text;
	Appendf( text, "Nebenan-Messung: Szene %s, %s-Build, Box3D %d.%d.%d\n", s_sceneNames[app.scene], s_buildType, version.major,
			 version.minor, version.revision );
	Appendf( text, "CPU: %s, %d logische Kerne, %d Performance-Kerne, %d Threads, Löser mit %d Spuren\n",
			 app.cpuName.empty() ? "unbekannt" : app.cpuName.c_str(), nbGetHardwareThreadCount(), app.performanceCores,
			 app.workerCount, b3GetSIMDWidth() );
	Appendf( text, "GPU: %s, Bild %d x %d, MSAA %dx, Monitor %d Hz\n", app.gpuName.empty() ? "unbekannt" : app.gpuName.c_str(),
			 sapp_width(), sapp_height(), sapp_sample_count(), app.refreshRate );
	Appendf( text, "Bild: %.0f FPS, 1%% Low %.0f FPS, Mittel %.2f ms, Spitze %.1f ms (letzte %d Bilder), VSync %s, ungebremst %s\n",
			 app.fpsMeter.fps, app.fpsMeter.lowFps, app.fpsMeter.frameTime, frameMax, app.historyCount, app.vsync ? "an" : "aus",
			 app.unthrottled ? "ja" : "nein" );
	Appendf( text, "CPU pro Bild, Mittel / Spitze: Einschläge %.1f / %.1f, Simulation %.1f / %.1f, Grafik %.1f / %.1f ms\n", impactAvg,
			 impactMax, simulationAvg, simulationMax, graphicsAvg, graphicsMax );
	if ( app.parallelPhysics )
	{
		Appendf( text, "Physik parallel zum Zeichnen: an, der Hauptthread wartet auf sie %.1f / %.1f ms\n", waitAvg, waitMax );
	}
	else
	{
		Appendf( text, "Physik parallel zum Zeichnen: aus\n" );
	}
	Appendf( text, "Physiktakt " );
	AppendStepRate( text, app );
	Appendf( text, ", pro Schritt: Box3D %.2f ms, Zerstörung %.2f ms\n", app.physicsTime, app.destructionTime );
	Appendf( text, "Welt: %d Bruchstücke, %d Verbindungen, %d Trümmerkörper (%d wach), %d Schutt, %d Kontakte, Budget %d, Ruhezeit %.2f s, Bruchstückgröße x%.2f\n",
			 stats.chunkCount, stats.bondCount, stats.dynamicBodyCount, view.awakeBodies, stats.rubbleCount,
			 view.counters.contactCount, app.maxDebrisBodies, app.debrisRestTime, app.fragmentScale );
	const nbStoreyCollapse* collapse = ActiveCollapse( app );
	Appendf( text, "Einsturz: %d Etagen eingestürzt, %s, eine Etage gibt nach bei ", stats.collapsedStoreyCount,
			 app.storeyRandom ? "Zufall je Etage" : "Werte der Regler" );
	AppendRange( text, collapse[0].damageMin, collapse[0].damageMax );
	Appendf( text, " zerstört, es bleiben " );
	AppendRange( text, collapse[0].residueMin, collapse[0].residueMax );
	Appendf( text, " der übrigen, die oberste bei " );
	AppendRange( text, collapse[1].damageMin, collapse[1].damageMax );
	Appendf( text, ", es bleiben " );
	AppendRange( text, collapse[1].residueMin, collapse[1].residueMax );
	Appendf( text, "; Statik ohne Decken x%.2f, %d Verbindungen gebrochen, %d Teile beim Aufprall zerbrochen\n", app.supportScale,
			 stats.overloadedBondCount, stats.landingSplitCount );
	Appendf( text, "Grafik: %dk Dreiecke, %d Draw Calls, %d kB Upload\n", rs.triangleCount / 1000, rs.drawCalls, rs.uploadedBytes / 1024 );
	if ( HasFigures( app.scene ) )
	{
		const nbFigureStats& figures = view.figures;
		Appendf( text,
				 "Figuren: %d, stehen %d (%d folgen dem Clip), fangen sich %d, liegen %d (%d wach), stehen auf %d; Treffer %d, "
				 "Schritte %d, gefangen %d, umgeworfen %d, aufgestanden %d, gerückt %d, abgebrochen %d, gedrückt %d, "
				 "losgelassen %d\n",
				 figures.figureCount, figures.animatedCount, figures.followingCount, figures.balancingCount, figures.ragdollCount,
				 figures.awakeRagdollCount, figures.gettingUpCount, figures.hitCount, figures.stepCount, figures.catchCount,
				 figures.knockdownCount, figures.getUpCount, figures.shiftCount, figures.abortCount, figures.pushCount,
				 figures.letGoCount );
	}
	if ( app.scene == SceneCity )
	{
		Appendf(
			text,
			"Große Stadt: %d von %d Häusern geladen, Laderadius %.0f m, Streaming %.2f ms, %d geladen, %d entladen, %.0f MB\n",
			view.loadedHouses, CitySide * CitySide, app.cityRadius, view.streamTime, view.loads, view.unloads,
			(double)( stats.byteCount + view.counters.byteCount ) / 1048576.0 );
		Appendf( text, "Beschädigte Häuser: %d gespeichert, %d zurückgeholt, %.0f MB gespeichert\n", view.saves, view.restores,
				 (double)view.savedBytes / 1048576.0 );
	}
	return text;
}

static void StopComparison( App& app );

// In the mode of the network: whether it drives the figure of the player, and if not why, as the library says, see
// nbFigure_CheckTracker, with the numbers the file of the network gives, see nbTracker_GetInfo
static void DrawPlayerNetworkStatus( const App& app )
{
	const ImVec4 good = ImVec4( 0.35f, 0.85f, 0.4f, 1.0f );
	const ImVec4 wait = ImVec4( 0.95f, 0.8f, 0.3f, 1.0f );
	const ImVec4 bad = ImVec4( 1.0f, 0.4f, 0.3f, 1.0f );
	nbTrackerInfo info = nbTracker_GetInfo( app.tracker );
	int subSteps = nbGetSubStepCount( app.stepRate );
	switch ( app.trackFit )
	{
		case nb_trackFits:
			ImGui::TextColored( good, "Das Netz führt die Spielfigur." );
			break;
		case nb_trackNoNetwork:
			ImGui::TextColored( bad, "Kein Netz: %stracker.bin fehlt oder lässt sich nicht lesen.\n"
									 "Die Figur geht ohne Netz. tracker.bin schreibt tools/protomotions/export_tracker.py,\n"
									 "der Ordner geht auch mit --track.",
								app.trackFolder.c_str() );
			break;
		case nb_trackNotStanding:
			ImGui::TextColored( wait, "Die Figur fällt, liegt oder steht auf: Das Netz übernimmt, sobald sie steht." );
			break;
		case nb_trackNeedsBank:
			break; // below
		case nb_trackOtherBones:
			ImGui::TextColored( bad, "Das Netz passt nicht: Es lernte mit anderen Knochen oder Gelenken, als die Figur\n"
									 "der Bibliothek hat. Ein Netz aus einem anderen Stand der Bibliothek?" );
			break;
		case nb_trackOtherStepRate:
			ImGui::TextColored( bad, "Das Netz passt nicht: Es lernte mit %.0f Hz und %d Teilschritten, die Welt rechnet\n"
									 "mit %.0f Hz und %d. Den Physiktakt im Menü auf %.0f Hz stellen.",
								(double)info.stepRate, info.subSteps, (double)app.stepRate, subSteps, (double)info.stepRate );
			break;
		case nb_trackOtherGravity:
			ImGui::TextColored( bad, "Das Netz passt nicht: Es lernte mit einer Schwerkraft von %.2f m/s², die Welt hat\n"
									 "eine andere.",
								(double)info.gravity );
			break;
		case nb_trackOtherHeight:
			ImGui::TextColored( bad, "Das Netz passt nicht: Es lernte mit einer Figur von %.2f m Standhöhe, die Spielfigur\n"
									 "ist anders groß.",
								(double)info.standHeight );
			break;
		case nb_trackOtherMass:
			ImGui::TextColored( bad, "Das Netz passt nicht: Es lernte mit einer Figur von %.1f kg, die Spielfigur wiegt\n"
									 "anders.",
								(double)info.mass );
			break;
		case nb_trackNoFigure:
			ImGui::TextColored( wait, "Keine Spielfigur." );
			break;
		case nb_trackDriven:
			ImGui::TextColored( wait, "Ein anderes Netz führt die Spielfigur." );
			break;
	}
	// The library says the first reason only; without a network it does not get to the missing bank
	if ( app.trackFit == nb_trackNeedsBank || app.bankNames.empty() )
	{
		ImGui::TextColored( bad, "Kein Stil: Im Ordner %s liegt keine Bank (.nbbank), und das Netz folgt nur einer.\n"
								 "tools/protomotions/export_bank.py schreibt sie, der Ordner geht auch mit --banks.",
							app.bankFolder.c_str() );
	}
	if ( app.tracker != nullptr )
	{
		ImGui::Text( "Netz: %d Gelenkachsen, %s; Stürze: %d, fernster Knochen: %.0f cm", info.dofCount,
					 info.residual ? "korrigiert die Animation" : "gibt die Ziele selbst", app.playerFalls,
					 100.0 * (double)nbFigure_GetTrackError( app.player ) );
	}
}

static void DrawUi( App& app )
{
	float dpi = sapp_dpi_scale();
	ImGui::SetNextWindowPos( ImVec2( 12.0f * dpi, 12.0f * dpi ), ImGuiCond_FirstUseEver );
	ImGui::SetNextWindowSize( ImVec2( 330.0f * dpi, 0.0f ), ImGuiCond_FirstUseEver );
	ImGui::Begin( "Nebenan - Zerstörung", nullptr, ImGuiWindowFlags_AlwaysAutoResize );

	b3Version version = b3GetVersion();
	ImGui::TextDisabled( "Box3D %d.%d.%d  |  %s", version.major, version.minor, version.revision, s_buildType );
#ifndef NDEBUG
	ImGui::TextColored( ImVec4( 1.0f, 0.4f, 0.3f, 1.0f ), "Debug-Build: 5- bis 20-mal langsamer.\nFür echte Leistung Release bauen (build.bat)." );
#endif

	// The comparison keeps everything as it is while it runs
	ImGui::BeginDisabled( app.comparison.active );
	ImGui::SeparatorText( "Szene" );
	int scene = (int)app.scene;
	if ( ImGui::Combo( "##scene", &scene, s_sceneNames, SceneCount ) )
	{
		LoadScene( app, (SceneKind)scene );
	}
	ImGui::SameLine();
	if ( ImGui::Button( "Neu laden (R)" ) )
	{
		LoadScene( app, app.scene );
	}
	if ( app.scene == SceneTrack )
	{
		ImGui::TextUnformatted( app.trackMessage.c_str() );
	}
	if ( app.scene == ScenePlayer && nbFigure_IsValid( app.player ) )
	{
		ImGui::TextUnformatted( app.gamepad ? "Gamepad: linker Stick steuert, rechter dreht die Kamera"
										   : "Kein Gamepad gefunden (XInput). Tasten: WASD, Umschalt rennt, Q/E Kamera" );
		ImGui::TextUnformatted( "N (Y am Gamepad) wechselt zwischen Netz und berechnetem Gang" );
	}
	if ( app.scene == SceneCity )
	{
		if ( ImGui::SliderFloat( "Laderadius", &app.cityRadius, 40.0f, 250.0f, "%.0f m" ) )
		{
			nbStream_SetLoadRadius( app.city.stream, app.cityRadius );
		}
		if ( ImGui::IsItemHovered() )
		{
			ImGui::SetTooltip(
				"Häuser in diesem Umkreis der Kamera sind geladen, dazu alle in der Nähe von\nallem, was sich bewegt. Häuser "
				"weiter weg gehen wieder, beschädigte\nwerden mit ihrem Schutt gespeichert, sobald alles ruht. Größer kostet\nSpeicher "
				"und Grafik." );
		}
		const WorldView& view = app.view;
		ImGui::Text( "Häuser geladen %d von %d, beschädigt %d", view.loadedHouses, CitySide * CitySide, view.damagedHouses );
		ImGui::Text( "Streaming %.2f ms, geladen %d, entladen %d", view.streamTime, view.loads, view.unloads );
		ImGui::Text( "Gespeichert %d, zurückgeholt %d, %.0f MB im Speicher", view.saves, view.restores,
					 (double)view.savedBytes / 1048576.0 );
		ImGui::Text( "Speicher %.0f MB (Nebenan und Box3D)", (double)( view.stats.byteCount + view.counters.byteCount ) / 1048576.0 );
	}
	if ( HasFigures( app.scene ) )
	{
		const nbFigureStats& figures = app.view.figures;
		ImGui::Text( "Figuren %d: stehen %d (%d folgen dem Clip), fangen sich %d, liegen %d (%d wach), stehen auf %d",
					 figures.figureCount, figures.animatedCount, figures.followingCount, figures.balancingCount,
					 figures.ragdollCount, figures.awakeRagdollCount, figures.gettingUpCount );
		ImGui::Text( "Treffer %d, Schritte %d, gefangen %d, umgeworfen %d, aufgestanden %d, gerückt %d, abgebrochen %d, "
					 "gedrückt %d, losgelassen %d",
					 figures.hitCount, figures.stepCount, figures.catchCount, figures.knockdownCount, figures.getUpCount,
					 figures.shiftCount, figures.abortCount, figures.pushCount, figures.letGoCount );
		if ( app.scene == ScenePlayer )
		{
			static const char* boneNames[nb_humanoidBoneCount] = { "Becken",
																   "Bauch",
																   "Rippen",
																   "untere Brust",
																   "Brust",
																   "Hals",
																   "Kopf",
																   "Oberarm links",
																   "Unterarm links",
																   "Hand links",
																   "Oberarm rechts",
																   "Unterarm rechts",
																   "Hand rechts",
																   "Oberschenkel links",
																   "Schienbein links",
																   "Fuß links",
																   "Oberschenkel rechts",
																   "Schienbein rechts",
																   "Fuß rechts" };
			const nbPoseCheck& pose = app.view.playerPose;
			const ImVec4 warn( 1.0f, 0.6f, 0.25f, 1.0f );
			const float degree = B3_PI / 180.0f;
			bool past = pose.bone >= 0 && pose.bone < nb_humanoidBoneCount && pose.past > degree;
			bool deep = pose.boneA >= 0 && pose.boneB >= 0 && pose.boneB < nb_humanoidBoneCount && pose.depth > 0.005f;
			if ( past )
			{
				ImGui::TextColored( warn, "Haltung: Gelenk von %s %.0f° über seiner Grenze", boneNames[pose.bone],
									pose.past / degree );
			}
			if ( deep )
			{
				ImGui::TextColored( warn, "Haltung: %s und %s %.0f mm ineinander", boneNames[pose.boneA], boneNames[pose.boneB],
									1000.0f * pose.depth );
			}
			if ( past == false && deep == false )
			{
				ImGui::Text( "Haltung: jedes Gelenk in seinem Bereich, nichts ineinander" );
			}
			if ( ImGui::IsItemHovered() )
			{
				ImGui::SetTooltip( "Die Prüfung der Bibliothek, nbFigure_CheckPose: das Gelenk der Spielfigur, das am weitesten\n"
								   "über seiner Grenze liegt, und die zwei Körperteile, die am tiefsten ineinander liegen,\n"
								   "jeweils das Meiste der letzten zwei Sekunden. Die Grenzen sind die des Skeletts, wie ein\n"
								   "Mensch sich bewegen kann. Mit Blick in Laufrichtung ist die Haltung möglich; mit festem\n"
								   "Blick zur Seite (Strg halten) noch nicht, siehe F94 in der Roadmap." );
			}
		}
		ImGui::SliderFloat( "Gewehr auf Figuren", &app.figureHitImpulse, 10.0f, 1500.0f, "%.0f N s",
							ImGuiSliderFlags_Logarithmic );
		if ( ImGui::IsItemHovered() )
		{
			ImGui::SetTooltip( "So stark stößt ein Treffer des Gewehrs eine Figur. Ab 50 N s werden ihre Knochen\n"
							   "dynamisch, und sie fängt sich mit Schritten wie auf ragdoll-11, wo ein Schritt\n"
							   "zu kurz kommt, schwingen ihre Arme in Fallrichtung aus, je weiter, je kürzer er\n"
							   "kommt, und halten, solange sie tritt. Sie fällt, wo auch das nicht reicht: auf die\n"
							   "Brust von vorn ab etwa 120 N s, von hinten ab 130 N s, von der Seite ab 95 N s.\n"
							   "Darunter zuckt sie zurück, Kopf und Arme schwingen nach, wo der Treffer sie\n"
							   "trifft, und sie tritt nach, wo sie über ihren Füßen nicht stehen bleiben kann.\n"
							   "Granate und Kanone treffen Figuren mit ihrer eigenen Wucht. Um 1000 N s fliegt\n"
							   "eine Figur der Szene Figuren durch die dünne Bretterwand hinter ihr, an der\n"
							   "Ziegelwand bleibt sie liegen." );
		}
		ImGui::Text( "Aufpralle auf Wände %d, durchgebrochen %d", app.figureCollisions, app.figureBreakThroughs );
		if ( app.figureCollisions > 0 )
		{
			const nbCollisionEvent& last = app.lastFigureCollision;
			ImGui::Text( "Zuletzt %.0f J bei %.1f m/s, %d Stücke heraus, behielt %.0f %% des Schwungs", last.energy,
						 last.approachSpeed, last.detachedChunkCount, 100.0f * last.passThrough );
		}
		// Every figure hit with the impulse of the rifle: on its chest from the front or from its right, to see it catch
		// itself or fall, or below the knockdown impulse on its face from the front or on its right forearm from behind, to
		// see the head and the arm swing, see nbBoneDef::flinch
		bool chest = ImGui::Button( "Brusttreffer" );
		ImGui::SameLine();
		bool side = ImGui::Button( "Seitenstoß" );
		ImGui::SameLine();
		bool face = ImGui::Button( "Kopftreffer" );
		ImGui::SameLine();
		bool arm = ImGui::Button( "Armtreffer" );
		if ( ImGui::IsItemHovered() )
		{
			ImGui::SetTooltip( "Kopftreffer und Armtreffer zeigen unter 50 N s, wie Kopf und Arme einzeln\nschwingen: der Kopf "
							   "schnellt zurück, der rechte Arm schwingt nach vorn,\nder Rumpf dreht nur mit dem, was Hals "
							   "und Schulter weitergeben.\nGewehr auf Figuren dafür auf etwa 20 N s stellen." );
		}
		if ( chest || side || face || arm )
		{
			for ( const FigureVisual& visual : app.figures )
			{
				b3WorldTransform frame = nbFigure_GetFrame( visual.id );
				int bone = nb_humanoidChest;
				b3Vec3 local = { 0.0f, 0.08f, 0.1f };
				b3Vec3 toward = side ? b3Vec3{ 1.0f, 0.0f, 0.0f } : b3Vec3{ 0.0f, 0.0f, -1.0f };
				if ( face )
				{
					bone = nb_humanoidHead;
					local = { 0.0f, 0.08f, 0.09f };
				}
				else if ( arm )
				{
					bone = nb_humanoidForearmRight;
					local = { 0.0f, 0.12f, -0.04f };
					toward = { 0.0f, 0.0f, 1.0f };
				}
				b3Vec3 direction = b3RotateVector( frame.q, toward );
				b3BodyId body = nbFigure_GetBody( visual.id, bone );
				nbHitDef hit = { 0, bone, b3MulSV( app.figureHitImpulse, direction ), b3Body_GetWorldPoint( body, local ) };
				nbFigure_ApplyHit( visual.id, &hit );
			}
		}
		ImGui::SameLine();
		if ( ImGui::Button( "Alle umwerfen" ) )
		{
			for ( const FigureVisual& visual : app.figures )
			{
				nbFigure_Knockdown( visual.id );
			}
		}
		ImGui::SameLine();
		ImGui::Checkbox( "Zustand", &app.showFigureStates );
		ImGui::SameLine();
		ImGui::Checkbox( "Zielhaltung", &app.showFigureTargets );
		if ( ImGui::IsItemHovered() )
		{
			ImGui::SetTooltip( "Zeigt als Linien, wohin jede Figur ihre Knochen bringen will: stehend und beim\nAufstehen die nächste "
							   "Haltung ihres Clips, als Ragdoll die Haltung, zu der\nihre Gelenke ziehen, auf ihrem Becken." );
		}
		ImGui::SameLine();
		if ( ImGui::Checkbox( "Muskeln", &app.figureMuscles ) )
		{
			LoadScene( app, app.scene );
		}
		if ( ImGui::IsItemHovered() )
		{
			ImGui::SetTooltip( "Die Gelenke ziehen mit Muskeln: Sie spannen sich in etwa 30 ms an und in 80 ms ab,\nund der Rumpf "
							   "zieht umso schwächer, je schneller er sich dreht, gegen seine Richtung\ngedreht bis 1,5-mal so stark. "
							   "Lädt die Szene neu. Gemessen fängt sich die Figur\ndamit gleich oft, ihr Rumpf ruckt bei harten "
							   "Treffern auf den Bauch weniger, auf die\nBrust mehr. Zum Vergleich mit dem Auge an- und ausschalten." );
		}
		ImGui::SameLine();
		if ( ImGui::Checkbox( "Stütze durch die Beine", &app.figureLegHold ) )
		{
			LoadScene( app, app.scene );
		}
		if ( ImGui::IsItemHovered() )
		{
			ImGui::SetTooltip( "Eine Figur, die sich fängt, hält ihr Becken gegen die Oberschenkel ihrer Beine aufrecht,\nnicht "
							   "gegen die Welt: aus eigener Kraft, Stufe 1 der Roadmap, F61. Lädt die Szene neu.\nGemessen fällt "
							   "sie so nach 17 von 168 leichten Treffern, mit der Stütze gegen die\nWelt nach keinem." );
		}
		if ( ImGui::Checkbox( "Teile farbig", &app.figurePartColors ) )
		{
			app.rebuildFigures = true;
		}
		if ( ImGui::IsItemHovered() )
		{
			ImGui::SetTooltip(
				"An: jeder Körperteil einer Figur in seiner eigenen Farbe. Aus: jede Figur ganz in einer\nFarbe, wie die "
				"Gliederpuppen eines Spiels. Gilt für die Gliederpuppe, nicht für „Als Mensch“." );
		}
		ImGui::SameLine();
		if ( ImGui::Checkbox( "Modell", &app.figureModel ) )
		{
			app.rebuildFigures = true;
		}
		if ( ImGui::IsItemHovered() )
		{
			ImGui::SetTooltip(
				"An: die Gliederpuppe nach dem Modell von Quaternius (CC0), ein Stück, das sich an den Gelenken\nmitbiegt, mit "
				"„Teile farbig“ orange mit violetten Gelenken, sonst in der Farbe der Figur. Aus: die\nGliederpuppe aus den "
				"Formen der Physik. Gilt nicht für „Als Mensch“." );
		}
		ImGui::SameLine();
		if ( ImGui::Checkbox( "Als Mensch", &app.figureHuman ) )
		{
			app.rebuildFigures = true;
		}
		if ( ImGui::IsItemHovered() )
		{
			ImGui::SetTooltip(
				"Aus: die Gliederpuppe wie bisher. An: jede Figur als Mensch gezeichnet, mit Kopf, Schultern,\nWaden und "
				"Schuhen, in Hemd und Hose. Die Formen der Physik sind in beiden dieselben." );
		}
		if ( app.scene == ScenePlayer )
		{
			// Two modes, apart on the user's word of 15 December 2026, see playerNetwork
			ImGui::SeparatorText( "Spielfigur" );
			if ( ImGui::RadioButton( "Netz (ProtoMotions)", app.playerNetwork ) && app.playerNetwork == false )
			{
				app.switchPlayerMode = true;
			}
			if ( ImGui::IsItemHovered() )
			{
				ImGui::SetTooltip( "Ein Netz, mit ProtoMotions gelernt, führt die Spielfigur, F99: Die Tasten steuern ihre\n"
								   "Animation nach einem Stil (Bank), die eine Entscheidung vor dem Körper herläuft, und das\n"
								   "Netz bewegt die Knochen als Ragdoll mit den Federn der Gelenke hinterher. Was sie trifft,\n"
								   "wirft sie wirklich. tracker.bin schreibt tools/protomotions/export_tracker.py in den\n"
								   "Ordner protomotions neben der Demo. N oder Y am Gamepad wechselt." );
			}
			ImGui::SameLine();
			if ( ImGui::RadioButton( "Berechneter Gang (ohne Netz)", app.playerNetwork == false ) && app.playerNetwork )
			{
				app.switchPlayerMode = true;
			}
			if ( ImGui::IsItemHovered() )
			{
				ImGui::SetTooltip( "Der Gang, den die Bibliothek berechnet, mit Clips, Kampfstand, Tritt und der Fuß-IK, ohne\n"
								   "Netz: so lief die Figur vor dem Netz. N oder Y am Gamepad wechselt." );
			}
			if ( app.playerNetwork )
			{
				DrawPlayerNetworkStatus( app );
				{
					// The style the network follows
					const char* now = app.playerBank >= 0 && app.playerBank < (int)app.bankNames.size()
										  ? app.bankNames[app.playerBank].c_str()
										  : "keine Bank gefunden";
					if ( ImGui::BeginCombo( "Stil (Bank)", now ) )
					{
						// The network follows a bank only: the computed gait is the other mode, see playerNetwork
						for ( int i = 0; i < (int)app.bankNames.size(); ++i )
						{
							if ( ImGui::Selectable( app.bankNames[i].c_str(), i == app.playerBank ) )
							{
								app.playerBank = i;
								ApplyPlayerBank( app );
							}
						}
						ImGui::EndCombo();
					}
					if ( ImGui::IsItemHovered() )
					{
						ImGui::SetTooltip( "Die Animation, der das Netz folgt: Aufnahmen dieses Stils (nbFigure_SetMotionBank).\n"
										   "Die Dateien liegen im Ordner banks neben der Demo, geschrieben von\n"
										   "tools/protomotions/export_bank.py." );
					}
					const char* getUpLabel = app.getUpLooked && app.getUpBank == nullptr
												 ? "Aufstehen nach Aufnahmen (keine getup.nbbank)"
												 : "Aufstehen nach Aufnahmen";
					if ( ImGui::Checkbox( getUpLabel, &app.playerGetUpBank ) )
					{
						ApplyPlayerGetUp( app );
					}
					if ( ImGui::IsItemHovered() )
					{
						ImGui::SetTooltip( "Liegt die Spielfigur nach einem Sturz still, steht sie nach Aufnahmen von CMU auf:\n"
										   "das Bild, das zur Lage passt, bis zum Stand, dann wieder nach ihrem Stil\n"
										   "(nbFigure_SetGetUp). Braucht einen Stil (Bank) und banks/getup.nbbank, geschrieben\n"
										   "von tools/protomotions/export_cmu.py --bank. Das Aufstehen selbst noch ohne Netz:\n"
										   "es kommt mit Training 9." );
					}
				}
			}
			else
			{
				if ( ImGui::Checkbox( "Gang nach Clips", &app.playerGaitClips ) )
				{
					// The figure is made again: in a stance of its own it walks in that stance or not, see MakeFigures
					app.rebuildFigures = true;
				}
				if ( ImGui::IsItemHovered() )
				{
					ImGui::SetTooltip( "Die Spielfigur geht und rennt nach Clips ihres Gangs, F85: Rumpf, Arme, Kopf und Becken\n"
									   "aus den Clips, im Takt ihrer Schritte, die Füße setzt weiter die Bibliothek, Treffer "
									   "wie\n"
									   "immer. Ohne \"Aufnahmen\" und \"100STYLE\" sind die Clips der Gang der Bibliothek,\n"
									   "aufgezeichnet mit nbMakeHumanoidGaitClip, so sieht sie damit aus wie ohne. Ein Spiel\n"
									   "gibt hier seine Clips." );
				}
				ImGui::SameLine();
				ImGui::BeginDisabled( app.playerGaitClips == false );
				if ( ImGui::Checkbox( "Aufnahmen", &app.playerRecordedGait ) )
				{
					app.rebuildFigures = true;
				}
				ImGui::EndDisabled();
				if ( ImGui::IsItemHovered( ImGuiHoveredFlags_AllowWhenDisabled ) )
				{
					ImGui::SetTooltip( "Gehen und Rennen nach zwei Aufnahmen eines Menschen (eigenes Material des Projekts,\n"
									   "je ein Doppelschritt mit 1,2 und 3,0 m/s, umgerechnet mit make_clip.py --gait --still):\n"
									   "Rumpf, Arme und Kopf aus den Clips, von der Bibliothek in die Grenzen der Gelenke\n"
									   "eingepasst; Becken und Beine setzt die Bibliothek. Der Stand ist dann nur "
									   "Stand-Animation." );
				}
				ImGui::SameLine();
				ImGui::BeginDisabled( app.playerGaitClips == false || app.playerRecordedGait );
				if ( ImGui::Checkbox( "100STYLE", &app.playerStyleWalk ) )
				{
					app.rebuildFigures = true;
				}
				ImGui::EndDisabled();
				if ( ImGui::IsItemHovered( ImGuiHoveredFlags_AllowWhenDisabled ) )
				{
					ImGui::SetTooltip( "Gehen nach einem Clip aus dem Datensatz 100STYLE (Ian Mason, Sebastian Starke, Taku "
					                   "Komura,\n"
									   "CC BY 4.0): ein Doppelschritt des neutralen Stils mit 0,94 m/s, umgerechnet mit\n"
									   "tools/mannequin/make_clip.py. Rumpf, Arme und Kopf aus dem Clip, das Bein eines\n"
									   "schwingenden Fußes, wie der Clip es führt. Rennen nach dem aufgezeichneten Gang der\n"
									   "Bibliothek. Der Stand ist dann nur Stand-Animation. Ohne Wirkung mit \"Aufnahmen\"." );
				}
				ImGui::SameLine();
				ImGui::BeginDisabled( app.playerGaitClips == false );
				if ( ImGui::Checkbox( "Arme im Clip vorn", &app.playerClipArms ) )
				{
					ApplyPlayerGaitClips( app );
				}
				ImGui::EndDisabled();
				if ( ImGui::IsItemHovered( ImGuiHoveredFlags_AllowWhenDisabled ) )
				{
					ImGui::SetTooltip( "Die Clips der Bibliothek mit den Oberarmen in jedem Schlüsselbild 60° nach vorn "
					                   "gedreht:\n"
									   "Die Figur folgt ihren Clips, die Beine und Füße bleiben, wie die Bibliothek sie setzt.\n"
									   "Ohne Wirkung mit \"Aufnahmen\"." );
				}
				ImGui::SameLine();
				ImGui::BeginDisabled( app.playerGaitClips == false );
				if ( ImGui::Checkbox( "Normaler Gang", &app.playerNormalWalk ) )
				{
					ApplyPlayerGaitClips( app );
				}
				ImGui::EndDisabled();
				if ( ImGui::IsItemHovered( ImGuiHoveredFlags_AllowWhenDisabled ) )
				{
					ImGui::SetTooltip(
						"Gehen nach einem eigenen Clip, einem ruhigen Gang mit 0,62 m/s (eigenes Material des\n"
						"Projekts, ein Doppelschritt, umgerechnet mit tools/mannequin/make_clip.py --gait). Schneller\n"
						"tritt die Figur öfter; rennen tut sie nach dem aufgezeichneten Gang der Bibliothek." );
				}
#if defined( NEBENAN_PRIVATE_IDLE )
				const char* stances = "Bibliothek\0Kampfstand\0Aggro\0Privat\0";
#else
				const char* stances = "Bibliothek\0Kampfstand\0Aggro\0";
#endif
				ImGui::SetNextItemWidth( 130.0f );
				if ( ImGui::Combo( "Stand", &app.playerStance, stances ) )
				{
					app.rebuildFigures = true;
				}
				if ( ImGui::IsItemHovered() )
				{
					ImGui::SetTooltip( "Die Stand-Animation der Spielfigur. Bibliothek: der Stand der Bibliothek. Kampfstand:\n"
									   "ein Fuß zurück (Quaternius, CC0, umgerechnet mit tools/mannequin/make_clip.py). Aggro:\n"
									   "ein tiefer, seitlicher Kampfstand (eigenes Material des Projekts). Sie geht daraus los "
									   "wie\n"
									   "aus dem Stand der Bibliothek, behält den Oberkörper der Animation und tritt beim "
									   "Anhalten\n"
									   "wieder in den Stand. Mit \"Gang nach Clips\" geht sie aus dem Stand in den Gang der "
									   "Clips\n"
									   "und tritt beim Anhalten wieder hinein." );
				}
				ImGui::SameLine();
				ImGui::BeginDisabled( PlayerMayKick( app ) == false );
				if ( ImGui::Button( "Tritt (K)" ) )
				{
					app.playerKickAsked = true;
				}
				ImGui::EndDisabled();
				if ( ImGui::IsItemHovered( ImGuiHoveredFlags_AllowWhenDisabled ) )
				{
					ImGui::SetTooltip( "Die Spielfigur spielt einen hohen Tritt ab, 2,2 s, mit tools/mannequin/make_clip.py aus\n"
									   "einer BVH-Datei umgerechnet (demo/kick.h). Nur mit dem berechneten Gang: das\n"
									   "Netz hat keinen Tritt gelernt, mit ihm kam der Fuß 0,38 statt 1,53 m hoch und die Figur\n"
									   "fiel. Die Bibliothek\n"
									   "spielt den Clip einmal und blendet danach zurück in den Stand. Trifft der rechte Fuß "
									   "dabei\n"
									   "eine andere Figur, bekommt sie einen Treffer (nbFigure_Strike). Er trifft, wer 0,9 bis\n"
									   "1,3 m vor ihr steht, geradeaus oder links davon; rechts geht der Fuß vorbei." );
				}
				ImGui::SliderFloat( "Tempo des Tritts", &app.playerKickSpeed, 0.5f, 3.0f, "%.1f-fach" );
				if ( ImGui::IsItemHovered() )
				{
					ImGui::SetTooltip( "Wie schnell der Clip des Tritts abläuft (nbFigure_PlayClip): 1 ist das Tempo der "
					                   "Aufnahme,\n"
									   "4,5 s; mit 2 dauert er 2,2 s. Gilt ab dem nächsten Tritt." );
				}
				ImGui::SliderFloat( "Wucht des Tritts", &app.playerKickImpulse, 10.0f, 150.0f, "%.0f N s" );
				if ( ImGui::IsItemHovered() )
				{
					ImGui::SetTooltip( "Der Impuls, den ein Treffer des Tritts überträgt (nbStrikeDef::impulse). Unter 50 N s "
					                   "zuckt\n"
									   "die Getroffene und bleibt stehen, ab 50 fängt sie sich mit Schritten oder fällt: bei 60\n"
									   "taumelt sie meist knapp 2 s und steht wieder, darüber fällt sie öfter." );
				}
			}
			ImGui::Checkbox( "Blick zur Kamera", &app.playerFacesCamera );
			if ( ImGui::IsItemHovered() )
			{
				ImGui::SetTooltip(
					"Die Spielfigur schaut, wohin die Kamera schaut, und geht, wohin die Tasten sie schicken:\n"
					"seitwärts, schräg und rückwärts. Becken und Beine drehen sich dabei gehend bis 70°, rennend\n"
					"bis 90° in die Laufrichtung, Brust und Kopf bleiben bei der Kamera, und rückwärts rennt sie\n"
					"mit Flugphase. Strg halten tut dasselbe, solange die Taste unten ist (nbSteer::faceVelocity)." );
			}
			bool steeringChanged =
				ImGui::SliderFloat( "Anfahren aus dem Stand", &app.playerStartAcceleration, 0.0f, 10.0f, "%.1f m/s²" );
			if ( ImGui::IsItemHovered() )
			{
				ImGui::SetTooltip( "Wie schnell die Spielfigur aus dem Stand Tempo aufnimmt\n"
								   "(nbFigureSteering::startAcceleration). 0 heißt aus: Dann gilt auch aus dem Stand die\n"
								   "Beschleunigung darunter. Mit 4 hat sie ihr Gehtempo etwa mit der ersten Landung und ihr\n"
								   "Renntempo nach zwei weiteren Schritten." );
			}
			steeringChanged |= ImGui::SliderFloat( "Anhalten aus dem Gehen", &app.playerStopBraking, 0.0f, 14.0f, "%.1f m/s²" );
			if ( ImGui::IsItemHovered() )
			{
				ImGui::SetTooltip( "Wie hart die Spielfigur höchstens bremst, wenn sie aus dem Gehen anhält\n"
								   "(nbFigureSteering::stopBraking). Mit 4 rollt der Körper über den letzten Schritt aus,\n"
								   "und der hintere Fuß schließt auf. 0 heißt aus: Dann steht sie so hart, wie sie bremst,\n"
								   "mitten im Schritt, und die Füße sortieren sich danach." );
			}
			steeringChanged |= ImGui::SliderFloat( "Beschleunigung", &app.playerAcceleration, 2.0f, 20.0f, "%.1f m/s²" );
			if ( ImGui::IsItemHovered() )
			{
				ImGui::SetTooltip( "Wie schnell die Spielfigur schneller wird, auch mitten im Lauf\n"
								   "(nbFigureSteering::acceleration). Der Standard der Bibliothek ist 10." );
			}
			if ( steeringChanged && nbFigure_IsValid( app.player ) )
			{
				nbFigureSteering steering = nbDefaultFigureDef().steering;
				steering.acceleration = app.playerAcceleration;
				steering.startAcceleration = app.playerStartAcceleration;
				steering.stopBraking = app.playerStopBraking;
				nbFigure_SetSteering( app.player, &steering );
			}
		}
	}

	ImGui::SeparatorText( "Werkzeug" );
	for ( int i = 0; i < ToolCount; ++i )
	{
		char label[32];
		snprintf( label, sizeof( label ), "%s [%d]", s_toolNames[i], i + 1 );
		if ( ImGui::RadioButton( label, app.tool == i ) )
		{
			app.tool = (Tool)i;
		}
		if ( i + 1 < ToolCount )
		{
			ImGui::SameLine();
		}
	}

	ToolSettings& settings = app.tools[app.tool];
	if ( app.tool == ToolStick )
	{
		Stick& stick = app.stick;
		ImGui::SliderFloat( "Kraft der Hände (N)", &stick.force, 20.0f, 2000.0f, "%.0f", ImGuiSliderFlags_Logarithmic );
		if ( ImGui::IsItemHovered() )
		{
			ImGui::SetTooltip( "Mit dieser Kraft halten die Hände den Stock und schieben ihn vor, mit ihr mal 0,4 m\n"
							   "drehen sie ihn. Mit wenig Kraft drückt er sanft und schwingt nach, mit viel folgt er\n"
							   "dem Blick straff und schiebt fester." );
		}
		ImGui::SliderFloat( "Masse (kg)", &stick.mass, 0.3f, 20.0f, "%.1f", ImGuiSliderFlags_Logarithmic );
		ImGui::SliderFloat( "Länge (m)", &stick.length, 0.8f, 3.0f, "%.1f" );
		ImGui::SliderFloat( "Dicke (m)", &stick.radius, 0.01f, 0.1f, "%.3f" );
		ImGui::SliderFloat( "Hände vor dem Auge (m)", &stick.handDistance, 0.1f, 1.0f, "%.2f" );
		ImGui::TextWrapped( "Du hältst den Stock mit beiden Händen wie einen Stab, ein Drittel reicht hinter dich, "
							"die Spitze zeigt auf die Mitte des Blicks. Er geht mit dem Blick wie eine Waffe in einem "
							"Spiel: Dreh dich langsam, und er drückt, dreh dich schnell, und er schlägt. Linke Taste "
							"halten: weiter vorschieben. Mausrad: Hände vor und zurück. Rechte Taste: Umsehen an und "
							"aus, die Taste 4 schaltet es gleich ein." );
	}
	else if ( app.tool == ToolCannon )
	{
		ImGui::SliderFloat( "Kugelradius (m)", &settings.radius, 0.1f, 0.6f, "%.2f" );
		ImGui::SliderFloat( "Geschwindigkeit (m/s)", &settings.ejectSpeed, 10.0f, 120.0f, "%.0f" );
		ImGui::SliderFloat( "Schuss pro Sekunde", &settings.rate, 0.5f, 10.0f, "%.1f" );
	}
	else
	{
		ImGui::SliderFloat( "Radius (m)", &settings.radius, 0.1f, 3.0f, "%.2f" );
		ImGui::SliderFloat( "Schaden", &settings.damage, 1.0e3f, 2.0e6f, "%.0f", ImGuiSliderFlags_Logarithmic );
		ImGui::SliderFloat( "Auswurf (m/s)", &settings.ejectSpeed, 0.0f, 30.0f, "%.1f" );
		ImGui::SliderInt( "Bruchstücke (0 = auto)", &settings.fragments, 0, 150 );
		ImGui::SliderFloat( "Schuss pro Sekunde", &settings.rate, 0.5f, 20.0f, "%.1f" );
	}

	ImGui::SeparatorText( "Leistung" );
	// A setting that changes the worlds waits for the steps of the frame by itself, see nbWorld_Step
	if ( ImGui::SliderFloat( "Bruchstückgröße", &app.fragmentScale, 0.5f, 4.0f, "x %.2f" ) )
	{
		nbWorld_SetFragmentScale( app.destruction, app.fragmentScale );
	}
	if ( ImGui::IsItemHovered() )
	{
		ImGui::SetTooltip( "Größere Bruchstücke: weniger Teile pro Einschlag, weniger Körper,\nKontakte und Dreiecke. x2 halbiert ungefähr die Zeit\nbei Massenzerstörung. Gilt für die nächsten Einschläge." );
	}
	if ( ImGui::Checkbox( "Zufall je Etage", &app.storeyRandom ) )
	{
		nbWorld_SetStoreyCollapse( app.destruction, ActiveCollapse( app )[0], ActiveCollapse( app )[1] );
	}
	if ( ImGui::IsItemHovered() )
	{
		ImGui::SetTooltip( "An: Es gelten die festen Bereiche darunter, die Regler sind aus. Jede Etage\nzieht beim Laden des Hauses ihre Werte daraus, für dasselbe Haus immer\ndieselben. Aus: Die Regler sind an, und jede Etage nimmt ihre Werte." );
	}
	for ( int top = 0; top < 2; ++top )
	{
		const char* damageLabel = top == 1 ? "Oberste gibt nach" : "Etage gibt nach";
		const char* residueLabel = top == 1 ? "Oberste Stütze" : "Stütze bleibt";
		const char* damageTip =
			top == 1 ? "Dasselbe wie „Etage gibt nach“ für die oberste Etage unter dem Dach."
					 : "Ist so viel der Wände einer Etage zerstört, gibt sie nach. Mit „Zufall je\nEtage“ gilt der feste Bereich, aus dem jede Etage ihren Wert beim Laden\nzieht. Was „Stütze bleibt“ sagt, bleibt von den übrigen Wänden stehen, in\nZellen zerbrochen, der Rest fliegt heraus. Alles darüber sinkt in einem\nStück darauf und kippt oder bleibt stehen, bis weitere Treffer die Reste\nwegschießen. 0 schaltet es ab.";
		const char* residueTip =
			top == 1 ? "Dasselbe wie „Stütze bleibt“ für die oberste Etage unter dem Dach."
					 : "So viel der übrigen Wände einer Etage, die nachgibt, bleibt stehen, in\nZellen zerbrochen: bei Schaden auf einer Seite auf der stärksten Seite,\nsonst an zufälligen Stellen. Der Rest fliegt heraus. 0 wirft alle\nheraus, 100 lässt alle stehen. Gilt für die Etagen, die danach nachgeben.";
		if ( app.storeyRandom )
		{
			// The fixed ranges, shown with the sliders off
			const nbStoreyCollapse* collapse = app.randomCollapse + top;
			float damage[2] = { 100.0f * collapse->damageMin, 100.0f * collapse->damageMax };
			float residue[2] = { 100.0f * collapse->residueMin, 100.0f * collapse->residueMax };
			ImGui::BeginDisabled();
			if ( damage[0] < damage[1] )
			{
				ImGui::DragFloatRange2( damageLabel, damage, damage + 1, 0.1f, 0.0f, 100.0f, "bei %.0f", "bis %.0f %%" );
			}
			else
			{
				ImGui::SliderFloat( damageLabel, damage, 0.0f, 100.0f, "bei %.0f %% zerstört" );
			}
			if ( ImGui::IsItemHovered( ImGuiHoveredFlags_AllowWhenDisabled ) )
			{
				ImGui::SetTooltip( "%s", damageTip );
			}
			if ( residue[0] < residue[1] )
			{
				ImGui::DragFloatRange2( residueLabel, residue, residue + 1, 0.1f, 0.0f, 100.0f, "%.0f", "bis %.0f %%" );
			}
			else
			{
				ImGui::SliderFloat( residueLabel, residue, 0.0f, 100.0f, "%.0f %% der übrigen Wände" );
			}
			if ( ImGui::IsItemHovered( ImGuiHoveredFlags_AllowWhenDisabled ) )
			{
				ImGui::SetTooltip( "%s", residueTip );
			}
			ImGui::EndDisabled();
			continue;
		}

		nbStoreyCollapse* collapse = app.fixedCollapse + top;
		float damage = 100.0f * collapse->damageMin;
		float residue = 100.0f * collapse->residueMin;
		bool changed = ImGui::SliderFloat( damageLabel, &damage, 0.0f, 100.0f, "bei %.0f %% zerstört" );
		if ( ImGui::IsItemHovered() )
		{
			ImGui::SetTooltip( "%s", damageTip );
		}
		changed |= ImGui::SliderFloat( residueLabel, &residue, 0.0f, 100.0f, "%.0f %% der übrigen Wände" );
		if ( ImGui::IsItemHovered() )
		{
			ImGui::SetTooltip( "%s", residueTip );
		}
		if ( changed )
		{
			*collapse = nbStoreyCollapse{ 0.01f * damage, 0.01f * damage, 0.01f * residue, 0.01f * residue };
			nbWorld_SetStoreyCollapse( app.destruction, ActiveCollapse( app )[0], ActiveCollapse( app )[1] );
		}
	}
	if ( ImGui::SliderFloat( "Statik ohne Decken", &app.supportScale, 0.0f, 4.0f, "x %.2f" ) )
	{
		nbWorld_SetSupportScale( app.destruction, app.supportScale );
	}
	if ( ImGui::IsItemHovered() )
	{
		ImGui::SetTooltip( "Lastprüfung für Bauwerke ohne Decken, wie die Mauern: Druck und\nBiegung, was nicht trägt, bricht ein. Häuser prüft sie nie.\nVoreingestellt ist 1, 0 schaltet sie ab." );
	}
	if ( ImGui::SliderInt( "Bewegte Trümmer", &app.maxDebrisBodies, 100, 5000 ) )
	{
		nbWorld_SetDebrisBudget( app.destruction, app.maxDebrisBodies );
	}
	if ( ImGui::IsItemHovered() )
	{
		ImGui::SetTooltip( "So viele Trümmer bewegt Box3D höchstens gleichzeitig, sobald sie liegen.\nDie langsamsten darüber erstarren zu Schutt, nie im Flug, gelöscht\nwird nichts. Weniger macht die Physik schneller." );
	}
	if ( ImGui::SliderFloat( "Ruhezeit", &app.debrisRestTime, 0.02f, 0.5f, "%.2f s" ) )
	{
		nbWorld_SetDebrisRestTime( app.destruction, app.debrisRestTime );
	}
	if ( ImGui::IsItemHovered() )
	{
		ImGui::SetTooltip( "So lange muss ein Trümmer fast still liegen, bevor er zu Schutt erstarrt.\nKürzer macht die Physik unter Dauerfeuer schneller, kann aber ein\nkleines Stück anhalten, das beim Kippen nur kurz innehält. Vorher 0,2 s." );
	}
	if ( ImGui::Checkbox( "Physik parallel zum Zeichnen", &app.parallelPhysics ) )
	{
		nbWorld_SetAsyncStep( app.destruction, app.parallelPhysics );
	}
	if ( ImGui::IsItemHovered() )
	{
		ImGui::SetTooltip( "An: Nebenan rechnet die Physik eines Bilds auf einem eigenen Thread, während\ndas Bild davor gezeichnet wird. Ein Bild kostet so viel wie der längere der\nbeiden Teile statt beide zusammen und zeigt die Welt einen Schritt später.\nAus: alles nacheinander auf einem Thread. Die Welt rechnet in beiden Fällen gleich.\nDie Threads passen sich beim nächsten Laden der Szene an (R)." );
	}
	ImGui::Checkbox( "Zwischen Schritten zeichnen", &app.interpolate );
	if ( ImGui::IsItemHovered() )
	{
		ImGui::SetTooltip( "An: Die Bibliothek gibt jedem Bild Lagen zwischen den letzten zwei Schritten der\nPhysik. So bewegen sich die Trümmer flüssig, wenn mehr Bilder kommen als Schritte,\netwa auf Monitoren mit 144 Hz. Das Bild liegt dann einen Schritt hinter der Physik.\nAus: Jedes Bild zeigt den Stand nach dem letzten Schritt. Die Physik rechnet gleich." );
	}
	ImGui::SameLine();
	ImGui::Checkbox( "Zeitlupe", &app.slowMotion );
	if ( ImGui::IsItemHovered() )
	{
		ImGui::SetTooltip( "Die Physik bekommt ein Viertel der Zeit. Dann kommen viermal so viele Bilder wie\nSchritte, und der Unterschied von „Zwischen Schritten zeichnen“ zeigt sich auf\njedem Monitor." );
	}
	static const float s_stepRates[3] = { 30.0f, 60.0f, 120.0f };
	static const char* s_stepRateNames[3] = { "30 Hz", "60 Hz", "120 Hz" };
	int stepRateIndex = app.stepRate < 45.0f ? 0 : ( app.stepRate < 90.0f ? 1 : 2 );
	if ( ImGui::Combo( "Physiktakt", &stepRateIndex, s_stepRateNames, 3 ) )
	{
		app.stepRate = s_stepRates[stepRateIndex];
		nbWorld_SetStepRate( app.destruction, app.stepRate );
	}
	if ( ImGui::IsItemHovered() )
	{
		ImGui::SetTooltip( "So viele Schritte rechnet die Physik pro Sekunde, jeden mit so vielen Teilschritten,\ndass es 240 pro Sekunde sind. 30 Hz kostet weniger, aber Kontakte und Treffer kommen\nbis zu einen Schritt später, und schnelle Trümmer durchdringen einander leichter.\n120 Hz ist genauer und kostet mehr. Mit „Zwischen Schritten zeichnen“ bewegt sich\ndas Bild bei jedem Takt flüssig. Vorgabe 60 Hz." );
	}
	if ( app.vsyncAvailable )
	{
		if ( ImGui::Checkbox( "VSync (V)", &app.vsync ) )
		{
			DemoSetVsync( app.vsync );
		}
		if ( ImGui::IsItemHovered() )
		{
			ImGui::SetTooltip( "Aus: so viele Bilder wie möglich, die FPS zeigen, was der PC schafft.\nAn: an die Bildwiederholrate des Monitors gebunden, etwa 60 oder 144 Hz." );
		}
		ImGui::SameLine();
	}
	ImGui::Checkbox( "Pause (P)", &app.paused );
	ImGui::SameLine();
	if ( ImGui::Button( "Trümmer entfernen (C)" ) )
	{
		nbWorld_ClearDebris( app.destruction );
	}

	ImGui::EndDisabled();

	ImGui::SeparatorText( "Messung" );
	const nbStats& stats = app.view.stats;
	RenderStats renderStats = app.renderer.GetStats();
	float frameAvg, frameMax, impactAvg, impactMax, simulationAvg, simulationMax, graphicsAvg, graphicsMax, waitAvg, waitMax;
	HistoryStats( app, app.historyFrame, &frameAvg, &frameMax );
	HistoryStats( app, app.historyImpacts, &impactAvg, &impactMax );
	HistoryStats( app, app.historySimulation, &simulationAvg, &simulationMax );
	HistoryStats( app, app.historyGraphics, &graphicsAvg, &graphicsMax );
	HistoryStats( app, app.historyWait, &waitAvg, &waitMax );

	// With parallel physics the main thread draws while the simulation runs and then waits for what is left of it, so the
	// CPU could make a frame in the longer of the two
	float cpuFrame = impactAvg + graphicsAvg + ( app.parallelPhysics ? waitAvg : simulationAvg );
	float cpuLimit = app.parallelPhysics ? b3MaxFloat( simulationAvg, impactAvg + graphicsAvg ) : cpuFrame;
	const FpsMeter& meter = app.fpsMeter;
	ImGui::Text( "Bild        %6.2f ms  %.0f FPS, 1%% Low %.0f FPS", meter.frameTime, meter.fps, meter.lowFps );
	ImGui::Text( "            Spitze %.1f ms (letzte %d Bilder)", frameMax, app.historyCount );
	if ( app.parallelPhysics )
	{
		ImGui::Text( "Hauptthread %6.2f ms  Einschläge %.2f, Grafik %.2f,", cpuFrame, impactAvg, graphicsAvg );
		ImGui::Text( "                      Warten auf die Simulation %.2f", waitAvg );
		ImGui::Text( "Simulation  %6.2f ms  parallel zum Zeichnen", simulationAvg );
	}
	else
	{
		ImGui::Text( "CPU         %6.2f ms  Einschläge %.2f, Simulation %.2f,", cpuFrame, impactAvg, simulationAvg );
		ImGui::Text( "                      Grafik %.2f", graphicsAvg );
	}

	// Whatever a frame takes beyond the CPU time of the main thread is the wait for the display or the graphics card
	ImVec4 hint = ImVec4( 1.0f, 0.75f, 0.3f, 1.0f );
	bool waiting = frameAvg > 1.2f * cpuFrame + 0.5f;

	// Frames that come exactly at the refresh rate with vertical sync off mean something else syncs them
	bool displayLocked = app.vsync == false && app.refreshRate > 0 && cpuFrame < 0.7f * meter.frameTime &&
						 fabsf( meter.frameTime * (float)app.refreshRate / 1000.0f - 1.0f ) < 0.03f;
	if ( displayLocked && app.unthrottled == false )
	{
		ImGui::TextColored( hint, "  Die FPS kleben an den %d Hz des Monitors:\n  Windows erlaubt hier kein Tearing", app.refreshRate );
	}
	else if ( displayLocked )
	{
		ImGui::TextColored( hint, "  Die FPS kleben an den %d Hz des Monitors:\n  VSync ist wohl im Grafiktreiber erzwungen", app.refreshRate );
	}
	else if ( waiting && app.vsync )
	{
		ImGui::TextColored( hint, "  VSync begrenzt, die CPU schafft etwa %.0f FPS", 1000.0f / b3MaxFloat( cpuLimit, 0.01f ) );
	}
	else if ( waiting )
	{
		ImGui::TextColored( hint, "  Die Grafikkarte begrenzt die FPS" );
	}
	else if ( app.parallelPhysics && waitAvg > 0.25f * cpuFrame )
	{
		ImGui::TextDisabled( "  Die Simulation begrenzt die FPS" );
	}
	else
	{
		ImGui::TextDisabled( "  Die CPU begrenzt die FPS" );
	}
	ImGui::Text( "Physik      %6.2f ms  (Box3D Schritt)", app.physicsTime );
	ImGui::Text( "Zerstörung  %6.2f ms  (Update)", app.destructionTime );
	ImGui::Text( "Einschlag   %6.2f ms  davon parallel %.2f ms", app.lastImpact.totalTime, app.lastImpact.fractureTime );
	ImGui::Text( "Bruchstücke %d  Verbindungen %d", stats.chunkCount, stats.bondCount );
	ImGui::Text( "Trümmerkörper %d  wach %d  Kontakte %d", stats.dynamicBodyCount, app.view.awakeBodies,
				 app.view.counters.contactCount );
	ImGui::Text( "Dreiecke %dk  Draw Calls %d  Upload %d kB", renderStats.triangleCount / 1000, renderStats.drawCalls,
				 renderStats.uploadedBytes / 1024 );
	ImGui::TextDisabled( "%s", app.gpuName.empty() ? "Grafikkarte unbekannt" : app.gpuName.c_str() );
	if ( ImGui::Button( "Messwerte kopieren" ) )
	{
		std::string text = BuildReport( app );
		sapp_set_clipboard_string( text.c_str() );
		app.copiedFrame = app.frame;
	}
	ImGui::SameLine();
	ImGui::TextDisabled( app.frame - app.copiedFrame < 180 ? "kopiert, einfach einfügen" : "für den Chat" );

	Comparison& comparison = app.comparison;
	if ( comparison.active )
	{
		char label[64];
		DescribeComparisonRun( comparison, label, sizeof( label ) );
		int houseCount = TownRows * TownColumns;
		if ( comparison.kind == Comparison::JointPacks )
		{
			ImGui::Text( "%s, Bild %d von %d", label, comparison.frame,
						 comparison.run == 0 ? Comparison::WarmupFrames : Comparison::BarrageFrames );
		}
		else
		{
			ImGui::Text( "%s, Haus %d von %d, Bild %d", label, b3MinInt( app.demolition.house + 1, houseCount ), houseCount,
						 comparison.frame );
		}
		if ( ImGui::Button( "Messung abbrechen" ) )
		{
			StopComparison( app );
		}
	}
	else
	{
		if ( ImGui::Button( "Parallel gegen nacheinander messen" ) )
		{
			comparison.requested = true;
			comparison.kind = Comparison::ParallelAgainstSerial;
		}
		if ( ImGui::IsItemHovered() )
		{
			ImGui::SetTooltip(
				"Lädt die Stadt, aus der Stadt mit Figuren diese, und reißt sie Haus für Haus mit\nGranaten ab, Wand für Wand von "
				"oben nach unten, bis jedes Haus unten ist, mit Budget\n5000 und nur so schnell, dass nie mehr als 3000 Trümmer "
				"zugleich fliegen: einmal kurz\nzum Aufwärmen, dann parallel, nacheinander, nacheinander und parallel, mit einem\n"
				"Schritt pro Bild und jeweils mit den passenden Threads. Das Ergebnis kommt in die\nZwischenablage, danach lädt "
				"die Szene von vorher neu." );
		}
		// The threads the library takes without parallel physics against one fewer, both ways
		int more = nbGetRecommendedWorkerCount( false );
		int fewer = b3MaxInt( more - 1, 1 );
		char threadsLabel[64];
		snprintf( threadsLabel, sizeof( threadsLabel ), "%d gegen %d Threads messen", fewer, more );
		ImGui::BeginDisabled( fewer == more );
		if ( ImGui::Button( threadsLabel ) )
		{
			comparison.requested = true;
			comparison.kind = Comparison::ThreadCounts;
		}
		ImGui::EndDisabled();
		if ( ImGui::IsItemHovered( ImGuiHoveredFlags_AllowWhenDisabled ) )
		{
			if ( fewer == more )
			{
				ImGui::SetTooltip( "Auf diesem PC nimmt die Bibliothek nur einen Thread." );
			}
			else
			{
				ImGui::SetTooltip( "Reißt die Stadt wie beim Vergleich Haus für Haus ab, einmal kurz zum Aufwärmen, dann\n"
								   "parallel und nacheinander, jeweils mit %d und mit %d Threads, und dieselben vier\n"
								   "Läufe noch einmal rückwärts, damit eine Drift des PCs alle gleich trifft. Die\n"
								   "Bibliothek nimmt parallel %d und nacheinander %d Threads. Das dauert doppelt so\n"
								   "lange wie der Vergleich. Das Ergebnis kommt in die Zwischenablage, danach lädt die\n"
								   "Szene von vorher neu.",
								   fewer, more, nbGetRecommendedWorkerCount( true ), more );
			}
		}
		if ( ImGui::Button( "Skalierung messen" ) )
		{
			comparison.requested = true;
			comparison.kind = Comparison::Scaling;
		}
		if ( ImGui::IsItemHovered() )
		{
			ImGui::SetTooltip(
				"Reißt die Stadt wie beim Vergleich Haus für Haus ab, einmal kurz zum Aufwärmen,\ndann mit 1, 2, 4 und so weiter "
				"bis %d Threads, alle mit der Physik nacheinander.\nDie Bibliothek misst dabei jede Stufe von Box3D und Nebenan, "
				"und rechnet aus,\nwas mit mehr Threads auf einem Thread übrig bleibt. Das dauert ein paar Minuten.\nDas "
				"Ergebnis kommt in die Zwischenablage, danach lädt die Szene von vorher neu.",
				nbGetRecommendedWorkerCount( false ) );
		}
		if ( ImGui::Button( "Mit und ohne F8 messen" ) )
		{
			comparison.requested = true;
			comparison.kind = Comparison::JointPacks;
		}
		if ( ImGui::IsItemHovered() )
		{
			ImGui::SetTooltip(
				"Lädt die Stadt mit Figuren und beschießt sie Haus für Haus wie beim Abriss, aber nach\nfestem Plan "
				"mit zwölf Granaten pro Sekunde, 40 s lang, in jedem Lauf dieselben: einmal\nkurz zum Aufwärmen, dann "
				"mit F8, ohne, ohne und mit, die Physik parallel zum Zeichnen.\nMit F8 rechnet Box3D die Gelenke wacher "
				"Ragdolls in den Paketen ganzer Inseln und in\nden Gebieten großer Inseln, ohne wie vorher: Farbe für "
				"Farbe, solange ein Ragdoll wach\nist. Das Ergebnis kommt in die Zwischenablage, danach lädt die Szene "
				"von vorher neu." );
		}
		if ( comparison.summary.empty() == false )
		{
			ImGui::TextUnformatted( comparison.summary.c_str() );
		}
	}

	ImGui::SeparatorText( "Steuerung" );
	if ( app.scene == ScenePlayer )
	{
		ImGui::TextWrapped( "Linke Maustaste: schießen (halten = Dauerfeuer)\n"
							"K: Tritt, nur ohne Netz\n"
							"Rechte Maustaste: Kamera mit der Maus drehen\n"
							"WASD gehen (im Kampfstand im Nachstellschritt), Shift\n"
							"laufen, Alt langsam (getroffen taumelt sie im Stand),\n"
							"Q/E Kamera drehen,\n"
							"Strg halten: Blick bleibt bei der Kamera (seitwärts gehen)\n"
							"N (Gamepad Y): Netz oder Steuerung von vorher (Gang mit IK)\n"
							"1-3 Werkzeug, R neu laden, P Pause, C Trümmer weg,\n"
							"V VSync, F1 Menü" );
	}
	else
	{
		ImGui::TextWrapped( "Linke Maustaste: schießen (halten = Dauerfeuer)\n"
							"Rechte Maustaste halten: umsehen\n"
							"WASD bewegen, Q/E runter/hoch, Shift schneller\n"
							"1-3 Werkzeug, R neu laden, P Pause, C Trümmer weg,\n"
							"V VSync, F1 Menü" );
	}

	ImGui::End();
}

// A point of the world on the screen, in the coordinates of the user interface, false behind the camera
static bool ProjectToScreen( const App& app, b3Vec3 point, ImVec2* screen )
{
	b3Vec3 offset = b3Sub( point, app.camera.position );
	float depth = b3Dot( offset, app.camera.Forward() );
	if ( depth < 0.1f )
	{
		return false;
	}

	float width = sapp_widthf();
	float height = sapp_heightf();
	float tanY = tanf( 0.5f * app.camera.fovY );
	float tanX = tanY * width / height;
	float ndcX = b3Dot( offset, app.camera.Right() ) / ( depth * tanX );
	float ndcY = b3Dot( offset, app.camera.Up() ) / ( depth * tanY );
	float dpi = sapp_dpi_scale();
	*screen = ImVec2( 0.5f * ( ndcX + 1.0f ) * width / dpi, 0.5f * ( 1.0f - ndcY ) * height / dpi );
	return true;
}

// With --stick in the scene with figures the script turns the eye instead of the mouse, and the stick in the hands turns
// along, by the seconds since the start: in front of the fourth figure of the row, from 0.7 s for three seconds slowly to
// the left, so the stick presses against the right side of its head until it steps aside, from 4.3 s up, over its head
// back to the right and down in one and a half seconds, from 6.7 s in 0.13 s to the left across its chest where it stands
// then, as fast as a quick flick of the mouse. The stick stops at it, and the hands push on until it falls. From 7.5 s
// up, so the stick lets go of it.
static void RunStickScript( App& app, float time )
{
	if ( app.scene != SceneFigures )
	{
		return;
	}

	app.tool = ToolStick;
	app.camera.position = { 6.3f, 1.75f, 1.15f };
	app.stick.handDistance = 0.25f;
	float yaw;
	float pitch;
	if ( time < 4.3f )
	{
		float t = b3ClampFloat( ( time - 0.7f ) / 3.0f, 0.0f, 1.0f );
		yaw = 0.3f - 0.9f * t;
		pitch = -0.09f;
	}
	else if ( time < 6.7f )
	{
		float up = b3ClampFloat( ( time - 4.3f ) / 0.4f, 0.0f, 1.0f );
		float across = b3ClampFloat( ( time - 4.7f ) / 0.5f, 0.0f, 1.0f );
		float down = b3ClampFloat( ( time - 5.2f ) / 0.5f, 0.0f, 1.0f );
		yaw = -0.6f + 0.6f * across;
		pitch = -0.09f + 0.49f * up - 0.7f * down;
	}
	else if ( time < 7.5f )
	{
		float t = b3ClampFloat( ( time - 6.7f ) / 0.13f, 0.0f, 1.0f );
		yaw = -1.4f * t;
		pitch = -0.3f;
	}
	else
	{
		float t = b3ClampFloat( ( time - 7.5f ) / 0.5f, 0.0f, 1.0f );
		yaw = -1.4f;
		pitch = -0.3f + 0.8f * t;
	}
	app.camera.yaw = yaw;
	app.camera.pitch = pitch;
}

// What a figure does, for the label over its head
static const char* FigureStateName( const nbFigureInfo& info )
{
	if ( info.state == nb_figureTracked )
	{
		return "folgt dem Netz";
	}
	if ( info.state == nb_figureAnimated && info.following )
	{
		return info.stepping ? "folgt dem Clip, tritt nach" : "folgt dem Clip";
	}
	if ( info.state == nb_figureAnimated )
	{
		return info.stepping ? "tritt nach" : "steht";
	}
	if ( info.state == nb_figureBalancing )
	{
		return info.stepping ? "fängt sich, tritt" : "fängt sich";
	}
	if ( info.state == nb_figureGettingUp )
	{
		if ( info.getUpAfterBank )
		{
			return "steht auf nach Aufnahmen, ohne Netz";
		}
		if ( info.shifting )
		{
			return "rückt, um aufzustehen";
		}
		return info.onBack ? "steht auf, vom Rücken" : "steht auf, vom Bauch";
	}
	switch ( info.wait )
	{
		case nb_waitGround:
			return "liegt, kein Boden";
		case nb_waitRoom:
			return "liegt, kein Platz";
		case nb_waitDebris:
			return "liegt, etwas liegt auf ihr";
		case nb_waitStaysDown:
			return "bleibt liegen";
		default:
			return info.speed > 1.0f ? "fällt" : "liegt";
	}
}

// Over every figure what it does, and as lines the pose it goes for, as the last steps left them, see TakeWorldView
static void DrawFigureOverlay( App& app )
{
	if ( HasFigures( app.scene ) == false || ( app.showFigureStates == false && app.showFigureTargets == false ) )
	{
		return;
	}

	ImDrawList* draw = ImGui::GetForegroundDrawList();
	ImFont* font = ImGui::GetFont();
	float size = ImGui::GetFontSize();
	for ( const FigureVisual& visual : app.figures )
	{
		const nbFigureInfo& info = visual.info;
		ImU32 color = IM_COL32( 120, 200, 250, 255 );
		switch ( info.state )
		{
			case nb_figureAnimated:
				color = IM_COL32( 150, 230, 150, 255 );
				break;
			case nb_figureRagdoll:
				color = IM_COL32( 250, 170, 80, 255 );
				break;
			case nb_figureBalancing:
				color = IM_COL32( 240, 230, 110, 255 );
				break;
			case nb_figureTracked:
				color = IM_COL32( 200, 160, 250, 255 );
				break;
			default:
				break;
		}

		if ( app.showFigureTargets )
		{
			for ( size_t i = 0; i < visual.targets.size(); ++i )
			{
				const nbBoneDef& bone = app.figureBones[i];
				b3Vec3 a = bone.start;
				b3Vec3 b = bone.end;
				if ( bone.shape != nb_capsuleBone )
				{
					// Through the box along its longest axis
					b3Vec3 h = bone.halfExtents;
					b3Vec3 along = h.x >= h.y && h.x >= h.z ? b3Vec3{ h.x, 0.0f, 0.0f }
															: ( h.y >= h.z ? b3Vec3{ 0.0f, h.y, 0.0f } : b3Vec3{ 0.0f, 0.0f, h.z } );
					a = b3Sub( bone.center, along );
					b = b3Add( bone.center, along );
				}
				ImVec2 pa, pb;
				const b3WorldTransform& target = visual.targets[i];
				if ( ProjectToScreen( app, b3ToVec3( b3TransformWorldPoint( target, a ) ), &pa ) &&
					 ProjectToScreen( app, b3ToVec3( b3TransformWorldPoint( target, b ) ), &pb ) )
				{
					draw->AddLine( pa, pb, color, 2.0f );
				}
			}
		}

		// Over the head as it is drawn
		BodySlots* head = FindBodySlots( app, visual.bodies[nb_humanoidHead] );
		ImVec2 point;
		if ( app.showFigureStates && head != nullptr && head->posed &&
			 ProjectToScreen( app, b3Add( b3ToVec3( head->pose.p ), b3Vec3{ 0.0f, 0.3f, 0.0f } ), &point ) )
		{
			char label[64];
			if ( info.state == nb_figureRagdoll || info.state == nb_figureBalancing )
			{
				snprintf( label, sizeof( label ), "%s, Kraft %.2f", FigureStateName( info ), info.strength );
			}
			else
			{
				snprintf( label, sizeof( label ), "%s", FigureStateName( info ) );
			}
			ImVec2 extent = font->CalcTextSizeA( size, FLT_MAX, 0.0f, label );
			ImVec2 corner = ImVec2( point.x - 0.5f * extent.x, point.y - extent.y );
			draw->AddRectFilled( ImVec2( corner.x - 4.0f, corner.y - 2.0f ), ImVec2( corner.x + extent.x + 4.0f, corner.y + extent.y + 2.0f ),
								 IM_COL32( 16, 20, 26, 160 ), 4.0f );
			draw->AddText( font, size, corner, color, label );
		}
	}
}

// Frame rate in the top right corner and the crosshair, with and without the menu
static void DrawOverlay( App& app )
{
	DrawFigureOverlay( app );

	float dpi = sapp_dpi_scale();
	ImDrawList* draw = ImGui::GetForegroundDrawList();
	const FpsMeter& meter = app.fpsMeter;

	char fps[32];
	snprintf( fps, sizeof( fps ), "%.0f FPS", meter.fps );
	char detail[96];
	snprintf( detail, sizeof( detail ), "%.2f ms   1%% Low %.0f   VSync %s", meter.frameTime, meter.lowFps, app.vsync ? "an" : "aus" );

	ImFont* font = ImGui::GetFont();
	float smallSize = ImGui::GetFontSize();
	float largeSize = 2.0f * smallSize;
	ImVec2 fpsExtent = font->CalcTextSizeA( largeSize, FLT_MAX, 0.0f, fps );
	ImVec2 detailExtent = font->CalcTextSizeA( smallSize, FLT_MAX, 0.0f, detail );
	float pad = 8.0f * dpi;
	float right = ImGui::GetIO().DisplaySize.x - 12.0f * dpi;
	float top = 12.0f * dpi;
	float width = b3MaxFloat( fpsExtent.x, detailExtent.x ) + 2.0f * pad;
	float height = fpsExtent.y + detailExtent.y + 2.0f * pad;
	draw->AddRectFilled( ImVec2( right - width, top ), ImVec2( right, top + height ), IM_COL32( 16, 20, 26, 180 ), 6.0f * dpi );

	// Green from 60 frames per second, yellow from 30, red below
	ImU32 fpsColor = meter.fps >= 60.0f ? IM_COL32( 120, 230, 120, 255 )
										: ( meter.fps >= 30.0f ? IM_COL32( 250, 210, 90, 255 ) : IM_COL32( 250, 100, 90, 255 ) );
	draw->AddText( font, largeSize, ImVec2( right - pad - fpsExtent.x, top + pad ), fpsColor, fps );
	draw->AddText( font, smallSize, ImVec2( right - pad - detailExtent.x, top + pad + fpsExtent.y ), IM_COL32( 225, 230, 235, 255 ), detail );

	// The comparison shows how far it is, also without the menu
	const Comparison& comparison = app.comparison;
	if ( comparison.active )
	{
		char label[64];
		DescribeComparisonRun( comparison, label, sizeof( label ) );
		char progress[96];
		snprintf( progress, sizeof( progress ), "%s", label );
		ImVec2 extent = font->CalcTextSizeA( smallSize, FLT_MAX, 0.0f, progress );
		draw->AddText( font, smallSize, ImVec2( right - pad - extent.x, top + height + pad ), IM_COL32( 250, 210, 90, 255 ), progress );
	}

	// Crosshair at the aim point
	ImVec2 center = app.mouseLook ? ImVec2( 0.5f * sapp_widthf() / dpi, 0.5f * sapp_heightf() / dpi )
								  : ImVec2( app.mouseX / dpi, app.mouseY / dpi );
	ImU32 color = IM_COL32( 255, 255, 255, 200 );
	draw->AddLine( ImVec2( center.x - 9, center.y ), ImVec2( center.x - 3, center.y ), color, 2.0f );
	draw->AddLine( ImVec2( center.x + 3, center.y ), ImVec2( center.x + 9, center.y ), color, 2.0f );
	draw->AddLine( ImVec2( center.x, center.y - 9 ), ImVec2( center.x, center.y - 3 ), color, 2.0f );
	draw->AddLine( ImVec2( center.x, center.y + 3 ), ImVec2( center.x, center.y + 9 ), color, 2.0f );
}

//----------------------------------------------------------------------------------------------------------------------
// Scripted runs for measurements and screenshots

// The shots of the script for the frame that counts from its start
static void RunScript( App& app, int frame )
{
	int f = frame;
	switch ( app.scene )
	{
		case SceneWall:
			if ( f >= 20 && f < 80 && f % 4 == 0 )
			{
				int k = ( f - 20 ) / 4;
				FireAt( app, ToolRifle, { -3.0f + 1.5f * (float)( k % 5 ), 2.4f - 0.6f * (float)( k / 5 ), 0.15f } );
			}
			else if ( f == 90 )
			{
				FireAt( app, ToolGrenade, { 2.6f, 0.9f, 0.15f } );
			}
			else if ( f == 100 )
			{
				FireAt( app, ToolCannon, { -2.4f, 1.2f, 0.0f } );
			}
			break;

		case SceneFigures:
			// The rifle on the chests of the row, the fourth so hard it flies through the boards behind it, a grenade between
			// two of them, the cannon at the block under the two on it
			if ( f >= 30 && f < 70 && f % 10 == 0 )
			{
				int k = ( f - 30 ) / 10;
				float impulse = app.figureHitImpulse;
				app.figureHitImpulse = k == 3 ? 1200.0f : impulse;
				FireAt( app, ToolRifle, { 2.0f * (float)k, 1.3f, 0.05f } );
				app.figureHitImpulse = impulse;
			}
			else if ( f == 80 )
			{
				FireAt( app, ToolGrenade, { 7.0f, 0.5f, 0.6f } );
			}
			else if ( f == 100 )
			{
				FireAt( app, ToolCannon, { 11.5f, 0.6f, 0.3f } );
			}
			break;

		case SceneStress:
			if ( f >= 20 && f < 120 && f % 5 == 0 )
			{
				int k = ( f - 20 ) / 5;
				FireAt( app, k % 3 == 0 ? ToolGrenade : ToolRifle, { -8.0f + 0.8f * (float)k, 1.5f, 0.15f } );
			}
			break;

		case SceneCity:
		{
			// Down the street at 16 m/s with a grenade on a house on either side every fifth frame, after 20 seconds back
			// again, past the damaged houses that were saved meanwhile
			app.camera.position.x += f < 1200 ? 16.0f / 60.0f : -16.0f / 60.0f;
			if ( f >= 20 && f % 5 == 0 )
			{
				int k = ( f - 20 ) / 5;
				float half = 0.5f * (float)( CitySide - 1 );
				int i = (int)floorf( ( app.camera.position.x + 10.0f + 14.0f * (float)( k % 3 ) ) / 14.0f + half + 0.5f );
				int j = ( k & 1 ) != 0 ? CitySide / 2 : CitySide / 2 - 1;
				b3Vec3 center = CityHousePosition( j * CitySide + i );
				float along = (float)( ( k * 5 ) % 9 ) / 4.0f - 1.0f;
				float height = ( k % 3 ) == 0 ? 4.4f : 1.2f;
				FireAt( app, ToolGrenade, b3Add( center, b3Vec3{ 4.2f * along, height, ( k & 1 ) != 0 ? -3.4f : 3.4f } ) );
			}
			break;
		}

		default:
			if ( f >= 20 && f % 5 == 0 )
			{
				// Twelve grenades a second on the walls of the houses, like holding the fire button
				int k = ( f - 20 ) / 5;
				int house = ( k * 7 ) % ( TownRows * TownColumns );
				b3Vec3 center = TownHousePosition( house / TownColumns, house % TownColumns );
				float along = (float)( ( k * 5 ) % 9 ) / 4.0f - 1.0f;
				float height = ( k % 3 ) == 0 ? 4.4f : 1.2f;
				b3Vec3 local = ( k % 4 ) < 2 ? b3Vec3{ 4.2f * along, height, ( k % 4 ) == 0 ? 3.4f : -3.4f }
											  : b3Vec3{ ( k % 4 ) == 2 ? 4.7f : -4.7f, height, 3.0f * along };
				FireAt( app, ToolGrenade, b3Add( center, local ) );
			}
			break;
	}
}

// The position and rotation of a body into a hash, see HashWorld
static void HashTransform( uint64_t* hash, b3WorldTransform transform )
{
	b3Vec3 p = b3ToVec3( transform.p );
	float values[7] = { p.x, p.y, p.z, transform.q.v.x, transform.q.v.y, transform.q.v.z, transform.q.s };
	uint8_t bytes[sizeof( values )];
	memcpy( bytes, values, sizeof( values ) );
	for ( uint8_t byte : bytes )
	{
		*hash = ( *hash ^ byte ) * 1099511628211ull;
	}
}

// Hash of where every chunk and every bone of the figures is, to compare runs: the same script must end in the same world
// with and without parallel physics
static uint64_t HashWorld( const App& app )
{
	uint64_t hash = 14695981039346656037ull;
	for ( const ChunkVisual& visual : app.chunks )
	{
		if ( visual.alive )
		{
			HashTransform( &hash, b3Body_GetTransform( nbChunk_GetBody( visual.id ) ) );
		}
	}
	for ( const FigureVisual& visual : app.figures )
	{
		for ( b3BodyId body : visual.bodies )
		{
			HashTransform( &hash, b3Body_GetTransform( body ) );
		}
	}
	return hash;
}

// The comparison takes the town down house by house. The first pass puts grenades on every wall of the house, one every
// 1.2 m along it and two per storey up it, row by row from the top storey down, so no storey falls whole before its walls
// are gone. A little later every place where the house still stands bonded higher than 1.5 m gets a grenade of its own,
// highest first, until nothing stands there anymore, at most five more times. Then comes the next house. With the same
// settings every run fires the same shots.
static const int DemolitionShotsPerRow = 24;
static const int DemolitionShotsPerFrame = 4;
static const int DemolitionStart = 20;
static const int DemolitionCheckDelay = 15;
static const int DemolitionMaxPasses = 6;
static const float DemolitionStandingHeight = 1.5f;

// Over budget the slowest debris freezes, and in a burst also pieces still in flight, which then hang in the air. So the
// demolition runs with this budget and fires the next grenade only while less than 3 000 pieces move, the most debris a
// few grenades throw added stays below it.
static const int DemolitionBudget = 5000;
static const int DemolitionMovingLimit = 3000;

// Shot k of the first pass at a house: its rows from the top down, in each the front and back walls with seven shots
// each, then the end walls with five each
static b3Vec3 DemolitionTarget( int house, int k )
{
	int row = 2 * TownHouseFloors( house ) - 1 - k / DemolitionShotsPerRow;
	k %= DemolitionShotsPerRow;
	float height = 3.25f * (float)( row / 2 ) + ( row % 2 == 0 ? 0.9f : 2.2f );
	b3Vec3 local;
	if ( k < 14 )
	{
		local = { -3.6f + 1.2f * (float)( k % 7 ), height, k < 7 ? 3.4f : -3.4f };
	}
	else
	{
		local = { k < 19 ? 4.7f : -4.7f, height, -2.4f + 1.2f * (float)( ( k - 14 ) % 5 ) };
	}
	return b3Add( TownHousePosition( house / TownColumns, house % TownColumns ), local );
}

// The places where the house still stands: chunks still bonded into it that reach higher than 1.5 m, highest first,
// one place per 1.2 m
static void FindStanding( const App& app, int house, std::vector<b3Vec3>& targets )
{
	targets.clear();
	nbDestructibleId id = app.townHouses[(size_t)house];
	std::vector<nbChunkId> chunks( (size_t)nbDestructible_GetChunkCount( id ) );
	int count = nbDestructible_GetChunks( id, chunks.data(), (int)chunks.size() );

	std::vector<std::pair<float, b3Vec3>> standing;
	for ( int i = 0; i < count; ++i )
	{
		nbChunkId chunk = chunks[(size_t)i];
		if ( nbChunk_IsDynamic( chunk ) || nbChunk_GetBondCount( chunk ) == 0 )
		{
			continue;
		}

		b3AABB box = b3Shape_GetAABB( nbChunk_GetShape( chunk ) );
		if ( box.upperBound.y > DemolitionStandingHeight )
		{
			standing.push_back( { box.upperBound.y, b3MulSV( 0.5f, b3Add( box.lowerBound, box.upperBound ) ) } );
		}
	}

	std::stable_sort( standing.begin(), standing.end(),
					  []( const std::pair<float, b3Vec3>& a, const std::pair<float, b3Vec3>& b ) { return a.first > b.first; } );
	for ( const std::pair<float, b3Vec3>& place : standing )
	{
		bool covered = false;
		for ( b3Vec3 target : targets )
		{
			covered = covered || b3LengthSquared( b3Sub( target, place.second ) ) < 1.2f * 1.2f;
		}
		if ( covered == false )
		{
			targets.push_back( place.second );
		}
	}
}

static void FireDemolition( App& app, int frame )
{
	Demolition& demolition = app.demolition;
	int houseCount = (int)app.townHouses.size();
	if ( frame < DemolitionStart || demolition.house >= houseCount )
	{
		return;
	}

	// After a pass the house gets a moment, then whatever still stands is the next pass
	if ( demolition.wait > 0 )
	{
		demolition.wait -= 1;
		if ( demolition.wait > 0 )
		{
			return;
		}

		FindStanding( app, demolition.house, demolition.targets );
		demolition.pass += 1;
		demolition.shot = 0;
		if ( demolition.targets.empty() || demolition.pass == DemolitionMaxPasses )
		{
			demolition.house += 1;
			demolition.pass = 0;
			demolition.targets.clear();
			if ( demolition.house == houseCount )
			{
				demolition.doneFrame = frame;
			}
		}
		return;
	}

	bool first = demolition.pass == 0;
	int passShots = first ? 2 * TownHouseFloors( demolition.house ) * DemolitionShotsPerRow : (int)demolition.targets.size();
	for ( int i = 0; i < DemolitionShotsPerFrame && demolition.shot < passShots; ++i )
	{
		nbStats stats = nbWorld_GetStats( app.destruction );
		if ( stats.debrisCount - stats.rubbleCount >= DemolitionMovingLimit )
		{
			break;
		}

		b3Vec3 target = first ? DemolitionTarget( demolition.house, demolition.shot ) : demolition.targets[(size_t)demolition.shot];
		FireAt( app, ToolGrenade, target );
		demolition.shot += 1;
		demolition.shots += 1;
	}

	if ( demolition.shot == passShots )
	{
		demolition.wait = DemolitionCheckDelay;
	}
}

static void RunDemolition( App& app, int frame )
{
	FireDemolition( app, frame );

	// The debris moving right after the shots, before the next update freezes what is over budget
	nbStats stats = nbWorld_GetStats( app.destruction );
	app.demolition.maxMoving = b3MaxInt( app.demolition.maxMoving, stats.debrisCount - stats.rubbleCount );
}

// The town under fire for the comparison with and without the joints in the packs: the shots of the first pass of the
// demolition, house by house and wall by wall from the top down, see DemolitionTarget, but at a fixed pace, a grenade every
// fifth frame, twelve a second, so every run gets the same ones at the same frames whatever the debris does
static const int BarrageInterval = 5;

static void RunBarrage( App& app, int frame )
{
	if ( frame >= DemolitionStart && ( frame - DemolitionStart ) % BarrageInterval == 0 )
	{
		int shot = ( frame - DemolitionStart ) / BarrageInterval;
		for ( int house = 0; house < (int)app.townHouses.size(); ++house )
		{
			int passShots = 2 * TownHouseFloors( house ) * DemolitionShotsPerRow;
			if ( shot < passShots )
			{
				FireAt( app, ToolGrenade, DemolitionTarget( house, shot ) );
				break;
			}
			shot -= passShots;
		}
	}

	nbStats stats = nbWorld_GetStats( app.destruction );
	app.demolition.maxMoving = b3MaxInt( app.demolition.maxMoving, stats.debrisCount - stats.rubbleCount );
}

//----------------------------------------------------------------------------------------------------------------------
// Parallel against serial physics with one click, see Comparison

static void BeginComparisonRun( App& app )
{
	Comparison& comparison = app.comparison;
	app.parallelPhysics = RunIsParallel( comparison, comparison.run );
	app.forcedWorkers = comparison.runWorkers[comparison.run];
	app.jointPacks = comparison.runJointPacks[comparison.run];
	app.maxDebrisBodies = DemolitionBudget;
	app.demolition = Demolition();
	LoadScene( app, comparison.town );

	// The profile counts the steps of the demolition, not the loading of the town
	nbWorld_ResetProfile( app.destruction );

	int run = comparison.run;
	comparison.threads[run] = app.workerCount;
	comparison.frame = 0;
	comparison.frameTimes[run].clear();
	comparison.simulationTime[run] = 0.0;
	comparison.graphicsTime[run] = 0.0;
	comparison.waitTime[run] = 0.0;
	comparison.longestSimulation[run] = 0.0f;
	comparison.longestWait[run] = 0.0f;
}

static void StartComparison( App& app )
{
	Comparison& comparison = app.comparison;
	comparison.active = true;
	comparison.run = 0;

	// Parallel, serial, serial and parallel, each with the threads the library picks for it
	comparison.runCount = Comparison::RunCount;
	for ( int run = 0; run < Comparison::MaxRuns; ++run )
	{
		comparison.runParallel[run] = run == 0 || run == 1 || run == Comparison::RunCount - 1;
		comparison.runWorkers[run] = 0;
		comparison.runJointPacks[run] = true;
	}

	// With the joints in the packs, without, without and with, all with parallel physics like a game
	if ( comparison.kind == Comparison::JointPacks )
	{
		for ( int run = 0; run < Comparison::RunCount; ++run )
		{
			comparison.runParallel[run] = true;
			comparison.runJointPacks[run] = run == 0 || run == 1 || run == Comparison::RunCount - 1;
		}
	}

	// Both ways with the threads the library takes without parallel physics and with one fewer, then the same the other
	// way round
	if ( comparison.kind == Comparison::ThreadCounts )
	{
		int more = nbGetRecommendedWorkerCount( false );
		int fewer = b3MaxInt( more - 1, 1 );
		const bool parallel[] = { true, true, true, false, false, false, false, true, true };
		const int workers[] = { fewer, fewer, more, more, fewer, fewer, more, more, fewer };
		comparison.runCount = Comparison::MaxRuns;
		for ( int run = 0; run < Comparison::MaxRuns; ++run )
		{
			comparison.runParallel[run] = parallel[run];
			comparison.runWorkers[run] = workers[run];
		}
	}

	// The scaling warms up with the most threads, then takes a run for each number of threads, the fewest first
	if ( comparison.kind == Comparison::Scaling )
	{
		int counts[Comparison::MaxRuns - 1];
		int countCount = nbGetScalingWorkerCounts( counts, Comparison::MaxRuns - 1 );
		comparison.runCount = countCount + 1;
		comparison.runWorkers[0] = counts[countCount - 1];
		comparison.runParallel[0] = false;
		for ( int i = 0; i < countCount; ++i )
		{
			comparison.runWorkers[i + 1] = counts[i];
			comparison.runParallel[i + 1] = false;
		}
	}
	comparison.scene = app.scene;
	comparison.town = comparison.kind == Comparison::JointPacks || app.scene == SceneFigureTown ? SceneFigureTown : SceneTown;
	comparison.tool = app.tool;
	comparison.maxDebrisBodies = app.maxDebrisBodies;
	comparison.parallelPhysics = app.parallelPhysics;
	comparison.jointPacks = app.jointPacks;
	comparison.vsync = app.vsync;
	comparison.paused = app.paused;
	comparison.slowMotion = app.slowMotion;

	// Frames as fast as they come, else both would wait for the display, and steps at their normal pace
	app.paused = false;
	app.slowMotion = false;
	if ( app.vsyncAvailable )
	{
		app.vsync = false;
		DemoSetVsync( false );
	}
	BeginComparisonRun( app );
}

// Back to the scene and the settings from before
static void StopComparison( App& app )
{
	Comparison& comparison = app.comparison;
	comparison.active = false;
	app.forcedWorkers = 0;
	app.tool = comparison.tool;
	app.maxDebrisBodies = comparison.maxDebrisBodies;
	app.parallelPhysics = comparison.parallelPhysics;
	app.jointPacks = comparison.jointPacks;
	app.paused = comparison.paused;
	app.slowMotion = comparison.slowMotion;
	if ( app.vsyncAvailable )
	{
		app.vsync = comparison.vsync;
		DemoSetVsync( app.vsync );
	}
	LoadScene( app, comparison.scene );
}

// The average of some frame times, their 1 % low and the longest
struct FrameStats
{
	float average = 0.0f;
	float lowFps = 0.0f;
	float longest = 0.0f;
};

static FrameStats GetFrameStats( std::vector<float> times )
{
	FrameStats stats;
	if ( times.empty() )
	{
		return stats;
	}

	double total = 0.0;
	for ( float time : times )
	{
		total += time;
	}
	stats.average = (float)( total / (double)times.size() );
	std::sort( times.begin(), times.end() );
	stats.lowFps = 1000.0f / b3MaxFloat( times[times.size() * 99 / 100], 0.001f );
	stats.longest = times.back();
	return stats;
}

// The counted runs with or without parallel physics: their frames, and the CPU time per frame
struct ComparisonResult
{
	int threads = 0;
	FrameStats frames;
	float simulationTime = 0.0f;
	float graphicsTime = 0.0f;
	float waitTime = 0.0f;
};

// The counted runs that match
template <typename Match> static ComparisonResult SumRuns( const Comparison& comparison, Match match )
{
	ComparisonResult result;
	std::vector<float> times;
	double simulation = 0.0, graphics = 0.0, wait = 0.0, frames = 0.0;
	for ( int run = 1; run < comparison.runCount; ++run )
	{
		if ( match( run ) == false )
		{
			continue;
		}

		times.insert( times.end(), comparison.frameTimes[run].begin(), comparison.frameTimes[run].end() );
		simulation += comparison.simulationTime[run];
		graphics += comparison.graphicsTime[run];
		wait += comparison.waitTime[run];
		frames += (double)comparison.frames[run];
		result.threads = comparison.threads[run];
	}
	frames = b3MaxFloat( (float)frames, 1.0f );
	result.frames = GetFrameStats( times );
	result.simulationTime = (float)( simulation / frames );
	result.graphicsTime = (float)( graphics / frames );
	result.waitTime = (float)( wait / frames );
	return result;
}

// The counted runs with or without parallel physics, with so many threads or, with zero, any
static ComparisonResult SumComparison( const Comparison& comparison, bool parallel, int threads )
{
	return SumRuns( comparison, [&]( int run ) {
		return RunIsParallel( comparison, run ) == parallel && ( threads == 0 || comparison.threads[run] == threads );
	} );
}

// The machine of a report: the CPU with the lanes of the solver, and the GPU with the frame, which can hold up the frames
static void AppendMachine( std::string& text, const App& app )
{
	Appendf( text, "CPU: %s, %d logische Kerne, %d Performance-Kerne, Löser mit %d Spuren\n",
			 app.cpuName.empty() ? "unbekannt" : app.cpuName.c_str(), nbGetHardwareThreadCount(), app.performanceCores,
			 b3GetSIMDWidth() );
	Appendf( text, "GPU: %s, Bild %d x %d, MSAA %dx, Monitor %d Hz, VSync %s\n", app.gpuName.empty() ? "unbekannt" : app.gpuName.c_str(),
			 sapp_width(), sapp_height(), sapp_sample_count(), app.refreshRate, app.vsyncAvailable ? "aus" : "an, lässt sich nicht abschalten" );
}

// The report of the scaling goes to the clipboard, to paste into a chat: the frames of every run and the profile of the
// library fitted over the runs, see nbFormatScalingReport
static void FinishScaling( App& app )
{
	Comparison& comparison = app.comparison;
	const nbProfile* profiles = comparison.profiles + 1;
	int profileCount = comparison.runCount - 1;
	bool same = true;
	for ( int run = 2; run < comparison.runCount; ++run )
	{
		same = same && comparison.hashes[run] == comparison.hashes[1];
	}

	b3Version version = b3GetVersion();
	std::string text;
	Appendf( text, "Nebenan-Skalierung: Abriss der %s%s", s_sceneNames[comparison.town],
			 HasFigures( comparison.town ) ? ", mit" : " mit" );
	for ( int run = 1; run < comparison.runCount; ++run )
	{
		Appendf( text, "%s %d", run == 1 ? "" : ( run == comparison.runCount - 1 ? " und" : "," ), comparison.runWorkers[run] );
	}
	Appendf( text, " Threads, Physik nacheinander, %s-Build, Box3D %d.%d.%d\n", s_buildType, version.major, version.minor,
			 version.revision );
	AppendMachine( text, app );
	const Demolition& demolition = comparison.demolition;
	Appendf( text,
			 "Abriss mit %d Granaten, bis zu %d pro Bild, solange weniger als %d Trümmer fliegen, Bruchstückgröße x%.2f, "
			 "Budget %d, Physiktakt ",
			 demolition.shots, DemolitionShotsPerFrame, DemolitionMovingLimit, app.fragmentScale, DemolitionBudget );
	AppendStepRate( text, app );
	Appendf( text, ", 1/60 s pro Bild, erst ein Lauf mit %d Bildern zum Aufwärmen, der nicht zählt\n", Comparison::WarmupFrames );
	if ( demolition.doneFrame >= 0 )
	{
		Appendf( text, "Alle %d Häuser nach %d Bildern unten, %d Bilder pro Lauf\n", demolition.house, demolition.doneFrame,
				 comparison.frames[1] );
	}
	else
	{
		Appendf( text, "Nach %d Bildern erst %d Häuser unten\n", comparison.frames[1], demolition.house );
	}
	Appendf( text, "Die Welt endet in allen Läufen %s\n", same ? "gleich" : "verschieden" );
	for ( int run = 1; run < comparison.runCount; ++run )
	{
		FrameStats stats = GetFrameStats( comparison.frameTimes[run] );
		double frames = b3MaxFloat( (float)comparison.frames[run], 1.0f );
		Appendf( text,
				 "  Lauf %d, %d Threads: %d Bilder, %.2f ms pro Bild, Simulation %.2f ms, 1%% Low %.0f FPS, längste Simulation "
				 "%.1f ms\n",
				 run, comparison.runWorkers[run], comparison.frames[run], stats.average,
				 (float)( comparison.simulationTime[run] / frames ), stats.lowFps, comparison.longestSimulation[run] );
	}

	int length = nbFormatScalingReport( profiles, profileCount, nullptr, 0 );
	std::string table( (size_t)length, ' ' );
	nbFormatScalingReport( profiles, profileCount, table.data(), length + 1 );
	text += table;
	comparison.report = text;

	nbScaling scaling = nbFitScaling( profiles, profileCount );
	float total8 = nbScaling_Project( &scaling, nb_profileTotal, 8 );
	char summary[160];
	snprintf( summary, sizeof( summary ),
			  "Mit 8 Threads hochgerechnet %.2f ms Physik pro Bild,\n%.0f %% davon seriell. In der Zwischenablage.", total8,
			  100.0f * scaling.serial[nb_profileTotal] / b3MaxFloat( total8, 0.001f ) );
	comparison.summary = summary;
	sapp_set_clipboard_string( text.c_str() );

	if ( app.automation.compare )
	{
		printf( "%s", text.c_str() );
		sapp_request_quit();
	}
	StopComparison( app );
}

// Whether every counted run ended with the same world
static bool ComparisonRunsAgree( const Comparison& comparison )
{
	bool same = true;
	for ( int run = 2; run < comparison.runCount; ++run )
	{
		same = same && comparison.hashes[run] == comparison.hashes[1];
	}
	return same;
}

// How much faster a time a than a time b, in percent, and the word for it
static float Gain( float a, float b, const char** direction )
{
	float gain = 100.0f * ( b - a ) / b3MaxFloat( b, 0.001f );
	*direction = gain >= 0.0f ? "schneller" : "langsamer";
	return fabsf( gain );
}

// How much faster the frames of a than those of b
static float FrameGain( const ComparisonResult& a, const ComparisonResult& b, const char** direction )
{
	return Gain( a.frames.average, b.frames.average, direction );
}

// The demolition of a comparison and what is left of the town at the end
static void AppendDemolition( std::string& text, const App& app )
{
	const Comparison& comparison = app.comparison;
	int storeys = 0;
	for ( int house = 0; house < TownRows * TownColumns; ++house )
	{
		storeys += TownHouseFloors( house );
	}
	const Demolition& demolition = comparison.demolition;
	Appendf( text,
			 "Abriss der %s Haus für Haus mit %d Granaten, bis zu %d pro Bild, solange weniger als %d Trümmer fliegen, "
			 "Bruchstückgröße x%.2f, Budget %d, höchstens %d Trümmer zugleich unterwegs, Physiktakt ",
			 s_sceneNames[comparison.town], demolition.shots, DemolitionShotsPerFrame, DemolitionMovingLimit, app.fragmentScale,
			 DemolitionBudget, demolition.maxMoving );
	AppendStepRate( text, app );
	Appendf( text, ", 1/60 s pro Bild\n" );
	// The runs that end in different worlds can take different numbers of frames, see FinishJointPacks
	int fewest = comparison.frames[1], most = comparison.frames[1];
	for ( int run = 2; run < comparison.runCount; ++run )
	{
		fewest = b3MinInt( fewest, comparison.frames[run] );
		most = b3MaxInt( most, comparison.frames[run] );
	}
	std::string frames;
	if ( fewest == most )
	{
		Appendf( frames, "%d Bilder", fewest );
	}
	else
	{
		Appendf( frames, "%d bis %d Bilder", fewest, most );
	}
	if ( demolition.doneFrame >= 0 )
	{
		Appendf( text, "Alle %d Häuser nach %d Bildern unten, %s pro Lauf, erst einer mit %d zum Aufwärmen, der nicht zählt\n",
				 demolition.house, demolition.doneFrame, frames.c_str(), Comparison::WarmupFrames );
	}
	else
	{
		Appendf( text, "Nach %s erst %d Häuser unten, erst ein Lauf mit %d zum Aufwärmen, der nicht zählt\n", frames.c_str(),
				 demolition.house, Comparison::WarmupFrames );
	}
	Appendf( text, "Am Ende: %d von %d Etagen eingestürzt, %d Bruchstücke, %d davon als Trümmer, %d Schutt\n",
			 comparison.stats.collapsedStoreyCount, storeys, comparison.stats.chunkCount, comparison.stats.dynamicBodyCount,
			 comparison.stats.rubbleCount );
	if ( HasFigures( comparison.town ) )
	{
		const nbFigureStats& figures = comparison.figures[comparison.runCount - 1];
		Appendf( text,
				 "Figuren: %d, am Ende stehen %d, liegen %d, stehen auf %d; umgeworfen %d, aufgestanden %d, abgebrochen %d\n",
				 figures.figureCount, figures.animatedCount, figures.ragdollCount, figures.gettingUpCount, figures.knockdownCount,
				 figures.getUpCount, figures.abortCount );
	}
}

// The counted runs of one way and number of threads together
static void AppendResult( std::string& text, const ComparisonResult& result, bool parallel )
{
	Appendf( text, "%s mit %d Threads: %.2f ms pro Bild, %.0f FPS, 1%% Low %.0f FPS; Simulation %.2f, Grafik %.2f",
			 parallel ? "Parallel" : "Nacheinander", result.threads, result.frames.average,
			 1000.0f / b3MaxFloat( result.frames.average, 0.001f ), result.frames.lowFps, result.simulationTime,
			 result.graphicsTime );
	if ( parallel )
	{
		Appendf( text, ", Warten %.2f", result.waitTime );
	}
	Appendf( text, " ms\n" );
}

// Each run on its own, to see where the slow frames come from, with its threads if they change from run to run
static void AppendRuns( std::string& text, const Comparison& comparison, bool threads )
{
	for ( int run = 0; run < comparison.runCount; ++run )
	{
		FrameStats stats = GetFrameStats( comparison.frameTimes[run] );
		bool runParallel = RunIsParallel( comparison, run );
		std::string name;
		if ( run == 0 )
		{
			Appendf( name, "Aufwärmen, %s", runParallel ? "parallel" : "nacheinander" );
		}
		else
		{
			Appendf( name, "Lauf %d, %s", run, runParallel ? "parallel" : "nacheinander" );
		}
		if ( threads )
		{
			Appendf( name, ", %d Threads", comparison.threads[run] );
		}
		Appendf( text, "  %s: %.2f ms pro Bild, 1%% Low %.0f FPS, längstes Bild %.1f ms, längste Simulation %.1f ms",
				 name.c_str(), stats.average, stats.lowFps, stats.longest, comparison.longestSimulation[run] );
		if ( runParallel )
		{
			Appendf( text, ", längstes Warten %.1f ms", comparison.longestWait[run] );
		}
		Appendf( text, "\n" );
	}
}

// The report goes to the clipboard, to paste into a chat, and with --compare to the console
static void PublishComparison( App& app, const std::string& text, const char* summary )
{
	Comparison& comparison = app.comparison;
	comparison.report = text;
	comparison.summary = summary;
	sapp_set_clipboard_string( text.c_str() );

	if ( app.automation.compare )
	{
		printf( "%s", text.c_str() );
		sapp_request_quit();
	}
	StopComparison( app );
}

// Both ways with the threads the library takes and one fewer: what one thread more or less changes, and what the
// library's choice does, parallel against serial each with the threads the library takes for it
static void FinishThreadCounts( App& app )
{
	Comparison& comparison = app.comparison;
	int fewer = comparison.runWorkers[1];
	int more = comparison.runWorkers[2];
	ComparisonResult parallelFewer = SumComparison( comparison, true, fewer );
	ComparisonResult parallelMore = SumComparison( comparison, true, more );
	ComparisonResult serialFewer = SumComparison( comparison, false, fewer );
	ComparisonResult serialMore = SumComparison( comparison, false, more );

	b3Version version = b3GetVersion();
	std::string text;
	Appendf( text,
			 "Nebenan-Threads: Physik parallel zum Zeichnen und nacheinander mit %d und %d Threads, %s-Build, Box3D %d.%d.%d\n",
			 fewer, more, s_buildType, version.major, version.minor, version.revision );
	AppendMachine( text, app );
	AppendDemolition( text, app );
	AppendResult( text, parallelFewer, true );
	AppendResult( text, parallelMore, true );
	AppendResult( text, serialFewer, false );
	AppendResult( text, serialMore, false );

	const char* parallelWay;
	const char* serialWay;
	const char* choiceWay;
	float parallelGain = FrameGain( parallelFewer, parallelMore, &parallelWay );
	float serialGain = FrameGain( serialFewer, serialMore, &serialWay );
	int parallelChoice = nbGetRecommendedWorkerCount( true );
	float choiceGain = FrameGain( parallelChoice == fewer ? parallelFewer : parallelMore, serialMore, &choiceWay );
	Appendf( text, "Mit %d statt %d Threads ist parallel %.1f %% %s, nacheinander %.1f %% %s\n", fewer, more, parallelGain,
			 parallelWay, serialGain, serialWay );
	Appendf( text, "Parallel mit %d gegen nacheinander mit %d Threads, wie die Bibliothek sie wählt: parallel %.1f %% %s\n",
			 parallelChoice, more, choiceGain, choiceWay );
	Appendf( text, "Die Welt endet in allen Läufen %s\n", ComparisonRunsAgree( comparison ) ? "gleich" : "verschieden" );
	AppendRuns( text, comparison, true );

	char summary[160];
	snprintf( summary, sizeof( summary ),
			  "Parallel %.2f und %.2f, nacheinander %.2f und %.2f ms\npro Bild mit %d und %d Threads. In der Zwischenablage.",
			  parallelFewer.frames.average, parallelMore.frames.average, serialFewer.frames.average, serialMore.frames.average,
			  fewer, more );
	PublishComparison( app, text, summary );
}

// The fixed fire on the town with figures, the same in every run, see RunBarrage, the houses it reached, and what is left
// of the town and its figures after the last run
static void AppendBarrage( std::string& text, const App& app )
{
	const Comparison& comparison = app.comparison;
	int storeys = 0;
	for ( int house = 0; house < TownRows * TownColumns; ++house )
	{
		storeys += TownHouseFloors( house );
	}
	int grenades = comparison.profiles[comparison.runCount - 1].impactCount;
	int houses = 0;
	for ( int shots = grenades; shots > 0 && houses < TownRows * TownColumns; ++houses )
	{
		shots -= 2 * TownHouseFloors( houses ) * DemolitionShotsPerRow;
	}
	Appendf( text,
			 "Beschuss der %s Haus für Haus wie beim Abriss, Wand für Wand von oben nach unten, aber nach festem Plan, zwölf "
			 "Granaten pro Sekunde, %d in %d Bildern pro Lauf auf %d Häuser, in jedem Lauf dieselben, Bruchstückgröße x%.2f, "
			 "Budget %d, höchstens %d Trümmer zugleich unterwegs, Physiktakt ",
			 s_sceneNames[comparison.town], grenades, Comparison::BarrageFrames, houses, app.fragmentScale, DemolitionBudget,
			 comparison.demolition.maxMoving );
	AppendStepRate( text, app );
	Appendf( text, ", 1/60 s pro Bild, erst ein Lauf mit %d Bildern zum Aufwärmen, der nicht zählt\n", Comparison::WarmupFrames );
	const nbStats& stats = comparison.stats;
	const nbFigureStats& figures = comparison.figures[comparison.runCount - 1];
	Appendf( text, "Am Ende: %d von %d Etagen eingestürzt, %d Bruchstücke, %d davon als Trümmer, %d Schutt\n",
			 stats.collapsedStoreyCount, storeys, stats.chunkCount, stats.dynamicBodyCount, stats.rubbleCount );
	Appendf( text, "Figuren: %d, am Ende stehen %d, liegen %d, stehen auf %d; umgeworfen %d, aufgestanden %d, abgebrochen %d\n",
			 figures.figureCount, figures.animatedCount, figures.ragdollCount, figures.gettingUpCount, figures.knockdownCount,
			 figures.getUpCount, figures.abortCount );
}

// The profile of the library over the counted runs with or without the joints in the packs, its stages per step over all
// their steps
static nbProfile SumJointProfiles( const Comparison& comparison, bool jointPacks )
{
	nbProfile sum = {};
	for ( int run = 1; run < comparison.runCount; ++run )
	{
		const nbProfile& profile = comparison.profiles[run];
		if ( comparison.runJointPacks[run] != jointPacks )
		{
			continue;
		}

		for ( int stage = 0; stage < nb_profileStageCount; ++stage )
		{
			sum.stages[stage] += profile.stages[stage] * (float)profile.stepCount;
		}
		sum.workerCount = profile.workerCount;
		sum.stepCount += profile.stepCount;
		sum.packStepCount += profile.packStepCount;
		sum.domainStepCount += profile.domainStepCount;
		sum.ragdollStepCount += profile.ragdollStepCount;
		sum.maxRagdollCount = b3MaxInt( sum.maxRagdollCount, profile.maxRagdollCount );
	}
	for ( int stage = 0; stage < nb_profileStageCount; ++stage )
	{
		sum.stages[stage] /= (float)b3MaxInt( sum.stepCount, 1 );
	}
	return sum;
}

// The share of the steps of a profile in percent
static float StepShare( const nbProfile& profile, int steps )
{
	return 100.0f * (float)steps / (float)b3MaxInt( profile.stepCount, 1 );
}

// The counted runs with or without the joints in the packs: their frames, then per step the step of Box3D, its solver and
// the figures in the update, and how often the solver took whole islands per thread and domains while ragdolls were awake
static void AppendJointResult( std::string& text, const ComparisonResult& result, const nbProfile& profile, bool jointPacks )
{
	Appendf( text,
			 "%s mit %d Threads: %.2f ms pro Bild, %.0f FPS, 1%% Low %.0f FPS; Simulation %.2f, Grafik %.2f, Warten %.2f ms\n",
			 jointPacks ? "Mit F8" : "Ohne F8", result.threads, result.frames.average,
			 1000.0f / b3MaxFloat( result.frames.average, 0.001f ), result.frames.lowFps, result.simulationTime,
			 result.graphicsTime, result.waitTime );
	Appendf( text,
			 "  pro Schritt: Box3D %.3f ms, Löser %.3f, darin Bedingungen %.3f, Figuren im Update %.3f ms; ganze Inseln pro "
			 "Thread in %.0f %%, Gebiete in %.0f %% der Schritte, Ragdolls wach nach %.0f %%, höchstens %d zugleich\n",
			 profile.stages[nb_profileStep], profile.stages[nb_profileSolve], profile.stages[nb_profileConstraints],
			 profile.stages[nb_profileFigures], StepShare( profile, profile.packStepCount ),
			 StepShare( profile, profile.domainStepCount ), StepShare( profile, profile.ragdollStepCount ),
			 profile.maxRagdollCount );
}

// With and without the joints of the ragdolls in the packs of islands, see b3WorldDef::enableJointPacks: what step F8 gains
// while figures lie in the rubble. Without it any awake ragdoll keeps the solver color by color and the large islands out
// of their domains, so the runs of each way end alike and those with and without in different worlds, under the same
// grenades, see RunBarrage.
static void FinishJointPacks( App& app )
{
	Comparison& comparison = app.comparison;
	ComparisonResult with = SumRuns( comparison, [&]( int run ) { return comparison.runJointPacks[run]; } );
	ComparisonResult without = SumRuns( comparison, [&]( int run ) { return comparison.runJointPacks[run] == false; } );
	nbProfile withProfile = SumJointProfiles( comparison, true );
	nbProfile withoutProfile = SumJointProfiles( comparison, false );

	b3Version version = b3GetVersion();
	std::string text;
	Appendf( text,
			 "Nebenan-Gelenke: %s mit und ohne Gelenke in den Paketen (F8), Physik parallel zum Zeichnen, %s-Build, Box3D "
			 "%d.%d.%d\n",
			 s_sceneNames[comparison.town], s_buildType, version.major, version.minor, version.revision );
	AppendMachine( text, app );
	AppendBarrage( text, app );
	AppendJointResult( text, with, withProfile, true );
	AppendJointResult( text, without, withoutProfile, false );

	const char* frameWay;
	const char* simulationWay;
	const char* stepWay;
	const char* solveWay;
	float frameGain = FrameGain( with, without, &frameWay );
	float simulationGain = Gain( with.simulationTime, without.simulationTime, &simulationWay );
	float stepGain = Gain( withProfile.stages[nb_profileStep], withoutProfile.stages[nb_profileStep], &stepWay );
	float solveGain = Gain( withProfile.stages[nb_profileSolve], withoutProfile.stages[nb_profileSolve], &solveWay );
	Appendf( text,
			 "Mit F8 sind die Bilder %.1f %% %s, die Simulation %.1f %% %s, der Box3D-Schritt %.1f %% %s, der Löser %.1f %% %s\n",
			 frameGain, frameWay, simulationGain, simulationWay, stepGain, stepWay, solveGain, solveWay );

	// The runs of each way against the first of that way, and the two ways against each other
	int first[2] = { -1, -1 };
	bool same[2] = { true, true };
	for ( int run = 1; run < comparison.runCount; ++run )
	{
		int way = comparison.runJointPacks[run] ? 1 : 0;
		first[way] = first[way] < 0 ? run : first[way];
		same[way] = same[way] && comparison.hashes[run] == comparison.hashes[first[way]];
	}
	bool across = first[0] > 0 && first[1] > 0 && comparison.hashes[first[0]] == comparison.hashes[first[1]];
	Appendf( text, "Die Welt endet mit F8 in beiden Läufen %s, ohne F8 %s, mit und ohne F8 %s\n",
			 same[1] ? "gleich" : "verschieden", same[0] ? "gleich" : "verschieden", across ? "gleich" : "verschieden" );

	for ( int run = 0; run < comparison.runCount; ++run )
	{
		FrameStats stats = GetFrameStats( comparison.frameTimes[run] );
		const nbProfile& profile = comparison.profiles[run];
		const nbFigureStats& figures = comparison.figures[run];
		std::string name;
		if ( run == 0 )
		{
			Appendf( name, "Aufwärmen" );
		}
		else
		{
			Appendf( name, "Lauf %d", run );
		}
		double frames = b3MaxFloat( (float)comparison.frames[run], 1.0f );
		Appendf(
			text,
			"  %s, %s F8: %d Bilder, %d Granaten, %.2f ms pro Bild, Simulation %.2f ms, längstes Bild %.1f ms; Box3D %.3f ms, "
			"Löser %.3f ms pro Schritt, ganze Inseln in %.0f %%, Gebiete in %.0f %% der Schritte; %d umgeworfen, %d "
			"aufgestanden\n",
			name.c_str(), comparison.runJointPacks[run] ? "mit" : "ohne", comparison.frames[run], profile.impactCount,
			stats.average, (float)( comparison.simulationTime[run] / frames ), stats.longest, profile.stages[nb_profileStep],
			profile.stages[nb_profileSolve], StepShare( profile, profile.packStepCount ),
			StepShare( profile, profile.domainStepCount ), figures.knockdownCount, figures.getUpCount );
	}

	char summary[160];
	snprintf( summary, sizeof( summary ),
			  "Simulation mit F8 %.2f ms, ohne %.2f ms pro Bild,\nmit F8 %.0f %% %s. In der Zwischenablage.", with.simulationTime,
			  without.simulationTime, simulationGain, simulationWay );
	PublishComparison( app, text, summary );
}

static void FinishComparison( App& app )
{
	Comparison& comparison = app.comparison;
	if ( comparison.kind == Comparison::Scaling )
	{
		FinishScaling( app );
		return;
	}
	if ( comparison.kind == Comparison::JointPacks )
	{
		FinishJointPacks( app );
		return;
	}
	if ( comparison.kind == Comparison::ThreadCounts )
	{
		FinishThreadCounts( app );
		return;
	}

	ComparisonResult parallel = SumComparison( comparison, true, 0 );
	ComparisonResult serial = SumComparison( comparison, false, 0 );
	const char* direction;
	float gain = FrameGain( parallel, serial, &direction );

	b3Version version = b3GetVersion();
	std::string text;
	Appendf( text, "Nebenan-Vergleich: Physik parallel zum Zeichnen gegen nacheinander, %s-Build, Box3D %d.%d.%d\n", s_buildType,
			 version.major, version.minor, version.revision );
	AppendMachine( text, app );
	AppendDemolition( text, app );
	AppendResult( text, parallel, true );
	AppendResult( text, serial, false );
	Appendf( text, "Parallel ist %.1f %% %s, die Welt endet in allen Läufen %s\n", gain, direction,
			 ComparisonRunsAgree( comparison ) ? "gleich" : "verschieden" );
	AppendRuns( text, comparison, false );

	char summary[160];
	snprintf( summary, sizeof( summary ),
			  "Parallel %.2f ms, nacheinander %.2f ms pro Bild,\nparallel %.0f %% %s. In der Zwischenablage.",
			  parallel.frames.average, serial.frames.average, gain, direction );
	PublishComparison( app, text, summary );
}

// The first frame of a run also waited for the town to load, it does not count
static void AdvanceComparison( App& app, float frameTime, float graphicsTime )
{
	Comparison& comparison = app.comparison;
	int run = comparison.run;
	if ( comparison.frame > 0 )
	{
		comparison.frameTimes[run].push_back( frameTime );
	}
	comparison.simulationTime[run] += app.simulationTime;
	comparison.graphicsTime[run] += graphicsTime;
	comparison.waitTime[run] += app.waitTime;
	comparison.longestSimulation[run] = b3MaxFloat( comparison.longestSimulation[run], app.simulationTime );
	comparison.longestWait[run] = b3MaxFloat( comparison.longestWait[run], app.waitTime );

	comparison.frame += 1;
	const Demolition& demolition = app.demolition;
	bool settled = demolition.doneFrame >= 0 && comparison.frame >= demolition.doneFrame + Comparison::SettleFrames;
	if ( comparison.kind == Comparison::JointPacks )
	{
		settled = comparison.frame >= Comparison::BarrageFrames;
	}
	if ( run == 0 ? comparison.frame < Comparison::WarmupFrames : settled == false && comparison.frame < Comparison::MaxRunFrames )
	{
		return;
	}

	// The worlds after the steps of the last frame
	FinishPhysics( app );
	ApplyPhysics( app );
	SyncChunks( app );
	comparison.hashes[run] = HashWorld( app );
	comparison.frames[run] = comparison.frame;
	comparison.stats = nbWorld_GetStats( app.destruction );
	comparison.profiles[run] = nbWorld_GetProfile( app.destruction );
	comparison.figures[run] = nbWorld_GetFigureStats( app.destruction );
	comparison.demolition = demolition;
	comparison.run += 1;
	if ( comparison.run < comparison.runCount )
	{
		BeginComparisonRun( app );
	}
	else
	{
		FinishComparison( app );
	}
}

//----------------------------------------------------------------------------------------------------------------------
// sokol callbacks

static void OnInit()
{
	App& app = *s_app;

	sg_desc desc = {};
	desc.environment = sglue_environment();
	desc.logger.func = slog_func;
	desc.buffer_pool_size = 1024;
	desc.view_pool_size = 1024;
	sg_setup( &desc );

	simgui_desc_t uiDesc = {};
	uiDesc.color_format = desc.environment.defaults.color_format;
	uiDesc.depth_format = desc.environment.defaults.depth_format;
	uiDesc.sample_count = desc.environment.defaults.sample_count;
	uiDesc.logger.func = slog_func;
	simgui_setup( &uiDesc );

	ImGuiStyle& style = ImGui::GetStyle();
	style.WindowRounding = 6.0f;
	style.FrameRounding = 4.0f;
	style.ScaleAllSizes( sapp_dpi_scale() );
	ImGui::GetIO().FontGlobalScale = sapp_dpi_scale();
	ImGui::GetIO().IniFilename = nullptr;

	app.renderer.Init();
	app.vsyncAvailable = DemoSetVsync( app.vsync );
	app.vsync = app.vsync || app.vsyncAvailable == false;
	app.refreshRate = DemoRefreshRate();
	app.unthrottled = DemoUnthrottled();

	// For the report, the threads come from nbGetRecommendedWorkerCount, see PreferredWorkers
	app.performanceCores = nbGetPerformanceCoreCount();
	app.cpuName = SystemCpuName();
	app.gpuName = SystemGpuName();

	app.camera.fovY = 60.0f * B3_PI / 180.0f;
	app.tools[ToolRifle] = { 0.35f, 1.2e5f, 9.0f, 0, 8.0f };
	app.tools[ToolGrenade] = { 1.3f, 3.0e5f, 12.0f, 0, 2.0f };
	app.tools[ToolCannon] = { 0.25f, 0.0f, 45.0f, 0, 3.0f };
	app.tools[ToolStick] = { 0.0f, 0.0f, 0.0f, 0, 1.0f };

	int scene = app.automation.scene >= 0 && app.automation.scene < SceneCount ? app.automation.scene : SceneWall;
	LoadScene( app, (SceneKind)scene );
	if ( app.automation.compare )
	{
		Comparison::Kind kind = app.automation.threadCounts ? Comparison::ThreadCounts : Comparison::ParallelAgainstSerial;
		kind = app.automation.scaling ? Comparison::Scaling : kind;
		app.comparison.kind = app.automation.jointPacks ? Comparison::JointPacks : kind;
		StartComparison( app );
	}
	app.frameTicks = b3GetTicks();
}

static void PrintAutomationReport( App& app )
{
	nbStats stats = nbWorld_GetStats( app.destruction );
	printf( "scene %d frame %d: chunks %d bonds %d debris %d rubble %d\n", (int)app.scene, app.frame, stats.chunkCount, stats.bondCount,
			stats.dynamicBodyCount, stats.rubbleCount );
	printf( "  physics %s, world hash %016llx\n", app.parallelPhysics ? "parallel" : "serial",
			(unsigned long long)HashWorld( app ) );
	if ( app.automation.demolition )
	{
		printf( "  demolition: %d grenades, %d of %d houses down, the last at frame %d, %d storeys collapsed, at most %d debris moving\n",
				app.demolition.shots, app.demolition.house, (int)app.townHouses.size(), app.demolition.doneFrame,
				stats.collapsedStoreyCount, app.demolition.maxMoving );
	}

	RenderStats rs = app.renderer.GetStats();
	printf( "  render: draw calls %d, vertices %d (%d of removed meshes), pages %d, slots %d\n", rs.drawCalls, rs.vertexCount,
			rs.deadVertexCount, rs.pageCount, rs.slotCount );

	// Per frame averages, 95th percentile and maximum
	struct Series
	{
		const char* name;
		const std::vector<float>* values;
		float scale;
	};
	Series series[] = {
		{ "frame ms", &app.automation.realFrameTimes, 1.0f },
		{ "simulation ms", &app.automation.simulationTimes, 1.0f },
		{ "cpu frame ms", &app.automation.frameTimes, 1.0f },
		{ "graphics ms", &app.automation.graphicsTimes, 1.0f },
		{ "wait ms", &app.automation.waitTimes, 1.0f },
		{ "upload ms", &app.automation.uploadTimes, 1.0f },
		{ "uploaded kB", &app.automation.uploadedBytes, 1.0f / 1024.0f },
		{ "triangles k", &app.automation.triangles, 1.0f / 1000.0f },
	};
	for ( const Series& entry : series )
	{
		std::vector<float> values = *entry.values;
		std::sort( values.begin(), values.end() );
		float total = 0.0f;
		for ( float v : values )
		{
			total += v;
		}
		size_t n = values.size();
		printf( "  %-14s avg %9.2f  p95 %9.2f  max %9.2f\n", entry.name, entry.scale * total / (float)b3MaxInt( (int)n, 1 ),
				n > 0 ? entry.scale * values[n * 95 / 100] : 0.0f, n > 0 ? entry.scale * values[n - 1] : 0.0f );
	}

	printf( "%s", BuildReport( app ).c_str() );
}

static void OnFrame()
{
	App& app = *s_app;
	float frameTime = b3GetMillisecondsAndReset( &app.frameTicks );
	app.fpsMeter.Add( frameTime );

	float dt = (float)sapp_frame_duration();
	dt = b3ClampFloat( dt, 0.0f, 0.1f );

	// Automated runs and the comparison advance the physics 1/60 s per frame, one step at 60 Hz, so they repeat exactly on
	// any machine and take the same time at every step rate
	if ( app.automation.frameLimit > 0 || app.comparison.active )
	{
		dt = 1.0f / 60.0f;
	}

	// With parallel physics the steps of the frame before ran while it was drawn, and this frame shows their result.
	// Without, the frame before took its steps and their poses itself.
	uint64_t cpuTicks = b3GetTicks();
	app.simulationTime = 0.0f;
	app.waitTime = 0.0f;
	uint64_t graphicsTicks = b3GetTicks();
	float graphicsTime = 0.0f;
	if ( app.parallelPhysics )
	{
		FinishPhysics( app );
		graphicsTicks = b3GetTicks();
		ApplyPhysics( app );
		graphicsTime = b3GetMilliseconds( graphicsTicks );
	}

	// The other mode of the player, from N, Y or the menu: the scene starts again, here where no step runs
	if ( app.switchPlayerMode )
	{
		app.switchPlayerMode = false;
		if ( app.scene == ScenePlayer )
		{
			app.playerNetwork = !app.playerNetwork;
			LoadScene( app, app.scene );
		}
	}

	// New colors for the figures from the menu, here where no step runs that could move their bodies
	if ( app.rebuildFigures )
	{
		app.rebuildFigures = false;
		RebuildFigureVisuals( app );
	}

	// During the comparison the camera stays, it decides what is drawn. The figure of the player takes the keys.
	if ( app.automation.look && app.scene == ScenePlayer )
	{
		app.camera.yaw = app.automation.lookYaw;
		app.camera.pitch = app.automation.lookPitch;
	}
	if ( app.automation.walk && app.scene == ScenePlayer )
	{
		app.automation.walkTime += dt;
		RunWalkScript( app, app.automation.walkTime );
	}
	if ( app.comparison.active == false && app.scene == ScenePlayer )
	{
		UpdatePlayer( app, dt );
	}
	else if ( app.comparison.active == false )
	{
		UpdateCamera( app, dt );
	}

	// The camera of the scene of the learned network goes along with its figure as far as the figure moved over the ground
	// since the frame before; the keys and the mouse move and turn it as anywhere else
	if ( app.comparison.active == false && app.scene == SceneTrack && app.figures.empty() == false )
	{
		b3Vec3 pelvis = b3ToVec3( b3Body_GetPosition( nbFigure_GetBody( app.figures[0].id, nb_humanoidPelvis ) ) );
		if ( app.trackFollow )
		{
			app.camera.position.x += pelvis.x - app.trackPelvis.x;
			app.camera.position.z += pelvis.z - app.trackPelvis.z;
		}
		app.trackPelvis = pelvis;
		app.trackFollow = true;
	}

	// Automatic fire while the button is held. The worlds change in the same order as without parallel physics: the
	// impacts of a frame come after the steps of the frame before and before its own.
	uint64_t impactTicks = b3GetTicks();
	app.fireCooldown -= dt;
	bool uiWantsMouse = ImGui::GetIO().WantCaptureMouse && app.mouseLook == false;
	// The left button shoots, also with a figure of the player, whose kick is K; until 14 December 2026 the key F shot
	// there and the left button kicked
	bool shoots = app.mouseDown;
	if ( shoots && uiWantsMouse == false && app.fireCooldown <= 0.0f && app.comparison.active == false && app.tool != ToolStick )
	{
		float x = app.mouseLook ? 0.5f * sapp_widthf() : app.mouseX;
		float y = app.mouseLook ? 0.5f * sapp_heightf() : app.mouseY;
		Fire( app, x, y );
		app.fireCooldown = 1.0f / app.tools[app.tool].rate;
	}
	if ( app.automation.stick )
	{
		app.automation.stickTime += dt;
		RunStickScript( app, app.automation.stickTime );
	}
	UpdateStick( app, dt, uiWantsMouse );

	// A comparison takes the town down by the frames of each of its runs, also with --demolition, else its runs would end
	// at different frames in different worlds. The one with and without the joints in the packs fires at a fixed pace, see
	// RunBarrage.
	if ( app.automation.script )
	{
		RunScript( app, app.frame );
	}
	else if ( app.comparison.active && app.comparison.kind == Comparison::JointPacks )
	{
		RunBarrage( app, app.comparison.frame );
	}
	else if ( app.comparison.active )
	{
		RunDemolition( app, app.comparison.frame );
	}
	else if ( app.automation.demolition )
	{
		RunDemolition( app, app.frame );
	}
	float impactTime = b3GetMilliseconds( impactTicks );

	if ( app.parallelPhysics )
	{
		graphicsTicks = b3GetTicks();
		SyncChunks( app );
		TakeWorldView( app );
		graphicsTime += b3GetMilliseconds( graphicsTicks );
		StartPhysics( app, dt );
	}
	else
	{
		StartPhysics( app, dt );
		FinishPhysics( app );
		graphicsTicks = b3GetTicks();
		ApplyPhysics( app );
		SyncChunks( app );
		TakeWorldView( app );
		graphicsTime += b3GetMilliseconds( graphicsTicks );
	}

	graphicsTicks = b3GetTicks();
	int width = sapp_width();
	int height = sapp_height();

	simgui_frame_desc_t frameDesc = {};
	frameDesc.width = width;
	frameDesc.height = height;
	frameDesc.delta_time = sapp_frame_duration();
	frameDesc.dpi_scale = sapp_dpi_scale();
	simgui_new_frame( &frameDesc );
	if ( app.showUi )
	{
		DrawUi( app );
	}
	DrawOverlay( app );

	app.renderer.Render( app.camera, width, height );
	simgui_render();
	sg_end_pass();
	sg_commit();
	graphicsTime += b3GetMilliseconds( graphicsTicks );

	int slot = app.historyNext;
	app.historyFrame[slot] = frameTime;
	app.historyImpacts[slot] = impactTime;
	app.historySimulation[slot] = app.simulationTime;
	app.historyGraphics[slot] = graphicsTime;
	app.historyWait[slot] = app.waitTime;
	app.historyNext = ( slot + 1 ) % App::HistorySize;
	app.historyCount = b3MinInt( app.historyCount + 1, App::HistorySize );

	if ( app.automation.frameLimit > 0 )
	{
		RenderStats rs = app.renderer.GetStats();
		app.automation.realFrameTimes.push_back( frameTime );
		app.automation.simulationTimes.push_back( app.simulationTime );
		app.automation.frameTimes.push_back( b3GetMilliseconds( cpuTicks ) );
		app.automation.graphicsTimes.push_back( graphicsTime );
		app.automation.waitTimes.push_back( app.waitTime );
		app.automation.uploadTimes.push_back( rs.uploadTime );
		app.automation.uploadedBytes.push_back( (float)rs.uploadedBytes );
		app.automation.triangles.push_back( (float)rs.triangleCount );
	}

	if ( app.comparison.requested )
	{
		app.comparison.requested = false;
		StartComparison( app );
	}
	else if ( app.comparison.active )
	{
		AdvanceComparison( app, frameTime, graphicsTime );
	}

	app.frame += 1;
	if ( app.automation.frameLimit > 0 && app.frame == app.automation.frameLimit )
	{
		// The report counts the worlds after the steps of the last frame
		FinishPhysics( app );
		ApplyPhysics( app );
		SyncChunks( app );
		TakeWorldView( app );
		PrintAutomationReport( app );
		if ( app.automation.screenshotPath != nullptr )
		{
			DemoSaveScreenshot( app.automation.screenshotPath, width, height );
		}
		sapp_request_quit();
	}
}

static void OnEvent( const sapp_event* event )
{
	App& app = *s_app;
	simgui_handle_event( event );
	ImGuiIO& io = ImGui::GetIO();

	switch ( event->type )
	{
		case SAPP_EVENTTYPE_KEY_DOWN:
			if ( (int)event->key_code < SAPP_MAX_KEYCODES )
			{
				app.keys[event->key_code] = true;
			}
			if ( io.WantCaptureKeyboard )
			{
				break;
			}

			// During the comparison only the menu goes on and off
			if ( app.comparison.active && event->key_code != SAPP_KEYCODE_F1 )
			{
				break;
			}
			if ( event->key_code == SAPP_KEYCODE_1 || event->key_code == SAPP_KEYCODE_2 || event->key_code == SAPP_KEYCODE_3 ||
				 event->key_code == SAPP_KEYCODE_4 )
			{
				app.tool = (Tool)( event->key_code - SAPP_KEYCODE_1 );

				// With the stick the mouse looks around and swings it at once, without a button held
				if ( app.tool == ToolStick && app.mouseLook == false )
				{
					SetMouseLook( app, true );
				}
			}
			else if ( event->key_code == SAPP_KEYCODE_R )
			{
				LoadScene( app, app.scene );
			}
			else if ( event->key_code == SAPP_KEYCODE_P )
			{
				app.paused = !app.paused;
			}
			else if ( event->key_code == SAPP_KEYCODE_N )
			{
				// The player goes over from the network to the computed gait or back, see playerNetwork
				app.switchPlayerMode = true;
			}
			else if ( event->key_code == SAPP_KEYCODE_K )
			{
				// The figure of the player kicks, as the button "Tritt" does
				app.playerKickAsked = true;
			}
			else if ( event->key_code == SAPP_KEYCODE_C )
			{
				nbWorld_ClearDebris( app.destruction );
			}
			else if ( event->key_code == SAPP_KEYCODE_F1 )
			{
				app.showUi = !app.showUi;
			}
			else if ( event->key_code == SAPP_KEYCODE_V && app.vsyncAvailable )
			{
				app.vsync = !app.vsync;
				DemoSetVsync( app.vsync );
			}
			else if ( event->key_code == SAPP_KEYCODE_ESCAPE && app.mouseLook )
			{
				SetMouseLook( app, false );
			}
			break;

		case SAPP_EVENTTYPE_KEY_UP:
			if ( (int)event->key_code < SAPP_MAX_KEYCODES )
			{
				app.keys[event->key_code] = false;
			}
			break;

		case SAPP_EVENTTYPE_MOUSE_DOWN:
			if ( event->mouse_button == SAPP_MOUSEBUTTON_LEFT )
			{
				if ( io.WantCaptureMouse == false || app.mouseLook )
				{
					app.mouseDown = true;
					app.fireCooldown = 0.0f;
				}
			}
			else if ( event->mouse_button == SAPP_MOUSEBUTTON_RIGHT && ( io.WantCaptureMouse == false || app.mouseLook ) )
			{
				SetMouseLook( app, app.mouseLook == false );
			}
			break;

		case SAPP_EVENTTYPE_MOUSE_UP:
			if ( event->mouse_button == SAPP_MOUSEBUTTON_LEFT )
			{
				app.mouseDown = false;
			}
			break;

		case SAPP_EVENTTYPE_MOUSE_MOVE:
			// Looking around, the mouse turns the eye, and the stick in the hands turns along, see StickTarget
			if ( app.mouseLook )
			{
				if ( app.comparison.active == false )
				{
					// Behind the figure of the player the camera stays above the ground
					float low = app.scene == ScenePlayer ? -1.2f : -1.5f;
					float high = app.scene == ScenePlayer ? 0.5f : 1.5f;
					app.camera.yaw += LookPerPixel * event->mouse_dx;
					app.camera.pitch = b3ClampFloat( app.camera.pitch - LookPerPixel * event->mouse_dy, low, high );
				}
			}
			else
			{
				app.mouseX = event->mouse_x;
				app.mouseY = event->mouse_y;
			}
			break;

		case SAPP_EVENTTYPE_MOUSE_SCROLL:
			if ( ( io.WantCaptureMouse == false || app.mouseLook ) && app.comparison.active == false && app.tool == ToolStick )
			{
				app.stick.handDistance = b3ClampFloat( app.stick.handDistance + 0.05f * event->scroll_y, 0.1f, 1.0f );
			}
			else if ( io.WantCaptureMouse == false && app.comparison.active == false )
			{
				app.camera.position = b3MulAdd( app.camera.position, 0.5f * event->scroll_y, app.camera.Forward() );
			}
			break;

		// A minimized window would otherwise draw as fast as it can
		case SAPP_EVENTTYPE_ICONIFIED:
			if ( app.vsyncAvailable )
			{
				DemoSetVsync( true );
			}
			break;

		case SAPP_EVENTTYPE_RESTORED:
			if ( app.vsyncAvailable )
			{
				DemoSetVsync( app.vsync );
			}
			break;

		default:
			break;
	}
}

static void OnCleanup()
{
	App& app = *s_app;
	DestroyScene( app );

	app.renderer.Shutdown();
	simgui_shutdown();
	sg_shutdown();
}

int main( int argc, char** argv )
{
	static App app;
	s_app = &app;

	// The files of the learned network lie in the folder protomotions next to the demo, see BuildTrackScene
	std::string exe = argc > 0 ? argv[0] : "";
	size_t slash = exe.find_last_of( "/\\" );
	app.trackFolder = ( slash == std::string::npos ? std::string() : exe.substr( 0, slash + 1 ) ) + "protomotions/";
	app.bankFolder = ( slash == std::string::npos ? std::string() : exe.substr( 0, slash + 1 ) ) + "banks/";
	std::string bankAsked;

	for ( int i = 1; i < argc; ++i )
	{
		if ( strcmp( argv[i], "--track" ) == 0 && i + 1 < argc )
		{
			// The folder of tracker.bin and motion.bin for the scene of the learned network instead
			app.trackFolder = std::string( argv[++i] ) + "/";
			continue;
		}
		if ( strcmp( argv[i], "--frames" ) == 0 && i + 1 < argc )
		{
			app.automation.frameLimit = atoi( argv[++i] );
		}
		else if ( strcmp( argv[i], "--screenshot" ) == 0 && i + 1 < argc )
		{
			app.automation.screenshotPath = argv[++i];
		}
		else if ( strcmp( argv[i], "--stick" ) == 0 )
		{
			// The stick swings left of the middle, where the menu would hide it; F1 shows the menu
			app.automation.stick = true;
			app.showUi = false;
		}
		else if ( strcmp( argv[i], "--script" ) == 0 )
		{
			app.automation.script = true;
		}
		else if ( strcmp( argv[i], "--walk-side" ) == 0 )
		{
			// As --walk, seen from the right of the figure
			app.automation.walk = true;
			app.automation.walkSide = true;
			app.showUi = false;
		}
		else if ( strcmp( argv[i], "--walk" ) == 0 )
		{
			// The figure of the player walks its course by itself, seen without the menu; F1 shows it
			app.automation.walk = true;
			app.showUi = false;
		}
		else if ( strcmp( argv[i], "--look" ) == 0 && i + 2 < argc )
		{
			// The figure of the player seen from an angle around it in degrees, 0 from behind and 180 from the front, and
			// from a distance in meters, without the menu: for pictures of the figure
			app.automation.look = true;
			app.automation.lookYaw = (float)atof( argv[++i] ) * B3_PI / 180.0f;
			app.automation.lookDistance = (float)atof( argv[++i] );
			app.showUi = false;
		}
		else if ( strcmp( argv[i], "--look-down" ) == 0 && i + 1 < argc )
		{
			// With --look: the camera looks down on the figure by this many degrees, as the camera of the player does
			app.automation.lookPitch = -(float)atof( argv[++i] ) * B3_PI / 180.0f;
		}
		else if ( strcmp( argv[i], "--shapes" ) == 0 )
		{
			// The mannequin from the shapes of the physics instead of the model, as the menu does with "Modell" off
			app.figureModel = false;
		}
		else if ( strcmp( argv[i], "--human" ) == 0 )
		{
			// The figures drawn as people, as the menu does with "Als Mensch"
			app.figureHuman = true;
		}
		else if ( strcmp( argv[i], "--faces-camera" ) == 0 )
		{
			// The figure of the player faces where the camera looks, as the menu does with "Blick zur Kamera": with
			// --walk-side it walks its course to its right
			app.playerFacesCamera = true;
		}
		else if ( strcmp( argv[i], "--gait-clips" ) == 0 || strcmp( argv[i], "--clip-arms" ) == 0 )
		{
			// The figure of the player walks after clips of the gait of the library, with --clip-arms the upper arms
			// held forward in them, as the menu does with "Gang nach Clips" without "Aufnahmen" and "Arme im Clip vorn"
			app.playerGaitClips = true;
			app.playerRecordedGait = false;
			app.playerStyleWalk = false;
			app.playerClipArms = strcmp( argv[i], "--clip-arms" ) == 0;
		}
		else if ( strcmp( argv[i], "--library-gait" ) == 0 )
		{
			// The figure of the player walks and runs as the gait of the library moves it, without clips
			app.playerGaitClips = false;
		}
		else if ( strcmp( argv[i], "--banks" ) == 0 && i + 1 < argc )
		{
			// The folder of the banks the player can walk after
			app.bankFolder = std::string( argv[++i] ) + "/";
		}
		else if ( strcmp( argv[i], "--bank" ) == 0 && i + 1 < argc )
		{
			// The bank the player walks after from the start, by its name without the ending
			bankAsked = argv[++i];
		}
		else if ( strcmp( argv[i], "--network" ) == 0 )
		{
			// The network of tracker.bin drives the figure of the player, as the menu does with "Netz führt"
			app.playerNetwork = true;
		}
		else if ( strcmp( argv[i], "--kick" ) == 0 )
		{
			// The figure of the player kicks as the demo starts, as the button "Tritt" does
			app.playerKickAsked = true;
		}
		else if ( strcmp( argv[i], "--fight-stance" ) == 0 || strcmp( argv[i], "--no-fight-stance" ) == 0 ||
				  strcmp( argv[i], "--aggro-stance" ) == 0 )
		{
			// The figure of the player stands in the stance of a fighter, in that of the library or in the aggressive
			// one, as the menu does with "Stand"
			bool aggro = strcmp( argv[i], "--aggro-stance" ) == 0;
			app.playerStance = strcmp( argv[i], "--fight-stance" ) == 0 ? 1 : aggro ? 2 : 0;
		}
		else if ( strcmp( argv[i], "--normal-walk" ) == 0 )
		{
			// The figure of the player walks after the clip of normal_walk.h, as the menu does with "Normaler Gang"
			app.playerGaitClips = true;
			app.playerRecordedGait = false;
			app.playerStyleWalk = false;
			app.playerNormalWalk = true;
		}
		else if ( strcmp( argv[i], "--scene" ) == 0 && i + 1 < argc )
		{
			app.automation.scene = atoi( argv[++i] );
		}
		else if ( strcmp( argv[i], "--msaa" ) == 0 && i + 1 < argc )
		{
			app.automation.msaa = b3ClampInt( atoi( argv[++i] ), 1, 8 );
		}
		else if ( strcmp( argv[i], "--highdpi" ) == 0 )
		{
			app.automation.highDpi = true;
		}
		else if ( strcmp( argv[i], "--vsync" ) == 0 )
		{
			app.vsync = true;
		}
		else if ( strcmp( argv[i], "--fragment-scale" ) == 0 && i + 1 < argc )
		{
			app.fragmentScale = b3ClampFloat( (float)atof( argv[++i] ), 0.25f, 8.0f );
		}
		else if ( strcmp( argv[i], "--threads" ) == 0 && i + 1 < argc )
		{
			app.automation.threads = b3ClampInt( atoi( argv[++i] ), 1, 8 );
		}
		else if ( strcmp( argv[i], "--serial-physics" ) == 0 )
		{
			app.parallelPhysics = false;
		}
		else if ( strcmp( argv[i], "--step-rate" ) == 0 && i + 1 < argc )
		{
			app.stepRate = (float)atof( argv[++i] );
		}
		else if ( strcmp( argv[i], "--compare" ) == 0 )
		{
			app.automation.compare = true;
		}
		else if ( strcmp( argv[i], "--compare-threads" ) == 0 )
		{
			app.automation.compare = true;
			app.automation.threadCounts = true;
		}
		else if ( strcmp( argv[i], "--scaling" ) == 0 )
		{
			app.automation.compare = true;
			app.automation.scaling = true;
		}
		else if ( strcmp( argv[i], "--compare-joints" ) == 0 )
		{
			app.automation.compare = true;
			app.automation.jointPacks = true;
		}
		else if ( strcmp( argv[i], "--demolition" ) == 0 )
		{
			app.automation.demolition = true;
			app.automation.scene = SceneTown;
			app.maxDebrisBodies = DemolitionBudget;
		}
	}

	FindBanks( app );
	for ( int i = 0; i < (int)app.bankNames.size(); ++i )
	{
		if ( app.bankNames[i] == bankAsked )
		{
			app.playerBank = i;
		}
	}

	sapp_desc desc = {};
	desc.init_cb = OnInit;
	desc.frame_cb = OnFrame;
	desc.event_cb = OnEvent;
	desc.cleanup_cb = OnCleanup;
	desc.width = 1600;
	desc.height = 900;
	desc.sample_count = app.automation.msaa;
	desc.high_dpi = app.automation.highDpi;
	// The reports of the measurements go to the clipboard, the scaling with the stages of the team takes more than 8 KB
	desc.enable_clipboard = true;
	desc.clipboard_size = 32768;
	desc.window_title = "Nebenan - polygonale Zerstörung mit Box3D";
	desc.gl.major_version = 4;
	desc.gl.minor_version = 3;
	desc.logger.func = slog_func;
	sapp_run( &desc );
	return 0;
}

// match_check.c: a steered humanoid that walks after a bank of motions against one that walks with the gait of the
// library, F101 in the roadmap, round 257, without a network and without IK:
//   nebenan_match_check [--track TRACKER] [--bank FILE] [--toggle ON OFF] [--push ACROSS UP SPIN [SOONEST LATEST]]
//                       program [walk [run]]
//   nebenan_match_check [--track TRACKER] [--bank FILE] [--toggle ON OFF] [--push ...] random COUNT SECONDS [SEED]
//   with --corrections FOLLOW REACH after --bank (and --getup) the corrections behind the network on (1) or off (0),
//   see nbFigure_SetTrackCorrections; both on without
//   nebenan_match_check [--track TRACKER] [--bank FILE] [--toggle ON OFF] [--push ...] pad COUNT SECONDS [SEED]
//   nebenan_match_check [--track TRACKER] [--bank FILE] cost FIGURES SECONDS [SEED [THREADS]]
//   nebenan_match_check --bank FILE raw
//   nebenan_match_check --bank FILE corpus DIR COUNT SECONDS [SEED [hard|pad]]
//   nebenan_match_check --bank FILE --getup FILE getup DIR COUNT [SEED]
//   nebenan_match_check --track TRACKER --bank FILE --getup FILE getup COUNT [SEED]
// The first steers the figure through the program of nebenan_gait_check, stand, walk, run, stop, walk backward, rest,
// to the side, pause, a bend and an end, at the speeds given, by default 0.8 m/s walking and 1.4 running. The second
// steers it COUNT times SECONDS long at random, the same for the same SEED: it stands, turns on the spot, walks and
// runs where it faces, and goes to the side, backward and at a slant with its heading held, from 0.3 up to 2.5 m/s,
// for 1.5 to 5 s each. With pad it is steered as a player with a gamepad steers a figure, see PadPart. Without --bank
// the figure walks with the gait of the library.
// For every part, and for all of it: how long the figure took to go 80 percent as fast as it was steered and to face
// within 15 degrees of where it was steered, how far its speed was off and its way across where it was steered over
// the second half of the part, how fast a foot that stands slid over the ground (see nbFigure_GetFeetDown, median and
// 95th percentile), the share of updates in which a joint lay more than 5 degrees past its limits (nbFigure_CheckPose),
// the hardest jolt of the pelvis (how fast its velocity changed between updates, m/s squared) and how often the figure
// went over to another frame. For all parts of a run together, F103 F3: how soon the figure answered its steering,
// when the velocity of its pelvis first came a quarter of the way to the one steered, see ANSWER_SHARE, and when it
// first went over to another frame of its bank, in the mean, median and 95th percentile over the parts. It runs the
// program again and with four threads: every bone has to end where it ended, to the bit.
// The sixth, for training 9 (E11 R3 in the roadmap): COUNT falls of the figure, each after it walked or ran 1 to 3 s in
// a direction and at a speed at random and knocked down, in three of four with a hit from a direction at random on a
// bone at random as it goes down, and how it gets up after the bank of --getup, see nbFigure_SetGetUp, without a
// network: from the pose it lies in, which the ragdoll of the library took, fading into the frame of the bank nearest
// it, the motion of that frame through to its end, and a second of standing after the bank of --bank. That animation is
// what a network follows in a game after a fall; recorded as DIR/library_getup_000.bin and on, as the fifth records,
// from the update it begins to get up. A fall that wakes up standing, or gets up with the clips of the library, is not
// written. The seventh lets the network get up after COUNT such falls, the same for the same SEED and every network:
// how often it stood for a second at the first try and within 20 s, how long the tries it lost went on, and how often
// it fell again within 2 s. The third steers FIGURES figures at random for SECONDS and tells how long a step of the
// world takes, in the mean and the slowest step in a hundred, with --track all of them driven by the network, on
// THREADS threads, one by default, and a hash of where the bones of all figures ended: the same with any number of
// threads, F103 E5. The fourth tells how fast a foot that stands slides in the recordings of the bank themselves, the
// measure for the figure. The fifth, for training 5 (F101 R6): COUNT motions of SECONDS each, steered at random as in
// the second, the same for the same SEED, recorded as DIR/library_bank_000.bin and on in the format of
// nebenan_gait_check --corpus (NBMOTION): every
// bone at every step of 1/60 s, its place, rotation, the velocity of its origin and its angular velocity. With hard,
// for training 6, the parts last 0.6 to 2.5 s and come where the figure fell after the banks: a turn of 120 to 180
// degrees while running in three of ten, one of 60 to 120 in one of ten, a short stand to start from in two, a walk or
// run in any direction in two and the side or back with the heading held in two. With pad, for training 7, as a player
// with a gamepad steers it, the parts of the second form pad. With --track the network of the file export_tracker.py
// writes drives the bones of the figure toward its animation, see nbFigure_TrackAnimation, F101 R4: it tells how often
// the network lost the bones and the figure fell, and how far the bones were from where the decision before sent them;
// a fallen figure gets up and is tracked again. With --track and --push the figure gets a push every SOONEST to LATEST
// seconds, by default 2 to 5, while the network drives it, as a training gives them (training 6, mimic_match6.py: 0.3
// 0.1 0.3; training 7, mimic_match7.py: 0.5 0.1 0.5 1.5 4): the whole figure gets a velocity of up to ACROSS m/s along
// each axis over the ground and up to UP m/s up or down, and turns about its root at up to SPIN rad/s about each axis,
// the same as nbsim_push gives it in training. It tells how many pushes landed and how often the figure fell within 2 s
// of one. The pushes are the same for the same SEED, and the same for every run of the program. With --bank, round 263
// (R5): how fast a foot the animation has down slid in the 0.25 s after the figure went over to another frame of its
// bank and elsewhere; with --track also how fast a foot slipped over the ground at the points it pressed on it with in
// Box3D, whatever the animation has, the slide the eye sees, without the way of a foot that rolls over its toes. With
// --track and --toggle, F103 E4, the figure follows its animation with the network for ON seconds, is then asked every
// update to go back to its animation, see nbFigure_StopTracking, stays animated for OFF seconds and is taken by the
// network again. It tells how often it went back, how long it was asked before it was calm (median and 95th
// percentile), how often it fell within 2 s of the network taking it, and of the network taking it while its pelvis
// went faster than 1.5 m/s, how soon after it at the soonest (-1 without a fall), the share of updates it was animated,
// and the jolts, see ToggleWatch: the largest change of the velocity of a bone between two updates, in m/s squared, the
// most of it in the 40 updates after it went back, after the network took it, and in windows as long elsewhere, as
// median, 95th percentile and most of the windows, for all bones and for the pelvis; and how fast a standing foot slid
// in the windows after it went back.
#define _CRT_SECURE_NO_WARNINGS
#include "nebenan/nebenan.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BONES nb_humanoidBoneCount
#define BODY 13
#define RATE 60
#define PI 3.14159265f
#define MOST_UPDATES 200000

// R5: the slides of a standing foot apart for the SWITCH_WINDOW updates after the figure went over to another frame of
// its bank, where the fade carries a foot to where the new frame has it, and elsewhere
#define SWITCH_WINDOW 15
static float* switchSlides;
static float* otherSlides;
static int switchSlideCount, otherSlideCount, sinceSwitch, switchesSeen;
// With --track the same for a foot that presses on the ground in Box3D, whatever the animation has: how fast it slips
// over the ground where it presses, the slide the eye sees, without the way a foot that rolls over its toes goes
static float* switchTouch;
static float* otherTouch;
static int switchTouchCount, otherTouchCount;

// How fast a foot slips over the ground of the scene at the points it pressed on it with in the last step, the mean
// over those points of the velocity along the ground; -1 where it presses nowhere
static float SlipOnGround( b3BodyId foot, b3BodyId ground )
{
	b3ContactData contacts[16];
	int count = b3Body_GetContactData( foot, contacts, 16 );
	float sum = 0.0f;
	int points = 0;
	for ( int c = 0; c < count; ++c )
	{
		b3BodyId a = b3Shape_GetBody( contacts[c].shapeIdA ), b = b3Shape_GetBody( contacts[c].shapeIdB );
		bool footIsA = B3_ID_EQUALS( a, foot );
		if ( ( footIsA ? B3_ID_EQUALS( b, ground ) : B3_ID_EQUALS( a, ground ) ) == false )
		{
			continue;
		}
		b3Pos center = b3Body_GetWorldCenter( foot );
		for ( int m = 0; m < contacts[c].manifoldCount; ++m )
		{
			const b3Manifold* manifold = contacts[c].manifolds + m;
			for ( int k = 0; k < manifold->pointCount; ++k )
			{
				const b3ManifoldPoint* point = manifold->points + k;
				if ( point->totalNormalImpulse <= 0.0f )
				{
					continue;
				}
				b3Pos at = b3OffsetPos( center, footIsA ? point->anchorA : point->anchorB );
				b3Vec3 v = b3Body_GetWorldPointVelocity( foot, at );
				v = b3MulSub( v, b3Dot( v, manifold->normal ), manifold->normal );
				sum += b3Length( v );
				points += 1;
			}
		}
	}
	return points > 0 ? sum / (float)points : -1.0f;
}

typedef struct Part
{
	const char* name;
	float seconds;
	b3Vec3 velocity;
	float heading;
	bool faceVelocity;
	float turn;
} Part;

static Part program[] = {
	{ "stand", 3.0f, { 0.0f, 0.0f, 0.0f }, 0.0f, true, 0.0f },		{ "walk", 8.0f, { 0.0f, 0.0f, 1.0f }, 0.0f, true, 0.0f },
	{ "run", 6.0f, { 0.0f, 0.0f, 1.0f }, 0.0f, true, 0.0f },		{ "stop", 3.0f, { 0.0f, 0.0f, 0.0f }, 0.0f, true, 0.0f },
	{ "back", 6.0f, { 0.0f, 0.0f, -0.75f }, 0.0f, false, 0.0f },	{ "rest", 2.0f, { 0.0f, 0.0f, 0.0f }, 0.0f, false, 0.0f },
	{ "side", 6.0f, { 0.65f, 0.0f, 0.0f }, 0.0f, false, 0.0f },		{ "pause", 2.0f, { 0.0f, 0.0f, 0.0f }, 0.0f, false, 0.0f },
	{ "bend", 6.0f, { 0.0f, 0.0f, 1.0f }, 0.0f, true, 1.5707963f }, { "end", 3.0f, { 0.0f, 0.0f, 0.0f }, 0.0f, true, 0.0f },
};
#define PROGRAM_COUNT ( (int)( sizeof( program ) / sizeof( program[0] ) ) )

static nbMotionBank* bank = NULL;
static nbMotionBank* getUpBank = NULL;

// With --track the network that drives the bones toward the animation, see nbFigure_TrackAnimation
static nbTracker* tracker = NULL;

// With --push: how hard, and the pushes of one run, drawn anew from the same seed for every run
#define PUSH_FELL 2.0f
static bool pushing = false;
// --corrections FOLLOW REACH: the corrections behind the network on (1) or off (0), see nbFigure_SetTrackCorrections
static bool followOn = true, reachOn = true;
static float pushAcross = 0.0f, pushUp = 0.0f, pushSpin = 0.0f, pushSoonest = 2.0f, pushLatest = 5.0f;
static uint32_t pushSeed = 1u, pushState;
static float pushClock, pushNext, pushedAt;

typedef struct Scene
{
	b3WorldId physics;
	nbWorldId world;
	nbFigureId figures[64];
	int count;
	nbBoneDef bones[BONES];
	nbRigDef rig;
	nbTaskSystem* pool;
	b3BodyId ground;
} Scene;

static int CreateScene( Scene* s, int count, int threads )
{
	b3WorldDef worldDef = b3DefaultWorldDef();
	worldDef.enableSleep = false;
	s->pool = NULL;
	if ( threads > 1 )
	{
		s->pool = nbCreateTaskSystem( threads - 1 );
		worldDef.workerCount = (uint32_t)threads;
		worldDef.enqueueTask = nbEnqueueTask;
		worldDef.finishTask = nbFinishTask;
		worldDef.userTaskContext = s->pool;
	}
	s->physics = b3CreateWorld( &worldDef );
	b3BodyDef bodyDef = b3DefaultBodyDef();
	bodyDef.position = b3ToPos( ( b3Vec3 ){ 0.0f, -1.0f, 0.0f } );
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	shapeDef.baseMaterial.friction = 1.0f;
	b3BoxHull box = b3MakeBoxHull( 4000.0f, 1.0f, 4000.0f );
	s->ground = b3CreateBody( s->physics, &bodyDef );
	b3CreateHullShape( s->ground, &shapeDef, &box.base );
	nbWorldDef def = nbDefaultWorldDef();
	def.physicsWorld = s->physics;
	def.workerCount = threads;
	def.taskSystem = s->pool;
	def.asyncStep = false;
	s->world = nbCreateWorld( &def );

	float stand = nbMakeHumanoidBones( 1.8f, 74.0f, s->bones, BONES );
	s->rig = nbDefaultRigDef();
	s->rig.bones = s->bones;
	s->rig.boneCount = BONES;
	s->count = count;
	for ( int i = 0; i < count; ++i )
	{
		nbFigureDef figureDef = nbDefaultFigureDef();
		figureDef.rig = &s->rig;
		figureDef.standHeight = stand;
		figureDef.steered = true;
		figureDef.position = b3ToPos( ( b3Vec3 ){ 6.0f * (float)( i % 8 ), 0.0f, 6.0f * (float)( i / 8 ) } );
		s->figures[i] = nbCreateFigure( s->world, &figureDef );
		nbFigure_SetTrackCorrections( s->figures[i], followOn, reachOn );
		if ( nbFigure_IsValid( s->figures[i] ) == false )
		{
			return 0;
		}
		if ( bank != NULL )
		{
			nbFigure_SetMotionBank( s->figures[i], bank );
		}
		if ( tracker != NULL && nbFigure_TrackAnimation( s->figures[i], tracker ) == false )
		{
			return 0;
		}
	}
	return 1;
}

static void DestroyScene( Scene* s )
{
	nbDestroyWorld( s->world );
	b3DestroyWorld( s->physics );
	if ( s->pool != NULL )
	{
		nbDestroyTaskSystem( s->pool );
	}
}

typedef struct Watch
{
	int updates;
	int past;
	float jolt;
	float reached;
	float faced;
	float wentOver;
	float answered;
	float speedOff;
	float acrossOff;
	int steady;
	float* slides;
	int slideCount;
	int fell;

	// With --track: how often the network lost the bones and the figure fell, how far the bones were from where the
	// decision before sent them, in the mean and at most, over the updates it tracked
	int falls;
	float error;
	float worst;
	int tracked;

	// With --push: the pushes that landed, and the falls within PUSH_FELL seconds of one
	int pushes;
	int pushFalls;
	// How often the animation caught the body, see nbFigureInfo::matchCatches
	int catches;
} Watch;

static int CompareFloats( const void* a, const void* b )
{
	float x = *(const float*)a, y = *(const float*)b;
	return x < y ? -1 : x > y;
}

static float Percentile( float* values, int count, float share )
{
	if ( count == 0 )
	{
		return 0.0f;
	}
	qsort( values, (size_t)count, sizeof( float ), CompareFloats );
	return values[b3MinInt( (int)( share * (float)count ), count - 1 )];
}

static float Heading( nbFigureId figure )
{
	b3Quat q = b3Body_GetRotation( nbFigure_GetBody( figure, 0 ) );
	b3Vec3 z = b3RotateVector( q, (b3Vec3){ 0.0f, 0.0f, 1.0f } );
	return atan2f( z.x, z.z );
}

static b3Vec3 FootCenter( Scene* s, nbFigureId figure, int foot )
{
	b3WorldTransform t = b3Body_GetTransform( nbFigure_GetBody( figure, foot ) );
	b3Pos p = b3TransformWorldPoint( t, s->bones[foot].center );
	return (b3Vec3){ (float)p.x, (float)p.y, (float)p.z };
}

static float Wrap( float a )
{
	while ( a > PI )
	{
		a -= 2.0f * PI;
	}
	while ( a < -PI )
	{
		a += 2.0f * PI;
	}
	return a;
}

static uint32_t Random( uint32_t* state );
static float Uniform( uint32_t* state, float low, float high );

// --toggle ON OFF, F103 E4: the first figure follows its animation with the network ON seconds, then is asked to go
// back to it every update until it does, see nbFigure_StopTracking, stays animated OFF seconds and follows it with the
// network again. Jolts: per update the largest change of velocity of a bone between updates (m/s squared), over all
// bones and of the pelvis; the most of them in the WINDOW after a stop, after a retrack, and in windows as long
// elsewhere, and those of the windows elsewhere in which the figure was animated all along.
#define TOGGLE_WINDOW 40
#define TOGGLE_MOST 20000
// A takeover by the network counts as one at a run where the pelvis went faster than this over the ground, in m/s
#define TOGGLE_RUN 1.5f
static bool toggling = false;
static float toggleOn = 3.0f, toggleOff = 3.0f;
static int togglePhase, toggleSince, toggleAsked, toggleWindow, toggleKind, toggleSteps;
static int stops, retracks, retrackFalls, askNever, animatedUpdates, trackedUpdates;
static int retracksRun, retrackFallsRun;
static bool retrackRun;
static float retrackSoonest;
static float waits[TOGGLE_MOST], stopAll[TOGGLE_MOST], stopPelvis[TOGGLE_MOST], backAll[TOGGLE_MOST],
	backPelvis[TOGGLE_MOST], restAll[TOGGLE_MOST], restPelvis[TOGGLE_MOST], stopSlides[TOGGLE_MOST];
static int waitCount, stopCount, backCount, restCount, stopSlideCount;
static float winAll, winPelvis, retrackClock;
static b3Vec3 bonePlace[BONES], boneVelocity[BONES];
static int boneFilled;
static int winBone, stopBones[BONES], winAnimated, winUpdates;
static float animAll[TOGGLE_MOST];
static int animCount;

static void ToggleReset( void )
{
	togglePhase = 0;
	toggleSince = 0;
	toggleAsked = 0;
	toggleWindow = 0;
	toggleKind = 0;
	toggleSteps = 0;
	stops = retracks = retrackFalls = askNever = animatedUpdates = trackedUpdates = 0;
	retracksRun = retrackFallsRun = 0;
	retrackRun = false;
	retrackSoonest = -1.0f;
	waitCount = stopCount = backCount = restCount = stopSlideCount = 0;
	winAll = winPelvis = 0.0f;
	retrackClock = -1.0f;
	boneFilled = 0;
	animCount = 0;
	winAnimated = winUpdates = 0;
	memset( stopBones, 0, sizeof( stopBones ) );
}

// The jolts of this update, into the window that runs; counts is whether the figure is on its feet, animated or driven
// by the network, what it does as a ragdoll or getting up is left out
static void ToggleWatch( nbFigureId f, bool counts )
{
	float all = 0.0f, pelvis = 0.0f;
	for ( int i = 0; i < BONES; ++i )
	{
		b3Pos p = b3Body_GetPosition( nbFigure_GetBody( f, i ) );
		b3Vec3 now = { (float)p.x, (float)p.y, (float)p.z };
		b3Vec3 v = b3MulSV( (float)RATE, b3Sub( now, bonePlace[i] ) );
		if ( boneFilled >= 2 && counts )
		{
			float a = b3Length( b3Sub( v, boneVelocity[i] ) ) * RATE;
			if ( a > all && a > winAll )
			{
				winBone = i;
			}
			all = fmaxf( all, a );
			pelvis = i == 0 ? a : pelvis;
		}
		bonePlace[i] = now;
		boneVelocity[i] = v;
	}
	boneFilled = counts ? boneFilled + 1 : 0;
	winAll = fmaxf( winAll, all );
	winPelvis = fmaxf( winPelvis, pelvis );
	winAnimated += nbFigure_GetState( f ) == nb_figureAnimated ? 1 : 0;
	winUpdates += 1;
	toggleWindow += 1;
	if ( toggleWindow >= TOGGLE_WINDOW )
	{
		if ( toggleKind == 0 && winAnimated == winUpdates && animCount < TOGGLE_MOST )
		{
			animAll[animCount++] = winAll;
		}
		if ( toggleKind == 1 && stopCount < TOGGLE_MOST )
		{
			stopBones[winBone] += 1;
			stopAll[stopCount] = winAll;
			stopPelvis[stopCount++] = winPelvis;
		}
		else if ( toggleKind == 2 && backCount < TOGGLE_MOST )
		{
			backAll[backCount] = winAll;
			backPelvis[backCount++] = winPelvis;
		}
		else if ( toggleKind == 0 && restCount < TOGGLE_MOST )
		{
			restAll[restCount] = winAll;
			restPelvis[restCount++] = winPelvis;
		}
		toggleWindow = 0;
		toggleKind = 0;
		winAll = winPelvis = 0.0f;
		winAnimated = winUpdates = 0;
	}
}

// A window that begins now, of a kind: 1 after a stop, 2 after a retrack; what ran of the one before is dropped
static void ToggleBegin( int kind )
{
	toggleWindow = 0;
	toggleKind = kind;
	winAll = winPelvis = 0.0f;
	winAnimated = winUpdates = 0;
}

static void ToggleReport( void )
{
	float wait50 = Percentile( waits, waitCount, 0.5f ), wait95 = Percentile( waits, waitCount, 0.95f );
	printf( "toggle   stops %d, asked and never calm %d, waited %.2f / %.2f s, retracks %d, falls within 2 s of one %d, "
			"animated %.1f %% of the updates\n",
			stops, askNever, (double)wait50, (double)wait95, retracks, retrackFalls,
			animatedUpdates + trackedUpdates ? 100.0 * animatedUpdates / ( animatedUpdates + trackedUpdates ) : 0.0 );
	printf( "at a run retracks with the pelvis faster than %.1f m/s %d, falls within 2 s of one %d; the soonest fall %.2f s "
			"after a retrack\n",
			(double)TOGGLE_RUN, retracksRun, retrackFallsRun, (double)retrackSoonest );
	printf( "jolts    after a stop %.0f / %.0f / %.0f (pelvis %.1f / %.1f / %.1f), after a retrack %.0f / %.0f / %.0f "
			"(pelvis %.1f / %.1f / %.1f), elsewhere %.0f / %.0f / %.0f (pelvis %.1f / %.1f / %.1f) m/s2, windows %d %d %d\n",
			(double)Percentile( stopAll, stopCount, 0.5f ), (double)Percentile( stopAll, stopCount, 0.95f ),
			(double)Percentile( stopAll, stopCount, 1.0f ), (double)Percentile( stopPelvis, stopCount, 0.5f ),
			(double)Percentile( stopPelvis, stopCount, 0.95f ), (double)Percentile( stopPelvis, stopCount, 1.0f ),
			(double)Percentile( backAll, backCount, 0.5f ), (double)Percentile( backAll, backCount, 0.95f ),
			(double)Percentile( backAll, backCount, 1.0f ), (double)Percentile( backPelvis, backCount, 0.5f ),
			(double)Percentile( backPelvis, backCount, 0.95f ), (double)Percentile( backPelvis, backCount, 1.0f ),
			(double)Percentile( restAll, restCount, 0.5f ), (double)Percentile( restAll, restCount, 0.95f ),
			(double)Percentile( restAll, restCount, 1.0f ), (double)Percentile( restPelvis, restCount, 0.5f ),
			(double)Percentile( restPelvis, restCount, 0.95f ), (double)Percentile( restPelvis, restCount, 1.0f ),
			stopCount, backCount, restCount );
	printf( "animated windows elsewhere %.0f / %.0f / %.0f m/s2 (%d); the bone of the most after a stop:",
			(double)Percentile( animAll, animCount, 0.5f ), (double)Percentile( animAll, animCount, 0.95f ),
			(double)Percentile( animAll, animCount, 1.0f ), animCount );
	for ( int i = 0; i < BONES; ++i )
	{
		if ( stopBones[i] > 0 )
		{
			printf( " %d:%d", i, stopBones[i] );
		}
	}
	printf( "\n" );
	printf( "slides   of a standing foot in the window after a stop %.3f / %.3f / %.3f m/s\n",
			(double)Percentile( stopSlides, stopSlideCount, 0.5f ), (double)Percentile( stopSlides, stopSlideCount, 0.95f ),
			(double)Percentile( stopSlides, stopSlideCount, 1.0f ) );
}

// A push of the whole figure, as nbsim_push gives it in training: every bone gets the velocity, and the spin about the
// root, with the velocity that spin gives its center of mass
static void Push( nbFigureId figure )
{
	// One draw a statement: C leaves the order of the expressions of an initializer open
	b3Vec3 v, w;
	v.x = Uniform( &pushState, -pushAcross, pushAcross );
	v.y = Uniform( &pushState, -pushUp, pushUp );
	v.z = Uniform( &pushState, -pushAcross, pushAcross );
	w.x = Uniform( &pushState, -pushSpin, pushSpin );
	w.y = Uniform( &pushState, -pushSpin, pushSpin );
	w.z = Uniform( &pushState, -pushSpin, pushSpin );
	b3Pos root = b3Body_GetPosition( nbFigure_GetBody( figure, 0 ) );
	for ( int i = 0; i < BONES; ++i )
	{
		b3BodyId body = nbFigure_GetBody( figure, i );
		b3Vec3 more = b3Add( v, b3Cross( w, b3SubPos( b3Body_GetWorldCenter( body ), root ) ) );
		b3Body_SetLinearVelocity( body, b3Add( b3Body_GetLinearVelocity( body ), more ) );
		b3Body_SetAngularVelocity( body, b3Add( b3Body_GetAngularVelocity( body ), w ) );
	}
}

// How soon the figure answered its steering, over the parts of a run: where a part steers the pelvis to a velocity more
// than ANSWER_LEAST m/s from the one it has, when the velocity of the pelvis, smoothed over about four updates, first
// came ANSWER_SHARE of the way to it; and when the figure first went over to another frame of its bank
#define ANSWER_LEAST 0.5f
#define ANSWER_SHARE 0.25f
#define ANSWER_MOST 4096
static float answers[ANSWER_MOST], wentOvers[ANSWER_MOST];
static int answerCount, wentOverCount;

// One part on the first figure of the scene, watched; the others steered alike
static void RunPart( Scene* s, const Part* part, Watch* w, float start )
{
	int steps = (int)( part->seconds * RATE + 0.5f );
	float speed = b3Length( part->velocity );
	b3Vec3 before = b3Vec3_zero, pelvisBefore = b3Vec3_zero, feetBefore[2] = { b3Vec3_zero, b3Vec3_zero };
	bool downBefore[2] = { false, false };
	b3Pos last = b3Body_GetPosition( nbFigure_GetBody( s->figures[0], 0 ) );
	float reached = -1.0f, faced = -1.0f;
	// How soon it answered the steering, see ANSWER_SHARE
	float wentOver = -1.0f, answered = -1.0f;
	int switchesAtStart = nbFigure_GetInfo( s->figures[0] ).matchSwitches;
	b3Vec3 velocityAtStart = b3Vec3_zero, quick = b3Vec3_zero;
	int filled = 0;
	for ( int step = 0; step < steps; ++step )
	{
		float t = (float)step / RATE;
		float turn = part->turn * t / part->seconds;
		b3CosSin cs = b3ComputeCosSin( turn );
		b3Vec3 velocity = { cs.cosine * part->velocity.x + cs.sine * part->velocity.z, 0.0f,
							-cs.sine * part->velocity.x + cs.cosine * part->velocity.z };
		nbSteer steer = { velocity, part->heading, part->faceVelocity, false };
		for ( int i = 0; i < s->count; ++i )
		{
			// Standing animated again after a fall, the network drives it again
			if ( tracker != NULL && nbFigure_GetState( s->figures[i] ) == nb_figureAnimated &&
				 ( toggling == false || i > 0 || togglePhase != 2 ) )
			{
				if ( nbFigure_TrackAnimation( s->figures[i], tracker ) && i == 0 && toggling )
				{
					togglePhase = 0;
					toggleSince = 0;
				}
			}
			nbFigure_Steer( s->figures[i], &steer );
		}
		nbFigureId f = s->figures[0];
		bool stoppedNow = false, backNow = false;
		if ( toggling )
		{
			int stateNow = nbFigure_GetState( f );
			toggleSince += 1;
			if ( togglePhase == 0 && stateNow == nb_figureTracked && toggleSince >= (int)( toggleOn * RATE ) )
			{
				togglePhase = 1;
				toggleAsked = 0;
			}
			if ( togglePhase == 1 )
			{
				if ( stateNow != nb_figureTracked )
				{
					askNever += 1;
					togglePhase = 0;
					toggleSince = 0;
				}
				else if ( nbFigure_StopTracking( f ) )
				{
					if ( waitCount < TOGGLE_MOST )
					{
						waits[waitCount++] = (float)toggleAsked / RATE;
					}
					stops += 1;
					togglePhase = 2;
					toggleSince = 0;
					stoppedNow = true;
				}
				else
				{
					toggleAsked += 1;
				}
			}
			else if ( togglePhase == 2 && toggleSince >= (int)( toggleOff * RATE ) )
			{
				b3Vec3 going = b3Body_GetLinearVelocity( nbFigure_GetBody( f, 0 ) );
				if ( nbFigure_TrackAnimation( f, tracker ) )
				{
					retracks += 1;
					retrackRun = sqrtf( going.x * going.x + going.z * going.z ) > TOGGLE_RUN;
					retracksRun += retrackRun ? 1 : 0;
					togglePhase = 0;
					toggleSince = 0;
					backNow = true;
					retrackClock = 0.0f;
				}
			}
		}
		bool wasTracked = nbFigure_GetState( f ) == nb_figureTracked;
		if ( pushing )
		{
			pushClock += 1.0f / RATE;
			if ( pushClock >= pushNext )
			{
				pushNext = pushClock + Uniform( &pushState, pushSoonest, pushLatest );
				if ( wasTracked )
				{
					Push( f );
					pushedAt = pushClock;
					w->pushes += 1;
				}
			}
		}
		nbWorld_Step( s->world, 1.0f / RATE, nbGetSubStepCount( RATE ) );

		int state = nbFigure_GetState( f );
		if ( toggling )
		{
			if ( stoppedNow )
			{
				ToggleBegin( 1 );
			}
			else if ( backNow )
			{
				ToggleBegin( 2 );
			}
			bool up = state == nb_figureAnimated || state == nb_figureTracked;
			ToggleWatch( f, up );
			animatedUpdates += state == nb_figureAnimated ? 1 : 0;
			trackedUpdates += state == nb_figureTracked ? 1 : 0;
			if ( retrackClock >= 0.0f )
			{
				retrackClock += 1.0f / RATE;
				if ( wasTracked && state != nb_figureTracked && retrackClock <= PUSH_FELL &&
					 ( stoppedNow == false || state != nb_figureAnimated ) )
				{
					retrackFalls += 1;
					retrackFallsRun += retrackRun ? 1 : 0;
					retrackSoonest = retrackSoonest < 0.0f || retrackClock < retrackSoonest ? retrackClock : retrackSoonest;
				}
				retrackClock = retrackClock > PUSH_FELL ? -1.0f : retrackClock;
			}
		}
		if ( wasTracked && state != nb_figureTracked && ( stoppedNow == false || state != nb_figureAnimated ) )
		{
			w->falls += 1;
			w->pushFalls += pushing && pushedAt >= 0.0f && pushClock - pushedAt <= PUSH_FELL ? 1 : 0;
		}
		if ( state == nb_figureTracked )
		{
			float error = nbFigure_GetTrackError( f );
			w->error += error;
			w->worst = fmaxf( w->worst, error );
			w->tracked += 1;
		}
		if ( state != nb_figureAnimated && state != nb_figureTracked )
		{
			w->fell += 1;
			continue;
		}
		w->updates += 1;
		nbPoseCheck check = nbFigure_CheckPose( f, NULL, 0 );
		w->past += check.past > 0.0872665f ? 1 : 0;

		// The way of the pelvis over the ground, smoothed over half a second
		b3Pos now = b3Body_GetPosition( nbFigure_GetBody( f, 0 ) );
		b3Vec3 moved = b3SubPos( now, last );
		last = now;
		b3Vec3 v = { moved.x * RATE, 0.0f, moved.z * RATE };
		b3Vec3 pelvis = { moved.x * RATE, moved.y * RATE, moved.z * RATE };
		if ( step > 1 )
		{
			w->jolt = fmaxf( w->jolt, b3Length( b3Sub( pelvis, pelvisBefore ) ) * RATE );
		}
		pelvisBefore = pelvis;
		before = filled == 0 ? v : b3Lerp( before, v, 1.0f / 15.0f );
		filled += 1;
		float flat = b3Length( before );
		if ( wentOver < 0.0f && nbFigure_GetInfo( f ).matchSwitches != switchesAtStart )
		{
			wentOver = t;
		}
		if ( filled == 1 )
		{
			velocityAtStart = v;
			quick = v;
		}
		quick = b3Lerp( quick, v, 0.25f );
		b3Vec3 asked = b3Sub( part->velocity, velocityAtStart );
		if ( answered < 0.0f && b3LengthSquared( asked ) > ANSWER_LEAST * ANSWER_LEAST &&
			 b3Dot( b3Sub( quick, velocityAtStart ), asked ) >= ANSWER_SHARE * b3LengthSquared( asked ) )
		{
			answered = t;
		}
		if ( speed > 0.0f && reached < 0.0f && flat >= 0.8f * speed )
		{
			reached = t;
		}
		float want = part->faceVelocity ? ( speed > 0.0f ? atan2f( velocity.x, velocity.z ) : Heading( f ) ) : part->heading;
		if ( faced < 0.0f && fabsf( Wrap( Heading( f ) - want ) ) < 15.0f * PI / 180.0f )
		{
			faced = t;
		}
		if ( t >= 0.5f * part->seconds )
		{
			w->speedOff += fabsf( flat - speed );
			if ( speed > 0.0f && flat > 0.1f )
			{
				float across = Wrap( atan2f( before.x, before.z ) - atan2f( velocity.x, velocity.z ) );
				w->acrossOff += fabsf( across ) * 180.0f / PI;
			}
			w->steady += 1;
		}

		// A foot that stands, and stood the update before: how fast it slid over the ground
		bool down[2];
		nbFigure_GetFeetDown( f, down );
		int switchesNow = nbFigure_GetInfo( f ).matchSwitches;
		sinceSwitch = switchesNow != switchesSeen ? 0 : sinceSwitch + 1;
		switchesSeen = switchesNow;
		for ( int k = 0; k < 2; ++k )
		{
			b3Vec3 c = FootCenter( s, f, k == 0 ? nb_humanoidFootLeft : nb_humanoidFootRight );
			if ( down[k] && downBefore[k] && w->slideCount < MOST_UPDATES )
			{
				b3Vec3 d = b3Sub( c, feetBefore[k] );
				w->slides[w->slideCount++] = sqrtf( d.x * d.x + d.z * d.z ) * RATE;
				if ( sinceSwitch < SWITCH_WINDOW && switchSlideCount < MOST_UPDATES )
				{
					switchSlides[switchSlideCount++] = sqrtf( d.x * d.x + d.z * d.z ) * RATE;
				}
				else if ( sinceSwitch >= SWITCH_WINDOW && otherSlideCount < MOST_UPDATES )
				{
					otherSlides[otherSlideCount++] = sqrtf( d.x * d.x + d.z * d.z ) * RATE;
				}
				if ( toggling && toggleKind == 1 && stopSlideCount < TOGGLE_MOST )
				{
					stopSlides[stopSlideCount++] = sqrtf( d.x * d.x + d.z * d.z ) * RATE;
				}
			}
			b3BodyId footBody = nbFigure_GetBody( f, k == 0 ? nb_humanoidFootLeft : nb_humanoidFootRight );
			float slide = tracker != NULL ? SlipOnGround( footBody, s->ground ) : -1.0f;
			if ( slide >= 0.0f )
			{
				if ( sinceSwitch < SWITCH_WINDOW && switchTouchCount < MOST_UPDATES )
				{
					switchTouch[switchTouchCount++] = slide;
				}
				else if ( sinceSwitch >= SWITCH_WINDOW && otherTouchCount < MOST_UPDATES )
				{
					otherTouch[otherTouchCount++] = slide;
				}
			}
			feetBefore[k] = c;
			downBefore[k] = down[k];
		}
	}
	(void)start;
	w->reached = reached;
	w->faced = faced;
	w->wentOver = wentOver;
	w->answered = answered;
}

static void Report( const char* name, Watch* w, int switches )
{
	float slide50 = Percentile( w->slides, w->slideCount, 0.5f );
	float slide95 = Percentile( w->slides, w->slideCount, 0.95f );
	printf( "%-8s reached %5.2f s, faced %5.2f s, speed off %.2f m/s, way off %4.1f deg, slides %.3f / %.3f m/s, past %4.1f %%, "
			"jolt %5.1f m/s2, switches %d, fell %d",
			name, (double)w->reached, (double)w->faced, w->steady ? (double)( w->speedOff / w->steady ) : 0.0,
			w->steady ? (double)( w->acrossOff / w->steady ) : 0.0, (double)slide50, (double)slide95,
			w->updates ? 100.0 * w->past / w->updates : 0.0, (double)w->jolt, switches, w->fell );
	if ( tracker != NULL )
	{
		printf( ", falls %d, error %.3f / %.3f m, catches %d", w->falls, w->tracked ? (double)( w->error / w->tracked ) : 0.0,
				(double)w->worst, w->catches );
	}
	if ( pushing )
	{
		printf( ", pushes %d, falls after a push %d", w->pushes, w->pushFalls );
	}
	// The time to count its falls over: random and pad go on to the end of a part, longer than they were asked to,
	// and a figure on the ground does not fall
	printf( ", on its feet %.2f s\n", (double)w->updates / RATE );
}

static uint32_t Hash( Scene* s )
{
	uint32_t h = 2166136261u;
	for ( int i = 0; i < s->count; ++i )
	{
		for ( int b = 0; b < BONES; ++b )
		{
			b3WorldTransform t = b3Body_GetTransform( nbFigure_GetBody( s->figures[i], b ) );
			const unsigned char* p = (const unsigned char*)&t;
			for ( size_t k = 0; k < sizeof( t ); ++k )
			{
				h = ( h ^ p[k] ) * 16777619u;
			}
		}
	}
	return h;
}

static uint32_t Random( uint32_t* state )
{
	*state = *state * 1664525u + 1013904223u;
	return *state >> 8;
}

static float Uniform( uint32_t* state, float low, float high )
{
	return low + ( high - low ) * (float)Random( state ) / 16777216.0f;
}

// A random part, as the second form of the program has them
static Part RandomPart( uint32_t* state )
{
	Part p = { "random", Uniform( state, 1.5f, 5.0f ), b3Vec3_zero, 0.0f, true, 0.0f };
	int kind = (int)( Random( state ) % 4 );
	float angle = Uniform( state, -PI, PI );
	b3CosSin cs = b3ComputeCosSin( angle );
	if ( kind == 0 )
	{
		p.name = "stand";
		p.heading = angle;
		p.faceVelocity = false;
	}
	else if ( kind == 1 || kind == 2 )
	{
		float speed = kind == 1 ? Uniform( state, 0.3f, 1.4f ) : Uniform( state, 1.4f, 2.5f );
		p.name = kind == 1 ? "walk" : "run";
		p.velocity = (b3Vec3){ speed * cs.sine, 0.0f, speed * cs.cosine };
	}
	else
	{
		float speed = Uniform( state, 0.3f, 1.2f );
		// two draws, one after the other: in one expression their order is the compiler's to choose
		float away = Uniform( state, 0.6f, 2.8f );
		away *= Random( state ) % 2 ? 1.0f : -1.0f;
		b3CosSin go = b3ComputeCosSin( angle + away );
		p.name = "held";
		p.heading = angle;
		p.faceVelocity = false;
		p.velocity = (b3Vec3){ speed * go.sine, 0.0f, speed * go.cosine };
	}
	return p;
}

// A part as a player with a gamepad steers a figure in third person: it faces where it goes, runs with the stick
// pushed through or walks, holds a way for 2 to 8 s and often bends it by up to 60 degrees meanwhile. From one part
// to the next the way changes at once, as a stick does: in half of the parts by up to 45 degrees, in three of ten by
// 45 to 120, in two of ten by 120 to 180. In 15 of 100 parts the figure stands for 1 to 4 s.
static Part PadPart( uint32_t* state, float* angle, bool* moving )
{
	Part p = { "stand", Uniform( state, 1.0f, 4.0f ), b3Vec3_zero, 0.0f, true, 0.0f };
	if ( Random( state ) % 100 < 15 )
	{
		*moving = false;
		return p;
	}
	p.seconds = Uniform( state, 2.0f, 8.0f );
	uint32_t how = Random( state ) % 100;
	float side = Random( state ) % 2 ? 1.0f : -1.0f;
	float change = how < 50 ? Uniform( state, 0.0f, 0.7854f ) : how < 80 ? Uniform( state, 0.7854f, 2.0944f ) : Uniform( state, 2.0944f, PI );
	float fresh = Uniform( state, -PI, PI );
	*angle = *moving ? Wrap( *angle + side * change ) : fresh;
	bool run = Random( state ) % 100 < 60;
	float speed = run ? Uniform( state, 2.0f, 2.5f ) : Uniform( state, 0.8f, 1.4f );
	float bend = Uniform( state, -1.0472f, 1.0472f );
	p.turn = Random( state ) % 2 ? bend : 0.0f;
	p.name = run ? "run" : "walk";
	b3CosSin cs = b3ComputeCosSin( *angle );
	p.velocity = (b3Vec3){ speed * cs.sine, 0.0f, speed * cs.cosine };
	*angle = Wrap( *angle + p.turn );
	*moving = true;
	return p;
}

static int Run( const Part* parts, int count, int threads, uint32_t* hash, bool report )
{
	Scene s;
	if ( CreateScene( &s, 1, threads ) == 0 )
	{
		return 0;
	}
	Watch all = { 0 };
	all.slides = malloc( sizeof( float ) * MOST_UPDATES );
	int switchesBefore = 0;
	switchSlides = malloc( sizeof( float ) * MOST_UPDATES );
	otherSlides = malloc( sizeof( float ) * MOST_UPDATES );
	switchSlideCount = otherSlideCount = 0;
	switchTouch = malloc( sizeof( float ) * MOST_UPDATES );
	otherTouch = malloc( sizeof( float ) * MOST_UPDATES );
	switchTouchCount = otherTouchCount = 0;
	sinceSwitch = SWITCH_WINDOW;
	switchesSeen = nbFigure_GetInfo( s.figures[0] ).matchSwitches;
	answerCount = 0;
	wentOverCount = 0;
	ToggleReset();
	pushState = pushSeed;
	pushClock = 0.0f;
	pushNext = Uniform( &pushState, pushSoonest, pushLatest );
	pushedAt = -1.0f;
	for ( int p = 0; p < count; ++p )
	{
		Watch w = { 0 };
		w.slides = malloc( sizeof( float ) * MOST_UPDATES );
		RunPart( &s, parts + p, &w, 0.0f );
		nbFigureInfo info = nbFigure_GetInfo( s.figures[0] );
		int switches = info.matchSwitches - switchesBefore;
		switchesBefore = info.matchSwitches;
		w.catches = info.matchCatches - all.catches;
		all.catches = info.matchCatches;
		if ( report )
		{
			Report( parts[p].name, &w, switches );
		}
		if ( w.answered >= 0.0f && answerCount < ANSWER_MOST )
		{
			answers[answerCount++] = w.answered;
		}
		if ( w.wentOver >= 0.0f && wentOverCount < ANSWER_MOST )
		{
			wentOvers[wentOverCount++] = w.wentOver;
		}
		all.updates += w.updates;
		all.past += w.past;
		all.jolt = fmaxf( all.jolt, w.jolt );
		all.speedOff += w.speedOff;
		all.acrossOff += w.acrossOff;
		all.steady += w.steady;
		all.fell += w.fell;
		all.falls += w.falls;
		all.error += w.error;
		all.worst = fmaxf( all.worst, w.worst );
		all.tracked += w.tracked;
		all.pushes += w.pushes;
		all.pushFalls += w.pushFalls;
		for ( int k = 0; k < w.slideCount && all.slideCount < MOST_UPDATES; ++k )
		{
			all.slides[all.slideCount++] = w.slides[k];
		}
		free( w.slides );
	}
	if ( report )
	{
		all.reached = -1.0f;
		all.faced = -1.0f;
		Report( "all", &all, switchesBefore );
		if ( count > 1 )
		{
			float answerSum = 0.0f, wentOverSum = 0.0f;
			for ( int k = 0; k < answerCount; ++k )
			{
				answerSum += answers[k];
			}
			for ( int k = 0; k < wentOverCount; ++k )
			{
				wentOverSum += wentOvers[k];
			}
			printf( "answered the steering after %.3f s in the mean, %.3f s median, %.3f s 95th percentile, in %d parts; "
					"went over to another frame after %.3f s in the mean, %.3f s median, in %d parts\n",
					answerCount ? (double)( answerSum / (float)answerCount ) : 0.0,
					(double)Percentile( answers, answerCount, 0.5f ), (double)Percentile( answers, answerCount, 0.95f ),
					answerCount, wentOverCount ? (double)( wentOverSum / (float)wentOverCount ) : 0.0,
					(double)Percentile( wentOvers, wentOverCount, 0.5f ), wentOverCount );
		}
		if ( toggling )
		{
			ToggleReport();
		}
		if ( bank != NULL )
		{
			float switchSum = 0.0f, otherSum = 0.0f;
			for ( int k = 0; k < switchSlideCount; ++k )
			{
				switchSum += switchSlides[k];
			}
			for ( int k = 0; k < otherSlideCount; ++k )
			{
				otherSum += otherSlides[k];
			}
			printf( "standing feet slid %.3f m/s median, %.3f mean, %.3f 95th percentile in the %.2f s after a switch (%d), "
					"%.3f median, %.3f mean, %.3f 95th percentile elsewhere (%d)\n",
					(double)Percentile( switchSlides, switchSlideCount, 0.5f ),
					switchSlideCount ? (double)( switchSum / (float)switchSlideCount ) : 0.0,
					(double)Percentile( switchSlides, switchSlideCount, 0.95f ), (double)SWITCH_WINDOW / RATE,
					switchSlideCount, (double)Percentile( otherSlides, otherSlideCount, 0.5f ),
					otherSlideCount ? (double)( otherSum / (float)otherSlideCount ) : 0.0,
					(double)Percentile( otherSlides, otherSlideCount, 0.95f ), otherSlideCount );
			if ( tracker != NULL )
			{
				float a = 0.0f, b = 0.0f;
				for ( int k = 0; k < switchTouchCount; ++k )
				{
					a += switchTouch[k];
				}
				for ( int k = 0; k < otherTouchCount; ++k )
				{
					b += otherTouch[k];
				}
				printf( "feet pressing on the ground slipped %.3f m/s median, %.3f mean, %.3f 95th percentile after a "
						"switch (%d), %.3f median, %.3f mean, %.3f 95th percentile elsewhere (%d)\n",
						(double)Percentile( switchTouch, switchTouchCount, 0.5f ),
						switchTouchCount ? (double)( a / (float)switchTouchCount ) : 0.0,
						(double)Percentile( switchTouch, switchTouchCount, 0.95f ), switchTouchCount,
						(double)Percentile( otherTouch, otherTouchCount, 0.5f ),
						otherTouchCount ? (double)( b / (float)otherTouchCount ) : 0.0,
						(double)Percentile( otherTouch, otherTouchCount, 0.95f ), otherTouchCount );
			}
		}
	}
	free( switchSlides );
	free( otherSlides );
	free( switchTouch );
	free( otherTouch );
	free( all.slides );
	*hash = Hash( &s );
	DestroyScene( &s );
	return 1;
}

// Thirteen numbers of every bone of the figure as it is now, the velocity that of the origin of the bone, where Box3D
// has that of its center of mass, as nebenan_gait_check records them
static void Record( nbFigureId figure, float* out )
{
	for ( int i = 0; i < BONES; ++i )
	{
		b3BodyId body = nbFigure_GetBody( figure, i );
		b3WorldTransform t = b3Body_GetTransform( body );
		b3Vec3 spin = b3Body_GetAngularVelocity( body );
		b3Vec3 arm = b3SubPos( b3Body_GetWorldCenter( body ), t.p );
		b3Vec3 velocity = b3Sub( b3Body_GetLinearVelocity( body ), b3Cross( spin, arm ) );
		float row[BODY] = { (float)t.p.x, (float)t.p.y, (float)t.p.z, t.q.v.x, t.q.v.y, t.q.v.z, t.q.s,
							velocity.x,	  velocity.y,	velocity.z,	  spin.x,  spin.y,	spin.z };
		memcpy( out + BODY * i, row, sizeof( row ) );
	}
}

static int Write( const char* path, const float* frames, int count )
{
	FILE* file = fopen( path, "wb" );
	if ( file == NULL )
	{
		return 0;
	}
	int head[3] = { 1, BONES, count };
	float rate = (float)RATE, ground = 0.0f;
	fwrite( "NBMOTION", 1, 8, file );
	fwrite( head, sizeof( int ), 3, file );
	fwrite( &rate, sizeof( float ), 1, file );
	fwrite( &ground, sizeof( float ), 1, file );
	fwrite( frames, sizeof( float ), (size_t)count * BONES * BODY, file );
	fclose( file );
	return 1;
}

// The fifth form: motions of the figure steered after the bank at random, for training 5 to learn on
// A part of the hard corpus: facing is where the figure faces after the part before and becomes where it faces after
// this one
static Part HardPart( uint32_t* state, float* facing )
{
	Part p = { "run", Uniform( state, 1.0f, 2.5f ), b3Vec3_zero, 0.0f, true, 0.0f };
	int kind = (int)( Random( state ) % 10 );
	float side = Random( state ) % 2 ? 1.0f : -1.0f;
	float angle;
	if ( kind < 3 )
	{
		angle = *facing + side * Uniform( state, 2.1f, PI );
	}
	else if ( kind == 3 )
	{
		angle = *facing + side * Uniform( state, 1.05f, 2.1f );
	}
	else if ( kind < 6 )
	{
		p.name = "stand";
		p.seconds = Uniform( state, 0.6f, 1.5f );
		p.heading = *facing + Uniform( state, -1.0f, 1.0f );
		p.faceVelocity = false;
		*facing = p.heading;
		return p;
	}
	else if ( kind < 8 )
	{
		angle = Uniform( state, -PI, PI );
	}
	else
	{
		float speed = Uniform( state, 0.3f, 1.2f );
		b3CosSin go = b3ComputeCosSin( *facing + side * Uniform( state, 0.6f, 2.8f ) );
		p.name = "held";
		p.seconds = Uniform( state, 1.0f, 2.5f );
		p.heading = *facing;
		p.faceVelocity = false;
		p.velocity = (b3Vec3){ speed * go.sine, 0.0f, speed * go.cosine };
		return p;
	}
	float speed = kind < 6 ? Uniform( state, 1.6f, 2.5f ) : Uniform( state, 0.3f, 2.5f );
	b3CosSin cs = b3ComputeCosSin( angle );
	p.name = speed < 1.4f ? "walk" : "run";
	p.velocity = (b3Vec3){ speed * cs.sine, 0.0f, speed * cs.cosine };
	*facing = angle;
	return p;
}

static int Corpus( const char* dir, int count, float seconds, uint32_t seed, bool hard, bool pad )
{
	int steps = (int)( seconds * RATE + 0.5f );
	float* frames = malloc( sizeof( float ) * (size_t)( steps + 1 ) * BONES * BODY );
	int written = 0;
	for ( int m = 0; m < count; ++m )
	{
		Scene s;
		if ( CreateScene( &s, 1, 1 ) == 0 )
		{
			printf( "the figure could not be made\n" );
			free( frames );
			return 1;
		}
		nbFigureId f = s.figures[0];
		Record( f, frames );
		int frame = 1;
		bool animated = true;
		float stood = 0.0f, walked = 0.0f, ran = 0.0f, held = 0.0f, facing = 0.0f, angle = 0.0f;
		bool moving = false;
		while ( frame <= steps && animated )
		{
			Part part = pad ? PadPart( &seed, &angle, &moving ) : hard ? HardPart( &seed, &facing ) : RandomPart( &seed );
			float* share = strcmp( part.name, "stand" ) == 0 ? &stood
						   : strcmp( part.name, "walk" ) == 0 ? &walked
						   : strcmp( part.name, "run" ) == 0  ? &ran
															  : &held;
			int partSteps = (int)( part.seconds * RATE + 0.5f );
			for ( int k = 0; k < partSteps && frame <= steps && animated; ++k )
			{
				// A part of pad bends its way as it goes, as in RunPart
				b3Vec3 velocity = part.velocity;
				if ( part.turn != 0.0f )
				{
					b3CosSin cs = b3ComputeCosSin( part.turn * (float)k / RATE / part.seconds );
					velocity = (b3Vec3){ cs.cosine * part.velocity.x + cs.sine * part.velocity.z, 0.0f,
										 -cs.sine * part.velocity.x + cs.cosine * part.velocity.z };
				}
				nbSteer steer = { velocity, part.heading, part.faceVelocity, false };
				nbFigure_Steer( f, &steer );
				nbWorld_Step( s.world, 1.0f / RATE, nbGetSubStepCount( RATE ) );
				animated = nbFigure_GetState( f ) == nb_figureAnimated;
				if ( animated )
				{
					Record( f, frames + (size_t)frame * BONES * BODY );
					frame += 1;
					*share += 1.0f / RATE;
				}
			}
		}
		char path[1024];
		snprintf( path, sizeof( path ), "%s/library_bank_%03d.bin", dir, m );
		if ( frame > RATE && Write( path, frames, frame ) )
		{
			written += 1;
		}
		printf( "%s: %d frames, standing and turning %.0f s, walking %.0f s, running %.0f s, heading held %.0f s%s\n", path,
				frame, (double)stood, (double)walked, (double)ran, (double)held, animated ? "" : ", left its animation" );
		DestroyScene( &s );
	}
	free( frames );
	printf( "%d of %d motions written\n", written, count );
	nbDestroyMotionBank( bank );
	return written == count ? 0 : 1;
}

// The sixth form: the longest a recording of getting up may last, how long the figure has to have stood with its pelvis
// above STOOD_SHARE of how high it was before the fall for it to end, and how low the pelvis has to be where it begins
// to get up: one that woke up standing is no getting up
#define GETUP_LONGEST 15.0f
#define GETUP_STOOD 1.0f
#define STOOD_SHARE 0.85f
#define GETUP_LOW 0.5f

// A fall drawn at random: the figure goes this way as fast for so many steps of the world and is knocked down, where
// the kind is not 0 with a hit of so many newton seconds on a bone
typedef struct Fall
{
	b3Vec3 velocity;
	float speed;
	int knockAt;
	uint32_t kind;
	b3Vec3 push;
	float impulse;
	int bone;
} Fall;

static Fall DrawFall( uint32_t* seed )
{
	const int bones[6] = { nb_humanoidChest, nb_humanoidPelvis, nb_humanoidHead, nb_humanoidThighLeft,
						   nb_humanoidThighRight, nb_humanoidUpperArmLeft };
	// Every draw in a statement of its own, so the order is the same everywhere
	Fall fall;
	float way = Uniform( seed, -B3_PI, B3_PI );
	fall.speed = Uniform( seed, 0.0f, 4.0f );
	float before = Uniform( seed, 1.0f, 3.0f );
	fall.kind = Random( seed ) % 4;
	float from = Uniform( seed, -B3_PI, B3_PI );
	fall.impulse = Uniform( seed, 60.0f, 200.0f );
	fall.bone = bones[Random( seed ) % 6];
	b3CosSin go = b3ComputeCosSin( way );
	b3CosSin hit = b3ComputeCosSin( from );
	fall.velocity = (b3Vec3){ fall.speed * go.sine, 0.0f, fall.speed * go.cosine };
	fall.knockAt = (int)( before * RATE );
	fall.push = (b3Vec3){ fall.impulse * hit.sine, 0.1f * fall.impulse, fall.impulse * hit.cosine };
	return fall;
}

// Before a step of the world: steers the figure up to its fall and knocks it down there. How high its pelvis was then
static void DoFall( nbFigureId f, const Fall* fall, int step, uint32_t hitId, float* stand )
{
	nbSteer steer = { fall->velocity, 0.0f, true, false };
	nbSteer still = { b3Vec3_zero, 0.0f, false, false };
	nbFigure_Steer( f, step < fall->knockAt ? &steer : &still );
	if ( step != fall->knockAt )
	{
		return;
	}
	*stand = (float)b3Body_GetPosition( nbFigure_GetBody( f, nb_humanoidPelvis ) ).y;
	if ( fall->kind != 0 )
	{
		b3Pos at = b3Body_GetPosition( nbFigure_GetBody( f, fall->bone ) );
		nbHitDef def = { hitId, fall->bone, fall->push, at };
		nbFigure_ApplyHit( f, &def );
	}
	// It falls with the velocities the hit gave its bones, even where it would have caught itself
	nbFigure_Knockdown( f );
}

static int GetUpCorpus( const char* dir, int count, uint32_t seed )
{
	int most = (int)( GETUP_LONGEST * RATE );
	float* frames = malloc( sizeof( float ) * (size_t)( most + 1 ) * BONES * BODY );
	int written = 0;
	for ( int m = 0; m < count; ++m )
	{
		Scene s;
		if ( CreateScene( &s, 1, 1 ) == 0 )
		{
			printf( "the figure could not be made\n" );
			free( frames );
			return 1;
		}
		nbFigureId f = s.figures[0];
		nbFigure_SetGetUp( f, getUpBank, NULL );
		Fall fall = DrawFall( &seed );
		float stand = 0.0f;
		bool down = false, up = false, refell = false;
		int frame = 0;
		float stood = 0.0f, low = 0.0f;
		int limit = fall.knockAt + (int)( 10.0f * RATE ) + most;
		for ( int step = 0; step < limit; ++step )
		{
			DoFall( f, &fall, step, (uint32_t)( m + 1 ), &stand );
			nbWorld_Step( s.world, 1.0f / RATE, nbGetSubStepCount( RATE ) );
			nbFigureState state = nbFigure_GetState( f );
			down = down || state == nb_figureRagdoll;
			// Getting up after the bank, or animated once it stands. Since 15 December 2026 the figure is getting up while
			// it follows the bank to get up after, where before it counted as animated: without the first this recorded
			// from where it stood again, and left out 7 of 8 falls as woken up standing
			bool upright = state == nb_figureAnimated ||
						   ( state == nb_figureGettingUp && nbFigure_GetInfo( f ).getUpAfterBank );
			if ( down && up == false && upright )
			{
				up = true;
				low = (float)b3Body_GetPosition( nbFigure_GetBody( f, nb_humanoidPelvis ) ).y;
				if ( low > GETUP_LOW )
				{
					break;
				}
			}
			if ( up && upright == false )
			{
				refell = true;
				break;
			}
			if ( up )
			{
				Record( f, frames + (size_t)frame * BONES * BODY );
				frame += 1;
				float pelvis = (float)b3Body_GetPosition( nbFigure_GetBody( f, nb_humanoidPelvis ) ).y;
				stood = pelvis > STOOD_SHARE * stand ? stood + 1.0f / RATE : 0.0f;
				if ( stood >= GETUP_STOOD || frame > most )
				{
					break;
				}
			}
		}
		char path[1024];
		snprintf( path, sizeof( path ), "%s/library_getup_%03d.bin", dir, m );
		bool good = up && low <= GETUP_LOW && refell == false && stood >= GETUP_STOOD;
		if ( good && Write( path, frames, frame ) )
		{
			written += 1;
		}
		char how[64] = "knocked down";
		if ( fall.kind != 0 )
		{
			snprintf( how, sizeof( how ), "hit with %.0f N s on bone %d", (double)fall.impulse, fall.bone );
		}
		printf( "%s: %s, %s at %.1f m/s; %d frames, the pelvis %.2f m high at the start, %s\n", path,
				good ? "written" : "left out", how, (double)fall.speed, frame, (double)low,
				down == false	 ? "did not fall"
				: up == false	 ? "did not get up"
				: low > GETUP_LOW ? "woke up standing"
				: refell		 ? "fell again"
				: stood >= GETUP_STOOD ? "stood up"
									   : "did not stand" );
		DestroyScene( &s );
	}
	free( frames );
	printf( "%d of %d falls written\n", written, count );
	nbDestroyMotionBank( getUpBank );
	nbDestroyMotionBank( bank );
	return 0;
}

// The network at getting up: how long after a fall the figure has, how long it is watched after it stood, and for how
// long at least a try has to have gone on to tell how one ends
#define GETUP_TIME 20.0f
#define GETUP_AFTER 2.0f

static int GetUpTracked( int count, uint32_t seed )
{
	const nbTracker* network = tracker;
	int first = 0, stood = 0, tries = 0, without = 0, refell = 0, lost = 0, never = 0;
	// First tries lost in their first second, while the pose the figure lay in fades into the recording, and later, the
	// pelvis never higher than half as high as standing and higher
	int soon = 0, low = 0, rising = 0;
	float* lostAfter = malloc( sizeof( float ) * 4096 );
	float* lostHigh = malloc( sizeof( float ) * 4096 );
	float* took = malloc( sizeof( float ) * (size_t)b3MaxInt( count, 1 ) );
	double off = 0.0;
	int offs = 0;
	for ( int m = 0; m < count; ++m )
	{
		// Up to the fall without the network, so that the falls are the same for every network
		tracker = NULL;
		Scene s;
		int made = CreateScene( &s, 1, 1 );
		tracker = (nbTracker*)network;
		if ( made == 0 )
		{
			printf( "the figure could not be made\n" );
			return 1;
		}
		nbFigureId f = s.figures[0];
		nbFigure_SetGetUp( f, getUpBank, network );
		Fall fall = DrawFall( &seed );
		float stand = 0.0f, high = 0.0f, upright = 0.0f;
		bool trying = false, isUp = false;
		int mine = 0, began = 0, stoodAt = -1, limit = fall.knockAt + (int)( GETUP_TIME * RATE );
		for ( int step = 0; step < limit; ++step )
		{
			DoFall( f, &fall, step, (uint32_t)( m + 1 ), &stand );
			nbWorld_Step( s.world, 1.0f / RATE, nbGetSubStepCount( RATE ) );
			if ( step <= fall.knockAt )
			{
				continue;
			}
			nbFigureState state = nbFigure_GetState( f );
			nbFigureInfo info = nbFigure_GetInfo( f );
			float pelvis = (float)b3Body_GetPosition( nbFigure_GetBody( f, nb_humanoidPelvis ) ).y;
			if ( isUp )
			{
				if ( state != nb_figureTracked )
				{
					refell += 1;
					break;
				}
				if ( step - stoodAt >= (int)( GETUP_AFTER * RATE ) )
				{
					break;
				}
				continue;
			}
			if ( trying == false && state == nb_figureTracked && info.getUpAfterBank )
			{
				trying = true;
				began = step;
				high = 0.0f;
				upright = 0.0f;
				mine += 1;
			}
			else if ( trying == false && ( state == nb_figureGettingUp || state == nb_figureAnimated ) )
			{
				// With the clips of the library, for want of room, or the bank without the network
				without += 1;
				break;
			}
			if ( trying == false )
			{
				continue;
			}
			if ( state != nb_figureTracked )
			{
				if ( lost < 4096 )
				{
					lostAfter[lost] = (float)( step - began ) / RATE;
					lostHigh[lost] = high;
					lost += 1;
				}
				if ( mine == 1 )
				{
					soon += step - began < RATE ? 1 : 0;
					low += step - began >= RATE && high <= 0.5f * stand ? 1 : 0;
					rising += step - began >= RATE && high > 0.5f * stand ? 1 : 0;
				}
				trying = false;
				continue;
			}
			off += (double)nbFigure_GetTrackError( f );
			offs += 1;
			high = b3MaxFloat( high, pelvis );
			upright = pelvis > STOOD_SHARE * stand ? upright + 1.0f / RATE : 0.0f;
			if ( upright >= GETUP_STOOD )
			{
				isUp = true;
				stoodAt = step;
				took[stood] = (float)( step - fall.knockAt ) / RATE;
				stood += 1;
				first += mine == 1 ? 1 : 0;
			}
		}
		tries += mine;
		never += mine == 0 ? 1 : 0;
		DestroyScene( &s );
	}
	printf( "getup: %d falls, stood at the first try %d, within %.0f s %d, tries %d, without the network %d, never tried %d, "
			"fell again within %.0f s %d\n",
			count, first, (double)GETUP_TIME, stood, tries, without, never, (double)GETUP_AFTER, refell );
	printf( "tries lost %d: after %.2f s in the median, the pelvis up to %.2f m high; stood %.1f s after the fall in the "
			"median; the farthest body %.3f m from the animation in the mean\n",
			lost, lost > 0 ? (double)Percentile( lostAfter, lost, 0.5f ) : 0.0,
			lost > 0 ? (double)Percentile( lostHigh, lost, 0.5f ) : 0.0,
			stood > 0 ? (double)Percentile( took, stood, 0.5f ) : 0.0, offs > 0 ? off / offs : 0.0 );
	printf( "first tries lost: %d in the first second, %d later still low, %d while rising\n", soon, low, rising );
	free( lostAfter );
	free( lostHigh );
	free( took );
	return 0;
}

// How fast a foot that stands slides in the recordings of the bank themselves, played frame by frame on the bones of
// the humanoid of 1.8 m: the measure the figure that walks after the bank is held to
static int Raw( void )
{
	nbBoneDef bones[BONES];
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, BONES );
	nbMotionBankInfo info = nbMotionBank_GetInfo( bank );
	float* slides = malloc( sizeof( float ) * 2 * (size_t)info.frameCount );
	int count = 0;
	for ( int m = 0; m < info.motionCount; ++m )
	{
		int start = nbMotionBank_GetMotionStart( bank, m ), frames = nbMotionBank_GetMotionFrames( bank, m );
		b3Vec3 before[2] = { b3Vec3_zero, b3Vec3_zero };
		bool downBefore[2] = { false, false };
		for ( int i = 0; i < frames; ++i )
		{
			b3Quat pose[BONES];
			b3Transform root;
			bool down[2];
			nbMotionBank_GetFrame( bank, start + i, pose, BONES, &root, down );
			b3Vec3 p[BONES];
			b3Quat q[BONES];
			for ( int b = 0; b < BONES; ++b )
			{
				int up = bones[b].parent;
				if ( up < 0 )
				{
					p[b] = root.p;
					q[b] = root.q;
					continue;
				}
				q[b] = b3NormalizeQuat( b3MulQuat( q[up], b3MulQuat( bones[b].restTransform.q, pose[b] ) ) );
				p[b] = b3Add( p[up], b3RotateVector( q[up], bones[b].restTransform.p ) );
			}
			for ( int k = 0; k < 2; ++k )
			{
				int foot = k == 0 ? nb_humanoidFootLeft : nb_humanoidFootRight;
				b3Vec3 c = b3Add( p[foot], b3RotateVector( q[foot], bones[foot].center ) );
				if ( down[k] && downBefore[k] )
				{
					b3Vec3 d = b3Sub( c, before[k] );
					slides[count++] = sqrtf( d.x * d.x + d.z * d.z ) * info.frameRate;
				}
				before[k] = c;
				downBefore[k] = down[k];
			}
		}
	}
	float slide50 = Percentile( slides, count, 0.5f );
	float slide95 = Percentile( slides, count, 0.95f );
	printf( "raw      slides %.3f / %.3f m/s over %d frames of standing feet\n", (double)slide50, (double)slide95, count );
	free( slides );
	return 0;
}

int main( int argc, char** argv )
{
	int a = 1;
	while ( a + 1 < argc && strcmp( argv[a], "--track" ) == 0 )
	{
		FILE* file = fopen( argv[a + 1], "rb" );
		if ( file == NULL )
		{
			printf( "no file %s\n", argv[a + 1] );
			return 1;
		}
		fseek( file, 0, SEEK_END );
		long size = ftell( file );
		fseek( file, 0, SEEK_SET );
		unsigned char* bytes = malloc( (size_t)size );
		size_t got = fread( bytes, 1, (size_t)size, file );
		fclose( file );
		tracker = got == (size_t)size ? nbCreateTracker( bytes, (size_t)size ) : NULL;
		free( bytes );
		if ( tracker == NULL )
		{
			printf( "the library does not take %s\n", argv[a + 1] );
			return 1;
		}
		a += 2;
	}
	if ( a + 1 < argc && strcmp( argv[a], "--bank" ) == 0 )
	{
		FILE* file = fopen( argv[a + 1], "rb" );
		if ( file == NULL )
		{
			printf( "no file %s\n", argv[a + 1] );
			return 1;
		}
		fseek( file, 0, SEEK_END );
		long size = ftell( file );
		fseek( file, 0, SEEK_SET );
		unsigned char* bytes = malloc( (size_t)size );
		size_t got = fread( bytes, 1, (size_t)size, file );
		fclose( file );
		bank = got == (size_t)size ? nbCreateMotionBank( bytes, (size_t)size ) : NULL;
		free( bytes );
		if ( bank == NULL )
		{
			printf( "the library does not take %s\n", argv[a + 1] );
			return 1;
		}
		a += 2;
	}
	if ( a + 1 < argc && strcmp( argv[a], "--getup" ) == 0 )
	{
		FILE* file = fopen( argv[a + 1], "rb" );
		if ( file == NULL )
		{
			printf( "no file %s\n", argv[a + 1] );
			return 1;
		}
		fseek( file, 0, SEEK_END );
		long size = ftell( file );
		fseek( file, 0, SEEK_SET );
		unsigned char* bytes = malloc( (size_t)size );
		size_t got = fread( bytes, 1, (size_t)size, file );
		fclose( file );
		getUpBank = got == (size_t)size ? nbCreateMotionBank( bytes, (size_t)size ) : NULL;
		free( bytes );
		if ( getUpBank == NULL )
		{
			printf( "the library does not take %s\n", argv[a + 1] );
			return 1;
		}
		a += 2;
	}
	if ( a + 2 < argc && strcmp( argv[a], "--corrections" ) == 0 )
	{
		followOn = atoi( argv[a + 1] ) != 0;
		reachOn = atoi( argv[a + 2] ) != 0;
		a += 3;
	}
	if ( a + 2 < argc && strcmp( argv[a], "--toggle" ) == 0 )
	{
		toggleOn = (float)atof( argv[a + 1] );
		toggleOff = (float)atof( argv[a + 2] );
		toggling = tracker != NULL;
		a += 3;
	}
	if ( a + 3 < argc && strcmp( argv[a], "--push" ) == 0 )
	{
		pushAcross = (float)atof( argv[a + 1] );
		pushUp = (float)atof( argv[a + 2] );
		pushSpin = (float)atof( argv[a + 3] );
		pushing = tracker != NULL;
		if ( pushing == false )
		{
			printf( "--push needs --track: only a figure the network drives is pushed\n" );
			return 1;
		}
		a += 4;
		char* end = NULL;
		if ( a + 1 < argc && ( strtod( argv[a], &end ), end != argv[a] && *end == 0 ) )
		{
			pushSoonest = (float)atof( argv[a] );
			pushLatest = (float)atof( argv[a + 1] );
			a += 2;
		}
		if ( pushSoonest <= 0.0f || pushLatest < pushSoonest )
		{
			printf( "--push: SOONEST above 0 and LATEST not below it\n" );
			return 1;
		}
	}
	if ( a >= argc )
	{
		printf( "nebenan_match_check [--track TRACKER] [--bank FILE] [--toggle ON OFF] [--push ACROSS UP SPIN [SOONEST LATEST]] "
				"program [walk [run]] | random COUNT SECONDS [SEED] | pad COUNT SECONDS [SEED] | cost FIGURES SECONDS [SEED [THREADS]] | "
				"raw | "
				"corpus DIR COUNT SECONDS [SEED [hard|pad]] | getup DIR COUNT [SEED] (with --getup FILE) | "
				"getup COUNT [SEED] (with --getup FILE and --track)\n" );
		return 1;
	}

	Part parts[4096];
	int count = 0;
	if ( strcmp( argv[a], "raw" ) == 0 && bank != NULL )
	{
		int result = Raw();
		nbDestroyMotionBank( bank );
		return result;
	}
	if ( strcmp( argv[a], "getup" ) == 0 && a + 2 < argc && bank != NULL && getUpBank != NULL && tracker == NULL )
	{
		return GetUpCorpus( argv[a + 1], atoi( argv[a + 2] ), a + 3 < argc ? (uint32_t)atoi( argv[a + 3] ) : 1u );
	}
	if ( strcmp( argv[a], "getup" ) == 0 && a + 1 < argc && bank != NULL && getUpBank != NULL && tracker != NULL )
	{
		int result = GetUpTracked( atoi( argv[a + 1] ), a + 2 < argc ? (uint32_t)atoi( argv[a + 2] ) : 1u );
		nbDestroyMotionBank( getUpBank );
		nbDestroyMotionBank( bank );
		return result;
	}
	if ( strcmp( argv[a], "corpus" ) == 0 && a + 3 < argc && bank != NULL && tracker == NULL )
	{
		return Corpus( argv[a + 1], atoi( argv[a + 2] ), (float)atof( argv[a + 3] ),
					   a + 4 < argc ? (uint32_t)atoi( argv[a + 4] ) : 1u, a + 5 < argc && strcmp( argv[a + 5], "hard" ) == 0,
					   a + 5 < argc && strcmp( argv[a + 5], "pad" ) == 0 );
	}
	if ( strcmp( argv[a], "program" ) == 0 )
	{
		float walk = a + 1 < argc ? (float)atof( argv[a + 1] ) : 0.8f;
		float run = a + 2 < argc ? (float)atof( argv[a + 2] ) : 1.4f;
		for ( int p = 0; p < PROGRAM_COUNT; ++p )
		{
			parts[count] = program[p];
			float share = strcmp( program[p].name, "run" ) == 0 ? run : walk;
			parts[count].velocity = b3MulSV( share, program[p].velocity );
			count += 1;
		}
	}
	else if ( strcmp( argv[a], "random" ) == 0 && a + 2 < argc )
	{
		int motions = atoi( argv[a + 1] );
		float seconds = (float)atof( argv[a + 2] );
		uint32_t seed = a + 3 < argc ? (uint32_t)atoi( argv[a + 3] ) : 1u;
		pushSeed = seed ^ 0x9e3779b9u;
		for ( int m = 0; m < motions; ++m )
		{
			float t = 0.0f;
			while ( t < seconds && count < 4096 )
			{
				parts[count] = RandomPart( &seed );
				t += parts[count].seconds;
				count += 1;
			}
		}
	}
	else if ( strcmp( argv[a], "pad" ) == 0 && a + 2 < argc )
	{
		int motions = atoi( argv[a + 1] );
		float seconds = (float)atof( argv[a + 2] );
		uint32_t seed = a + 3 < argc ? (uint32_t)atoi( argv[a + 3] ) : 1u;
		pushSeed = seed ^ 0x9e3779b9u;
		float angle = 0.0f;
		bool moving = false;
		for ( int m = 0; m < motions; ++m )
		{
			float t = 0.0f;
			while ( t < seconds && count < 4096 )
			{
				parts[count] = PadPart( &seed, &angle, &moving );
				t += parts[count].seconds;
				count += 1;
			}
		}
	}
	else if ( strcmp( argv[a], "cost" ) == 0 && a + 2 < argc )
	{
		int figures = b3ClampInt( atoi( argv[a + 1] ), 1, 64 );
		float seconds = (float)atof( argv[a + 2] );
		uint32_t seed = a + 3 < argc ? (uint32_t)atoi( argv[a + 3] ) : 1u;
		int threads = a + 4 < argc ? b3ClampInt( atoi( argv[a + 4] ), 1, NB_MAX_WORKERS ) : 1;
		Scene s;
		if ( CreateScene( &s, figures, threads ) == 0 )
		{
			return 1;
		}
		int steps = b3MaxInt( (int)( seconds * RATE ), 1 );
		float* took = malloc( sizeof( float ) * (size_t)steps );
		Part current[64];
		float left[64] = { 0 };
		double total = 0.0;
		for ( int step = 0; step < steps; ++step )
		{
			for ( int i = 0; i < figures; ++i )
			{
				if ( left[i] <= 0.0f )
				{
					current[i] = RandomPart( &seed );
					left[i] = current[i].seconds;
				}
				left[i] -= 1.0f / RATE;
				nbSteer steer = { current[i].velocity, current[i].heading, current[i].faceVelocity, false };
				if ( tracker != NULL && nbFigure_GetState( s.figures[i] ) == nb_figureAnimated )
				{
					nbFigure_TrackAnimation( s.figures[i], tracker );
				}
				nbFigure_Steer( s.figures[i], &steer );
			}
			uint64_t ticks = b3GetTicks();
			nbWorld_Step( s.world, 1.0f / RATE, nbGetSubStepCount( RATE ) );
			took[step] = b3GetMilliseconds( ticks );
			total += 1.0e-3 * (double)took[step];
		}
		int tracked = 0;
		for ( int i = 0; i < figures; ++i )
		{
			tracked += nbFigure_GetState( s.figures[i] ) == nb_figureTracked ? 1 : 0;
		}
		char on[32] = "one thread";
		if ( threads > 1 )
		{
			snprintf( on, sizeof( on ), "%d threads", threads );
		}
		printf( "%d figures %s%s, %.3f ms a step of the world on %s, %d tracked at the end\n", figures,
				bank != NULL ? "after the bank" : "with the gait", tracker != NULL ? " with the network" : "",
				1000.0 * total / steps, on, tracked );
		qsort( took, (size_t)steps, sizeof( float ), CompareFloats );
		printf( "the slowest step in a hundred %.3f ms, bones at the end 0x%08x\n", (double)took[( 99 * ( steps - 1 ) ) / 100],
				Hash( &s ) );
		free( took );
		DestroyScene( &s );
		nbDestroyMotionBank( bank );
		return 0;
	}
	else
	{
		printf( "unknown form\n" );
		return 1;
	}

	uint32_t one, again, four;
	if ( Run( parts, count, 1, &one, true ) == 0 || Run( parts, count, 1, &again, false ) == 0 ||
		 Run( parts, count, 4, &four, false ) == 0 )
	{
		printf( "the figure could not be made\n" );
		return 1;
	}
	printf( "bones at the end 0x%08x, again 0x%08x, with four threads 0x%08x: %s\n", one, again, four,
			one == again && one == four ? "the same" : "NOT the same" );
	nbDestroyMotionBank( bank );
	return one == again && one == four ? 0 : 1;
}

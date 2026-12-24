// SPDX-License-Identifier: MIT
// Nebenan - polygonal real-time destruction for Box3D

#pragma once

#include "base.h"

#include "box3d/types.h"

/**
 * @defgroup ids Ids
 * Handles to destruction objects. Ids are small value types that carry a generation,
 * so stale ids are detected instead of silently referring to reused memory.
 * @{
 */

/// Destruction world id. References a destruction world attached to one Box3D world.
typedef struct nbWorldId
{
	uint16_t index1;
	uint16_t generation;
} nbWorldId;

/// A destructible structure: one or more convex pieces that share a support graph.
typedef struct nbDestructibleId
{
	int32_t index1;
	uint16_t world0;
	uint16_t generation;
} nbDestructibleId;

/// A chunk is a single convex polyhedron. Every chunk owns exactly one Box3D hull shape.
typedef struct nbChunkId
{
	int32_t index1;
	uint16_t world0;
	uint16_t generation;
} nbChunkId;

/// Destructibles the workers prepare in the background, see nbStartCreating.
typedef struct nbCreationId
{
	int32_t index1;
	uint16_t world0;
	uint16_t generation;
} nbCreationId;

/// Loads and unloads the destructibles of a world too large to hold at once, see nbCreateStream.
typedef struct nbStreamId
{
	int32_t index1;
	uint16_t world0;
	uint16_t generation;
} nbStreamId;

/// A figure of bones on joints that an animation moves and that falls as an active ragdoll when hit hard, see
/// nbCreateFigure.
typedef struct nbFigureId
{
	int32_t index1;
	uint16_t world0;
	uint16_t generation;
} nbFigureId;

static const nbWorldId nb_nullWorldId = NB_ZERO_INIT;
static const nbDestructibleId nb_nullDestructibleId = NB_ZERO_INIT;
static const nbChunkId nb_nullChunkId = NB_ZERO_INIT;
static const nbCreationId nb_nullCreationId = NB_ZERO_INIT;
static const nbStreamId nb_nullStreamId = NB_ZERO_INIT;
static const nbFigureId nb_nullFigureId = NB_ZERO_INIT;

/// Use these to test for null. Example: `if ( NB_IS_NULL( chunkId ) ) { ... }`
#define NB_IS_NULL( id ) ( ( id ).index1 == 0 )

/// Use these to test for non-null.
#define NB_IS_NON_NULL( id ) ( ( id ).index1 != 0 )

/// Compare two ids for equality.
#define NB_ID_EQUALS( id1, id2 ) ( ( id1 ).index1 == ( id2 ).index1 && ( id1 ).generation == ( id2 ).generation )

/** @} */

/**
 * @defgroup material Material
 * @{
 */

/// Physical and fracture properties of a destructible material.
typedef struct nbMaterial
{
	/// Mass density in kg/m^3. Concrete is about 2400, brick 1900, wood 600.
	float density;

	/// Coulomb friction coefficient of the chunk shapes.
	float friction;

	/// Coefficient of restitution of the chunk shapes.
	float restitution;

	/// Damage needed to break one square meter of bond area. Bonds are the glued faces between chunks.
	/// Larger values make the material tougher.
	float strength;

	/// Typical edge length of the fragments created at the center of an impact, in meters.
	float fragmentSize;

	/// Fragments with a smaller volume are removed, in cubic meters.
	float minFragmentVolume;

	/// Maximum number of times a chunk can be refined by runtime fracture. Limits how deep the
	/// fracture hierarchy can go around repeated impacts.
	int maxDepth;

	/// User material id stored on the Box3D shapes. It is reported by ray casts and contact events.
	uint64_t userMaterialId;
} nbMaterial;

/// Maximum number of different materials in one destructible.
#define NB_MAX_MATERIALS 8

/** @} */

/**
 * @defgroup destructible Destructible
 * @{
 */

/// An anchor plane in the local frame of a destructible. Chunks that touch the half space
/// `dot(normal, x) <= offset` are glued to the world. Chunks without a path of intact bonds to an
/// anchored chunk collapse.
typedef struct nbAnchorPlane
{
	b3Vec3 normal;
	float offset;
} nbAnchorPlane;

/// Maximum number of anchor planes per destructible.
#define NB_MAX_ANCHORS 8

/// A box cut out of a piece, a window or a door. In the frame of the piece, along its axes.
typedef struct nbOpening
{
	/// Center in the frame of the piece.
	b3Vec3 center;

	/// Half extents along the axes of the piece.
	b3Vec3 halfExtents;
} nbOpening;

/// A convex piece of a destructible. Pieces are given in the local frame of the destructible.
/// Touching faces of different pieces are bonded together automatically.
typedef struct nbPieceDef
{
	/// Points of the convex piece. The convex hull of the points is used.
	/// Leave null to make a box from halfExtents and transform.
	const b3Vec3* points;

	/// Number of points.
	int pointCount;

	/// Half extents of a box piece. Used when points is null.
	b3Vec3 halfExtents;

	/// Local transform of the piece within the destructible.
	b3Transform transform;

	/// Render material id of the outer surface of this piece.
	uint8_t surfaceMaterial;

	/// Render material id of the fracture surfaces created inside this piece.
	uint8_t interiorMaterial;

	/// Material of this piece, null for the material of the destructible. A destructible holds up to
	/// NB_MAX_MATERIALS different materials. A bond between two materials is as strong as the weaker one.
	const nbMaterial* material;

	/// Pre-fracture of this piece into Voronoi cells of roughly this size, in meters. Zero takes the cell
	/// size of the destructible, a negative value keeps the piece a single chunk.
	float cellSize;

	/// Boxes cut out of the piece, windows and doors. With a cell size the piece is cut into cells first
	/// and the openings out of the cells, so the cells run around the openings and cracks do not follow
	/// their edges. Without, the piece is cut into convex parts around them. The faces of the openings
	/// get the surface material.
	const nbOpening* openings;

	/// Number of openings.
	int openingCount;
} nbPieceDef;

/// Destructible definition. Must be initialized with nbDefaultDestructibleDef.
typedef struct nbDestructibleDef
{
	/// World position of the destructible frame.
	b3Pos position;

	/// World rotation of the destructible frame.
	b3Quat rotation;

	/// Material of the pieces that do not have their own.
	nbMaterial material;

	/// Static destructibles are glued to the world through their anchors. Dynamic destructibles
	/// start as a free rigid body.
	bool isStatic;

	/// Anchor planes in the local frame. If none are given a static destructible is anchored
	/// at its lowest point along local -Y.
	nbAnchorPlane anchors[NB_MAX_ANCHORS];

	/// Number of anchor planes.
	int anchorCount;

	/// Optional pre-fracture of every piece into Voronoi cells of roughly this size, in meters.
	/// Zero starts every piece as a single chunk. Runtime fracture refines chunks around impacts
	/// either way.
	float cellSize;

	/// Seed for the deterministic fracture patterns and the values every storey picks, see nbStoreyCollapse.
	uint32_t seed;

	/// Collision filter of the chunk shapes.
	b3Filter filter;

	/// Collisions of dynamic chunks with other shapes can damage both sides.
	bool enableCollisionDamage;

	/// User data.
	void* userData;

	/// Used internally to detect a valid definition. DO NOT SET.
	int internalValue;
} nbDestructibleDef;

/** @} */

/**
 * @defgroup impact Impact
 * @{
 */

/// Describes an impact such as a bullet hit or an explosion.
typedef struct nbImpactDef
{
	/// Impact point in world space.
	b3Pos point;

	/// Direction of the incoming projectile in world space. Fragments behind the surface are ejected
	/// along it. Use zero for an explosion that ejects radially.
	b3Vec3 direction;

	/// Optional surface normal at the impact point in world space. Fragments near the surface spall
	/// back out along it, like the crater of a bullet hole. nbWorld_CastImpact fills it in.
	b3Vec3 normal;

	/// Damage radius in meters. Chunks overlapping this sphere are refined and damaged.
	float radius;

	/// Damage at the impact center. Damage falls off to zero at the radius.
	/// A bond breaks when its accumulated damage exceeds material strength times bond area.
	float damage;

	/// Speed of the fragments ejected at the impact center in meters per second.
	float ejectSpeed;

	/// Number of fragments created by runtime fracture around the impact center.
	/// Zero derives the count from the material fragment size and the damaged volume.
	int fragmentCount;

	/// Impulse per square meter of surface with which a Box3D explosion pushes every body around the impact after the
	/// fracture, see b3World_Explode, with the damage radius as its radius and falloff. Nebenan pushes the loose debris in
	/// the blast by itself, the explosion also reaches every other body, like the props and characters of a game, and the
	/// fresh fragments. Zero, the default, starts no explosion. The grenades of the demo take 40 times the eject speed.
	float explosionImpulse;

	/// Limit the impact to one destructible. Null affects all destructibles.
	nbDestructibleId destructibleId;
} nbImpactDef;

/// What an impact did.
typedef struct nbImpactResult
{
	/// Chunks that were split by runtime Voronoi fracture.
	int fracturedChunkCount;

	/// New chunks created by the fracture.
	int createdChunkCount;

	/// Bonds broken by damage.
	int brokenBondCount;

	/// Chunks that changed from glued to free.
	int detachedChunkCount;

	/// New rigid bodies created for debris and collapsing parts.
	int createdBodyCount;

	/// Time in milliseconds from the start of the fracture until all cells are done. The workers draw the fracture
	/// sites and compute the Voronoi cells and their hulls, the calling thread brings the rubble in reach back to
	/// life meanwhile.
	float fractureTime;

	/// Total time of the impact in milliseconds.
	float totalTime;
} nbImpactResult;

/** @} */

/**
 * @defgroup world World
 * @{
 */

/// Maximum number of fracture workers.
#define NB_MAX_WORKERS 32

/// A pool of threads Nebenan and Box3D can share, see nbCreateTaskSystem
typedef struct nbTaskSystem nbTaskSystem;

/// How the storeys of a building give way, see nbWorldDef::storeyCollapse. Every storey picks its own values between the
/// lower and the upper end of each range at creation, from the seed of its building, see nbDestructibleDef::seed, the
/// same for the same building every time. Equal ends give every storey the same.
typedef struct nbStoreyCollapse
{
	/// A storey gives way once this fraction of the walls it had at creation is destroyed. Zero turns it off.
	float damageMin;
	float damageMax;

	/// Of the walls that are left in a storey that gives way, this fraction stays where it is without a push. Zero
	/// throws all of the walls out, one keeps them all.
	float residueMin;
	float residueMax;
} nbStoreyCollapse;

/// Destruction world definition. Must be initialized with nbDefaultWorldDef.
typedef struct nbWorldDef
{
	/// The Box3D world that simulates the chunks. Required.
	b3WorldId physicsWorld;

	/// Maximum number of debris bodies that move. Beyond it the slowest debris that lies on something freezes into rubble
	/// right away: first what lies on the ground, a structure or rubble, then what lies slowly on moving pieces, which
	/// bring it back to life once they move away. Debris in flight never freezes, it would hang in the air, so after a
	/// large blast more debris moves until it lands. Debris is never removed, this only bounds the work of the Box3D step.
	int maxDebrisBodies;

	/// Debris that has come to rest turns into static rubble. It stays where it is and costs the physics step nothing.
	/// Anything that hits it hard or moves away from under it brings it back to life.
	bool enableRubble;

	/// Speed in meters per second below which debris counts as slow. Rest detection follows the reference engine: a piece
	/// comes to rest once it stayed at four times this speed at most for debrisRestTime, or once its mean position held
	/// still for 2 s while the solver kept rocking it. It freezes into rubble when it lies on the ground, a structure or
	/// rubble, or on a resting piece that does, so piles freeze from the bottom up. Box3D also puts whole islands to sleep
	/// that stay slower than this.
	float debrisSleepThreshold;

	/// Seconds a slow piece must stay near one pose before it counts as at rest, at most 1 s. Near means within 0.1 m/s
	/// times this time, counting rotation as the way its farthest corner moves: 1 cm at the default of 0.1 s. Under heavy
	/// fire almost half of the moving debris only waits out this time, so a shorter one keeps fewer bodies and contacts in
	/// the Box3D step. It can also stop a small piece that only paused while it tumbled.
	float debrisRestTime;

	/// Box3D sweeps a moving body against static shapes so it cannot pass through a wall within one step, see
	/// b3BodyDef::safetyFactor. Debris is swept once it moves this far in one step, in meters, or twice the radius of the
	/// largest sphere in its thinnest chunk if that is less, and large debris no later than Box3D sweeps it by default,
	/// once it moves half that radius. Debris that moves less sinks into a wall by less than its own size and is pushed
	/// back out the way it came. Keep it below the thickness of the thinnest wall. Zero keeps Box3D's default.
	float debrisSweepDistance;

	/// Debris that falls below this height along the gravity direction has left the world and is removed, in meters.
	float killDepth;

	/// A load check for structures without floors, like a single wall or a bridge. Buildings with floors never take it,
	/// they only give way storey by storey, see storeyCollapse. The load of every chunk flows along its bonds to the
	/// anchors, and a bond fails when the force through it exceeds its area times the strength of the weaker material,
	/// or the bending of an overhang exceeds what the shape of the bond carries. The part that loses its way to the
	/// anchors falls as one piece, and a chunk crushed under too much weight bursts into fragments. A part of such a
	/// structure that lands hard breaks in two, with or without the check. Lower values let structures give way
	/// sooner, one is the default. Zero turns the check off: a structure then only loses what is cut off from its
	/// anchors. Change it at run time with nbWorld_SetSupportScale.
	float supportScale;

	/// How the storeys of a static building give way, on any floor and whatever the walls could still carry: once the
	/// storey lost the damage of its walls, part of the walls that are left stays where it is without a push, broken
	/// into its cells. When the damage lies mostly on one side, they are cells on the strongest side, and those bonded to
	/// what is below stay with it, an anchor the part above tilts over. When the damage is spread around, they are cells
	/// picked at random that mostly come loose. The rest of the walls flies out, and everything above comes down in one
	/// piece onto what stayed and tilts over it as gravity and contacts make it, or stays on its loose cells until hits
	/// clear them away. Nothing else of a building collapses, no wall above a hole and no floor, only what is cut off from
	/// the anchors falls. Floors are the flat pieces of a destructible, at most a quarter as high along its local Y axis
	/// as they are wide in both other directions, and a storey is the room under a floor. By default a storey gives way at
	/// 17 to 31 percent of its walls destroyed, and all of the walls that are left stay, so nothing flies out. Change it
	/// at run time with nbWorld_SetStoreyCollapse.
	nbStoreyCollapse storeyCollapse;

	/// The same for the top storey of a building, the one under the roof. By default it gives way at 18 to 25 percent of
	/// its walls destroyed, and all of the walls that are left stay.
	nbStoreyCollapse topStoreyCollapse;

	/// Minimum approach speed for collision damage in meters per second.
	float collisionSpeedThreshold;

	/// Scales the collision energy (Joule) into damage.
	float collisionDamageScale;

	/// Damage radius of a collision is this scale times the cube root of the collision energy (Joule).
	float collisionRadiusScale;

	/// Maximum number of collision impacts processed per update of 1/60 s, in proportion for other steps, see stepRate.
	/// Limits worst case frame time. Impacts of figures go first, then the strongest. A figure makes one impact of all the
	/// contacts of its bones with a part of a destructible in a step, see nbRigDef::enableCollisionDamage.
	int maxCollisionImpactsPerUpdate;

	/// Upper bound for the fragments one impact creates. Bounds the cost of large explosions.
	int maxFragmentsPerImpact;

	/// Multiplies the fragment size of every material. The number of pieces an impact creates falls with the
	/// square of the fragment size, and with it the bodies, contacts and meshes: twice the size halves the
	/// cost of mass destruction. Change it at run time with nbWorld_SetFragmentScale.
	float fragmentScale;

	/// Fraction of the approach speed a body keeps when it breaks through a chunk. Box3D resolves the
	/// contact before the fracture happens, so without this a cannonball would bounce off the debris. A figure keeps it
	/// as far as the chunks under its contacts broke away, by their impulses: every bone gets back up to this share of
	/// its own speed toward the wall from before the step, all together no more than this share of the momentum of the
	/// figure, so it goes on through the hole in the pose it flew in and gains nothing.
	float collisionPassThrough;

	/// Number of threads that work on an impact, including the calling thread. They estimate how much of each
	/// chunk the impact damages, draw the fracture sites and compute the Voronoi cells and hulls, and the networks
	/// of the figures that decide in an update think on them, see nbFigure_TrackAnimation. Clamped to
	/// [1, NB_MAX_WORKERS]. Above 1, Nebenan uses the task callbacks below, or starts its own threads
	/// when none are given. Neither the fracture result nor what a network gives out depends on the number of workers.
	int workerCount;

	/// Optional pool of threads from nbCreateTaskSystem, shared with Box3D. Takes precedence over enqueueTask and
	/// finishTask. Nebenan prepares the destructibles of nbStartCreating there after all other tasks.
	nbTaskSystem* taskSystem;

	/// Optional task system. The signatures are the ones of Box3D, so one task system can serve both.
	/// Nebenan enqueues at most workerCount - 1 tasks at a time and finishes all of them before it
	/// enqueues more or returns. Only nbStartCreating leaves tasks running, one per destructible, until
	/// nbFinishCreating. The allocator set with nbSetAllocator must be thread safe when workers are used.
	b3EnqueueTaskCallback* enqueueTask;

	/// Finishes a task returned by enqueueTask.
	b3FinishTaskCallback* finishTask;

	/// User context passed to enqueueTask and finishTask.
	void* userTaskContext;

	/// nbWorld_Step takes the step on a thread of its own and returns right away, so the program draws its frame while
	/// the physics runs. The thread that called it waits for the step as soon as it calls a function of Nebenan or
	/// Box3D for the worlds again. Nothing else changes, the worlds end up the same to the bit as with the step on the
	/// calling thread. The allocators of Nebenan and Box3D must be thread safe. The workers of a step wait for their
	/// next task without sleeping, so leave the thread that draws a hardware thread of its own. It pays off when the
	/// program has enough to do meanwhile: the threads of the step share the cores with the program, and a stage of the
	/// step waits for its slowest worker, so the step loses time while the program runs. A program that does little
	/// between its steps runs faster without. On by default, see nbWorld_SetAsyncStep.
	bool asyncStep;

	/// Steps per second of nbWorld_Advance, 60 by default. Every step gets as many substeps as make 240 per second, see
	/// nbGetSubStepCount, so the solver works the same at any rate, and the limits per update, like
	/// maxCollisionImpactsPerUpdate, grow and shrink with the step, so the world takes as much per second. The pair search,
	/// the collision and the update run once per step: a lower rate costs less per second, but contacts and hits come up
	/// to a step later and fast debris passes through other debris more easily. A higher rate is more exact and costs more.
	/// The results are the same with any number of threads at every rate. Clamped to [10, 240], change it at run time
	/// with nbWorld_SetStepRate.
	float stepRate;

	/// Used internally to detect a valid definition. DO NOT SET.
	int internalValue;
} nbWorldDef;

/// A function of the program that nbWorld_RunAfterStep runs after the steps of nbWorld_Step
typedef void nbAfterStepFcn( void* context );

/// A body that hit a destructible hard enough to damage it, see nbWorldDef::collisionSpeedThreshold. A figure that hits
/// a part of a destructible with several of its bones in one step makes one collision of all their contacts with it.
/// For sounds, effects and the game: who hit what, in which step, how hard and what broke.
typedef struct nbCollisionEvent
{
	/// The update of the world it happened in, counted from one since the world was created
	uint64_t step;

	/// The destructible that was hit, and the body of the part that was hit: the static body of the destructible for the
	/// part that stands, the body of a piece of debris. A figure makes one collision per part it hits in a step.
	nbDestructibleId destructibleId;
	b3BodyId partBodyId;

	/// The body that hit it, of a figure the bone that pushed hardest
	b3BodyId bodyId;

	/// The figure whose bones hit, null for every other body
	nbFigureId figureId;

	/// Where it hit, for a figure the middle of its contacts by their impulses, and the normal out of the destructible
	/// toward the body
	b3Pos point;
	b3Vec3 normal;

	/// How fast the body came in, in meters per second, the normal impulse of its contacts in the step in newton seconds
	/// and the energy that went into the damage in joules
	float approachSpeed;
	float impulse;
	float energy;

	/// What broke
	int brokenBondCount;
	int detachedChunkCount;

	/// The share of its speed toward the destructible the body kept to go on through it, see
	/// nbWorldDef::collisionPassThrough, of a figure by the mass of its bones. Zero where the destructible held.
	float passThrough;
} nbCollisionEvent;

/// Destruction events collected since the last call to nbWorld_GetEvents. Use them to keep a
/// renderer in sync: build meshes for created chunks, drop destroyed chunks, re-parent moved chunks and
/// rebuild the meshes of exposed chunks.
typedef struct nbEvents
{
	/// Chunks created since the last call. They may already be destroyed again, check nbChunk_IsValid.
	const nbChunkId* createdChunks;

	/// Chunks destroyed since the last call.
	const nbChunkId* destroyedChunks;

	/// Chunks that moved to a different body since the last call. Created chunks are not repeated here.
	const nbChunkId* movedChunks;

	/// Chunks that lost a bond since the last call. Faces that the bond covered may be visible now, see
	/// nbChunk_GetVisibleFaces. They may already be destroyed again, check nbChunk_IsValid.
	const nbChunkId* exposedChunks;

	int createdCount;
	int destroyedCount;
	int movedCount;
	int exposedCount;

	/// Collisions that damaged a destructible since the last call, in the order they did
	const nbCollisionEvent* collisions;
	int collisionCount;
} nbEvents;

/// A body and where to draw it, see nbWorld_GetDrawPoses
typedef struct nbDrawPose
{
	b3BodyId bodyId;
	void* userData;
	b3WorldTransform transform;
} nbDrawPose;

/// The bodies whose pose to draw changed since the last call to nbWorld_GetDrawPoses
typedef struct nbDrawPoses
{
	const nbDrawPose* poses;
	int count;
} nbDrawPoses;

/// Counters and timings of a destruction world.
typedef struct nbStats
{
	int destructibleCount;
	int chunkCount;
	int bondCount;
	int staticBodyCount;
	int dynamicBodyCount;
	int debrisCount;

	/// Debris that came to rest and became static rubble. Also counted as debris and dynamic bodies.
	int rubbleCount;

	/// Totals since the world was created. Overloaded bonds broke because they could not carry their load.
	int impactCount;
	int fractureCount;
	int createdChunkCount;
	int overloadedBondCount;

	/// Storeys that gave way, see nbWorldDef::storeyCollapse. Total since the world was created.
	int collapsedStoreyCount;

	/// Parts of structures without floors that broke in two where they landed hard, see nbWorldDef::supportScale. Total
	/// since the world was created.
	int landingSplitCount;

	/// Chunks whose physics hull needed the quickhull fallback instead of the direct build.
	int hullFallbackCount;

	/// Timings of the last update and the last impact in milliseconds.
	float updateTime;
	float lastImpactTime;
	float lastFractureTime;

	/// The Box3D step that nbWorld_Step took last, and how long the thread that called it waited for its steps the last
	/// time it had to, in milliseconds. See nbWorldDef::asyncStep.
	float stepTime;
	float waitTime;

	/// Bytes allocated by Nebenan (all worlds).
	int64_t byteCount;
} nbStats;

/// The stages of a step that nbProfile times. A stage can hold others: the step holds the pairs, the collide and the
/// solve, these hold their parts on the calling thread, and the update holds its parts. Freezing and thawing and the
/// cells of the fractures happen inside the update and the impacts.
typedef enum nbProfileStage
{
	/// The step, the update and the impacts together
	nb_profileTotal,

	/// b3World_Step with the stages of b3Profile: the pair update and the new contacts in it, which run on the calling
	/// thread alone, the contact loop and the contacts in it that begin or end touching, again on the calling thread
	/// alone, the solver with its setup and its constraints, and the finish of the bodies with the continuous collision
	nb_profileStep,
	nb_profilePairs,
	nb_profileCreateContacts,
	nb_profileCollide,

	/// The parts of the contact loop before the contacts that begin or end touching, see b3Profile::gatherContacts: the
	/// calling thread gathers the awake contacts and clears the bits of the workers, the threads update the contacts, and
	/// the calling thread merges what they found
	nb_profileGatherContacts,
	nb_profileUpdateContacts,
	nb_profileMergeContacts,
	nb_profileContactStates,
	nb_profileSolve,
	nb_profileSolverSetup,

	/// The parts of the solver setup, see b3Profile::setupPacks: the islands in packs on the calling thread, two tasks on
	/// workers that give every body and contact its pack and put the contacts in order, meanwhile the knots of the
	/// overflow on the calling thread, and its waits for the tasks
	nb_profileSetupPacks,
	nb_profileSetupTasks,
	nb_profileSetupKnots,
	nb_profileSetupWait,
	nb_profileConstraints,

	/// The part of the constraints that the calling thread spends on the overflow of Box3D's constraint graph, in the
	/// steps that solve by colors, alone but for the groups of knots that the threads solve at once, see
	/// b3Profile::overflow
	nb_profileOverflow,
	nb_profileTransforms,

	/// nbWorld_Update with its collision damage, the debris that comes to rest, the debris budget and the rubble that
	/// lost what held it
	nb_profileUpdate,
	nb_profileCollisionDamage,
	nb_profileSettle,

	/// The parts of the checks of the debris that comes to rest: the calling thread gathers the moving debris, the threads
	/// check it, then the calling thread searches what carries the quiet pieces and freezes them, with the type changes of
	/// the freezes, see nbProfile::settleWork
	nb_profileGatherMoving,
	nb_profileCheckMoving,
	nb_profileSearchSupport,
	nb_profileFreezeRubble,
	nb_profileBudget,
	nb_profileRelease,

	/// The figures in the update: their clips, the targets of their bones and joints, their hits and whether they get up,
	/// see nbCreateFigure. Their bodies, contacts and joints cost in the step.
	nb_profileFigures,

	/// Debris that freezes into rubble and rubble that comes back to life, in the update and the impacts
	nb_profileTypeChanges,

	/// nbWorld_ApplyImpact and nbWorld_CastImpact between the steps
	nb_profileImpacts,

	/// The cells of the fractures of impacts and collision damage, and those of them that the calling thread computed
	/// alone, because a fracture had too few cells for the workers
	nb_profileCells,
	nb_profileCellsAlone,

	nb_profileStageCount
} nbProfileStage;

/// Where the time of the steps went, see nbWorld_GetProfile.
typedef struct nbProfile
{
	/// The workers of the Box3D world during the steps
	int workerCount;

	/// Steps counted, and the impacts between them
	int stepCount;
	int impactCount;

	/// Milliseconds per step, see nbProfileStage
	float stages[nb_profileStageCount];

	/// Freezes into rubble and thaws back to life per step
	float freezeCount;
	float thawCount;

	/// The share of the largest awake island in the work of the solver, see b3Counters::islandWork, mean over the steps of
	/// a Box3D world with workers, and how many steps that were. colorStepCount counts the steps with more than half of
	/// the work in one island. In the others a pack gives the island to one thread, so without a team the packs with n
	/// threads take at least the larger of its share and 1/n of the work. islandFloor holds the mean of that bound over
	/// those steps for 2, 4, 8 and 16 threads.
	float largestIsland;
	float islandFloor[4];
	int islandStepCount;
	int colorStepCount;

	/// The steps in which a team of all workers solved the largest packs of islands stage by stage, while they solved the
	/// other packs whole in between, see b3Counters::teamWork, and the share of those packs in the work of the solver, mean
	/// over those steps. Box3D takes a team once the largest pack holds clearly more than the even share of a worker, and
	/// with it every further pack above that share. teamJoinStepCount counts the steps with more than one pack in the team.
	int teamStepCount;
	float teamShare;
	int teamJoinStepCount;

	/// The constraints in the overflow of Box3D's constraint graph per step, the contacts of them that Box3D solves in
	/// batches of knots, several at once, and those batches, see b3Counters::knotContactCount
	float overflowCount;
	float knotContactCount;
	float knotBatchCount;

	/// Per step the batches of knots that one thread solves in a row, the most in a group, and the copies of the knots in
	/// several groups, see b3Counters::knotGroupBatchCount. A large overflow goes into groups that the threads solve at
	/// once.
	float knotGroupBatchCount;
	float knotCopyCount;

	/// How long a sleeping worker of Nebenan took to start a task it was given, in microseconds, mean and longest, over
	/// the tasks of the impacts and the collision damage that went to the workers
	float wakeTime;
	float longestWake;
	int wakeCount;

	/// The updates whose checks of the debris that comes to rest went to the workers, the share of the moving debris the
	/// workers checked in them, mean over those updates, and how long a sleeping worker took to start them, in
	/// microseconds, mean over their tasks. The calling thread checks what the workers do not take.
	int settleSplitCount;
	float settleWorkerShare;
	float settleWakeTime;

	/// Where the constraints of the steps with a team go, timed in every eighth of them, see b3Profile::teamTime: the
	/// timed steps, and in milliseconds per timed step the time of the team, the part the calling thread spends on the
	/// overflow of the team's pack and waiting at the end of the stages, and per worker the waits for a new stage and
	/// the time on other packs. Then per timed step the stages with a barrier and how often a worker gave up its core.
	int teamSampleCount;
	float teamTime;
	float teamOverflow;
	float teamStageWait;
	float teamWorkerWait;
	float teamWorkerPacks;
	float teamStageCount;
	float teamYieldCount;

	/// How the timed steps with a team spent the stages, by what they solve and by color, mean per timed step, see
	/// b3TeamStages: how long the stages were open and how much of that the threads solved blocks or other packs,
	/// waited before they came in or after their last block, what the calling thread solved alone, and how late the
	/// workers came in.
	b3TeamStages teamStages;

	/// How long the calling thread waits for the last packs of islands, milliseconds per step
	float packWait;

	/// What a unit of the solver's work costs, sampled in every eighth step, see b3Counters::solverSample: the sampled
	/// steps, and per sampled step the work of the awake islands, see b3Counters::islandWork, the milliseconds of the
	/// constraints on the calling thread, the milliseconds all threads spent solving whole packs of islands, one thread a
	/// pack, and the work of those packs. teamSampleWork is the work of the team per step that timed it, see
	/// teamSampleCount and b3Counters::teamWork, for the time of its blocks in teamStages.
	int solverSampleCount;
	float solverWork;
	float solverConstraints;
	float packSolveTime;
	float packSolveWork;
	float teamSampleWork;

	/// How the threads spent the contact loop, timed in every eighth step, see b3Profile::collideWork: the timed steps, and
	/// in milliseconds per timed step the loop on the calling thread and, summed over its tasks, the time in blocks, of it
	/// the checks of the contacts and the narrowphase, the time before a task started, between its blocks and after it
	/// found none left, then the longest block. Then per timed step the tasks, the blocks, the tasks that found no block
	/// left, the awake contacts and those of them that needed the narrowphase.
	int collideSampleCount;
	float collideLoop;
	float collideWork;
	float collideChecks;
	float collideNarrowphase;
	float collideLate;
	float collideClaim;
	float collideDone;
	float collideLongestBlock;
	float collideTaskCount;
	float collideBlockCount;
	float collideMissedCount;
	float collideContactCount;
	float collideNarrowphaseCount;

	/// How the threads spent the checks of the update, timed in every eighth update, see nb_profileCheckMoving: the timed
	/// updates, and in milliseconds per timed update the checks on the calling thread and, summed over their tasks, the
	/// time in blocks, of it the look at what carries the quiet pieces, the time before a task started, between its blocks
	/// and after it found none left, then the longest block. Then per timed update the tasks, the blocks, the tasks that
	/// found no block left, the moving pieces, those of them that were quiet and those the calling thread checked.
	int settleSampleCount;
	float settleCall;
	float settleWork;
	float settleSupportWork;
	float settleLate;
	float settleClaim;
	float settleDone;
	float settleLongestBlock;
	float settleTaskCount;
	float settleBlockCount;
	float settleMissedCount;
	float settleMovingCount;
	float settleQuietCount;
	float settleCallerCount;

	/// From how many items the workers help with a fracture and from how many moving pieces with the checks of the update,
	/// when the profile was read. Nebenan chooses both by how fast a worker starts: the calling thread alone would take
	/// longer than three times that time. Where workers start slowly they stay at 32 and 512.
	int fractureWorkerItems;
	int settleWorkerPieces;

	/// The steps whose solver took the awake islands in packs, each pack whole on one thread or by the team, joints
	/// included, see b3Counters::packCount, and the steps with domains of large islands, see b3Counters::domainCount. The
	/// others solved color by color with a barrier after each stage: without workers, with mesh contacts or while other
	/// programs take the cores, and with awake joints in a world that keeps them out of the packs, see
	/// b3WorldDef::enableJointPacks.
	int packStepCount;
	int domainStepCount;

	/// The steps after which ragdolls were awake, see nbFigureStats::awakeRagdollCount, and the most at once. Box3D solves
	/// their joints in the packs, see packStepCount.
	int ragdollStepCount;
	int maxRagdollCount;
} nbProfile;

/// The stages of profiles measured with different numbers of workers, fitted to T(n) = serial + parallel / n
/// milliseconds per step, see nbFitScaling.
typedef struct nbScaling
{
	int profileCount;
	float serial[nb_profileStageCount];
	float parallel[nb_profileStageCount];
} nbScaling;

/** @} */

/**
 * @defgroup stream Stream
 * @{
 */

/// What a stream builds the destructible of a site from, see nbStreamDef::prepareFcn. The pointers stay valid until the
/// stream calls nbStreamDef::releaseFcn for the site.
typedef struct nbSiteDef
{
	nbDestructibleDef def;
	const nbPieceDef* pieces;
	int pieceCount;
} nbSiteDef;

/// Fill in the definition of a site the stream is about to load. Called on the thread that streams, see nbStream_Update.
typedef void nbSitePrepareFcn( int site, nbSiteDef* siteDef, void* context );

/// The stream no longer needs what nbSitePrepareFcn gave it for a site.
typedef void nbSiteReleaseFcn( int site, void* context );

/// Keep the bytes of a damaged site that goes with its rubble, a file for example. Return false if they could not be
/// kept, then the site stays in the world.
typedef bool nbSiteStoreFcn( int site, const void* data, size_t size, void* context );

/// Write the bytes kept for a site into the buffer, as many as the store got. Return false if they are gone, then the
/// stream asks again after nbStreamDef::retryTime if it still wants the site, and loads the other ones meanwhile.
typedef bool nbSiteFetchFcn( int site, void* buffer, size_t size, void* context );

/// How a stream loads and unloads the destructibles of its sites, see nbCreateStream. The distances are in meters and
/// the times in seconds of simulation.
typedef struct nbStreamDef
{
	/// A site whose center lies within this distance of a viewer is loaded, the nearest first, see nbStream_Update.
	float loadRadius;

	/// A site goes again only beyond the load radius plus this margin, so one at the edge does not come and go.
	float unloadMargin;

	/// A body that moves loads the sites whose bounds lie within this distance of its center, before it can reach them.
	float activeLoadRadius;

	/// A body that moves keeps the sites whose bounds lie within this distance of its center from going, at least
	/// activeLoadRadius.
	float activeHoldRadius;

	/// How long no body may have moved within activeHoldRadius of a site before it goes.
	float holdTime;

	/// A site that could not go yet is asked again after this time, and the store for one it could not give back.
	float retryTime;

	/// Nothing that moves or can be moved may lie within this distance of a site that goes, see nbDestructible_CanUnload
	/// and nbCanSaveDestructibles.
	float margin;

	/// Sites that start to load per update, the nearest first, and sites that go per update, of those at most saveBudget
	/// damaged ones, which go with their rubble.
	int loadBudget;
	int unloadBudget;
	int saveBudget;

	/// Updates from the start of a load in the background to the update that builds it into the world, see
	/// nbStartCreating. One suits a game, the workers have a frame. More suit updates that come back to back.
	int loadDelay;

	/// The definitions of the sites, required, and the release of what prepareFcn gave, optional.
	nbSitePrepareFcn* prepareFcn;
	nbSiteReleaseFcn* releaseFcn;

	/// Where the damaged sites go with their rubble, both or neither. Without, the stream keeps them in memory.
	nbSiteStoreFcn* storeFcn;
	nbSiteFetchFcn* fetchFcn;

	/// Passed to the functions above.
	void* userContext;

	/// Used internally to detect a valid definition. DO NOT SET.
	int internalValue;
} nbStreamDef;

/// Counters and timings of a stream.
typedef struct nbStreamStats
{
	int siteCount;

	/// Sites in the world now, of those the damaged ones, sites the workers prepare, and damaged sites out of the world
	/// with their rubble
	int loadedCount;
	int damagedCount;
	int loadingCount;
	int savedCount;

	/// Totals since the stream was created: sites built into the world, of those the ones a moving body asked for, intact
	/// sites that went, damaged ones that went with their rubble, and saved ones that came back.
	int loads;
	int urgentLoads;
	int unloads;
	int saves;
	int restores;

	/// Bytes the stream keeps for its saved sites, zero with a store of the program
	size_t savedBytes;

	/// The last nbStream_Update and the marks of the moving bodies in the last step, in milliseconds
	float updateTime;
	float markTime;
} nbStreamStats;

/** @} */

/**
 * @defgroup geometry Chunk geometry
 * @{
 */

/// A polygon face of a chunk. Its plane is in nbGeometry::planes.
typedef struct nbFace
{
	/// First index into the index array.
	uint16_t firstIndex;

	/// Number of vertices of this convex polygon, counter clockwise seen from outside.
	uint8_t indexCount;

	/// Render material. The surface material of the piece or the interior material for fracture faces.
	uint8_t material;
} nbFace;

/// Read-only view of the convex polyhedron of a chunk. The data lives as long as the chunk.
typedef struct nbGeometry
{
	const b3Vec3* vertices;

	/// Outward plane of every face in the local frame of the chunk body, one per face
	const b3Plane* planes;

	const nbFace* faces;
	const uint8_t* indices;
	int vertexCount;
	int faceCount;
	int indexCount;
} nbGeometry;

/** @} */

/**
 * @defgroup figure Figure
 * Figures after the hybrid of Overgrowth, see the roadmap of the game, chapters 26 to 28 and 31 to 33. A rig describes
 * the bones at rest, a figure is one made from it in the world. Normally a figure is animated: its bones are kinematic
 * Box3D bodies that follow its clip, debris bounces off them, and Box3D solves none of its joints. The feet of the
 * humanoid stand on the ground under them, on slopes and rubble, and it steps to catch a hit it cannot catch over them. A hard hit, a blast,
 * heavy debris or ground that gives way turn it into an active ragdoll: the bones become dynamic with the velocities they
 * had, the hit acts once, spread over the bones near it, and the joints are springs with a torque limit that pull toward
 * a pose to fall with, as strong as the figure is fast: flailing while it flies fast, relaxed while it is slow, curled up
 * before it hits something and with the arms out ahead before it lands on its front. Lying still, it
 * gets up with a clip from its front or its back once it finds ground, room and nothing on it too heavy to push off,
 * blended from the pose it lies in, and stands animated again. Nothing is teleported: a ragdoll moves by the physics
 * alone, an animated figure moves its bodies with velocities.
 * @{
 */

/// How a bone is joined to its parent
typedef enum nbJointType
{
	/// No motion against the parent, the bone is welded on
	nb_fixedJoint,

	/// One rotation about the z axis of the joint frame, within limits: a knee, an elbow
	nb_hingeJoint,

	/// Rotation about the pivot: a swing of the z axis of the joint frame within a cone, and a twist about that axis within
	/// limits: a hip, a shoulder, the neck
	nb_ballJoint,
} nbJointType;

/// The collision shape of a bone
typedef enum nbBoneShape
{
	/// A capsule between two points with a radius
	nb_capsuleBone,

	/// A box around a center, for a foot that needs a flat sole
	nb_boxBone,

	/// A box around a center with its edges and corners rounded by the radius, like the trunk of a mannequin: a convex
	/// hull of 48 points, two faces on every edge, see nbCreateBoneHull
	nb_roundedBoxBone,
} nbBoneShape;

/// A bone of a rig: one rigid body with one shape, joined to its parent at the origin of the bone. Initialize with
/// nbDefaultBoneDef.
typedef struct nbBoneDef
{
	/// Optional name, for debugging
	const char* name;

	/// Index of the parent bone in the rig, -1 for the root. Parents come before their children.
	int parent;

	/// The pose of the bone in the frame of its parent at rest. Its position is the pivot of the joint. The root takes the
	/// pose of the figure instead.
	b3Transform restTransform;

	/// The collision shape, in the frame of the bone
	nbBoneShape shape;

	/// Capsule: the centers of its two ends and its radius. Rounded box: the radius of its edges.
	b3Vec3 start;
	b3Vec3 end;
	float radius;

	/// Box: its center and half extents
	b3Vec3 center;
	b3Vec3 halfExtents;

	/// Mass in kilograms. The density follows from it and the shape.
	float mass;

	/// Friction of the shape, zero for the friction of the rig, see nbRigDef::friction. Box3D takes the square root of
	/// the product of the frictions of two shapes that touch. The humanoid of the library has 0.9 on its feet, the grip
	/// of a rubber sole on dry concrete between sticking and sliding, and the 0.6 of the rig elsewhere. Zero by default.
	float friction;

	/// How the bone is joined to its parent, nothing for the root
	nbJointType joint;

	/// The joint frame in the frame of the bone: its z axis is the hinge axis, or the axis of the cone, which is the rest
	/// direction of the bone. Identity puts the axis along z.
	b3Quat jointFrame;

	/// Hinge: the range of the angle in radians, within -0.99 pi and 0.99 pi. Ball: the range of the twist.
	float lowerAngle;
	float upperAngle;

	/// Ball: how far the bone swings out of its rest direction, in radians, up to 0.5 pi, the same in every direction
	float coneAngle;

	/// Ball: how far the bone swings in each of four directions, in place of coneAngle, like a shoulder that swings far
	/// forward and out but little back. Its swing out of the rest direction turns about an axis in the xy plane of the
	/// joint frame: about the x axis it reaches from lowerSwingX to upperSwingX, about the y axis from lowerSwingY to
	/// upperSwingY, and between them the limit is a quarter of an ellipse, see b3SphericalJointDef::enableSwingLimit. In
	/// radians, the lower ones from -0.95 pi to 0, the upper ones from 0 to 0.95 pi. All zero, the default, takes
	/// coneAngle in every direction.
	float lowerSwingX;
	float upperSwingX;
	float lowerSwingY;
	float upperSwingY;

	/// Ball with swing limits: the bone first turns with its parent about the z axis of the joint frame, then swings, as
	/// a hand turns with the forearm before the wrist bends, see b3SphericalJointDef::swingAfterTwist. The swing limits
	/// then hold the swing in the joint frame turned by the twist. Off by default: the bone swings, then turns about
	/// itself. The humanoid of the library has it on at the hands, whose elbows are hinges without the turn of a forearm.
	bool swingAfterTwist;

	/// Ball with swing limits whose parent hangs on a hinge: its swing limits about the y axis follow the angle of that
	/// hinge, as a person turns the toes farther in and out with the knee bent, which lets the shin turn about itself,
	/// than with it straight, which locks it. lowerSwingY and upperSwingY hold with the hinge at bendFrom,
	/// lowerSwingYBent and upperSwingYBent with it at bendTo, all in radians; beyond either end the limits stay, between
	/// them they go over in a straight line with the angle. Box3D gets them for the angle the hinge stands at before
	/// every step, see nbWorld_LayHits, and so do the targets the figure keeps within its limits. The check of a pose
	/// takes them for the hinge in the pose, see nbCheckPose, and nbCheckJoint, which sees no hinge, the widest of them. Both
	/// zero, the default, the limits stay, as they do for bendFrom equal to bendTo. The humanoid of the library has it at
	/// the feet, with the hinge of the knee.
	float lowerSwingYBent;
	float upperSwingYBent;
	float bendFrom;
	float bendTo;

	/// Ball: the rotation of the joint, joint frame B against joint frame A, that its limits lie about, see
	/// b3SphericalJointDef::limitCenter: the swing limits and the twist limit hold the rotation turned back by it. A cone
	/// about a pose away from rest reaches farther there than one about rest: the hip of the humanoid has its cone about
	/// the thigh bent 70 degrees forward, so the bent leg spreads 71 degrees, as a person sitting cross-legged does, and
	/// the straight one 51. Identity by default, the limits about rest. A quaternion without a vector part, zero
	/// included, is no center.
	b3Quat limitCenter;

	/// Scales the torque limit of the motors for this joint, 1 by default: strong legs, a weak neck
	float strength;

	/// Scales the stiffness of the motors for this joint, 1 by default. Joints in a row bend like one joint of their
	/// stiffness over their number, so the four joints of the spine of the humanoid take four times it to hold the trunk
	/// like one. A light bone between two springs, like a neck, needs an armature: they turn it the faster the lighter
	/// it is, and from about half the substeps per second on it shakes.
	float stiffness;

	/// Rotational inertia added to the turn of this bone against its parent at its joint, in kilogram square meters, as by
	/// a flywheel geared to that turn, after the armature of MuJoCo, see b3SphericalJointDef::armature. The joint turns
	/// the two bones against each other as if they were that much heavier, the library sets the spring for that heavier
	/// turn so it holds as stiff as before, and the spring of a light bone no longer turns it fast enough to shake. Zero
	/// by default. Without the armature in Box3D a light bone needs a lower stiffness instead.
	float armature;

	/// Scales the damping ratio of the motors for this joint, 1 by default
	float damping;

	/// Scales the damping ratio of the motors for this joint once more while the figure catches itself, see
	/// nb_figureBalancing, 1 by default. A hit throws the chest of a figure that catches itself about, and a light bone on
	/// it with a heavier one on top, like the neck with the head, swings on between their springs. The humanoid of the
	/// library takes 8 at its neck and its head, see nbMakeHumanoidBones.
	float catchDamping;

	/// The share of its stiffness the joint keeps for a moment after a hit while the figure catches itself, see
	/// nb_figureBalancing, from 0 to 1, 1 by default. A hit of at least half the knockdown impulse on a bone whose joint
	/// gives way so softens every joint of the figure that gives way, at once: their springs pull with this share of their
	/// stiffness and their torque limit as before, so the body bends with the hit instead of standing stiff, and it keeps
	/// all its strength to catch itself. A hit from ahead or behind softens them by all of that, one from the side not at
	/// all, one between by the square of the cosine between the hit over the ground and the facing of the figure. They
	/// stay soft 0.15 seconds, after hard hits on a figure without the hold against the world less, from twice the
	/// knockdown impulse on half as long, and take their stiffness back smoothly over 0.35 more. The root and fixed joints
	/// ignore it. The humanoid of the library takes 0.3 at the four joints of its spine, see nbMakeHumanoidBones.
	float hitStiffness;

	/// With nbFigureMotors::muscles, how fast the muscles of this joint can turn it, in radians per second, after the
	/// muscle model of Hill (1938): the faster the joint turns the way they pull, the less they pull, nothing at this
	/// speed, and turned against them they hold up to nbFigureMotors::brakeStrength times as much. Zero, the default, puts
	/// no limit on the speed. The humanoid of the library has 25 rad/s on the joints of its trunk, neck and head and none on
	/// its limbs.
	float maxSpeed;

	/// How the bone swings from a hit while the figure stands, after the roadmap of the game, 26.4 and 26.5: a spring of
	/// its own turns it about its joint, at flinchHertz cycles per second with the damping ratio flinchDamping, from 0.05
	/// to 1, below 1 it swings past its pose and back. A hit on the bone or on a bone it carries turns it flinch times as
	/// fast as the hit would turn all it carries as one body about its joint, while the joint held. The trunk turns only
	/// from what the joint at the top of such bones takes, a hit on the face throws the head back, one on a hand the arm.
	/// While the bone above it turns, the bone lags behind and swings after it. What hangs beside the body at rest, an arm,
	/// hangs on as a pendulum and never swings into the body, which takes what pushes it there. Zero cycles per second, the
	/// default, hold the bone in its pose against its parent, as the root does and the spine of the humanoid, which the
	/// trunk turns. The humanoid of the library swings its neck, head and arms so, its legs stand.
	float flinch;
	float flinchHertz;
	float flinchDamping;
} nbBoneDef;

/// A rig: the bones of a figure at rest, standing with its y axis up and facing +z, shared by all figures made from it.
/// Initialize with nbDefaultRigDef.
typedef struct nbRigDef
{
	/// The bones, the root first and every parent before its children
	const nbBoneDef* bones;
	int boneCount;

	/// Friction of the shapes of the bones without one of their own, see nbBoneDef::friction
	float friction;

	/// Bones that are not joined to each other collide. Off, no bone of a figure collides with another of the same
	/// figure. Joined bones never collide with each other.
	bool selfCollision;

	/// The bones of a ragdoll damage the destructibles they hit, see nbWorldDef::collisionDamageScale. All contacts of its
	/// bones with a part of a destructible in a step make one impact and one nbCollisionEvent: its energy is the work of
	/// their impulses, half the normal impulse times the speed each came in with, its damage reaches past all of them,
	/// spread over that area, and each contact pushes out a chunk its bonds cannot hold. Where the chunks under the
	/// contacts broke away, the figure flies on through, see nbWorldDef::collisionPassThrough.
	bool enableCollisionDamage;

	/// Used internally to detect a valid definition. DO NOT SET.
	int internalValue;
} nbRigDef;

/// A pose at a time, see nbClipDef
typedef struct nbKeyframe
{
	/// Seconds from the start of the clip
	float time;

	/// The rotation of every bone against its rest pose, in the frame of the bone, one per bone of the rig. The root's
	/// goes unused, its pose is root.
	const b3Quat* rotations;

	/// The root bone in the frame of the figure, see nbClipDef::moveRoot: its position over the point on the ground the
	/// figure stands on, x to its left, y up, z ahead, and its rotation
	b3Transform root;
} nbKeyframe;

/// A clip of keyframes, sorted by time. Between two keyframes the rotations and the root are interpolated.
typedef struct nbClipDef
{
	const nbKeyframe* keyframes;
	int keyframeCount;

	/// Bones per keyframe, the bones of the rig
	int boneCount;

	/// Start over at the end, else the clip ends on its last pose. The last keyframe is where it starts over, the same
	/// as the first; where it is not, the figure gives up the difference in the last 0.3 s, so the clip does not jump,
	/// and plays the clip as it is up to then, however far apart its keyframes are.
	bool loop;

	/// The clip moves the root, as getting up does and the idle clip of the library, which stands above the stand
	/// height, see nb_clipIdle. Without, the root stands upright at the stand height of the figure, see
	/// nbFigureDef::standHeight, and the root of the keyframes goes unused.
	bool moveRoot;
} nbClipDef;

/// The most clips of the gait of a figure, see nbFigureDef::gaitClips
#define NB_MAX_GAIT_CLIPS 2

/// A clip of the gait of a steered figure, see nbFigureDef::gaitClips: one cycle of two steps straight ahead at a
/// steady speed on level ground, and when each foot touches down and lifts off in it, as the animation pipeline of a
/// game marks them. The keyframes may start anywhere in the cycle and end on the pose they started with, the clip
/// loops. The figure plays it in time with its own steps, both touchdowns of the clip on those of its feet, see
/// nbMakeHumanoidGaitClip. As the figure takes the clip, every keyframe comes within the limits of the joints of its
/// trunk, head and arms: what a joint of the spine or the neck cannot take, the next one up takes, and an arm goes as
/// far as its shoulder lets it. nbCheckClip says how far a clip lies past them. The pose of every update comes within
/// them the same way, with what the gait of the figure lays over the clips: its lean, the stance of an idle clip of its
/// own, and the turn of its trunk when it goes to a side with a fixed heading, where the chest then turns back toward
/// the heading only as far as the spine lets it.
/// The leg of a swinging foot goes as the clip has it: as the figure takes the clip, the gait of the library is
/// recorded at the speed of the clip, and thigh, shin and foot of a swinging leg turn as much farther from where the
/// gait reaches for the foot as the clip turns them other than that gait does, in after the foot lifts and out before
/// it lands. So the knee bends, the thigh lifts and the foot points as in the clip, at any speed and on any ground,
/// while the gait still says where each foot lifts and lands and when. No joint is turned past its limit by that, and
/// the sole stays a centimeter over the ground the foot lands on. A clip of nbMakeHumanoidGaitClip turns nothing, the
/// legs then stay as the gait has them. The recording steps a figure in a world of its own, about 12 ms for each speed
/// of a clip the world has not seen, and a world keeps what it recorded for four speeds: give the first figure its
/// clips where the game loads. Where no world is free for it, the legs stay as the gait has them.
typedef struct nbGaitClipDef
{
	/// The keyframes of the cycle, see nbClipDef. With nbClipDef::moveRoot the pelvis bobs, sways and turns as the
	/// keyframes have it, its way over the ground in the cycle taken out. Without, the gait of the library moves it up and
	/// down, and it faces ahead.
	nbClipDef clip;

	/// The speed over the ground the clip was made at, in meters per second
	float speed;

	/// When the left and the right foot touch down and lift off, in seconds from the first keyframe
	float footDown[2];
	float footUp[2];
} nbGaitClipDef;

/// The limit of its joint that a bone lies past, see nbJointCheck. The names are those of the limits in nbBoneDef.
typedef enum nbJointLimit
{
	/// Within every limit
	nb_limitNone,

	/// The swing of a ball joint about the x axis of its joint frame, past nbBoneDef::upperSwingX and lowerSwingX
	nb_limitUpperSwingX,
	nb_limitLowerSwingX,

	/// The swing of a ball joint about the y axis of its joint frame, past nbBoneDef::upperSwingY and lowerSwingY
	nb_limitUpperSwingY,
	nb_limitLowerSwingY,

	/// The twist of a ball joint or the angle of a hinge, past nbBoneDef::upperAngle and lowerAngle
	nb_limitUpperAngle,
	nb_limitLowerAngle,

	/// A hinge turned about another axis than its own
	nb_limitHingeAxis,

	/// The swing of a ball joint with a round cone, past nbBoneDef::coneAngle
	nb_limitCone
} nbJointLimit;

/// How far a rotation takes the joint of a bone past its limits, see nbCheckJoint, measured against the limits as
/// Box3D holds them when the bone is dynamic: what the limits of a ragdoll would push back. The angles are within half
/// a degree of how far the bone is turned past the limits of nbBoneDef: Box3D computes its arc tangent, cosine and sine
/// itself, to give the same bits on every platform, and holds the edge of a cone of 40 degrees at 40.4.
typedef struct nbJointCheck
{
	/// How far the twist of a ball joint about the z axis of its joint frame, or the angle of a hinge, lies past its
	/// range, in radians, negative as far as it lies within it, and which end of the range that is
	float twist;
	nbJointLimit twistLimit;

	/// How far the z axis of a ball joint swings past the edge of its cone, in radians, negative as far as it lies
	/// within it, and the direction it swings in. For a hinge, how far it is turned about another axis than its own.
	float swing;
	nbJointLimit swingLimit;
} nbJointCheck;

/// What a check of a pose finds, see nbCheckPose, nbCheckClip and nbFigure_CheckPose: a body can take a pose in which
/// no joint lies past its limits and no bone lies in another. A person cannot take any other, and a figure that turns
/// into a ragdoll in one is pushed out of it by its joints and its contacts at once.
typedef struct nbPoseCheck
{
	/// The bone whose joint lies farthest past its limits, how far in radians, and which limit: -1, 0 and none if no
	/// joint lies past one
	int bone;
	float past;
	nbJointLimit limit;

	/// The two bones that lie deepest in each other of those no joint joins, and how deep in meters, as the shapes of
	/// the physics have it and as far as they lie deeper than at rest: -1, -1 and 0 if none do
	int boneA;
	int boneB;
	float depth;

	/// For a clip, the keyframes where the joint and the two bones are that far, 0 otherwise
	int keyframe;
	int depthKeyframe;
} nbPoseCheck;

/// What nbHumanoidArmsOut did to a series of poses
typedef struct nbArmsOutResult
{
	/// The arms it turned, counted once per pose and side, and how far: the turn of the shoulder and of the elbow
	/// together, the square root of the sum of their squares in radians, the most of them and their sum
	int armsTurned;
	float mostTurn;
	float sumTurn;

	/// The arms that still lie in a bone more than a millimeter deeper than the tolerance, counted once per pose and
	/// side: where the limits of the shoulder and the elbow let them out no farther
	int armsStillIn;
} nbArmsOutResult;

/// What nbHumanoidLegsOut did to a series of poses
typedef struct nbLegsOutResult
{
	/// The legs it turned, counted once per pose and side, and how far outward at the hip, in radians: the most of them
	/// and their sum
	int legsTurned;
	float mostTurn;
	float sumTurn;

	/// The poses whose legs still lie in each other more than a millimeter deeper than the tolerance: where the limits of
	/// the hips let them out no farther
	int legsStillIn;

	/// The turns a hip at its limits held below the turn the leg needed, counted once per pose and side: a stance held
	/// for one of its poses counts all of them
	int legsHeld;
} nbLegsOutResult;

/// What nbHumanoidLegsUntwist did to a series of poses
typedef struct nbLegsUntwistResult
{
	/// The legs it turned, counted once per pose and side, and how far about the line from hip to ankle, in radians: the
	/// most of them and their sum
	int legsTurned;
	float mostTurn;
	float sumTurn;

	/// The legs whose thigh still twists past its limits, counted once per pose and side: where the foot, the swing of
	/// the thigh or the bend of the knee let the leg turn back no farther
	int legsHeld;
} nbLegsUntwistResult;

/// What nbHumanoidFeetWithin did to a series of poses
typedef struct nbFeetWithinResult
{
	/// The feet it turned back, counted once per pose and side, and how far, in radians: the most of them and their sum
	int feetTurned;
	float mostTurn;
	float sumTurn;
} nbFeetWithinResult;

/// What nbHumanoidHandsWithin did to a series of poses
typedef struct nbHandsWithinResult
{
	/// The hands it turned back, counted once per pose and side, and how far, in radians: the most of them and their
	/// sum
	int handsTurned;
	float mostTurn;
	float sumTurn;
} nbHandsWithinResult;

/// What nbHumanoidTrunkWithin did to a series of poses
typedef struct nbTrunkWithinResult
{
	/// The chains it shared a turn along, the trunk and the neck with the head, counted once per pose each, and how far
	/// the bone of each that turned farthest did, in radians: the most of them and their sum
	int chainsShared;
	float mostTurn;
	float sumTurn;

	/// The chains bent farther than all their bones may bend together, counted once per pose: a bone still lies past
	int chainsPast;
} nbTrunkWithinResult;

/// What nbHumanoidHipsWithin did to a series of poses
typedef struct nbHipsWithinResult
{
	/// The poses whose pelvis it tilted and how far, in radians: the most of them and their sum
	int posesTilted;
	float mostTilt;
	float sumTilt;

	/// The poses in which a tilt helps too little, since a thigh lies past to its side: tilted by a share, or left as
	/// they were
	int posesHeld;
} nbHipsWithinResult;

/// What nbHumanoidElbowsWithin did to a series of poses
typedef struct nbElbowsWithinResult
{
	/// The elbows it turned back, counted once per pose and side, and how far, in radians: the most of them and their
	/// sum
	int elbowsTurned;
	float mostTurn;
	float sumTurn;

	/// The arms whose shoulder let the upper arm not turn all the way, counted once per pose and side: their wrist lies
	/// off the line from the shoulder it lay on
	int armsHeld;
} nbElbowsWithinResult;

/// The clips of a figure, see nbFigureDef::clips and nbMakeHumanoidClip
typedef enum nbFigureClip
{
	/// While the figure stands, in a loop: it breathes and sways a little. It stands upright as a person stands at ease,
	/// the knees bent 6 degrees and the pelvis 1.8 cm over the stand height at 1.8 m, and moves the root there, see
	/// nbClipDef::moveRoot. A steered figure comes down from it onto the stance of its gait as it starts to move, the
	/// stand height, and stands up again once it stands, and the clips that get up end as upright.
	nb_clipIdle,

	/// The pose an active ragdoll falls with, in a loop, like the flailing of Overgrowth: the arms up and out, the knees
	/// bent. As far as the ragdoll is weak it relaxes toward its rest pose instead, see nbFigureInfo::strength.
	nb_clipFall,

	/// Mixed in while the figure flies at something it does not face: knees to the chest, the forearms before the face,
	/// see nbFigureInfo::protect
	nb_clipCurl,

	/// Mixed in instead of the curl while the figure flies at something with its front: the arms out ahead to catch it,
	/// the back straight, see nbFigureInfo::brace
	nb_clipBrace,

	/// Getting up from the front and from the back: from lying with the head ahead, that is along +z of the figure, to
	/// standing at the height of the idle clip, moving the root
	nb_clipGetUpFront,
	nb_clipGetUpBack,

	nb_figureClipCount
} nbFigureClip;

/// How hard the joints of a figure with dynamic bones pull toward their pose. A figure that catches itself after a hard
/// hit pulls at strength 1, see nb_figureBalancing. A ragdoll pulls toward the pose it falls with as strong as it is
/// fast, after the ragdoll strength of Overgrowth. At strength 1 a joint has the full stiffness and torque limit, at 0
/// the ragdoll hangs slack.
typedef struct nbFigureMotors
{
	/// Stiffness at strength 1 in newton meters per radian of error, before the scale of the bone. Box3D sets a joint
	/// spring in cycles per second against the inertia of its two bodies, the library turns this into them for every
	/// joint, so a heavy thigh and a light foot hold alike.
	float stiffness;

	/// Damping ratio of the joints, 1 is critical
	float dampingRatio;

	/// The most torque of a joint at strength 1 in newton meters, times the strength of its bone. Beyond it the joint gives
	/// way.
	float maxTorque;

	/// The joints pull with muscles, after the model of Hill (1938): the strength asked of them tenses and relaxes with a
	/// delay, see tenseTime, and a joint with a top speed pulls the less the faster it turns, see nbBoneDef::maxSpeed. Off
	/// by default: the joints then take the strength asked of them at once and pull as hard at any speed. Measured on 4 464
	/// hits on the chest and the belly of the humanoid of the library, with muscles it caught as many, its trunk jolted a
	/// fifth less from hard hits on the belly and a sixth more from hard hits on the chest, see the README.
	bool muscles;

	/// With muscles, the strength asked of the joints is reached as real muscles tense and relax, toward more within about
	/// tenseTime seconds and toward less within about relaxTime, the time constants of a first order lag. Zero follows at
	/// once. A figure that catches itself and one that falls take the strength the balance asks at once.
	float tenseTime;
	float relaxTime;

	/// With muscles, how much more a muscle holds while its joint turns against it than at rest, see nbBoneDef::maxSpeed
	float brakeStrength;

	/// Strength per meter per second of the average speed of the bones, up to fallStrength: a figure that flies holds
	/// its pose, one that slows down goes slack and lies as it fell. A figure that falls while a network drives it, see
	/// nbFigure_TrackAnimation, holds fallStrength for its first second, as a person that feels the fall coming.
	float strengthPerSpeed;
	float fallStrength;

	/// Seconds of slack after a hit that met the figure as a ragdoll or a blast that threw it: the strength starts that
	/// much lower and comes back at one per second, so the hit throws a slack body. Zero by default, the figure keeps its
	/// strength as on the branch ragdoll-11.
	float stunTime;

	/// While the figure catches itself, see nb_figureBalancing, a hold keeps its pelvis upright: a spring of this stiffness
	/// in newton meters per radian and this damping ratio, with at most this torque in newton meters. It lets go at once
	/// when the figure falls. Zero torque takes it away. Up to active-ragdoll-41 the parallel joint of Box3D applied
	/// half of its limit, and the 250 N m that were the default held 125, the default since. The torque bounds the hold
	/// against the world only: through the legs, see uprightAgainstWorld, the hold pulls as hard as the hip may.
	float uprightTorque;
	float uprightStiffness;
	float uprightDampingRatio;

	/// The hold pulls the pelvis upright against a static anchor of the world. False pulls it against the thighs of the
	/// legs that carry the figure instead, which push against the ground as a person's do, each with at most the torque
	/// limit of the joint of its thigh, as the stance hip of a person, and no harder than its foot holds on the ground,
	/// the load of its contacts times their friction over the length of the leg: the balance from the figure's own
	/// strength, which catches fewer hits than the hold against the world, see the roadmap, F61. Each leg brakes the
	/// tipping of the pelvis in the world as well, with uprightDampingRatio, as the hold against the world damps it.
	/// Without the hold against the world, also with uprightTorque at zero, a humanoid that catches itself braces its
	/// knees, steps at once after a clear push, takes up to ten steps in a row instead of five, swings each foot on
	/// with the speed it already has and pulls its toes up while it swings.
	bool uprightAgainstWorld;

	/// While a standing figure follows its clip with dynamic bones, see nbFigureDef::engageRadius, a drive pulls every bone
	/// where the clip puts it, as hard as the clip moves it, its mass times the acceleration the clip gives it, and with
	/// followStrength times its weight at 9.81 m/s² more against what pushes it. The drives of the root and of the legs of
	/// the humanoid also turn their bones, with at most that force times a quarter meter for a humanoid of 1.8 m, in
	/// proportion for others. At 1, the default, every bone of the idle clip stays within 3 mm of it, and the fist of a
	/// punch that swings out in 0.12 s within 5 cm. Below it, the feet of a figure that the program slides over the
	/// ground stick to it; above it, two fighters that press on each other push harder than a person on their feet.
	float followStrength;
} nbFigureMotors;

/// How a steered figure moves, see nbFigureDef::steered and nbFigure_Steer. A program steers it as a character controller
/// after chapters 2 and 25.1 of the roadmap of the game: it moves as a capsule from stepHeight over the ground to the top
/// of its head and slides along walls and what lies about. A probe under the capsule holds it over the ground like a
/// spring, so it walks up steps and over rubble lower than stepHeight. Ground steeper than maxSlope does not carry it.
/// Without ground it falls with gravity, and it falls as a ragdoll when it is in the air longer than a drop of about
/// 1.8 m takes. Its feet step after the capsule, its legs reach them and its arms swing against them.
typedef struct nbFigureSteering
{
	/// The radius of the capsule in meters. Zero takes the shoulders and the arms in the idle clip.
	float radius;

	/// How high a step the figure walks up, in meters: the capsule ends this high over the ground. Zero takes 0.4 of the
	/// stand height.
	float stepHeight;

	/// The steepest ground the figure walks on, in radians from level. Steeper ground stops it as a wall.
	float maxSlope;

	/// How fast the figure gets to the velocity it wants and how fast it slows down to it, in meters per second squared,
	/// and how much of that it has in the air, from 0 to 1
	float acceleration;
	float braking;
	float airControl;

	/// How fast the figure turns to the heading it wants, in radians per second, and how fast it gets to that and slows
	/// down from it, in radians per second squared. A turn acceleration of zero turns at the turn rate at once. The
	/// defaults, 4 and 25, turn about as fast as the feet follow: a figure that turns faster crosses its legs. A humanoid
	/// turns no farther than its feet let it: a foot on the ground turns with it by 45 degrees at most, then the heading
	/// waits until the feet have stepped round, so turning about takes about 1.1 s walking and 1.3 s running.
	float turnRate;
	float turnAcceleration;

	/// Steered at a walk and facing where it moves, a humanoid walks on the way it faces while it turns to where it is
	/// steered: a bend. It keeps this share of the speed it is steered at, and no more speed than it has that way
	/// already, and it bends only where it walks that way as the turn begins: from standing it turns on the spot.
	/// Turning about at 1.4 m/s it goes 0.3 m on the old way and half a meter to the side, and its feet keep their
	/// step. Zero turns on the spot as until round 160: across its heading the figure goes no faster than 0.3 m/s,
	/// so it nearly stops until it faces where it goes, and its pelvis sinks for the legs that wait. A game that
	/// needs the short way sets zero. The default is 0.7. Running, it brakes and turns either way.
	/// Steered more than 150 degrees off the way it faces, it does not bend: it turns about. It brakes gently while a
	/// foot lands where it aimed, waits for the foot it stands on and turns on the spot, 0.2 m on the old way and
	/// 0.3 m to the side, so it follows a stick that goes back and forth. It faces back after 1.1 s in the mean and
	/// 1.7 s at the latest. Zero turns about as until round 160 too.
	float walkBend;

	/// How fast a steered humanoid gets to the velocity it wants from standing, in meters per second squared: starting
	/// to walk or run, it gets faster no quicker than this until it goes as fast as it wants, so its body takes up its
	/// speed over its first steps instead of gliding off ahead of its legs. With acceleration at 10 it has its walking
	/// speed after 0.10 to 0.17 s, before a foot has landed; with 4 here after 0.25 to 0.42 s, about as its first foot
	/// lands, and its running speed after 0.7 to 1.05 s and two landings instead of 0.3 to 0.4 s and one. Once it moves,
	/// acceleration and braking decide alone. The default is 4 since round 178: the figure has its walking speed as its
	/// first foot lands, as people have it at the end of their first step, and its first step is 0.48 m long instead
	/// of the 0.70 m of its steady gait. Zero leaves the start to acceleration as well, as until round 177.
	float startAcceleration;

	/// How hard a steered humanoid brakes at most as it stops out of a walk, in meters per second squared: where the
	/// velocity it wants is zero and it had walked for a second, its body rolls out over its last step instead of
	/// freezing in the middle of it. It brakes no harder than this, and more gently where a foot stands or lands
	/// farther ahead, so that it comes to rest over that foot; the foot in the air lands where it stands at rest, and
	/// the other one closes up beside it. With braking alone, at 14, the capsule stood after 0.11 s and 0.08 m, and the
	/// feet took 1.85 s and three or four landings to come to rest under it; with 4 here the capsule stands after 0.45 s
	/// and 0.35 m, 0.67 s and 0.50 m at most, and the feet after 0.85 s, with two landings in three of four stops.
	/// Braking to turn about at a walk, see walkBend, it rolls out the same way since round 179, no harder than this,
	/// and turns from where it comes to rest: its pelvis sinks less often in turns, it faces back after 1.17 instead of
	/// 1.06 s, and steered back and forth every second it goes 0.11 instead of 0.26 of the speed it is steered at.
	/// Running and with other bones than those of the humanoid, braking decides alone. Zero stops as hard as it brakes,
	/// as until round 176. The default is 4.
	float stopBraking;

	/// With an idle clip of its own stance, see nbFigureDef::clips, a humanoid steered slower than this, in meters per
	/// second, walks in that stance in every direction, as a fighter steps up with a foot ahead: its root, legs and upper
	/// body stay as the clip has them, it steps 1.5 times as often as its gait ahead and 1.75 times sideways, backward and
	/// faster than 0.55 m/s, and lifts its feet 0.4 times as high, and the foot ahead in the clip stays ahead: out of
	/// stances whose feet stand 25 cm or more apart on every slow walk tried since round 217, and up to 1.1 m/s out of
	/// stances 35 cm or more apart since round 223. Since round 229 it goes to the side as fast as it is steered, up to
	/// 0.6 m/s, where it was held to 0.3 m/s: faster than 0.3 m/s across, its feet stand down to 0.3 of the cycle and
	/// its legs turn up to 50 degrees toward where it goes. Backward it goes no faster than 0.3 m/s. Faster, and steered
	/// faster than 0.6 m/s across where it faces, it walks from the stance of its gait as before, and in its stance
	/// again once it goes as slowly. Zero never walks in its stance: the stance is the idle clip only, and as the figure
	/// leaves it and steps back into it, its legs stay within the limits of hip and ankle, a foot on the edge of its sole
	/// where its ankle bends no farther. The default is 0.55; the demo walks its fighter in its stance up to 1.1, and
	/// not at all with recorded clips of its gait.
	float stanceWalkSpeed;
} nbFigureSteering;

/// A figure, see nbCreateFigure. Initialize with nbDefaultFigureDef.
typedef struct nbFigureDef
{
	/// The bones. The figure keeps what it needs, the rig can go afterwards.
	const nbRigDef* rig;

	/// The point on the ground the figure stands on, and where it faces: radians about up, zero facing +z
	b3Pos position;
	float heading;

	/// The height of the root bone over the ground in the stance the figure walks from, see nbMakeHumanoidBones: its
	/// size and its gait scale with it. An idle clip that moves the root may stand higher, see nb_clipIdle: a steered
	/// figure comes down from up to 1.8 cm above, at 1.8 m, as it starts to move.
	float standHeight;

	/// The clips, copied. Null takes the clip of the library for the humanoid of nbMakeHumanoidBones, see
	/// nbMakeHumanoidClip. A rig of other bones without a clip holds its rest pose there. The idle clip may stand in a
	/// stance of its own, as a fighter stands with a foot back and turned out: a steered humanoid walks from the stance
	/// of the idle clip of the library all the same. While it walks, its whole pose is that of that stance: the idle
	/// clip blends out as it starts to walk, its arms swing with the gait, and it blends in again as it stops; its last
	/// steps land where its clip has the feet, and standing, its knees bend to where the clip has them. A clip of
	/// nbFigure_PlayClip that plays while it walks gives up its pelvis and its legs alone: trunk, arms and head stay as
	/// the clip has them, so a strike goes on over the walking legs.
	const nbClipDef* clips[nb_figureClipCount];

	/// Clips of the gait of a steered humanoid, copied, see nbGaitClipDef: up to NB_MAX_GAIT_CLIPS, the slower one to walk
	/// and the faster one to run, or one that walks where its feet stand for half its cycle or more and runs otherwise.
	/// Its trunk, arms, head and pelvis then move as the clips have them, in time with its steps, blended in from the idle
	/// clip as it starts and from walking to running as its gait goes over. Its feet stand for as long a share of a cycle
	/// as in the clips, and it steps as often as they do at their speed, as much more often as it goes faster, see
	/// nbMakeHumanoidGaitClip. Its feet go where its gait puts them, on the ground it finds, and its legs reach them, a
	/// swinging leg bent and lifted as the clips have it, see nbGaitClipDef: the
	/// pelvis goes only as much lower than the clips have it as the legs need, and on stairs it goes up and down with the
	/// ground at the height the clips have it on average. Hits act on the body as the clips move it. While a clip of
	/// nbFigure_PlayClip plays, the library moves the body over that clip as without these, the steps keep their timing.
	/// Without, the library moves the body over the idle clip itself. A figure whose idle clip stands in a stance of
	/// its own, see clips, walks out of that stance and steps back into it with these clips as without them: its trunk,
	/// arms and head follow them as far as it has left its idle clip. See nbFigure_SetGaitClips.
	const nbGaitClipDef* gaitClips;
	int gaitClipCount;

	/// The motors of the ragdoll
	nbFigureMotors motors;

	/// A hit of at least this many newton seconds makes the bones of a standing figure dynamic, and it catches itself with
	/// steps or falls, see nb_figureBalancing. A weaker one makes it flinch. A body that runs into the figure counts with
	/// its momentum, but no more than brings the bones it hits to its own speed, and of several in the same step only the
	/// strongest hit counts. With what the figure does not take, bodies heavier than what they hit go on, and with them
	/// those that run right behind them. A light one that a heavy one shoves from behind hits as both together.
	float knockdownImpulse;

	/// How far the trunk of a standing figure flinches from a hit, in radians per newton second, up to flinchLimit, and
	/// how fast it straightens again, in cycles per second. The upper body of the humanoid turns about the axis up its
	/// spine farther and faster back, by the square root of how much more easily it turns about it than it tilts, up to
	/// the twist its spine allows. Bones with a spring of their own swing too, see nbBoneDef::flinch: from a hit on them
	/// the trunk turns only by what their joint passes on, the head of the humanoid takes most of a hit on its face. The
	/// limit holds for the swing of every bone.
	float flinchScale;
	float flinchLimit;
	float flinchHertz;

	/// A weaker hit that the humanoid cannot catch over its feet makes it step, see the roadmap 26.14 and 28.3: the hit
	/// gives its body a velocity, and it would come to rest over the capture point, the velocity over the frequency of a
	/// pendulum as long as the stand height ahead of its center of mass. Where that point lies outside the soles of its
	/// feet seen from above, shrunk to the part stepZone of them about its center of mass, the body moves there and the
	/// feet step after it, one at a time. A hit that would carry the body farther than stepReach in meters, or a step
	/// without ground or into a wall, makes the bones of the humanoid dynamic instead, and it catches itself with steps or
	/// falls, see nb_figureBalancing. A reach of zero lets the figure only flinch.
	float stepReach;
	float stepZone;

	/// Bodies that press on a standing figure from above with at least this many newtons knock it down, so what falls on
	/// it never comes to rest on it. A figure that gets up or catches itself falls from a quarter of it. What its bones
	/// push aside does not count, nor what presses on an arm of a humanoid that pushForce lets give way. A lying figure
	/// gets up under what presses on it with less than two thirds of it, 400 N for the humanoid, the weight of 40 kg,
	/// and pushes it off, and gives up only where that then weighs on it with all of it; under more it waits, see
	/// nb_waitDebris.
	float crushForce;

	/// A lying humanoid pinned by its arms or legs under more than it can push off pulls itself free, away from what
	/// pins it, with at most this many newtons, and what pins it takes the same force the other way: it braces against
	/// it. The rest of its body moves over the ground with no more than its grip there. It tries only where the
	/// friction on what is pinned lets it hope to, and gives up after three tries that did not move it, see
	/// nb_waitDebris. Zero turns it off.
	float pullForce;

	/// Bodies that push a bone of a standing humanoid sideways, or an arm from any side, with at least this many newtons
	/// for a few steps make it catch itself, so a slow push moves it instead of meeting a wall: its bones dynamic, its
	/// joints at full strength toward its pose and its steps after its balance, see nb_figureBalancing. An arm carries no
	/// load to the ground, it gives way, so a stick pressed into the elbow pushes it although the round ends of upper arm
	/// and forearm turn the push up and down. It stands animated again once nothing pushes it with half of it and it
	/// stands calm. A short blow is a hit instead, see nbFigure_ApplyHit. Zero turns it off, and what presses on an arm
	/// from above weighs on the figure again. For a figure with an engage radius, see engageRadius, other figures push
	/// neither its body nor its arms.
	float pushForce;

	/// Within this many meters of the pelvis of another figure, a standing figure follows its clip with dynamic bones
	/// instead of kinematic ones, as the fighters of Blade & Sorcery near the player, see the roadmap, F64: the clip only
	/// gives the pose, the body moves into it itself. Its joints go for the pose of the clip at full strength and turn as
	/// fast as the clip turns them, and drives pull its bones where the clip puts them, see motors.followStrength. Its fist
	/// or foot meets a block or a body with the force the clip takes behind it, and what hits it meets its bones. A hit
	/// counts with the impulse of its contact, see knockdownImpulse and stepReach. What other figures press on it is no
	/// push, see pushForce, and no load but from a ragdoll that lies on it, see crushForce, so a block or a clinch does
	/// not end it. Pushed or turned so far that its pelvis is 20 cm or half a radian off its clip, with a bone held 25 cm
	/// off it for half a second, as a fist caught under the arm of the other, or pressed level by other figures with more
	/// than half its weight at two checks in a row, it lets go and catches itself, see nb_figureBalancing. A second after
	/// the last figure left the distance and back on its clip, its bones are kinematic again. It stays nb_figureAnimated,
	/// see nbFigureInfo::following. Zero, the default, never follows, and the kinematic bones of two figures pass through
	/// each other. Two steered figures meet as their capsules either way, see steered.
	float engageRadius;

	/// A ragdoll counts as lying still while its bones move slower than this on average, in meters per second
	float restSpeed;

	/// Getting up: not before this many seconds as a ragdoll and a quarter second lying still, at this speed of the
	/// get-up clips, 1 as authored. Without canGetUp a ragdoll stays down. A humanoid that rests on its feet, its pelvis
	/// high and its spine upright, wakes up standing instead, without a get-up clip, as Overgrowth tells standing from
	/// falling, see the roadmap of the game 26.15: a ragdoll caught by its arm in a crack of a wall stands so.
	float getUpDelay;
	float getUpSpeed;
	bool canGetUp;

	/// Start as an active ragdoll, falling from the pose it is placed in
	bool startAsRagdoll;

	/// A program steers the figure, see nbFigure_Steer: it moves through the world on its own feet, as the program wants,
	/// see nbFigureSteering. nbFigure_Move places it. Two steered figures that stand animated meet as their capsules:
	/// neither goes through the other or pushes it, and their bones are no walls and no ground for each other. Closer
	/// than half a meter one slows down as it closes in on the other, turns aside where they are not head on, and walks
	/// on behind a slower one at its speed. Head on they stand against each other until the program steers them apart.
	/// Arms and legs reach beyond the capsules and can still pass through each other.
	bool steered;
	nbFigureSteering steering;

	/// Free for the program, see nbFigure_GetUserData
	void* userData;

	/// Used internally to detect a valid definition. DO NOT SET.
	int internalValue;
} nbFigureDef;

/// Whether a network takes a figure to drive after its animation, see nbFigure_CheckTracker, and if not, why
typedef enum nbTrackFit
{
	/// It takes it, or drives it already, after its animation or a motion
	nb_trackFits,
	/// No network given
	nb_trackNoNetwork,
	/// The figure does not stand animated: it lies, falls, catches itself or gets up, with the clips of the library or
	/// after recordings, see nbFigure_SetGetUp, where only the network given for that drives it
	nb_trackNotStanding,
	/// A steered figure without a bank of motions walks after the gait of the library, which the network does not
	/// follow, see nbFigure_SetMotionBank
	nb_trackNeedsBank,
	/// The network drives other bones or other joints than the figure has
	nb_trackOtherBones,
	/// The world steps another number of times a second, or with other substeps, than the network learnt in, see
	/// nbWorldDef::stepRate and nbTrackerInfo
	nb_trackOtherStepRate,
	/// Gravity pulls another way or harder or weaker than where the network learnt
	nb_trackOtherGravity,
	/// The figure stands higher or lower than the one the network learnt with, see nbFigureDef::standHeight
	nb_trackOtherHeight,
	/// Its bones weigh more or less than those of the figure the network learnt with
	nb_trackOtherMass,
	/// No figure has that id
	nb_trackNoFigure,
	/// Another network drives the figure, after its animation or a motion, see nbFigure_TrackMotion
	nb_trackDriven
} nbTrackFit;

/// What the file of a network says of the world and the figure it learnt in, see nbTracker_GetInfo. Files of version 1
/// and 2 say nothing, physics is false and the rest zero: such a network takes any world and any size.
typedef struct nbTrackerInfo
{
	/// How many coordinates of joints it drives and how many numbers it sees
	int dofCount;
	int inputCount;

	/// Whether it turns every joint on from where the animation has it (versions 2 and 4), else where it goes
	bool residual;

	/// Whether the file says the world and figure, and those: steps a second and substeps of a step, gravity down in
	/// meters per second squared, the stand height of the figure and the mass of all its bones in kilograms
	bool physics;
	float stepRate;
	int subSteps;
	float gravity;
	float standHeight;
	float mass;
} nbTrackerInfo;

/// What a figure does, see nbFigure_GetState
typedef enum nbFigureState
{
	/// The bones follow the clip, kinematic
	nb_figureAnimated,

	/// The bones are dynamic, the joints pull toward the pose to fall with
	nb_figureRagdoll,

	/// The bones follow a get-up clip, blended from the pose the ragdoll lay in: kinematic again, or dynamic with the
	/// force of nbFigureMotors::followStrength beside something loose, a stone or another figure that lies there, see
	/// nbFigureInfo::following. So it pushes a light stone aside and rises beside one it cannot move.
	nb_figureGettingUp,

	/// After a hard hit, a blast or debris the bones are dynamic, the joints pull toward the pose of the clip with the full
	/// strength of the motors, a hold keeps the pelvis upright, and the humanoid catches itself with steps, after the
	/// balance of the branch ragdoll-11 and the roadmap of the game, 26.13 to 26.15 and 28.3. Calm on its feet it stands
	/// animated again, where no step catches it it falls as a ragdoll. See nbFigureMotors::uprightTorque.
	nb_figureBalancing,

	/// The bones are dynamic and a learned network drives the springs of the joints, so that the body follows a motion,
	/// see nbFigure_TrackMotion, or the animation of the figure, see nbFigure_TrackAnimation, and F99 in the roadmap.
	/// Debris and other bodies push its bones as Box3D gives it, the network answers what it sees; nbFigure_Knockdown
	/// makes it fall as a ragdoll.
	nb_figureTracked,
} nbFigureState;

/// A learned network that drives the joints of a humanoid of the library toward a motion, made by nbCreateTracker from
/// the file tools/protomotions/export_tracker.py writes out of a network trained by ProtoMotions
typedef struct nbTracker nbTracker;

/// A motion for a tracked figure to follow, see nbFigure_TrackMotion: for every frame the transform of the origin of
/// every bone in the world, the velocity of that origin and the angular velocity of the bone, frame by frame, the bones
/// of a frame in the order of the rig. The library copies it.
typedef struct nbTrackMotion
{
	const b3WorldTransform* transforms;
	const b3Vec3* velocities;
	const b3Vec3* angularVelocities;
	int frameCount;

	/// The frames a second; the network decides as often as it was trained to, and a motion at another rate is read
	/// between its frames
	float frameRate;

	/// The height of the ground under the figure along the up axis of the world, which the network sees its root over
	float groundHeight;
} nbTrackMotion;

/// Recorded motions of the humanoid of the library, made by nbCreateMotionBank from the file
/// tools/protomotions/export_bank.py writes, one style of 100STYLE in each: for a steering that plays recordings
/// instead of computing a gait, F101 in the roadmap. Many figures share one bank; nothing writes into it.
typedef struct nbMotionBank nbMotionBank;

/// The numbers a bank keeps of every frame to find it again, see nbMotionBank_GetFeatures, in the frame of the root on
/// the ground, x to its left, y up and z ahead, in meters and meters a second: where the root is and which way it faces
/// a third, two thirds and a whole second later, x and z of each; where the box of each foot is and how fast it goes,
/// left foot first; and how fast the root goes
#define NB_BANK_FEATURES 27

/// What a bank of motions holds, see nbMotionBank_GetInfo
typedef struct nbMotionBankInfo
{
	/// The motions, all their frames together and the frames a second
	int motionCount;
	int frameCount;
	float frameRate;

	/// The frames with a second of their motion still ahead of them: those a steering can go on from
	int searchCount;

	/// The frames in which the joint of a bone lies more than 5 degrees past its limits, see nbCheckJoint, and how far
	/// the farthest lies, in radians
	int pastCount;
	float mostPast;

	/// The memory the bank takes, in bytes
	size_t bytes;
} nbMotionBankInfo;

/// Why a lying figure does not get up yet, see nbFigureInfo::wait
typedef enum nbFigureWait
{
	nb_waitNone,

	/// Not long enough a ragdoll, or it still moves
	nb_waitMoving,

	/// No ground that carries it under its pelvis. A humanoid that rests on its feet wakes up standing instead, see
	/// nbFigureDef::getUpDelay.
	nb_waitGround,

	/// Something stands where it would get up, and near it as well, see nbFigureInfo::shifting
	nb_waitRoom,

	/// Something too heavy to push off lies on it, see nbFigureDef::crushForce. If that pins an arm or a leg, it may
	/// pull itself free meanwhile, see nbFigureInfo::pulling.
	nb_waitDebris,

	/// It may not, see nbFigureDef::canGetUp
	nb_waitStaysDown,
} nbFigureWait;

/// The state of a figure as the last update left it, see nbFigure_GetInfo
typedef struct nbFigureInfo
{
	nbFigureState state;

	/// Seconds in this state
	float stateTime;

	/// The strength of the joints of the ragdoll, from 0 to 1, see nbFigureMotors
	float strength;

	/// How far the ragdoll protects itself from what it flies at, from 0 to 1, and how much of that it braces with its
	/// arms ahead. The rest of it, protect minus brace, it curls up. See nb_clipCurl and nb_clipBrace.
	float protect;
	float brace;

	/// The average speed of the bones, weighted by their mass, in meters per second
	float speed;

	/// Seconds the ragdoll has been lying still, see nbFigureDef::restSpeed
	float restTime;

	/// A lying figure lies on its back and gets up with nb_clipGetUpBack
	bool onBack;

	/// Why a lying figure does not get up yet
	nbFigureWait wait;

	/// Seconds into the get-up clip, and how far it blended from the pose the ragdoll lay in, from 0 to 1
	float getUpTime;
	float getUpBlend;

	/// It gets up after the bank to get up after, see nbFigure_SetGetUp, not after the clips of the library: as
	/// nb_figureGettingUp, or driven by the network given for it as nb_figureTracked
	bool getUpAfterBank;

	/// The flinch of the trunk of a standing figure, as a rotation vector in radians
	b3Vec3 flinch;

	/// A standing figure steps to catch a hit, see nbFigureDef::stepReach, or a figure that catches itself swings a foot,
	/// see nb_figureBalancing
	bool stepping;

	/// A figure that gets up first moves where it has room: without room where it lies, the humanoid looks back along its
	/// spine, to its sides and turned about its pelvis, see the roadmap of the game, 26.15
	bool shifting;

	/// A lying figure pulls an arm or a leg out from under what pins it, see nbFigureDef::pullForce
	bool pulling;

	/// A standing figure follows its clip with dynamic bones near another figure, see nbFigureDef::engageRadius, or one
	/// that gets up does beside something loose, see nb_figureGettingUp, until it stands and its bones are on its clip
	bool following;

	/// A steered figure, see nbFigure_Steer: the velocity it moves with, over the ground and along up, in meters per
	/// second, and whether the probe under its capsule finds ground it can walk on. Zero and false while it is not standing.
	b3Vec3 moveVelocity;
	bool onGround;

	/// Hits that landed, how often the figure was knocked down, got up and broke off getting up, the steps it took to
	/// catch hits, how often it moved to get up, how often it caught itself and stood again, see nb_figureBalancing, and
	/// how often a push made it catch itself, see nbFigureDef::pushForce, and how often it was pushed off its clip while
	/// it followed it and caught itself, see nbFigureDef::engageRadius, and how often it began to pull itself free, see
	/// nbFigureDef::pullForce
	int hitCount;
	int knockdownCount;
	int getUpCount;
	int abortCount;
	int stepCount;
	int shiftCount;
	int catchCount;
	int pushCount;
	int letGoCount;
	int pullCount;

	/// How often a figure that walks after a bank of motions went over to another frame, see nbFigure_SetMotionBank
	int matchSwitches;

	/// How often a figure that follows its animation after a bank caught its body: the animation took the pose of the
	/// bodies and looked in the bank from there, see nbFigure_TrackAnimation
	int matchCatches;
} nbFigureInfo;

/// What a program wants of a steered figure, see nbFigure_Steer
typedef struct nbSteer
{
	/// The velocity the figure wants over the ground, in meters per second. The part along up does not count.
	b3Vec3 velocity;

	/// The heading it wants to face, radians about up, zero facing +z, see nbFigureDef::heading
	float heading;

	/// Face where it moves instead, while it moves faster than 0.1 m/s, and keep that heading when it stops. It goes
	/// across its heading no faster than 0.3 m/s or 0.17 of the speed it wants, whichever is more, and backward no faster
	/// than 0.3 m/s, for the humanoid of 1.8 m: it turns to where it wants to go and gets there as it faces it. Without
	/// it, the figure faces heading and goes with velocity to the side, at a slant or backward. A steered humanoid then
	/// turns its pelvis and legs toward where it goes, walking up to 70 and running up to 90 degrees from its heading,
	/// while its chest and head stay with the heading, and going more than 110 degrees from it, it walks or runs backward.
	/// Its legs turn no faster than its heading may, and it goes across where they walk and against them no faster than
	/// they carry it. They turn no farther than its feet on the ground stay on their own sides, waiting a moment for a
	/// foot to step, so its feet do not cross as it stops or changes where it goes. With it, a steered humanoid turns no
	/// farther than its feet stay uncrossed across where it faces, and waits for a foot to swing past the other for half
	/// a second at most: it faces a new way up to 0.4 s later than its turn rate alone would let it, and its legs do not
	/// go through each other as it turns.
	bool faceVelocity;

	/// Catch itself in its own stance. A steered humanoid with an idle clip of its own that catches itself after a hit
	/// goes over to the stance of the gait of the library as it does walking, see nbFigure_ApplyHit, and back to its clip
	/// once it stands again; with this, it catches itself in the pose of its clip, its guard up, as before round 222.
	bool keepStance;
} nbSteer;

/// A hit on a bone, see nbFigure_ApplyHit
typedef struct nbHitDef
{
	/// Number of the hit event. A hit with the number of one of the last 16 hits the figure took is ignored, so a hit that
	/// several events report lands once. A hit with zero always lands.
	uint32_t id;

	/// The bone that is hit
	int bone;

	/// Impulse in newton seconds, in world space. It spreads from the point over the bones near it along the skeleton, see
	/// nbFigure_ApplyHit.
	b3Vec3 impulse;

	/// Where it hits, in world space
	b3Pos point;
} nbHitDef;

/// A strike of the clip a figure plays, see nbFigure_Strike
typedef struct nbStrikeDef
{
	/// The bone that strikes: the foot of a kick, the hand of a punch
	int bone;

	/// It strikes between these seconds of the clip
	float from;
	float until;

	/// The impulse in newton seconds the figure it touches takes, along the way the bone moves, see nbFigure_ApplyHit:
	/// from nbFigureDef::knockdownImpulse on it catches itself with steps or falls, below that it flinches and sways
	float impulse;

	/// How far around the bone the strike reaches, in meters
	float reach;
} nbStrikeDef;

/// What the figures of a world do, see nbWorld_GetFigureStats
typedef struct nbFigureStats
{
	int figureCount;
	int animatedCount;
	int ragdollCount;
	int gettingUpCount;
	int balancingCount;

	/// Ragdolls, figures that catch themselves and figures that follow their clips whose bones are awake in Box3D. Their
	/// joints keep Box3D from solving whole islands per thread, see "Gelenke und Pakete" in the README.
	int awakeRagdollCount;

	/// Figures that follow their clips with dynamic bones, see nbFigureInfo::following, counted among the animated ones
	/// and those that get up
	int followingCount;

	/// Since the figures were made: hits that landed, knockdowns, get-ups, get-ups broken off, steps to catch hits, moves
	/// to get up where there was room, how often a figure caught itself and stood again, how often a push made a
	/// standing figure catch itself, how often a figure was pushed off the clip it followed, and how often one began to
	/// pull itself free
	int hitCount;
	int knockdownCount;
	int getUpCount;
	int abortCount;
	int stepCount;
	int shiftCount;
	int catchCount;
	int pushCount;
	int letGoCount;
	int pullCount;

	/// How often a strike of a clip landed on another figure, see nbFigure_Strike
	int strikeCount;
} nbFigureStats;

/// The bones of the humanoid that nbMakeHumanoidBones builds, in the order of its array. The trunk runs from the pelvis
/// through belly, ribs and the lower chest to the chest, which carries the arms and on the neck the head. The four from
/// the belly up are its spine.
typedef enum nbHumanoidBone
{
	nb_humanoidPelvis,
	nb_humanoidBelly,
	nb_humanoidRibs,
	nb_humanoidLowerChest,
	nb_humanoidChest,
	nb_humanoidNeck,
	nb_humanoidHead,
	nb_humanoidUpperArmLeft,
	nb_humanoidForearmLeft,
	nb_humanoidHandLeft,
	nb_humanoidUpperArmRight,
	nb_humanoidForearmRight,
	nb_humanoidHandRight,
	nb_humanoidThighLeft,
	nb_humanoidShinLeft,
	nb_humanoidFootLeft,
	nb_humanoidThighRight,
	nb_humanoidShinRight,
	nb_humanoidFootRight,
	nb_humanoidBoneCount
} nbHumanoidBone;

/// The most keyframes of a clip of the library, see nbMakeHumanoidClip
#define NB_HUMANOID_CLIP_KEYFRAMES 96

/// A vertex of a skin, see nbSkin: where it lies in the rest pose of the figure the skin is written for, in meters, its
/// normal times 127, its material and the pose it moves with, an index into the poses of the skin
typedef struct nbSkinVertex
{
	float position[3];
	int8_t normal[3];
	uint8_t material;
	uint16_t pose;
} nbSkinVertex;

/// A pose of a skin, what its vertices move with: the pose of the bone first against its rest pose, or with a share
/// above zero a pose between those of the bones first and second, turned by that share from the first to the second
/// about the pivot, the joint between them as a point in the rest pose of the figure. So a skin stays one piece where
/// a joint bends.
typedef struct nbSkinPose
{
	int first;
	int second;
	float share;
	b3Vec3 pivot;
} nbSkinPose;

/// A skin over the bones of a figure, to draw the figure: a mesh in the rest pose of the figure it is written for, that
/// figure standing on the origin with its root at its stand height, its y axis up and facing +z, the rest pose of every
/// bone in that frame, the root first, and the poses the vertices move with. A game keeps the mesh, asks for the poses
/// in every frame, see nbFigure_PoseSkin, and moves every vertex with its pose, on the graphics card or before. The
/// data are constant and shared, nothing is to be freed.
typedef struct nbSkin
{
	const nbSkinVertex* vertices;
	int vertexCount;

	/// Triangles, three indices each, counter-clockwise seen from outside
	const uint16_t* indices;
	int indexCount;

	/// The rest pose of every bone of the figure
	const b3Transform* rest;
	int boneCount;

	const nbSkinPose* poses;
	int poseCount;

	/// The materials the vertices name, from 0
	int materialCount;

	/// The height in meters of the figure the skin is written for
	float height;
} nbSkin;

/** @} */

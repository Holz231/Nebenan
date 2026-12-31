// SPDX-License-Identifier: MIT
// Nebenan - polygonal real-time destruction for Box3D
//
// Nebenan breaks convex polyhedra into convex polyhedra. There are no voxels. Every chunk is a
// Box3D hull shape, every free piece of debris is a Box3D rigid body, and structures are held
// together by a support graph of bonds between touching chunk faces.
//
// Typical frame:
//
//   nbDrawPoses poses = nbWorld_GetDrawPoses( destructionWorld, nbWorld_GetStepFraction( destructionWorld ) );
//   nbEvents events = nbWorld_GetEvents( destructionWorld );
//   // move the render meshes of the bodies to their poses, update them from the events, apply impacts
//   nbWorld_Advance( destructionWorld, frameTime );
//   // draw every chunk at the pose of its body while the steps run on a thread of their own

#pragma once

#include "base.h"
#include "types.h"

#include "box3d/box3d.h"

/**
 * @defgroup world World
 * A destruction world lives next to a Box3D world and owns all destructibles in it.
 * @{
 */

/// Start a pool of threadCount threads besides the calling one, for Nebenan and Box3D together. Hand it to Box3D with
/// b3WorldDef::enqueueTask = nbEnqueueTask, b3WorldDef::finishTask = nbFinishTask and b3WorldDef::userTaskContext set
/// to the pool, and to Nebenan with nbWorldDef::taskSystem. Then both share the cores instead of crowding them with
/// threads of their own, and the threads take the tasks of a step or an impact before destructibles that are prepared in
/// the background.
NB_API nbTaskSystem* nbCreateTaskSystem( int threadCount );

/// Stop the threads of a pool. The worlds that use it must be gone.
NB_API void nbDestroyTaskSystem( nbTaskSystem* taskSystem );

/// b3EnqueueTaskCallback of a pool from nbCreateTaskSystem, the user context is the pool
NB_API void* nbEnqueueTask( b3TaskCallback* task, void* taskContext, void* userContext, const char* taskName );

/// b3FinishTaskCallback of a pool from nbCreateTaskSystem, the user context is the pool
NB_API void nbFinishTask( void* userTask, void* userContext );

/// The hardware threads of this machine, at least one.
NB_API int nbGetHardwareThreadCount( void );

/// The cores of the fastest kind on this machine, without their second hardware threads and without efficiency cores.
/// Zero if the system does not tell.
NB_API int nbGetPerformanceCoreCount( void );

/// How many threads Box3D and Nebenan run best with on this machine, for b3WorldDef::workerCount and
/// nbWorldDef::workerCount, and one less for nbCreateTaskSystem: one per performance core, at most 8. Second hardware
/// threads and efficiency cores add little to the solver or slow it down, and so do more threads than cores. With the
/// step on a thread of its own, see nbWorldDef::asyncStep, one hardware thread stays free for the thread that draws,
/// since the workers of a step wait for their next task without sleeping.
NB_API int nbGetRecommendedWorkerCount( bool asyncStep );

/// Default world definition.
NB_API nbWorldDef nbDefaultWorldDef( void );

/// Create a destruction world for an existing Box3D world. There can be as many at once as Box3D has, B3_MAX_WORLDS.
NB_API nbWorldId nbCreateWorld( const nbWorldDef* def );

/// Destroy a destruction world and all bodies and shapes it created in the Box3D world.
NB_API void nbDestroyWorld( nbWorldId worldId );

/// Is this world id valid?
NB_API bool nbWorld_IsValid( nbWorldId worldId );

/// Process collision damage and debris management. Call once after every b3World_Step and nbWorld_LayHits right before
/// it, or let nbWorld_Step do all three.
NB_API void nbWorld_Update( nbWorldId worldId, float timeStep );

/// Lay the hits on figures a network drives as forces on their bones over the next step of timeStep seconds, see
/// nbFigure_ApplyHit and nbFigure_PressHit, and set the swing limits that follow the bend of a hinge, as those of the
/// ankles of the humanoid follow its knees, for the angle it stands at, see nbBoneDef::lowerSwingYBent. It also keeps
/// how the bodies move, for those that go on after they hit a figure, see nbFigureDef::knockdownImpulse. Only for a
/// program that steps the Box3D world itself: it calls this right before every b3World_Step, as nbWorld_Step does, and
/// ends to the bit where nbWorld_Step ends. Without it such hits wait, adding up, until a step lays them, those limits
/// stay where they were, and a heavy body stops at the figure it hits. A step of no time lays no hits.
NB_API void nbWorld_LayHits( nbWorldId worldId, float timeStep );

/// Step the Box3D world with b3World_Step and update the destruction with nbWorld_Update. With nbWorldDef::asyncStep both
/// run on a thread of Nebenan and this returns right away, a step called meanwhile follows the one before. The calling
/// thread waits for them as soon as it calls a function of Nebenan or Box3D for the two worlds, so the program does all
/// of that before the step and draws while it runs. Other threads must leave the worlds alone until then.
NB_API void nbWorld_Step( nbWorldId worldId, float timeStep, int subStepCount );

/// How many steps of timeStep seconds a frame of frameTime seconds takes with nbWorld_Step, the time left over waits for
/// the next frame. When the steps cannot keep up, the simulation slows down instead of taking more and more steps per
/// frame, which would slow down every frame further: A frame counts at most 0.1 s and takes at most as many steps as
/// make 1/30 s, rounded, from one to eight, and as make 1/60 s unless the last step with its update took less than 4 ms
/// per 1/60 s. These are two steps or one at 60 Hz, four or two at 120 Hz and one at 30 Hz. Waits for the steps.
NB_API int nbWorld_PlanSteps( nbWorldId worldId, float frameTime, float timeStep );

/// The latest move of every body that moved in the steps of nbWorld_Step since the previous call, without the bodies that
/// went meanwhile. Waits for the steps, from any thread. The array stays valid until the next call.
NB_API b3BodyEvents nbWorld_GetBodyEvents( nbWorldId worldId );

/// Where to draw the bodies that move: between their poses before and after the last step of nbWorld_Step, fraction of
/// the way, so the picture moves smoothly when frames come more often than steps. With nbWorld_GetStepFraction the
/// picture lies one step behind the physics. The center of mass moves on a straight line and the body turns the short
/// way. Holds every body whose pose to draw changed since the previous call: the ones that moved in the last step, and
/// once more the ones that stopped since, at their last pose. Collects from the first call on, which has none. Waits for
/// the steps, from any thread. The array stays valid until the next call.
NB_API nbDrawPoses nbWorld_GetDrawPoses( nbWorldId worldId, float fraction );

/// How far the time that nbWorld_PlanSteps left over for the next step reaches into it, from 0 to 1, the fraction for
/// nbWorld_GetDrawPoses. 1 until the first call of nbWorld_PlanSteps.
NB_API float nbWorld_GetStepFraction( nbWorldId worldId );

/// Take the steps that a frame of frameTime seconds needs at the step rate of the world, see nbWorldDef::stepRate: plans
/// them with nbWorld_PlanSteps and starts each with nbWorld_Step and nbGetSubStepCount substeps. Returns how many it
/// started.
NB_API int nbWorld_Advance( nbWorldId worldId, float frameTime );

/// Change the steps per second of nbWorld_Advance from the next call on, see nbWorldDef::stepRate. Call it on the thread
/// that plans the steps. It does not wait for the steps.
NB_API void nbWorld_SetStepRate( nbWorldId worldId, float stepRate );

/// The steps per second of nbWorld_Advance, see nbWorldDef::stepRate. Does not wait for the steps.
NB_API float nbWorld_GetStepRate( nbWorldId worldId );

/// The substeps of a step at stepRate steps per second that make 480 substeps per second: 16 at 30 Hz, 8 at 60 Hz and 4
/// at 120 Hz, at least one. For a program that steps with nbWorld_Step or b3World_Step on its own. Fewer cost less
/// where no figure is driven by a network, but a network drives only a figure in a world with the substeps it learnt
/// with, see nbTrackerInfo::subSteps, and the bones of a figure jerk more with fewer.
NB_API int nbGetSubStepCount( float stepRate );

/// Run fcn( context ) after the steps that the calling thread started with nbWorld_Step, on the thread that takes them and
/// before the steps that follow, or right here if none runs. Like a step, fcn may use the two worlds while the calling
/// thread goes on, so that thread must leave alone what fcn touches until it waits for the steps. fcn must not call the
/// functions that wait for the steps from every thread: nbWorld_Step, nbWorld_RunAfterStep, nbWorld_GetBodyEvents,
/// nbWorld_SetAsyncStep, nbWorld_SetWorkerCount and nbDestroyWorld.
NB_API void nbWorld_RunAfterStep( nbWorldId worldId, nbAfterStepFcn* fcn, void* context );

/// Turn the thread of nbWorld_Step on or off, see nbWorldDef::asyncStep. Waits for the steps.
NB_API void nbWorld_SetAsyncStep( nbWorldId worldId, bool enabled );

/// Apply an impact immediately. This refines chunks near the impact with a Voronoi fracture,
/// damages bonds, detaches fragments and lets unsupported parts collapse.
NB_API nbImpactResult nbWorld_ApplyImpact( nbWorldId worldId, const nbImpactDef* def );

/// Cast a ray and apply the impact at the first chunk hit. The impact point and direction of
/// the definition are replaced by the hit point and the ray direction.
/// @return true if a chunk was hit
NB_API bool nbWorld_CastImpact( nbWorldId worldId, b3Pos origin, b3Vec3 translation, const nbImpactDef* def,
								nbImpactResult* result );

/// Get the events collected since the previous call. The arrays stay valid until the next call.
NB_API nbEvents nbWorld_GetEvents( nbWorldId worldId );

/// Get counters and timings.
NB_API nbStats nbWorld_GetStats( nbWorldId worldId );

/// Where the time of the steps went since the world was created or since nbWorld_ResetProfile, per step: Box3D's stages
/// and the parts of them that run on the calling thread alone, the update and its parts, the impacts, the share of the
/// largest island and how long the workers take to start. Waits for the steps.
NB_API nbProfile nbWorld_GetProfile( nbWorldId worldId );

/// Start the profile anew, for example once a scene is loaded. Waits for the steps.
NB_API void nbWorld_ResetProfile( nbWorldId worldId );

/// The worker counts to measure the scaling with on this machine: 1, 2, 4 and so on below the recommended count of
/// nbGetRecommendedWorkerCount without nbWorldDef::asyncStep, and that count itself. Returns how many, at most capacity.
NB_API int nbGetScalingWorkerCounts( int* counts, int capacity );

/// Fit T(n) = serial + parallel / n to every stage of profiles of the same work with different numbers of workers, by
/// least squares with both parts at least zero. With a single number of workers all time counts as serial.
NB_API nbScaling nbFitScaling( const nbProfile* profiles, int count );

/// Milliseconds per step of a stage with this many workers, from the fit.
NB_API float nbScaling_Project( const nbScaling* scaling, nbProfileStage stage, int workerCount );

/// The name of a stage of nbProfile, in English, for logs and tables.
NB_API const char* nbGetProfileStageName( nbProfileStage stage );

/// Write the profiles of the same work with different numbers of workers as a table into text: every stage per number
/// of workers, its fit and its projection to 8 and 16 workers, then the parts on the calling thread alone, the largest
/// island and the start of the workers. Writes at most capacity bytes with the terminating zero and returns the length
/// of the whole table, like snprintf.
NB_API int nbFormatScalingReport( const nbProfile* profiles, int count, char* text, int capacity );

/// Change the number of fracture workers, see nbWorldDef::workerCount. Restarts the internal threads.
NB_API void nbWorld_SetWorkerCount( nbWorldId worldId, int count );

/// Change the moving debris budget, see nbWorldDef::maxDebrisBodies. It bounds the work of the Box3D step. The next
/// update freezes what is over budget into rubble.
NB_API void nbWorld_SetDebrisBudget( nbWorldId worldId, int maxDebrisBodies );

/// Change how long debris must keep still before it counts as at rest, see nbWorldDef::debrisRestTime. Applies to the
/// next update.
NB_API void nbWorld_SetDebrisRestTime( nbWorldId worldId, float seconds );

/// Change how much load the bonds carry, see nbWorldDef::supportScale. The next update checks every structure again.
/// Turning the check on measures the faces of the bonds of every structure without floors once, only the check needs
/// their shape.
NB_API void nbWorld_SetSupportScale( nbWorldId worldId, float scale );

/// Change how the storeys of a building give way and the top storey, see nbWorldDef::storeyCollapse and
/// nbWorldDef::topStoreyCollapse. Every storey keeps where it lies in the ranges. The next update checks every structure
/// again.
NB_API void nbWorld_SetStoreyCollapse( nbWorldId worldId, nbStoreyCollapse storeys, nbStoreyCollapse topStorey );

/// Change the size of the fragments of all materials, see nbWorldDef::fragmentScale. Applies to the next impacts.
NB_API void nbWorld_SetFragmentScale( nbWorldId worldId, float scale );

/// Find the chunk that owns a Box3D shape. Returns null if the shape is not a chunk.
NB_API nbChunkId nbWorld_GetChunkFromShape( nbWorldId worldId, b3ShapeId shapeId );

/// Remove all free debris bodies.
NB_API void nbWorld_ClearDebris( nbWorldId worldId );

/** @} */

/**
 * @defgroup destructible Destructible
 * @{
 */

/// Default material. Plain concrete.
NB_API nbMaterial nbDefaultMaterial( void );

/// Default destructible definition.
NB_API nbDestructibleDef nbDefaultDestructibleDef( void );

/// Default piece definition, a unit cube.
NB_API nbPieceDef nbDefaultPieceDef( void );

/// Create a destructible from convex pieces. Touching faces of different pieces are bonded.
NB_API nbDestructibleId nbCreateDestructible( nbWorldId worldId, const nbDestructibleDef* def, const nbPieceDef* pieces,
											  int pieceCount );

/// Create many destructibles at once, defs[i] from the pieceCounts[i] pieces at pieceLists[i], and write their ids to ids.
/// The same as calling nbCreateDestructible for each of them in order, with the same ids and the same chunks and bonds to
/// the bit, but faster with workers: while the calling thread builds one destructible into the world, the workers
/// already compute the cells of the next. One without pieces gets a null id.
NB_API void nbCreateDestructibles( nbWorldId worldId, const nbDestructibleDef* defs, const nbPieceDef* const* pieceLists,
								   const int* pieceCounts, int count, nbDestructibleId* ids );

/// Start creating many destructibles like nbCreateDestructibles, but in the background: the workers draw the sites and
/// compute the cells, the shapes of the whole pieces and the contact areas, while the calling thread goes on, for
/// example with the physics step. Nothing goes into the world before nbFinishCreating builds them in. The definitions,
/// the pieces and all they point to must stay alive until then. Without workers, all of it happens right here, and so
/// it does for every destructible beyond the 32 that the built-in threads can have in the background at a time. A world
/// that is destroyed with creations in flight waits for its workers and drops what they prepared.
NB_API nbCreationId nbStartCreating( nbWorldId worldId, const nbDestructibleDef* defs, const nbPieceDef* const* pieceLists,
									 const int* pieceCounts, int count );

/// Build the destructibles of nbStartCreating into the world and write their ids, in order. They get the ids, chunks and
/// bonds to the bit that nbCreateDestructibles would give them at this point, waiting for the workers if they are not
/// done. The time of this call decides the result, never the speed of the workers. One without pieces gets a null id.
NB_API void nbFinishCreating( nbCreationId creationId, nbDestructibleId* ids );

/// Create a destructible box, for example a wall.
NB_API nbDestructibleId nbCreateBox( nbWorldId worldId, const nbDestructibleDef* def, b3Vec3 halfExtents );

/// Destroy a destructible with all of its chunks, bodies and shapes.
NB_API void nbDestroyDestructible( nbDestructibleId destructibleId );

/// Is this destructible id valid?
NB_API bool nbDestructible_IsValid( nbDestructibleId destructibleId );

/// Number of chunks of this destructible, glued or free.
NB_API int nbDestructible_GetChunkCount( nbDestructibleId destructibleId );

/// Get the chunks of this destructible.
/// @return the number of chunks written
NB_API int nbDestructible_GetChunks( nbDestructibleId destructibleId, nbChunkId* chunks, int capacity );

/// Get the user data of a destructible.
NB_API void* nbDestructible_GetUserData( nbDestructibleId destructibleId );

/// Is the destructible as it was created? Nothing damaged or broke a bond of it, and no chunk broke off or went away.
NB_API bool nbDestructible_IsIntact( nbDestructibleId destructibleId );

/// Can the destructible go now and come back later without anything noticing? That holds for a static destructible that
/// is intact, see nbDestructible_IsIntact, with nothing within margin meters of its bounds that could lie on it or hit it:
/// no debris, no rubble and no body that moves or can be moved. Static bodies, sensors, the standing parts of other
/// destructibles and shapes that do not collide with its chunks do not count. Created again from the same definition, it
/// has the same chunks and bonds to the bit, only with new ids.
/// This streams a large city: destroy the intact houses far from everything that happens with nbDestroyDestructible,
/// and create them again with nbCreateDestructibles before anything can come near them.
NB_API bool nbDestructible_CanUnload( nbDestructibleId destructibleId, float margin );

/// Whether destructibles can be saved with nbSaveDestructibles now, to go out of the world and come back later as they
/// were: each of them rests, every part of it stands or is rubble, its load check has run, nothing that moves or can be
/// moved lies within margin meters of its parts, and rubble lies on chunks of the set only, as no other rubble lies on
/// them. Destructibles whose rubble lies on each other go together.
NB_API bool nbCanSaveDestructibles( const nbDestructibleId* ids, int count, float margin );

/// Save destructibles at rest into a buffer: their chunks with their shapes, bonds, actors and rubble with what it lies on,
/// and the Box3D bodies of the rubble. The world does not change, so nbDestroyDestructible takes them out afterwards.
/// Returns the bytes it takes and writes them if they fit, so a call with a null buffer gives the size. Zero if one of
/// them does not rest or rubble links it to a destructible outside the set, see nbCanSaveDestructibles. The buffer loads
/// into the build that wrote it.
NB_API size_t nbSaveDestructibles( const nbDestructibleId* ids, int count, void* buffer, size_t capacity );

/// Bring destructibles saved with nbSaveDestructibles back into a world, with their chunks, bonds, actors and rubble to the
/// bit, under new ids that it writes in the order of the save. Their chunks are reported as created. Returns false and
/// changes nothing for a buffer of another build or one that does not hold what was saved.
NB_API bool nbLoadDestructibles( nbWorldId worldId, const void* buffer, size_t size, nbDestructibleId* ids );

/** @} */

/**
 * @defgroup chunk Chunk
 * @{
 */

/// Is this chunk id valid?
NB_API bool nbChunk_IsValid( nbChunkId chunkId );

/// The body carrying this chunk. The chunk geometry is in the local frame of this body.
NB_API b3BodyId nbChunk_GetBody( nbChunkId chunkId );

/// The Box3D hull shape of this chunk.
NB_API b3ShapeId nbChunk_GetShape( nbChunkId chunkId );

/// The destructible this chunk belongs to.
NB_API nbDestructibleId nbChunk_GetDestructible( nbChunkId chunkId );

/// Volume in cubic meters.
NB_API float nbChunk_GetVolume( nbChunkId chunkId );

/// Centroid in the local frame of the chunk body.
NB_API b3Vec3 nbChunk_GetCentroid( nbChunkId chunkId );

/// Number of fracture generations between this chunk and its original piece.
NB_API int nbChunk_GetDepth( nbChunkId chunkId );

/// Material of the chunk, the one of its original piece. Zero for an invalid chunk.
NB_API nbMaterial nbChunk_GetMaterial( nbChunkId chunkId );

/// Number of intact bonds of this chunk.
NB_API int nbChunk_GetBondCount( nbChunkId chunkId );

/// Is the chunk glued to the world directly through an anchor?
NB_API bool nbChunk_IsAnchored( nbChunkId chunkId );

/// Is the chunk part of free debris or a collapsing part, as opposed to a static structure?
NB_API bool nbChunk_IsDynamic( nbChunkId chunkId );

/// The convex polyhedron of the chunk.
NB_API nbGeometry nbChunk_GetGeometry( nbChunkId chunkId );

/// Which faces of the chunk can be seen. A face that the interfaces of the chunk's bonds cover completely lies
/// inside the structure and is false. When the chunk loses a bond it shows up in nbEvents::exposedChunks.
/// @param visible one flag per face of nbChunk_GetGeometry
/// @return the number of flags written
NB_API int nbChunk_GetVisibleFaces( nbChunkId chunkId, bool* visible, int capacity );

/** @} */

/**
 * @defgroup stream Stream
 * A world too large to hold at once, like a city of tens of thousands of houses, keeps only the destructibles near its
 * viewers and near anything that moves. The stream decides which ones and when, the program says what stands where.
 * @{
 */

/// Default stream definition: sites within 100 m of a viewer load, two per update, and go beyond 120 m once no body moved
/// within 20 m of them for five seconds, four per update, of those one damaged one with its rubble. A moving body loads the
/// sites within 10 m of it.
NB_API nbStreamDef nbDefaultStreamDef( void );

/// Create a stream for a world. Its sites start out of the world, see nbStream_AddSite.
NB_API nbStreamId nbCreateStream( nbWorldId worldId, const nbStreamDef* def );

/// Destroy a stream. Its sites in the world stay as destructibles of their own, a load in the background is built in
/// first, and the damaged sites it kept go. The world destroys its streams with it.
NB_API void nbDestroyStream( nbStreamId streamId );

/// Add a site: a place where the destructible that nbStreamDef::prepareFcn defines for it stands, with bounds that hold
/// it as it is built. Returns its number, counting from zero. It loads once a viewer or a moving body comes near.
NB_API int nbStream_AddSite( nbStreamId streamId, b3AABB bounds );

/// Load every site within the load radius of the viewers at once, with nbCreateDestructibles, for the start of a level
/// or after a viewer jumped far. Those the workers prepare already are built in first.
NB_API void nbStream_LoadAround( nbStreamId streamId, const b3Vec3* viewers, int viewerCount );

/// Stream around the viewers, once per frame: the sites that can go go, the ones the workers prepared come into the
/// world, and the next ones start, the ones a moving body asked for first, then the nearest. Every step marks the sites
/// near the bodies that moved. With nbWorldDef::asyncStep after nbWorld_Step this runs on the thread of the steps, after
/// them, see nbWorld_RunAfterStep, and the viewers are copied.
NB_API void nbStream_Update( nbStreamId streamId, const b3Vec3* viewers, int viewerCount );

/// Change the load radius, see nbStreamDef::loadRadius. Applies to the next update.
NB_API void nbStream_SetLoadRadius( nbStreamId streamId, float radius );

/// The destructible of a site, null while it is not in the world. It belongs to the stream: if the application destroys
/// it, the site stays empty for good and counts as a damaged one in the world.
NB_API nbDestructibleId nbStream_GetDestructible( nbStreamId streamId, int site );

/// Get counters and timings.
NB_API nbStreamStats nbStream_GetStats( nbStreamId streamId );

/** @} */

/**
 * @defgroup figure Figure
 * Figures after the hybrid of Overgrowth, see the types. The same Box3D world simulates them with the debris. Every
 * update after a step moves the bones of the animated figures toward the next pose of their clip, turns the figures that
 * were hit hard into active ragdolls, sets the joints of the ragdolls and gets those up that lie still.
 * @{
 */

/// Default bone: a capsule of 1 kg along y with a ball joint to its parent.
NB_API nbBoneDef nbDefaultBoneDef( void );

/// Default rig definition.
NB_API nbRigDef nbDefaultRigDef( void );

/// Write the bones of a humanoid of this height in meters and mass in kilograms, nb_humanoidBoneCount of them in the
/// order of nbHumanoidBone, built like a mannequin with the widths, the head and the arms of men of its height and
/// weight, after the survey ANSUR II: a round pelvis as the root, a trunk of belly, ribs and a chest in two parts as
/// rounded blocks on ball joints that let the back round, arch, lean and turn, a neck and a head as a rounded box on
/// ball joints, arms and legs as capsules that hang down with ball joints at the shoulders, hips, wrists and ankles and
/// hinges at the elbows and knees, simple capsules as hands and boxes as feet. It stands with its y axis up and faces
/// +z. Returns the stand height of nbFigureDef: the height of the pelvis origin over the soles in the stance its gait
/// walks from, a little in the knees. Standing still it stands upright, 1.8 cm higher at 1.8 m, see nb_clipIdle. The
/// shoulder joints lie where the mannequin of tools/mannequin has them, 37.4 cm apart at 1.8 m, 3.1 cm closer than on
/// those men. The names of the bones are static strings.
NB_API float nbMakeHumanoidBones( float height, float mass, nbBoneDef* bones, int capacity );

/// The convex hull of a bone that is a box or a rounded box, in the frame of the bone, as the physics has it: to draw it.
/// Null for a capsule. Destroy it with b3DestroyHull.
NB_API b3HullData* nbCreateBoneHull( const nbBoneDef* bone );

/// Write a clip of the library for the humanoid of nbMakeHumanoidBones of this height: up to capacity keyframes and their
/// rotations, the bones of each keyframe one after the other, and the clip that points at them. Returns the number of
/// keyframes, at most NB_HUMANOID_CLIP_KEYFRAMES, zero if the arrays are too small. To look at a clip, change it, or give
/// a figure a changed one, see nbFigureDef::clips.
NB_API int nbMakeHumanoidClip( nbFigureClip which, float height, nbKeyframe* keyframes, b3Quat* rotations, int capacity,
							   nbClipDef* clip );

/// Sample a clip at a time: the rotations of its bones and the root, interpolated between the two keyframes around the
/// time, up to capacity. Past the end the last pose, or around again for a clip that loops, closed as a figure plays it
/// where its last keyframe is not its first, see nbClipDef::loop. Root may be null.
NB_API void nbSampleClip( const nbClipDef* clip, float time, b3Quat* rotations, b3Transform* root, int capacity );

/// How far a rotation of a bone against its rest pose, as a keyframe has it, takes its joint past the limits of the
/// bone, see nbJointCheck. A bone on a fixed joint, like the root, lies within them. Swing limits that follow the bend
/// of the parent, see nbBoneDef::lowerSwingYBent, hold here as wide as they go; nbCheckPose takes them for the bend in
/// the pose.
NB_API nbJointCheck nbCheckJoint( const nbBoneDef* bone, b3Quat rotation );

/// How far one bone of a pose lies past the limits of its joint, see nbCheckJoint: the rotations of every bone against
/// its rest pose, as nbCheckPose takes them, and swing limits that follow the bend of the parent, see
/// nbBoneDef::lowerSwingYBent, for the angle of that hinge in the pose. To tell which limit of which bone a pose
/// lies past, where nbCheckPose gives the farthest alone.
NB_API nbJointCheck nbCheckPoseJoint( const nbBoneDef* bones, int bone, const b3Quat* rotations );

/// Check a pose of a rig: the rotation of every bone against its rest pose, one per bone as in a keyframe, the root's
/// unused. Whether a joint lies past its limits, and whether two bones that no joint joins lie in each other, see
/// nbPoseCheck. Past may be null: for every bone up to capacity, how far its joint lies past its limits in radians,
/// the larger of twist and swing, negative within them. To check the poses a game makes itself, a stance or the
/// keyframes of an editor, before a figure plays them.
NB_API nbPoseCheck nbCheckPose( const nbRigDef* rig, const b3Quat* rotations, float* past, int capacity );

/// Check every keyframe of a clip for a rig, see nbCheckPose: the worst of them, and in past the worst of every bone.
/// A clip made for other bones or converted from another skeleton often turns a joint farther than its bone can go; a
/// figure plays it as it is.
NB_API nbPoseCheck nbCheckClip( const nbRigDef* rig, const nbClipDef* clip, float* past, int capacity );

/// Turn the arms of a series of poses of the humanoid of nbMakeHumanoidBones out of its body, as recordings of people
/// need: the bones of the figure are as thick as those of men of its height and weight, and a person with a thinner
/// body, or a hand that lay on it, leaves the arms in the trunk, the head, a thigh or the other arm, where the bones of
/// a figure collide and cannot follow. In every pose where an upper arm, forearm or hand lies more than tolerance, in
/// meters, deeper than at rest in a bone that no joint joins it to, the shoulder turns about any axis and the elbow
/// about its hinge as little as they can for it not to, never farther past the limits of their joints than in the pose;
/// the hand keeps its rotation against the forearm, the rest of the body stays as it is. The left arm turns first and
/// the right one against it. The poses follow each other as the frames of one motion: in each pose the turns of least
/// cost are searched from no turn and from twelve starts, and of those the one per pose is taken that costs least over
/// all poses together, with what the turns change from pose to pose; then the turns are smoothed over the poses and
/// searched again where the smoothing left an arm in the body. So a small change in one pose seldom sends an arm
/// another way for the rest of the motion, see "Arme heraus: zwei Lösungen" in docs/Roadmap.md. Where the turns still
/// jump from one pose to the next, as where a recording takes an arm through a bone and the least turns hold it back
/// before the bone and set it ahead of it from then on, the poses around the jump are searched together, and the arm
/// turns aside and passes the bone, see "Arme heraus: um den Knochen herum" there. Rotations holds poseCount poses of
/// rig->boneCount rotations against the rest pose, the root's unused, as nbCheckPose takes one, and is changed in
/// place; the rig must be the humanoid with nb_humanoidBoneCount bones. Deterministic. For the banks and motions a
/// network learns from, see tools/protomotions/export_motion.py.
NB_API nbArmsOutResult nbHumanoidArmsOut( const nbRigDef* rig, b3Quat* rotations, int poseCount, float tolerance );

/// Turn the legs of a series of poses of the humanoid of nbMakeHumanoidBones apart, as recordings of people need: the
/// bones of the figure are as thick as those of men of its height and weight, and a person with thinner legs, who sets
/// the feet close or passes one foot close by the other, leaves a thigh, shin or foot in the other leg, where the bones
/// of a figure collide and cannot follow. Where a bone of one leg lies more than tolerance, in meters, deeper than at
/// rest in a bone of the other, the legs turn outward at the hips as little as they can for it not to, and never take
/// a hip farther past its limits than in the pose. The feet keep their rotation in the frame of the pelvis as far as the
/// ankles can without going farther past their limits than in the pose, and turn with the leg by the rest. A leg whose
/// foot stands, feet[2 * pose] for the left and feet[2 * pose + 1] for the right, turns by one angle about one axis held
/// fixed in the world as long as it stands, the axis ahead of the pelvis in the middle pose of the stance, so that the
/// turn moves the foot by the same in the world in every pose, also where the pelvis turns over it: the most any pose
/// of the stance or of the swings next to it within 6 poses of it needs, or less where a hip lies at its limits in a
/// pose of the stance. While the other foot stands only the swinging leg turns, and where both or neither stand, both
/// alike. A swinging leg turns from the angle of its last stance to that of the next evenly over the swing, and farther
/// where it needs to pass the other leg, keeping that turn for 6 poses before and after where it can, and changes its
/// turn by no more than 0.2 degrees from one pose to the next but where a stance next to it turns less than a pose near
/// it needs; it turns about the axis of its last stance, then about the axis ahead of the pelvis in the middle of the
/// swing and about that of its next stance, going over at the pace of its turn. The poses follow each other as the
/// frames of one motion. Feet may be null: then no foot stands. Rotations holds poseCount poses of rig->boneCount
/// rotations against the rest pose, as nbCheckPose takes one, with the rotation of the root in the world in the root's
/// slot, which only gives the axes of the stances: identity where it is not known, then every leg turns about the axis
/// ahead of the pelvis, as until 19 December 2026. It is changed in place but for the root's slot; the rig must be the
/// humanoid with nb_humanoidBoneCount bones. Turn the thighs back before, see nbHumanoidLegsUntwist, and the legs
/// before the arms, see nbHumanoidArmsOut: an arm that lay on a thigh may lie in it once the thigh turned.
/// Deterministic. For the banks and motions a network learns from, see tools/protomotions/export_motion.py.
NB_API nbLegsOutResult nbHumanoidLegsOut( const nbRigDef* rig, b3Quat* rotations, const bool* feet, int poseCount,
										  float tolerance );

/// Turn back the thighs of a series of poses of the humanoid of nbMakeHumanoidBones that twist past their limits about
/// themselves, as recordings need whose nearly straight knee took its plane from the foot: a straight leg does not tell
/// how far the thigh and how far the foot turn, and a leg turned far against the pelvis then turns it all in the thigh.
/// Such a leg turns about the line from its hip to its ankle, the foot kept where it is in the frame of the pelvis, as
/// little as it can for the thigh to come within its limits, so the foot takes the rest about the shin: no farther than
/// the foot stays within its limits, or no farther past them than in the pose, and the thigh swings no farther past its
/// limits than in the pose. Bent by 5 degrees or less a leg may turn by up to 60 degrees, bent by 45 or more not at
/// all, smoothly between by the sine of the bend, as tools/mannequin/make_clip.py takes the plane of a knee from its
/// foot; the knee moves with the turn, the ankle stays. Every pose on its own, and still the turn changes smoothly from
/// pose to pose. Rotations holds poseCount poses of rig->boneCount rotations against the rest pose, as nbCheckPose
/// takes one, the root's unused, and is changed in place, the thighs and the feet alone; the rig must be the humanoid
/// with nb_humanoidBoneCount bones. Turn the thighs back before turning the legs apart, see nbHumanoidLegsOut.
/// Deterministic. See "Überschuss der Oberschenkel an den Fuß" in docs/Roadmap.md.
NB_API nbLegsUntwistResult nbHumanoidLegsUntwist( const nbRigDef* rig, b3Quat* rotations, int poseCount );

/// Turn back the feet of a series of poses of the humanoid of nbMakeHumanoidBones that lie past the limits of their
/// ankles, as recordings of lying and kneeling need: on the front with the toes tucked under, and kneeling on the heels
/// with the toes turned in, the skeleton of a recording puts into the ankle what the toes and the foot of a person
/// take, past its own limits too. The ankle of the figure does not give, so a figure put into such a pose has its foot
/// thrown back at once, and one that follows it pulls against the limit. The swing of such a foot turns back about its
/// own axis to the edge of its limits, as they stand for the bend of its knee, see nbBoneDef::lowerSwingYBent, and its
/// twist to its range, as nbCheckPoseJoint measures both: afterwards it finds the foot within them. A foot within its
/// limits stays as it is, bit for bit, so does every other bone: the foot is the last bone of its leg, and nothing
/// moves with it. Every pose on its own, and the turn back changes from pose to pose as smoothly as the foot and the
/// knee do. Rotations holds poseCount poses of rig->boneCount rotations against the rest pose, as nbCheckPose takes
/// one, the root's unused, and is changed in place; the rig must be the humanoid with nb_humanoidBoneCount bones. Turn
/// the feet back last, after nbHumanoidLegsUntwist and nbHumanoidLegsOut, which turn the feet with the legs.
/// Deterministic. See "Füße an die Grenzen ihrer Knöchel" in docs/Roadmap.md.
NB_API nbFeetWithinResult nbHumanoidFeetWithin( const nbRigDef* rig, b3Quat* rotations, int poseCount );

/// Tilt the pelvis of a series of poses of the humanoid of nbMakeHumanoidBones forward where a thigh stretches back
/// past the limit of its hip, as recordings need: a suit may put the bend of a person who leans back into the hip
/// alone, 38 degrees of it in LeanBack of 100STYLE where the hip of the figure stretches 20, while the back above
/// stays straight. The pelvis turns about the line through both hips by as little as brings such a thigh within, and
/// what hangs on it turns back by as much: both legs stay where they are in the world, turned as they were, and the
/// trunk bends back at the belly instead and keeps its turn in the world, a little beside where it was, as far as the
/// pelvis below it swung. A thigh that lies past its limit to the side comes within only by a far larger tilt or not
/// at all; its pelvis tilts by a share of it or stays, see nbHipsWithinResult::posesHeld. Every pose on its own, and
/// the tilt changes from pose to pose as smoothly as the thighs do. Rotations holds poseCount poses of rig->boneCount
/// rotations against the rest pose, as nbCheckPose takes one, the root's unused, and roots the place and rotation of
/// the root in the world of each; both are changed in place, a pose without such a thigh stays as it is, bit for bit.
/// The rig must be the humanoid with nb_humanoidBoneCount bones. Tilt the pelvis first and share along the trunk after
/// it, see nbHumanoidTrunkWithin. Deterministic. See "Übrige Gelenke an ihre Grenzen" in docs/Roadmap.md.
NB_API nbHipsWithinResult nbHumanoidHipsWithin( const nbRigDef* rig, b3Quat* rotations, b3Transform* roots, int poseCount );

/// Share a turn that a bone of the trunk or the neck lies past its limits by among its neighbours, in a series of
/// poses of the humanoid of nbMakeHumanoidBones, as recordings need whose skeleton bends its back and its neck in
/// other joints than the figure: belly, ribs, lower chest and chest are one chain, neck and head the other. A bone
/// past its limits keeps what it may of its twist and its swing, as nbCheckPoseJoint measures both, and hands the rest
/// to the next bone, up the chain and down again; what all bones of a chain have no room for together, each takes the
/// same share of and lies past by that, see nbTrunkWithinResult::chainsPast. The last bone of a chain keeps its turn
/// in the world, so chest and head face as they were recorded; they lie elsewhere by some millimeters. A chain within
/// its limits stays as it is, bit for bit, and so does every other bone. Every pose on its own, and the shares change
/// from pose to pose as smoothly as the chain does. Rotations holds poseCount poses of rig->boneCount rotations
/// against the rest pose, as nbCheckPose takes one, the root's unused, and is changed in place; the rig must be the
/// humanoid with nb_humanoidBoneCount bones. Before the arms are turned out, see nbHumanoidArmsOut, since they move
/// with the chest. Deterministic. See "Übrige Gelenke an ihre Grenzen" in docs/Roadmap.md.
NB_API nbTrunkWithinResult nbHumanoidTrunkWithin( const nbRigDef* rig, b3Quat* rotations, int poseCount );

/// Turn back the hands of a series of poses of the humanoid of nbMakeHumanoidBones that lie past the limits of their
/// wrists, as recordings need: a hand propped on the hip lies up to 10 degrees past the tilt of the wrist to the
/// thumb. Such a hand turns back as nbHumanoidFeetWithin turns a foot, its twist to its range and its swing about its
/// own axis to the edge of its limits; nothing hangs on it, so nothing else moves. A hand within its limits stays as
/// it is, bit for bit. Rotations holds poseCount poses of rig->boneCount rotations against the rest pose, as
/// nbCheckPose takes one, the root's unused, and is changed in place; the rig must be the humanoid with
/// nb_humanoidBoneCount bones. Before the arms are turned out, see nbHumanoidArmsOut, which looks at how the hand
/// lies. Deterministic. See "Übrige Gelenke an ihre Grenzen" in docs/Roadmap.md.
NB_API nbHandsWithinResult nbHumanoidHandsWithin( const nbRigDef* rig, b3Quat* rotations, int poseCount );

/// Turn back the elbows of a series of poses of the humanoid of nbMakeHumanoidBones that lie past their limits, as
/// recordings need: the elbow of the figure stretches 5 degrees past straight and bends 145 and gives at neither, a
/// recorded one lies up to 24 degrees past the one, in the file of the recording already, as a suit measures it or a
/// loose elbow goes, and where a nearly straight arm took the plane of its elbow from the hand, and up to 6 degrees
/// past the other. A figure that follows such a pose pulls against the limit. Such an elbow turns about its hinge to
/// the limit it lies past, and the upper arm turns about the shoulder by the shortest way that puts the wrist back on
/// the line from the shoulder it lay on, so the hand stays where it pointed and comes a little farther out, by what
/// the straighter or less bent arm is longer; the upper arm goes no farther past the limits of the shoulder than in
/// the pose, and where they hold it the wrist lies off that line by the rest. The hand keeps its rotation against the
/// forearm. Afterwards nbCheckPoseJoint finds the elbow within its limits. An elbow within them stays as it is with
/// its upper arm, bit for bit, and so does every other bone. Every pose on its own, and the turn back changes from
/// pose to pose as smoothly as the arm does. Rotations holds poseCount poses of rig->boneCount rotations against the
/// rest pose, as nbCheckPose takes one, the root's unused, and is changed in place; the rig must be the humanoid with
/// nb_humanoidBoneCount bones. Turn the elbows back before turning the arms out, see nbHumanoidArmsOut, which finds
/// the least turns from where the arms then lie. Deterministic. See "Überstreckte Ellbogen" and "Zu weit gebeugte
/// Ellbogen" in docs/Roadmap.md.
NB_API nbElbowsWithinResult nbHumanoidElbowsWithin( const nbRigDef* rig, b3Quat* rotations, int poseCount );

/// The gait of the library for the humanoid of nbMakeHumanoidBones of this height at this speed straight ahead on level
/// ground, recorded as a clip of its gait, see nbGaitClipDef: the pose its gait goes for in every update of one cycle,
/// 60 keyframes a second up to capacity, and their rotations, the bones of each keyframe one after the other, with the
/// touchdowns and lift-offs where its gait times them and the idle clip held, so the clip loops without a jump. A cycle
/// of the gait is no whole number of updates: what the pose a cycle on differs from the first keyframe is spread over
/// the cycle, and the legs come round on the first keyframe as evenly as the rest. Given
/// back as the clip of the gait at that speed, it moves the body as the gait of the library does. It steps a world of
/// its own for a few seconds, two worlds while it runs, so call it where worlds are made. Returns the number of
/// keyframes, zero if the arrays are too small or no world was free.
NB_API int nbMakeHumanoidGaitClip( float speed, float height, nbKeyframe* keyframes, b3Quat* rotations, int capacity,
								   nbGaitClipDef* clip );

/// Motors of an active ragdoll after Overgrowth: 600 N m per radian and 120 N m at full strength, a tenth of it per meter
/// per second the figure flies, 0.8 at most, and 0.4 s of slack after a hard hit. Overgrowth keeps its figures slack for
/// 0.9 s after a hit, a figure falls from standing in about 0.6 s and would land without bracing.
NB_API nbFigureMotors nbDefaultFigureMotors( void );

/// Default figure definition: knocked down by 50 N s, crushed by 600 N, up again a second after it lies still, with the
/// get-up clips at 1.4 times their speed. A weaker hit makes it step up to 45 cm where the capture point lies outside 60 %
/// of its soles. Steered, it gets to its velocity at 10 m/s^2 and slows down at 14 m/s^2, a fifth of that in the air,
/// turns at 10 rad/s and walks on ground up to 0.75 rad steep.
NB_API nbFigureDef nbDefaultFigureDef( void );

/// Create a figure standing at its position in the pose of its idle clip, or falling from it as a ragdoll, see
/// nbFigureDef::startAsRagdoll. The bones are Box3D bodies in the world of the destruction world, the joints are Box3D
/// joints. Null for a rig that does not fit: the root first, every parent before its children.
NB_API nbFigureId nbCreateFigure( nbWorldId worldId, const nbFigureDef* def );

/// Destroy a figure with its bodies and joints.
NB_API void nbDestroyFigure( nbFigureId figureId );

/// Is this figure id valid?
NB_API bool nbFigure_IsValid( nbFigureId figureId );

/// The bones of the figure.
NB_API int nbFigure_GetBoneCount( nbFigureId figureId );

/// The Box3D body of a bone.
NB_API b3BodyId nbFigure_GetBody( nbFigureId figureId, int bone );

/// The Box3D joint of a bone to its parent, null for the root. Its limits come from the rig: a program that sets others
/// on it in Box3D binds the body with them, but the figure goes on aiming its joints within those it was created with,
/// and holds its pose after a jump of a motion bank within those it read at the first one.
NB_API b3JointId nbFigure_GetJoint( nbFigureId figureId, int bone );

/// The cycles per second of the spring of the joint of a bone that make it as stiff as a stiffness in newton meters per
/// radian, with an armature of the joint in kilogram square meters, in the pose the figure has now: Box3D sets a joint
/// spring against the rotational mass of its two bodies, taken here about the softest axis of the joint, as the
/// library sets the springs of its figures. For a trainer that gives a figure the springs of the library, as the
/// simulator of tools/protomotions does. Zero for the root, a fixed joint or no stiffness.
NB_API float nbFigure_GetSpringHertz( nbFigureId figureId, int bone, float stiffness, float armature );

/// What the figure does.
NB_API nbFigureState nbFigure_GetState( nbFigureId figureId );

/// The state of the figure as the last update left it.
NB_API nbFigureInfo nbFigure_GetInfo( nbFigureId figureId );

/// The user data of the definition.
NB_API void* nbFigure_GetUserData( nbFigureId figureId );

/// Where the figure stands: the point on the ground and its heading as a rotation about up. While it is a ragdoll, where
/// it stood last; once it gets up, where it gets up.
NB_API b3WorldTransform nbFigure_GetFrame( nbFigureId figureId );

/// Move a standing figure: the point on the ground it stands on and its heading. The next steps move its bones there
/// with velocities, a jump of more than a meter teleports them. A step it takes to catch a hit ends, the program moves it
/// now. Nothing for a ragdoll, a figure that catches itself or one that gets up.
NB_API void nbFigure_Move( nbFigureId figureId, b3Pos position, float heading );

/// Steer a figure made with nbFigureDef::steered: the velocity it wants over the ground and where it wants to face. It
/// keeps the wish until the next call, so a program calls it when its input changes or every frame. While it stands it
/// moves on its own feet, see nbFigureSteering, and a hit acts on it as on any standing figure, with the velocities its
/// bones have. A push it can catch adds to its velocity. While it catches itself, lies or gets up it keeps the wish and
/// goes on once it stands. Nothing for a figure that is not steered.
NB_API void nbFigure_Steer( nbFigureId figureId, const nbSteer* steer );

/// Change how a figure made with nbFigureDef::steered moves, see nbFigureSteering, while it lives: a game that lets its
/// character sprint, tire or carry a load sets other speeds and accelerations for it. It moves by them from its next
/// update on. Nothing for a figure that is not steered.
NB_API void nbFigure_SetSteering( nbFigureId figureId, const nbFigureSteering* steering );

/// Play a clip while the figure stands, from its start, at this speed, 1 for real time, blended in over a fifth of a
/// second. The clip is copied. Null goes back to the idle clip. A clip that does not loop holds its last pose. A steered
/// figure that walks or runs ends its gait for the clip: its body goes from the pose it has to that of the clip, it
/// stands as the clip is blended in, and while the clip plays it stays where the clip has it, whatever it is steered
/// to. Back in the idle clip it goes where it is steered again.
NB_API void nbFigure_PlayClip( nbFigureId figureId, const nbClipDef* clip, float speed );

/// How long the clip of nbFigure_PlayClip still plays, in seconds of the world at the speed it plays: a game that plays
/// a kick asks here when it is over and goes back to the idle clip then, instead of timing the clip with a clock of its
/// own, which runs on while the world stands or goes slowly. Zero once a clip that does not loop holds its last pose,
/// and while no clip of the program plays: after null, and after the figure fell and got up, into its idle clip. For a
/// clip that loops, how long until it starts over, and FLT_MAX for one played at no speed, which never gets there.
NB_API float nbFigure_GetClipLeft( nbFigureId figureId );

/// Let the clip a figure plays strike, see nbFigure_PlayClip: a kick or a punch of a game. Between two times of the
/// clip the first other figure that the bone touches takes a hit of the impulse given, at the bone and along the way
/// the bone moves, as from nbFigure_ApplyHit: it flinches, catches itself with steps or falls, by its own
/// nbFigureDef::knockdownImpulse. The strike lands once. While its clip plays, the figure that strikes stays on it:
/// the bodies of other figures it runs into are no hit on it and do not make it let go of its clip, see
/// nbFigureDef::engageRadius. It holds for the clip that plays now: call it after nbFigure_PlayClip, which takes it
/// away, as null does. Nothing while no clip plays, and nothing where the figure does not stand animated at that time.
NB_API void nbFigure_Strike( nbFigureId figureId, const nbStrikeDef* strike );

/// Give a steered humanoid clips of its gait, copied, see nbFigureDef::gaitClips. Null or zero goes back to the gait of
/// the library. Its body blends over from what it did as a new clip blends in, see nbFigure_PlayClip.
NB_API void nbFigure_SetGaitClips( nbFigureId figureId, const nbGaitClipDef* clips, int count );

/// Let a steered humanoid walk after a bank of recorded motions instead of its gait, see nbMotionBank, F101 in the
/// roadmap: every 0.15 s it looks in the bank for the frame whose next second fits best where it is steered, see
/// nbFigure_Steer, and whose pose fits the one it has, and plays on from there. Steered clearly elsewhere than when it
/// last looked, its velocity by more than 0.3 m/s for the humanoid of 1.8 m or the heading it is to hold by more than
/// 0.35 radians, it looks again within 0.05 s. The way ahead it looks for turns toward the steering no faster than a
/// runner can, 3 m/s squared; it does not go back within the recording it plays by half a second or less, and steered
/// to move from standing it goes over to a frame that fits well sooner. Where it starts after the bank, or again after
/// it got up or played a clip, it looks for its first frame from where its feet are and how fast it goes, not from the
/// frame it played last. It goes over the ground as the root goes in the recording, its capsule meeting walls, ground
/// and other figures as before, and its heading turns toward the one it is steered to by at most 0.5 radians a second
/// on top of how the recording turns, about its standing foot, so that the foot stays where it stood. Going over to
/// another frame its pose fades into the new one over a quarter of a second. A clip the game plays it plays as without
/// the bank. The bank must outlive the figure or be taken away first. Null goes back to the gait of the library, but
/// not while the network drives the figure after its animation, see nbFigure_TrackAnimation: then it keeps its bank,
/// as the gait of the library is no animation the network follows. Taken away while the figure gets up after
/// recordings, see nbFigure_SetGetUp, it falls and gets up again with the clips. Nothing for a figure that is not a
/// steered humanoid. Rounds 257 to 261, with no IK yet; and none under the network, 14 December 2026.
NB_API void nbFigure_SetMotionBank( nbFigureId figureId, const nbMotionBank* bank );

/// A bank of motions a fallen steered humanoid gets up after, and the network that drives it while it does, E11 in the
/// roadmap. Where it lies still with room to get up, the library looks in the bank for a frame whose pose and pelvis
/// lie near how the body lies, whichever way it faces, in the first half of each motion that ends standing, its pelvis
/// at least 0.6 of nbFigureDef::standHeight high, puts that frame on the ground under the pelvis, turned about up so
/// that the pelvis lies nearest, and plays its motion through to the end, the pose it lies in fading into it over half
/// a second. It takes a frame whose way there does not lead a hand or foot through the ground, and lifts the pelvis for
/// what is left; it reckons with level ground. A clip the game played as it fell ends there; then it walks after its
/// bank, see nbFigure_SetMotionBank, from the frame that fits its body. With a network the network drives the bones
/// after that animation, see nbFigure_TrackAnimation, and drives the figure on after it stands, as if it was given by
/// nbFigure_TrackAnimation, until nbFigure_StopTracking or a fall. Without a network, or with one that does not take
/// the figure, see nbFigure_CheckTracker, the bones follow the animation kinematically and the figure gets up as after
/// the clips, nb_figureGettingUp: a hit of a quarter of nbFigureDef::knockdownImpulse or what presses on it with a
/// quarter of nbFigureDef::crushForce makes it fall, but not what lay on it, see there, it follows no other figure, a
/// clip the game plays meanwhile it does not play, and nbFigure_TrackAnimation does not take it until it stands, see
/// nbFigureInfo::getUpAfterBank. Needs a bank to walk after; a figure that has to move to find room, or a bank where no
/// motion ends standing, gets up with the clips of the library as before. tools/protomotions/export_cmu.py --bank
/// writes such a bank from the recordings of getting up of CMU. The bank and the network must outlive the figure or be
/// taken away first: taken away here while the figure gets up after them, it falls and gets up again after what it is
/// given; a network that drives it after it stood goes with nbFigure_StopTracking. Null for both gets up as before.
NB_API void nbFigure_SetGetUp( nbFigureId figureId, const nbMotionBank* bank, const nbTracker* tracker );

/// Whether the left and the right foot of a standing steered humanoid stand on the ground now: walking after a bank of
/// motions as the frame it plays has them, see nbFigure_SetMotionBank, else as its gait sets them down and lifts them.
/// For the sound of a step, or to measure how far a foot that stands slides. A figure that tracks its animation, see
/// nbFigure_TrackAnimation, tells those of the pose of its animation its bones go after now, which is two decisions of
/// the network older than the animation itself; one that fell out of the network and stands again tells those of its
/// animation. False for both where the figure is no steered humanoid or neither stands animated nor tracks.
NB_API void nbFigure_GetFeetDown( nbFigureId figureId, bool* feet );

/// Apply a hit: an impulse at a point of a bone, once per hit id, see nbHitDef. The bones of a standing figure hit with at
/// least nbFigureDef::knockdownImpulse become dynamic with the velocities they had, and the impulse spreads over them as
/// Overgrowth spreads a hit, but along the skeleton: every bone takes a part as large as its mass over the square of its
/// way from the point through the joints, so a hit on a limb moves the limb most.
/// The humanoid of the library then catches itself with steps, with the full strength of its joints and its pelvis held
/// upright, and stands animated again, or falls as a ragdoll where no step catches it, see nb_figureBalancing. Other
/// rigs fall at once. A weaker hit makes the figure flinch, its trunk and the bones with a spring of their own by where
/// it lands, the head and the arms of the humanoid, see nbBoneDef::flinch, and a humanoid steps to catch it where it
/// cannot over its feet, see nbFigureDef::stepReach. A figure that catches itself takes any hit the same way, a figure
/// that gets up falls from a quarter of the knockdown impulse, and a ragdoll takes the impulse the same way, slack for
/// nbFigureMotors::stunTime. A figure a network drives, see nbFigure_TrackAnimation, takes any hit where it hits: on
/// the bone, at the point, as a force over the next step of the world, see nbFigure_PressHit, so a hit at the wrist turns
/// the forearm and one high on the chest tips the trunk. The network catches it or the figure falls as it falls from
/// tracking; a bone of its arms far from where the network sent it does not make it fall.
/// @return true if the hit landed, false if a hit with this id landed before or the bone does not exist
NB_API bool nbFigure_ApplyHit( nbFigureId figureId, const nbHitDef* hit );

/// Knock a standing figure, one that catches itself or one that gets up down at once, as a ragdoll with the velocities
/// its bones have, for a hit the game wants to win, see the roadmap 26.4.
NB_API void nbFigure_Knockdown( nbFigureId figureId );

/// Spread a hit over the bones of a figure as a figure that catches itself without a network and a ragdoll take it, see
/// nbFigure_ApplyHit, and change nothing else of the figure: not its state, not the hits it remembers. Every bone takes
/// a part at its center of mass, so no bone turns from where it was hit. Until 14 December 2026 the way of a figure a
/// network drives, which now takes it with nbFigure_PressHit; for measuring the two against each other. The bones must be
/// dynamic. Nothing for a bone that does not exist.
NB_API void nbFigure_SpreadHit( nbFigureId figureId, int bone, b3Vec3 impulse, b3Pos point );

/// Press a hit on a bone of a figure as a figure a network drives takes it, see nbFigure_ApplyHit: the impulse in newton
/// seconds at the point in the world, which the next step lays on the bone as a force for its length, the joints passing
/// it on while it lasts. nbWorld_Step lays it on; a program that steps the Box3D world itself calls nbWorld_LayHits
/// right before each step, a simulator nbFigure_LayHits for each figure as the training of tools/protomotions does, so
/// that a hit there lands as in a game; one that places the bones anew drops a hit pressed before, see
/// nbFigure_DropHits.
/// Changes nothing else of the figure: not its state, not the hits it remembers. The bones must be dynamic. Nothing for a
/// bone that does not exist.
NB_API void nbFigure_PressHit( nbFigureId figureId, int bone, b3Vec3 impulse, b3Pos point );

/// Lay the hits pressed on a figure since the last step on its bones as forces over the next step of timeStep seconds,
/// see nbFigure_PressHit; Box3D lets go of them after that step. Its swing limits that follow the bend of a hinge go to
/// the angle it stands at, see nbBoneDef::lowerSwingYBent. Only for a program that steps the Box3D world itself,
/// nbWorld_Step does it, see nbWorld_LayHits. A step of no time lays no hits.
NB_API void nbFigure_LayHits( nbFigureId figureId, float timeStep );

/// Drop the hits pressed on a figure that no step laid on yet, see nbFigure_PressHit, for a program that places its
/// bones anew between two steps, as the training of tools/protomotions does at the start of an episode: the hits were
/// meant for where the bones were. nbFigure_TrackMotion drops them itself.
NB_API void nbFigure_DropHits( nbFigureId figureId );

/// The pose of the figure as the physics has it: the world transform of every bone, up to capacity.
/// @return the number of transforms written
NB_API int nbFigure_GetBoneTransforms( nbFigureId figureId, b3WorldTransform* transforms, int capacity );

/// Check the pose of the figure as the physics has it, see nbCheckPose and nbFigure_GetBoneTransforms: the bones where
/// they are, with the limits of their joints and their shapes as Box3D keeps them. For tests and tools, and to see in a
/// game where a figure leaves what a body can do; it measures and changes nothing.
NB_API nbPoseCheck nbFigure_CheckPose( nbFigureId figureId, float* past, int capacity );

/// The skin of the humanoid of nbMakeHumanoidBones, to draw it without a mesh of one's own: a mannequin after a model
/// by Quaternius, in the public domain under CC0 1.0, see tools/mannequin, fitted to the bones of the humanoid at 1.8
/// m. Material 0 is the body, 1 the joints. A program that never calls this does not carry the data.
NB_API const nbSkin* nbGetHumanoidSkin( void );

/// How many times as large this figure is as the figure the skin is written for, from the bones of both at rest. Zero
/// if the skin is not written for the bones of this figure.
NB_API float nbFigure_GetSkinScale( nbFigureId figureId, const nbSkin* skin );

/// Where to draw the bones of the figure: the world transform of every bone, up to capacity, each where
/// nbWorld_GetDrawPoses puts its body for this fraction, between its poses before and after the last step of
/// nbWorld_Step. So a figure moves as smoothly as the debris when frames come more often than steps. With fraction 1,
/// and before the first call of nbWorld_GetDrawPoses, these are the transforms of nbFigure_GetBoneTransforms.
/// @return the number of transforms written
NB_API int nbFigure_GetDrawTransforms( nbFigureId figureId, float fraction, b3WorldTransform* transforms, int capacity );

/// The poses of a skin over this figure, to draw it: up to capacity, nbSkin::poseCount of them, for the bones where
/// nbFigure_GetDrawTransforms puts them for this fraction, the fraction of nbWorld_GetDrawPoses, or 1 for the figure as
/// the physics has it. A vertex of the skin lies in the world at pose.p + pose.q * ( scale * position ), with the scale
/// of nbFigure_GetSkinScale, and its normal points along pose.q * normal.
/// @return the number of poses written, zero if the skin is not written for the bones of this figure
NB_API int nbFigure_PoseSkin( nbFigureId figureId, const nbSkin* skin, float fraction, b3WorldTransform* poses, int capacity );

/// The poses of a skin over bones at these world transforms, as nbFigure_PoseSkin writes them for the bones of a
/// figure: for a game that places the bones itself.
/// @return the number of poses written, zero if these are not as many bones as the skin has
NB_API int nbPoseSkin( const nbSkin* skin, const b3WorldTransform* bones, int boneCount, float scale, b3WorldTransform* poses,
					   int capacity );

/// The pose the figure goes for: for a standing figure and one that gets up, where its bones move in the next step, for a
/// ragdoll the pose its joints pull toward within their limits, placed on its root as the physics has it. Drawn over the
/// bones it shows how far a ragdoll is from its pose.
/// @return the number of transforms written
NB_API int nbFigure_GetTargetTransforms( nbFigureId figureId, b3WorldTransform* transforms, int capacity );

/// The figure a Box3D body belongs to and which bone it is, for example the body a ray hit. Null for a body of no figure.
NB_API nbFigureId nbWorld_GetFigureFromBody( nbWorldId worldId, b3BodyId bodyId, int* bone );

/// What the figures of a world do.
NB_API nbFigureStats nbWorld_GetFigureStats( nbWorldId worldId );

/// A learned network out of the bytes of the file tools/protomotions/export_tracker.py writes: its layers, what it
/// expects of the body and how it drives the joints, see F99 in the roadmap. The library copies what it needs. Version
/// 1 of the file gives where every joint goes, version 2 turns every joint on from where the motion has it; versions 3
/// and 4 are those with the world and the figure the network learnt in: steps a second and substeps, gravity, the
/// height and mass of the figure, which nbFigure_TrackMotion and nbFigure_TrackAnimation check. A network sees one, two
/// or three poses of its motion, see nbTrackerInfo::poseCount; the library shows each as many as it learnt with.
/// @return the network, NULL if the bytes are no such file or not for the humanoid of the library
NB_API nbTracker* nbCreateTracker( const void* data, size_t size );

/// Free a network. No figure may track with it any more.
NB_API void nbDestroyTracker( nbTracker* tracker );

/// A bank of recorded motions out of the bytes of the file tools/protomotions/export_bank.py writes, see nbMotionBank.
/// The library copies what it needs and works out the numbers it finds frames by, see nbMotionBank_GetFeatures, the
/// same to the bit on every machine. About 2.3 microseconds a frame on one core, 45 ms for a style of 100STYLE.
/// @return the bank, NULL if the bytes are no such file or not for the humanoid of the library
NB_API nbMotionBank* nbCreateMotionBank( const void* data, size_t size );

/// Free a bank. No figure may play from it any more.
NB_API void nbDestroyMotionBank( nbMotionBank* bank );

/// What a bank holds
NB_API nbMotionBankInfo nbMotionBank_GetInfo( const nbMotionBank* bank );

/// The name of a motion, as the file gives it, its first frame among all frames of the bank and how many frames it has.
/// Null and zero for a motion the bank does not have.
NB_API const char* nbMotionBank_GetMotionName( const nbMotionBank* bank, int motion );
NB_API int nbMotionBank_GetMotionStart( const nbMotionBank* bank, int motion );
NB_API int nbMotionBank_GetMotionFrames( const nbMotionBank* bank, int motion );

/// A frame of the bank, counted over all its motions: the rotation of every bone against its rest pose up to capacity,
/// as a keyframe has it, the root's identity; the root in the world of the recording, y up; and whether the left and
/// the right foot stand on the ground. Each where it is not NULL. False for a frame the bank does not have.
NB_API bool nbMotionBank_GetFrame( const nbMotionBank* bank, int frame, b3Quat* rotations, int capacity, b3Transform* root,
								   bool* feet );

/// The numbers the bank finds a frame by, see NB_BANK_FEATURES, for the humanoid of nbMakeHumanoidBones at 1.8 m, up to
/// capacity; and whether a steering can go on from the frame, see nbMotionBankInfo::searchCount. False for a frame the
/// bank does not have.
NB_API bool nbMotionBank_GetFeatures( const nbMotionBank* bank, int frame, float* features, int capacity, bool* search );

/// How many coordinates of joints the network drives and how many numbers it sees, see nbTracker_Act
NB_API int nbTracker_GetDofCount( const nbTracker* tracker );
NB_API int nbTracker_GetInputCount( const nbTracker* tracker );

/// What the file of a network says of itself and of the world and figure it learnt in, zero for none
NB_API nbTrackerInfo nbTracker_GetInfo( const nbTracker* tracker );

/// One decision of the network as its trainer has it, for checking the library against ProtoMotions: of every body its
/// place, rotation as x y z w, velocity and angular velocity, thirteen numbers a body, and the same of the motion one
/// decision ahead, in the axes of the trainer, x ahead, y left and z up, with the height of the ground under the body,
/// and what the network gave out in the decision before, zeros at first. For a network that sees more poses, see
/// nbTrackerInfo::poseCount, the motion has those of the decisions after it behind the first, in the same thirteen
/// numbers a body, of which it reads the places and rotations. Writes what it sees, what it gives out and the
/// targets of the joints that follow, in the coordinates of the joints of the trainer, each where it is not NULL.
NB_API void nbTracker_Act( const nbTracker* tracker, const float* bodies, const float* motion, float groundHeight,
						   const float* previous, float* observation, float* action, float* targets );

/// The figure follows a motion, its bones dynamic and driven by the network, see nb_figureTracked: it is placed in the
/// first frame of the motion, with its velocities and as high above it as the training started its figures, and the
/// network decides at its own rate where the joints go, toward
/// the frame one decision ahead. At the end of the motion it keeps going for the last frame, standing still. The bones
/// of the figure must be those of nbMakeHumanoidBones, as the network was trained on them, and the up axis of the world
/// y. A figure tracks until a knockdown, see nbFigure_Knockdown, or until it tracks another motion.
/// @return false where the figure, the network or the motion do not fit together, also where the file of the network
/// says another step rate or number of substeps, gravity, height or mass of the figure than the world and the figure
/// have, each off by more than a percent; then the figure goes on as it was
NB_API bool nbFigure_TrackMotion( nbFigureId figureId, const nbTracker* tracker, const nbTrackMotion* motion );

/// The standing figure follows its own animation, its bones dynamic and driven by the network, see nb_figureTracked:
/// steering, the bank and clips go on as before, see nbFigure_Steer, nbFigure_SetMotionBank and nbFigure_PlayClip, but
/// as a ghost three decisions ahead of the bones, a tenth of a second. The ghost is the animation as it is, never the old
/// foot system: a steered figure is taken only after a bank of motions, not after the gait the library computes, and a
/// clip the game plays the ghost plays as the clip has it, no gait laid over it and no foot placed on the ground by IK.
/// Then in every decision the network goes for the pose the
/// ghost had two decisions before, one decision ahead of the bones, and is shown how the animation went on from it,
/// as the motions it learnt on have it, a network that sees more poses also the ones the ghost had since, so the figure
/// answers its steering 1/15 s later than its animation; after a
/// bank of motions the capsule of the ghost follows the bones over the ground, faster where a bone falls far behind;
/// nbFigure_GetTargetTransforms gives the ghost, nbFigure_GetTrackError how far the bones are from the pose they go
/// after; behind the network
/// shoulder and elbow turn their targets a little toward where the hand is in the animation, and
/// close to the animation the joints of trunk, neck, head and arms a little toward the angles they have in it, see
/// nbFigure_SetTrackCorrections; the targets of the legs are the network's alone. The
/// bones stay where they are with their velocities, so a figure may be taken while it walks; nbFigure_StopTracking gives
/// it back to its animation. Where a bone
/// stays more than half a meter from where the network sent it for three tenths of a second (the training ends an
/// episode past half a meter), goes more than 0.75 m from it, or the anchor bone goes more than half a meter, or where
/// the ghost loses its ground, the figure falls as a ragdoll, holding the full strength of its fall for its first second
/// as a person that feels the fall coming (see nbFigureMotors::strengthPerSpeed), and gets up as any figure, animated
/// again. After a bank of
/// motions the animation first catches the body where a bone got more than half a meter from where the network sent it,
/// the arms of the humanoid not counted, after a hit say: it takes the pose of the bodies, looks in the bank for a
/// frame that fits their feet and goes where their center of mass goes, and fades into it, the network going for it
/// and for how it goes on from its next decision on; no more than ten times a second and not where the pelvis is low,
/// see nbFigureInfo::matchCatches. The networks of the figures that decide in the same update think at once on the
/// workers of the world, see nbWorldDef::workerCount, each to the bit as it would alone. The bones of
/// the figure must be those of nbMakeHumanoidBones and the up axis of the world y. A figure tracks until it falls, a
/// knockdown, see nbFigure_Knockdown, or until it tracks a motion.
/// @return false where the figure does not stand animated, among them one that gets up after recordings, see
/// nbFigure_SetGetUp, is steered without a bank, the network does not fit it or it fell; then the figure goes on as it
/// was. nbFigure_CheckTracker says which.
NB_API bool nbFigure_TrackAnimation( nbFigureId figureId, const nbTracker* tracker );

/// Whether the two corrections the library lays on the targets of the network behind it while it follows an animation
/// are on, both by default: follow turns the joints of the trunk a little and those of the arms more toward how the
/// animation has them where the bones stray, see NB_TRACK_FOLLOW_TRUNK in figure_track.c; reach turns the joints of
/// the arms so the hand comes closer to where the animation has it, see nbTrackReachTurn. The legs are the network's
/// alone. Both were set for the networks of trainings 5 and 6 and help short networks of the recipe of training 8d too,
/// though none met them in its training; another network may follow better without them. To measure that, and to turn
/// them off where it does. Takes effect at the next decision.
NB_API void nbFigure_SetTrackCorrections( nbFigureId figureId, bool follow, bool reach );

/// Whether nbFigure_TrackAnimation would take the figure with this network now, and if not the first reason why, in the
/// order the library checks: for a game to say why a figure walks without its network, as the demo does. A figure this
/// network drives already fits; one that another network drives does not, see nb_trackDriven.
NB_API nbTrackFit nbFigure_CheckTracker( nbFigureId figureId, const nbTracker* tracker );

/// A figure that follows its animation after a bank of motions, see nbFigure_TrackAnimation and nbFigure_SetMotionBank,
/// goes back to that animation where it is calm, F103 E4 in the roadmap: where at every decision for half a second every
/// bone and the anchor bone were within 0.2 m of where the decision before sent them. At its next update, after the step
/// of the physics, its bones are kinematic again and follow the animation, which fades in from the pose and the
/// velocities the bodies have over 0.6 s, and its capsule stands under its pelvis; hits are taken as by any animated
/// figure. A knockdown before the update keeps it from going back, and so does a hit pressed on it after the ask, see
/// nbFigure_PressHit, as a strike of another figure in that update. Out of the network, here or by a fall, its joints
/// have the armature they have without it again and its bones may sleep. nbFigure_TrackAnimation gives it back to the
/// network: with the network of training 6 about one takeover in 1600 ended in a fall, and the faster the figure went
/// the farther it strayed at first. No figure goes back to its animation by itself: the figures of the project stay in
/// the network, on the user's word of 14 December 2026, and this is for a game that wants to animate figures far from
/// the camera, where it can afford no network for them: 16 figures after a bank took 0.28 ms a step of the world
/// animated and 4.1 ms driven by the network.
/// @return false where the figure does not follow its animation after a bank, plays a clip, gets up after recordings,
/// see nbFigure_SetGetUp, is not calm, or has a hit pressed on it, then it goes on as it was; ask again in a later update
NB_API bool nbFigure_StopTracking( nbFigureId figureId );

/// How far the bone farthest from its place in the motion is from it now, in meters, zero for a figure that does not
/// track. ProtoMotions ends an episode of the training past half a meter. Following the animation, how far the bone
/// farthest from where the decision before sent it was from that place at the last decision.
NB_API float nbFigure_GetTrackError( nbFigureId figureId );

/// How many seconds a tracking figure has followed its motion, zero for one that does not track
NB_API float nbFigure_GetTrackTime( nbFigureId figureId );

/** @} */

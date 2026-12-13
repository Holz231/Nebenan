// SPDX-License-Identifier: MIT

// A figure driven by a learned network, F99 in the roadmap, see figure_track.c: the file of a network as
// tools/protomotions/export_tracker.py writes it, here a small one of made-up weights, what the network sees and gives
// out, and a figure that tracks a motion with it, the same to the bit with any number of threads. That the library
// computes what ProtoMotions computes for a trained network checks export_tracker.py, that a figure of the library
// tracks as in the training tools/protomotions/sim/track_check.c.

#include "test_macros.h"

#include "figure.h"
#include "nebenan/nebenan.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define TRACK_BONES nb_humanoidBoneCount
#define TRACK_HIDDEN 16
#define TRACK_BODY 13

typedef struct TrackNet
{
	unsigned char* data;
	size_t size;
	int dofs, inputs;
	// where the floats of the file begin, and of every layer its weights and biases
	const float* weights[2];
	const float* biases[2];
} TrackNet;

static uint32_t TrackRandom( uint32_t* state )
{
	*state = *state * 1664525u + 1013904223u;
	return *state;
}

// A number from -scale to scale
static float TrackNumber( uint32_t* state, float scale )
{
	return scale * ( (float)( TrackRandom( state ) >> 8 ) / 8388608.0f - 1.0f );
}

static int TrackDofs( void )
{
	nbBoneDef bones[TRACK_BONES];
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, TRACK_BONES );
	int dofs = 0;
	for ( int i = 1; i < TRACK_BONES; ++i )
	{
		dofs += bones[i].joint == nb_hingeJoint ? 1 : bones[i].joint == nb_ballJoint ? 3 : 0;
	}
	return dofs;
}

// The file of a network of two layers with made-up weights: the inputs as they are, the output as it is over the joints
static void MakeTrackNet( TrackNet* net )
{
	int dofs = TrackDofs();
	int inputs = 1 + 15 * TRACK_BONES - 3 + 24 * TRACK_BONES + dofs;
	int head[6] = { 1, TRACK_BONES, dofs, inputs, 0, 2 };
	int sizes[3] = { inputs, TRACK_HIDDEN, dofs };
	size_t floats = 3 + 2 * (size_t)inputs + 2 * (size_t)dofs + 4 * TRACK_BONES + (size_t)inputs * TRACK_HIDDEN + TRACK_HIDDEN +
					TRACK_HIDDEN * (size_t)dofs + (size_t)dofs;
	net->size = 8 + sizeof( head ) + sizeof( sizes ) + floats * sizeof( float );
	net->data = malloc( net->size );
	net->dofs = dofs;
	net->inputs = inputs;
	memcpy( net->data, "NBTRACK1", 8 );
	memcpy( net->data + 8, head, sizeof( head ) );
	memcpy( net->data + 8 + sizeof( head ), sizes, sizeof( sizes ) );
	float* p = (float*)( net->data + 8 + sizeof( head ) + sizeof( sizes ) );
	uint32_t seed = 99;
	*p++ = 30.0f;
	*p++ = 5.0f;
	*p++ = 0.05f;
	for ( int i = 0; i < inputs; ++i )
	{
		*p++ = TrackNumber( &seed, 0.1f );
	}
	for ( int i = 0; i < inputs; ++i )
	{
		*p++ = 1.0f + TrackNumber( &seed, 0.5f );
	}
	for ( int k = 0; k < dofs; ++k )
	{
		*p++ = TrackNumber( &seed, 0.2f );
	}
	for ( int k = 0; k < dofs; ++k )
	{
		*p++ = 1.0f;
	}
	for ( int i = 0; i < TRACK_BONES; ++i )
	{
		*p++ = i == 0 ? 0.0f : 6.0f;
	}
	for ( int i = 0; i < TRACK_BONES; ++i )
	{
		*p++ = 1.0f;
	}
	for ( int i = 0; i < TRACK_BONES; ++i )
	{
		*p++ = 300.0f;
	}
	for ( int i = 0; i < TRACK_BONES; ++i )
	{
		*p++ = 0.02f;
	}
	for ( int l = 0; l < 2; ++l )
	{
		net->weights[l] = p;
		for ( int i = 0; i < sizes[l] * sizes[l + 1]; ++i )
		{
			*p++ = TrackNumber( &seed, l == 0 ? 0.05f : 0.2f );
		}
		net->biases[l] = p;
		for ( int j = 0; j < sizes[l + 1]; ++j )
		{
			*p++ = TrackNumber( &seed, 0.05f );
		}
	}
}

// The file is taken whole and only as it is meant
static int TrackerFileTest( void )
{
	TrackNet net;
	MakeTrackNet( &net );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	ENSURE( tracker != NULL );
	ENSURE( nbTracker_GetDofCount( tracker ) == net.dofs );
	ENSURE( nbTracker_GetInputCount( tracker ) == net.inputs );
	nbDestroyTracker( tracker );
	nbDestroyTracker( NULL );

	ENSURE( nbCreateTracker( net.data, net.size - 4 ) == NULL );
	ENSURE( nbCreateTracker( NULL, net.size ) == NULL );

	unsigned char* copy = malloc( net.size );
	memcpy( copy, net.data, net.size );
	copy[7] = '2';
	ENSURE( nbCreateTracker( copy, net.size ) == NULL );

	// the spread of an input must be above zero, the network divides by it
	memcpy( copy, net.data, net.size );
	size_t spread = 8 + 6 * sizeof( int ) + 3 * sizeof( int ) + ( 3 + (size_t)net.inputs + 7 ) * sizeof( float );
	float zero = 0.0f;
	memcpy( copy + spread, &zero, sizeof( float ) );
	ENSURE( nbCreateTracker( copy, net.size ) == NULL );

	// the inputs must be those of the bodies of the humanoid
	memcpy( copy, net.data, net.size );
	int wrong = net.inputs + 1;
	memcpy( copy + 8 + 3 * sizeof( int ), &wrong, sizeof( int ) );
	ENSURE( nbCreateTracker( copy, net.size ) == NULL );

	free( copy );
	free( net.data );
	return 0;
}

// The turn by angle about z, the up axis of the trainer, as x y z w
static void TrackTurn( float angle, const float* v, float* out )
{
	float c = cosf( angle ), s = sinf( angle );
	out[0] = c * v[0] - s * v[1];
	out[1] = s * v[0] + c * v[1];
	out[2] = v[2];
}

// Bodies and motion seen from somewhere else on the ground and turned about up
static void TrackMove( const float* in, float angle, float dx, float dy, float* out )
{
	float half[4] = { 0.0f, 0.0f, sinf( 0.5f * angle ), cosf( 0.5f * angle ) };
	for ( int i = 0; i < TRACK_BONES; ++i )
	{
		const float* b = in + TRACK_BODY * i;
		float* o = out + TRACK_BODY * i;
		TrackTurn( angle, b, o );
		o[0] += dx;
		o[1] += dy;
		// the rotation turned: half times q
		const float* q = b + 3;
		o[3] = half[3] * q[0] + half[0] * q[3] + half[1] * q[2] - half[2] * q[1];
		o[4] = half[3] * q[1] - half[0] * q[2] + half[1] * q[3] + half[2] * q[0];
		o[5] = half[3] * q[2] + half[0] * q[1] - half[1] * q[0] + half[2] * q[3];
		o[6] = half[3] * q[3] - half[0] * q[0] - half[1] * q[1] - half[2] * q[2];
		TrackTurn( angle, b + 7, o + 7 );
		TrackTurn( angle, b + 10, o + 10 );
	}
}

static void TrackBodies( uint32_t* seed, float* bodies )
{
	for ( int i = 0; i < TRACK_BONES; ++i )
	{
		float* b = bodies + TRACK_BODY * i;
		b[0] = TrackNumber( seed, 0.4f ) + 2.0f;
		b[1] = TrackNumber( seed, 0.4f ) - 1.0f;
		b[2] = TrackNumber( seed, 0.8f ) + 0.9f;
		float q[4] = { TrackNumber( seed, 1.0f ), TrackNumber( seed, 1.0f ), TrackNumber( seed, 1.0f ),
					   TrackNumber( seed, 1.0f ) + 1.5f };
		float length = sqrtf( q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3] );
		for ( int k = 0; k < 4; ++k )
		{
			b[3 + k] = q[k] / length;
		}
		for ( int k = 7; k < TRACK_BODY; ++k )
		{
			b[k] = TrackNumber( seed, 2.0f );
		}
	}
}

// What the network sees: the root over the ground, nothing between a body and the same body of the motion, the same
// wherever on the ground and however turned about up the figure is; and what it gives out, its layers as written
static int TrackerActTest( void )
{
	TrackNet net;
	MakeTrackNet( &net );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	ENSURE( tracker != NULL );
	int dofs = net.dofs, inputs = net.inputs;
	float bodies[TRACK_BONES * TRACK_BODY], motion[TRACK_BONES * TRACK_BODY];
	uint32_t seed = 7;
	TrackBodies( &seed, bodies );
	TrackBodies( &seed, motion );
	float* previous = malloc( sizeof( float ) * (size_t)dofs );
	for ( int k = 0; k < dofs; ++k )
	{
		previous[k] = TrackNumber( &seed, 1.0f );
	}
	float* seen = malloc( sizeof( float ) * (size_t)inputs );
	float* moved = malloc( sizeof( float ) * (size_t)inputs );
	float* action = malloc( sizeof( float ) * (size_t)dofs );
	float* targets = malloc( sizeof( float ) * (size_t)dofs );

	// the motion where the bodies are: the places, velocities and rotations against the bodies are nothing
	nbTracker_Act( tracker, bodies, bodies, 0.1f, previous, seen, action, targets );
	ENSURE( seen[0] == bodies[2] - 0.1f );
	int state = 1 + 15 * TRACK_BONES - 3;
	for ( int i = 0; i < 3 * TRACK_BONES; ++i )
	{
		ENSURE_SMALL( seen[state + 3 * TRACK_BONES + i], 1.0e-6f );
		ENSURE_SMALL( seen[state + 18 * TRACK_BONES + i], 1.0e-6f );
		ENSURE_SMALL( seen[state + 21 * TRACK_BONES + i], 1.0e-6f );
	}
	for ( int i = 0; i < TRACK_BONES; ++i )
	{
		const float* axes = seen + state + 12 * TRACK_BONES + 6 * i;
		ENSURE_SMALL( axes[0] - 1.0f, 1.0e-5f );
		ENSURE_SMALL( axes[5] - 1.0f, 1.0e-5f );
		ENSURE_SMALL( axes[1], 1.0e-5f );
		ENSURE_SMALL( axes[3], 1.0e-5f );
	}
	for ( int k = 0; k < dofs; ++k )
	{
		ENSURE( seen[inputs - dofs + k] == previous[k] );
	}

	// elsewhere on the ground and turned about up it sees the same
	nbTracker_Act( tracker, bodies, motion, 0.1f, previous, seen, action, targets );
	float bodiesMoved[TRACK_BONES * TRACK_BODY], motionMoved[TRACK_BONES * TRACK_BODY];
	TrackMove( bodies, 2.5f, 30.0f, -12.0f, bodiesMoved );
	TrackMove( motion, 2.5f, 30.0f, -12.0f, motionMoved );
	nbTracker_Act( tracker, bodiesMoved, motionMoved, 0.1f, previous, moved, NULL, NULL );
	float apart = 0.0f;
	for ( int i = 0; i < inputs; ++i )
	{
		apart = fmaxf( apart, fabsf( seen[i] - moved[i] ) );
	}
	printf( "  turned and moved the network sees up to %g more or less\n", (double)apart );
	ENSURE( apart < 1.0e-4f );

	// its layers in double precision: normalized and clamped, a ramp between, the output bent into the joints
	const float* floats = (const float*)( net.data + 8 + 9 * sizeof( int ) );
	const float *mean = floats + 3, *spread = mean + inputs, *offset = spread + inputs, *scale = offset + dofs;
	double hidden[TRACK_HIDDEN];
	for ( int j = 0; j < TRACK_HIDDEN; ++j )
	{
		double sum = net.biases[0][j];
		for ( int i = 0; i < inputs; ++i )
		{
			double x = fmin( 5.0, fmax( -5.0, ( (double)seen[i] - mean[i] ) / spread[i] ) );
			sum += x * net.weights[0][(size_t)i * TRACK_HIDDEN + (size_t)j];
		}
		hidden[j] = fmax( 0.0, sum );
	}
	float worst = 0.0f, worstTarget = 0.0f;
	for ( int k = 0; k < dofs; ++k )
	{
		double sum = net.biases[1][k];
		for ( int j = 0; j < TRACK_HIDDEN; ++j )
		{
			sum += hidden[j] * net.weights[1][(size_t)j * (size_t)dofs + (size_t)k];
		}
		worst = fmaxf( worst, fabsf( action[k] - (float)sum ) );
		worstTarget = fmaxf( worstTarget, fabsf( targets[k] - (float)( offset[k] + scale[k] * tanh( sum ) ) ) );
	}
	printf( "  output %g, targets %g from double precision\n", (double)worst, (double)worstTarget );
	ENSURE( worst < 1.0e-5f );
	ENSURE( worstTarget < 1.0e-5f );

	free( previous );
	free( seen );
	free( moved );
	free( action );
	free( targets );
	nbDestroyTracker( tracker );
	free( net.data );
	return 0;
}

typedef struct TrackScene
{
	b3WorldId physicsWorld;
	nbWorldId world;
	nbTaskSystem* pool;
	nbBoneDef bones[TRACK_BONES];
	nbRigDef rig;
	nbFigureId figure;
} TrackScene;

static void CreateTrackScene( TrackScene* scene, int threadCount, bool steered )
{
	memset( scene, 0, sizeof( TrackScene ) );
	b3WorldDef worldDef = b3DefaultWorldDef();
	if ( threadCount > 1 )
	{
		scene->pool = nbCreateTaskSystem( threadCount - 1 );
		worldDef.workerCount = (uint32_t)threadCount;
		worldDef.enqueueTask = nbEnqueueTask;
		worldDef.finishTask = nbFinishTask;
		worldDef.userTaskContext = scene->pool;
	}
	scene->physicsWorld = b3CreateWorld( &worldDef );
	b3BodyDef bodyDef = b3DefaultBodyDef();
	bodyDef.position = ( b3Vec3 ){ 0.0f, -1.0f, 0.0f };
	b3BoxHull box = b3MakeBoxHull( 50.0f, 1.0f, 50.0f );
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	b3CreateHullShape( b3CreateBody( scene->physicsWorld, &bodyDef ), &shapeDef, &box.base );

	nbWorldDef def = nbDefaultWorldDef();
	def.physicsWorld = scene->physicsWorld;
	def.workerCount = threadCount;
	def.taskSystem = scene->pool;
	scene->world = nbCreateWorld( &def );

	float stand = nbMakeHumanoidBones( 1.8f, 74.0f, scene->bones, TRACK_BONES );
	scene->rig = nbDefaultRigDef();
	scene->rig.bones = scene->bones;
	scene->rig.boneCount = TRACK_BONES;
	nbFigureDef figureDef = nbDefaultFigureDef();
	figureDef.rig = &scene->rig;
	figureDef.standHeight = stand;
	figureDef.heading = 0.4f;
	figureDef.steered = steered;
	scene->figure = nbCreateFigure( scene->world, &figureDef );
}

static void DestroyTrackScene( TrackScene* scene )
{
	nbDestroyWorld( scene->world );
	b3DestroyWorld( scene->physicsWorld );
	if ( scene->pool != NULL )
	{
		nbDestroyTaskSystem( scene->pool );
	}
}

static uint32_t TrackHash( uint32_t hash, const void* data, size_t size )
{
	const unsigned char* bytes = data;
	for ( size_t i = 0; i < size; ++i )
	{
		hash = ( hash ^ bytes[i] ) * 16777619u;
	}
	return hash;
}

// A figure tracks the pose it stands in for two seconds with the made-up network; returns a hash of where its bones are
// at every decision, 0 if something is off
static uint32_t RunTrackScenario( int threadCount )
{
	TrackNet net;
	MakeTrackNet( &net );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	TrackScene scene;
	CreateTrackScene( &scene, threadCount, false );

	enum
	{
		frames = 61
	};
	b3WorldTransform stand[TRACK_BONES];
	nbFigure_GetBoneTransforms( scene.figure, stand, TRACK_BONES );
	b3WorldTransform* transforms = malloc( sizeof( b3WorldTransform ) * frames * TRACK_BONES );
	b3Vec3* velocities = calloc( frames * TRACK_BONES, sizeof( b3Vec3 ) );
	for ( int k = 0; k < frames; ++k )
	{
		memcpy( transforms + k * TRACK_BONES, stand, sizeof( stand ) );
	}
	nbTrackMotion motion = { transforms, velocities, velocities, frames, 30.0f, 0.0f };

	uint32_t hash = 2166136261u;
	nbTrackMotion empty = motion;
	empty.frameCount = 0;
	bool fine = tracker != NULL && nbFigure_TrackMotion( scene.figure, tracker, &empty ) == false &&
				nbFigure_GetState( scene.figure ) == nb_figureAnimated &&
				nbFigure_TrackMotion( scene.figure, tracker, &motion ) && nbFigure_GetState( scene.figure ) == nb_figureTracked;
	for ( int step = 0; fine && step < 120; ++step )
	{
		nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
		if ( step % 2 == 1 )
		{
			b3WorldTransform now[TRACK_BONES];
			nbFigure_GetBoneTransforms( scene.figure, now, TRACK_BONES );
			hash = TrackHash( hash, now, sizeof( now ) );
		}
		if ( step == 59 )
		{
			// a second of the motion, thirty decisions after the first
			float seconds = nbFigure_GetTrackTime( scene.figure );
			fine = fabsf( seconds - 1.0f ) < 1.0e-4f && isfinite( nbFigure_GetTrackError( scene.figure ) );
		}
	}
	fine = fine && nbFigure_GetState( scene.figure ) == nb_figureTracked;

	// a knockdown ends it
	nbFigure_Knockdown( scene.figure );
	fine = fine && nbFigure_GetState( scene.figure ) == nb_figureRagdoll && nbFigure_GetTrackError( scene.figure ) == 0.0f;

	DestroyTrackScene( &scene );
	nbDestroyTracker( tracker );
	free( transforms );
	free( velocities );
	free( net.data );
	return fine ? hash : 0u;
}

// The made-up network of MakeTrackNet drives a figure that stood with heading 0.4 toward its standing pose for two
// seconds, in the same bits with one thread and with four, on every platform. Round 249.
#define NB_EXPECTED_TRACK_HASH 0xdeea7c91u

static int TrackFigureTest( void )
{
	uint32_t one = RunTrackScenario( 1 );
	uint32_t again = RunTrackScenario( 1 );
	uint32_t four = RunTrackScenario( 4 );
	printf( "  track hash: 0x%08x\n", one );
	ENSURE( one != 0u );
	ENSURE( one == again );
	ENSURE( one == four );
	ENSURE( one == NB_EXPECTED_TRACK_HASH );
	return 0;
}

// A steered figure tracks its own animation with the made-up network as it is steered to walk ahead, see
// nbFigure_TrackAnimation, until the network lost the body and the figure fell; it gets up animated, and follows its
// animation again. Returns a hash of where its bones are at every decision, 0 if something is off.
static uint32_t RunTrackAnimationScenario( int threadCount )
{
	TrackNet net;
	MakeTrackNet( &net );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	TrackScene scene;
	CreateTrackScene( &scene, threadCount, true );

	// a step animated first, so that its animation is a step ahead of its bones
	nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
	b3Vec3 ahead = { sinf( 0.4f ), 0.0f, cosf( 0.4f ) };
	nbSteer walk = { b3MulSV( 2.0f, ahead ), 0.4f, true, false };
	nbSteer stand = { b3Vec3_zero, 0.4f, true, false };
	nbFigure_Steer( scene.figure, &walk );
	b3Pos start = nbFigure_GetFrame( scene.figure ).p;

	uint32_t hash = 2166136261u;
	bool fine = tracker != NULL && nbFigure_TrackAnimation( scene.figure, NULL ) == false &&
				nbFigure_GetState( scene.figure ) == nb_figureAnimated && nbFigure_TrackAnimation( scene.figure, tracker ) &&
				nbFigure_GetState( scene.figure ) == nb_figureTracked;
	// only a figure that stands animated tracks its animation
	fine = fine && nbFigure_TrackAnimation( scene.figure, tracker ) == false;
	b3Pos ghost = start;
	int fell = -1, stood = -1;
	for ( int step = 0; fine && step < 600 && stood < 0; ++step )
	{
		nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
		if ( step % 2 == 1 )
		{
			b3WorldTransform now[TRACK_BONES];
			nbFigure_GetBoneTransforms( scene.figure, now, TRACK_BONES );
			hash = TrackHash( hash, now, sizeof( now ) );
		}
		nbFigureState state = nbFigure_GetState( scene.figure );
		if ( step == 11 )
		{
			// a fifth of a second, six decisions after the first, the bones within half a meter of their animation
			float seconds = nbFigure_GetTrackTime( scene.figure );
			fine = state == nb_figureTracked && fabsf( seconds - 0.2f ) < 1.0e-4f &&
				   nbFigure_GetTrackError( scene.figure ) < 0.5f;
		}
		if ( state == nb_figureTracked )
		{
			ghost = nbFigure_GetFrame( scene.figure ).p;
		}
		else if ( fell < 0 )
		{
			// the animation went on as steered, though the figure no longer moved as its capsule, and the network lost the
			// body: it fell as a ragdoll
			fell = step;
			fine = state == nb_figureRagdoll && b3Dot( b3SubPos( ghost, start ), ahead ) > 0.1f &&
				   nbFigure_GetTrackError( scene.figure ) == 0.0f;
			nbFigure_Steer( scene.figure, &stand );
		}
		else if ( state == nb_figureAnimated )
		{
			// up again it follows its animation again
			stood = step;
			fine = nbFigure_TrackAnimation( scene.figure, tracker ) && nbFigure_GetState( scene.figure ) == nb_figureTracked;
		}
	}
	fine = fine && fell > 11 && stood > fell;

	DestroyTrackScene( &scene );
	nbDestroyTracker( tracker );
	free( net.data );
	return fine ? hash : 0u;
}

// A figure the network drives takes a hit on its bones: one below the knockdown impulse pushes its chest, and one above
// it does not make it fall at once, the network has its chance to catch it
static int TrackHitTest( void )
{
	TrackNet net;
	MakeTrackNet( &net );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	TrackScene scene;
	CreateTrackScene( &scene, 1, true );
	nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
	nbSteer stand = { b3Vec3_zero, 0.4f, true, false };
	nbFigure_Steer( scene.figure, &stand );
	bool fine = tracker != NULL && nbFigure_TrackAnimation( scene.figure, tracker );
	for ( int step = 0; fine && step < 6; ++step )
	{
		nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
	}
	fine = fine && nbFigure_GetState( scene.figure ) == nb_figureTracked;

	b3BodyId chest = nbFigure_GetBody( scene.figure, nb_humanoidChest );
	float before = b3Body_GetLinearVelocity( chest ).x;
	nbHitDef soft = { 1, nb_humanoidChest, { 20.0f, 0.0f, 0.0f }, b3Body_GetWorldCenter( chest ) };
	fine = fine && nbFigure_ApplyHit( scene.figure, &soft );
	float pushed = b3Body_GetLinearVelocity( chest ).x - before;
	fine = fine && nbFigure_GetState( scene.figure ) == nb_figureTracked;

	nbHitDef hard = { 2, nb_humanoidChest, { 60.0f, 0.0f, 0.0f }, b3Body_GetWorldCenter( chest ) };
	fine = fine && nbFigure_ApplyHit( scene.figure, &hard );
	bool stayed = nbFigure_GetState( scene.figure ) == nb_figureTracked;
	printf( "  a hit of 20 N s pushed the chest by %.2f m/s, after one of 60 N s it still tracks: %d\n", (double)pushed,
			stayed ? 1 : 0 );

	DestroyTrackScene( &scene );
	nbDestroyTracker( tracker );
	free( net.data );
	ENSURE( fine && stayed );
	ENSURE( pushed > 0.2f );
	return 0;
}

// The made-up network of MakeTrackNet drives a steered figure toward its animation as it is steered to walk until it
// falls, and it gets up, in the same bits with one thread and with four, on every platform. Round 251. Round 252: the
// trunk of the animation turns by what each joint has room for, see nbTurnTrunk. December 2026: hands and feet turn
// toward the animation behind the network, and the figure falls only after a bone stays past half a meter. Since
// training 6 for 0.3 s instead of 0.2, which changed the hash from 0x1b0d3c92.
// How far a bone of a figure may be turned from its animation against the root in TrackResidualTest, in radians
#define RESIDUAL_STANDS 0.02f

#define NB_EXPECTED_TRACK_ANIMATION_HASH 0xae3a5ee6u

// A figure that follows its animation falls where a bone stays past half a meter for 0.3 s, at once where a bone goes
// past 0.75 m or its anchor bone past half a meter, and the time starts again where the bone comes back
static int TrackLostTest( void )
{
	float step = 1.0f / 60.0f, held = 0.0f;
	for ( int i = 0; i < 600; ++i )
	{
		ENSURE( nbTrackLostRule( 0.49f, 0.4f, &held, step ) == false );
	}
	ENSURE( held == 0.0f );
	int steps = 0;
	while ( nbTrackLostRule( 0.6f, 0.1f, &held, step ) == false && steps < 100 )
	{
		steps += 1;
	}
	// seventeen steps of 1/60 s it holds, the eighteenth makes 0.3 s and it falls
	printf( "  held for %d steps of 1/60 s\n", steps );
	ENSURE( steps == 17 );
	held = 0.0f;
	for ( int i = 0; i < 16; ++i )
	{
		ENSURE( nbTrackLostRule( 0.6f, 0.1f, &held, step ) == false );
	}
	ENSURE( nbTrackLostRule( 0.3f, 0.1f, &held, step ) == false && held == 0.0f );
	for ( int i = 0; i < 16; ++i )
	{
		ENSURE( nbTrackLostRule( 0.6f, 0.1f, &held, step ) == false );
	}
	held = 0.0f;
	ENSURE( nbTrackLostRule( 0.76f, 0.1f, &held, step ) );
	held = 0.0f;
	ENSURE( nbTrackLostRule( 0.3f, 0.51f, &held, step ) );
	return 0;
}

// The turn that brings a hand or a foot closer: none without an error, across the lever and the error, padded where the
// limb is short, without what the joint itself is off, and never past 0.26 radians
static int TrackReachTest( void )
{
	b3Vec3 lever = { 0.0f, -0.5f, 0.0f };
	b3Vec3 none = nbTrackReachTurn( lever, b3Vec3_zero, b3Vec3_zero, 0.8f );
	ENSURE( b3Length( none ) == 0.0f );

	b3Vec3 error = { 0.01f, 0.0f, 0.0f };
	b3Vec3 turn = nbTrackReachTurn( lever, error, b3Vec3_zero, 0.8f );
	ENSURE( fabsf( b3Dot( turn, lever ) ) < 1.0e-9f && fabsf( b3Dot( turn, error ) ) < 1.0e-9f );
	ENSURE( fabsf( b3Length( turn ) - 0.8f * 0.5f * 0.01f / ( 0.25f + 0.04f ) ) < 1.0e-7f );
	// the turn moves the end toward its place: a turn about z by a positive angle moves -y toward +x
	ENSURE( turn.z > 0.0f );

	// where the joint is off by as much as the end, a quarter of it is left
	b3Vec3 shared = nbTrackReachTurn( lever, error, error, 0.8f );
	ENSURE( fabsf( b3Length( shared ) - 0.25f * b3Length( turn ) ) < 1.0e-7f );

	b3Vec3 far = nbTrackReachTurn( lever, ( b3Vec3 ){ 2.0f, 0.0f, 0.0f }, b3Vec3_zero, 0.8f );
	ENSURE( fabsf( b3Length( far ) - 0.26f ) < 1.0e-6f );
	return 0;
}

static int TrackFollowTest( void )
{
	float period = 1.0f / 30.0f;
	ENSURE( nbTrackFollowWeight( 0.1f, 1.0f, period ) == 1.0f );
	ENSURE( nbTrackFollowWeight( 0.16f, 1.0f, period ) == 1.0f );
	ENSURE( nbTrackFollowWeight( 0.36f, 1.0f, period ) == 0.0f );
	ENSURE( nbTrackFollowWeight( 0.6f, 1.0f, period ) == 0.0f );
	ENSURE( fabsf( nbTrackFollowWeight( 0.26f, 1.0f, period ) - 0.5f ) < 1.0e-5f );
	// off at once, back on over half a second
	ENSURE( fabsf( nbTrackFollowWeight( 0.1f, 0.0f, period ) - 2.0f * period ) < 1.0e-7f );
	float weight = 0.0f;
	for ( int i = 0; i < 14; ++i )
	{
		weight = nbTrackFollowWeight( 0.1f, weight, period );
	}
	ENSURE( weight < 1.0f );
	ENSURE( nbTrackFollowWeight( 0.1f, weight, period ) == 1.0f );

	b3Quat rest = b3Quat_identity;
	b3Quat none = nbTrackFollowTurn( rest, rest, 0.75f );
	ENSURE( b3Length( none.v ) == 0.0f && none.s == 1.0f );

	// a joint 0.2 radians off about z: the turn is about z, the same way, by the share of it
	b3Quat off = { { 0.0f, 0.0f, sinf( 0.1f ) }, cosf( 0.1f ) };
	b3Quat turn = nbTrackFollowTurn( rest, off, 0.5f );
	ENSURE( turn.v.x == 0.0f && turn.v.y == 0.0f && turn.v.z > 0.0f );
	ENSURE( fabsf( 2.0f * atan2f( turn.v.z, turn.s ) - 0.1f ) < 1.0e-3f );
	// the other sign of the same rotation is the same rotation
	b3Quat other = nbTrackFollowTurn( rest, b3NegateQuat( off ), 0.5f );
	ENSURE( fabsf( other.v.z - turn.v.z ) < 1.0e-7f && fabsf( other.s - turn.s ) < 1.0e-7f );
	// and back from it the other way
	b3Quat back = nbTrackFollowTurn( off, rest, 0.5f );
	ENSURE( fabsf( back.v.z + turn.v.z ) < 1.0e-6f );

	// far off the turn stays within a quarter of a radian
	b3Quat far = nbTrackFollowTurn( rest, ( b3Quat ){ { 0.0f, 0.0f, sinf( 1.0f ) }, cosf( 1.0f ) }, 0.75f );
	float angle = 2.0f * atan2f( far.v.z, far.s );
	ENSURE( angle > 0.2f && angle <= 0.25f );
	return 0;
}

// The ghost goes after the bones with its short half-life as the farthest bone gets from 0.3 to 0.45 m from where the
// network sent it: not at all nearer, wholly farther, half of it halfway, and never less as the bone gets farther
static int TrackPullTest( void )
{
	ENSURE( nbTrackPullWeight( 0.0f ) == 0.0f );
	ENSURE( nbTrackPullWeight( 0.3f ) == 0.0f );
	ENSURE( nbTrackPullWeight( 0.45f ) == 1.0f );
	ENSURE( nbTrackPullWeight( 0.9f ) == 1.0f );
	ENSURE( fabsf( nbTrackPullWeight( 0.375f ) - 0.5f ) < 1.0e-5f );
	float before = 0.0f;
	for ( int i = 0; i <= 60; ++i )
	{
		float weight = nbTrackPullWeight( 0.01f * (float)i );
		ENSURE( weight >= before && weight <= 1.0f );
		before = weight;
	}
	return 0;
}

// A network of version 2 turns every joint on from where the motion has it. One that gives out nothing, its last layer
// all zeros and its offsets none, lets the springs alone hold the figure in the pose of its motion; as version 1 it
// pulls every joint to the offset of its coordinates instead, another pose. Without gravity, so that it is the springs that are seen
// and not how long a body stands that nothing balances, and after a motion, where nothing else turns the targets.
// With otherSigns the motion has the rotations of some bodies as the negative quaternion, the same rotation, as the
// motions of a training have them: each body with a sign of its own.
static uint32_t RunTrackResidualScenario( int version, int threadCount, bool otherSigns, float* worst, bool* tracked )
{
	TrackNet net;
	MakeTrackNet( &net );
	memcpy( net.data + 8, &version, sizeof( int ) );
	memset( (float*)net.weights[1], 0, sizeof( float ) * TRACK_HIDDEN * (size_t)net.dofs );
	memset( (float*)net.biases[1], 0, sizeof( float ) * (size_t)net.dofs );
	if ( version == 2 )
	{
		// no offsets, as export_tracker.py writes such a file: they come after the three numbers, the means and the spreads
		float* offsets = (float*)( net.data + 8 + 6 * sizeof( int ) + 3 * sizeof( int ) ) + 3 + 2 * net.inputs;
		memset( offsets, 0, sizeof( float ) * (size_t)net.dofs );
	}
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	TrackScene scene;
	CreateTrackScene( &scene, threadCount, false );
	b3World_SetGravity( scene.physicsWorld, b3Vec3_zero );

	enum
	{
		frames = 31
	};
	b3WorldTransform stand[TRACK_BONES];
	nbFigure_GetBoneTransforms( scene.figure, stand, TRACK_BONES );
	b3WorldTransform* transforms = malloc( sizeof( b3WorldTransform ) * frames * TRACK_BONES );
	b3Vec3* velocities = calloc( frames * TRACK_BONES, sizeof( b3Vec3 ) );
	for ( int k = 0; k < frames; ++k )
	{
		memcpy( transforms + k * TRACK_BONES, stand, sizeof( stand ) );
	}
	if ( otherSigns )
	{
		int bones[] = { nb_humanoidForearmLeft, nb_humanoidShinRight, nb_humanoidUpperArmRight, nb_humanoidChest };
		for ( int k = 0; k < frames; ++k )
		{
			for ( int j = 0; j < 4; ++j )
			{
				b3WorldTransform* t = transforms + k * TRACK_BONES + bones[j];
				t->q = b3NegateQuat( t->q );
			}
		}
	}
	nbTrackMotion motion = { transforms, velocities, velocities, frames, 30.0f, 0.0f };

	uint32_t hash = 2166136261u;
	bool fine = tracker != NULL && nbFigure_TrackMotion( scene.figure, tracker, &motion );
	*worst = 0.0f;
	*tracked = fine;
	for ( int step = 0; fine && step < 60; ++step )
	{
		nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
		b3WorldTransform now[TRACK_BONES];
		nbFigure_GetBoneTransforms( scene.figure, now, TRACK_BONES );
		hash = TrackHash( hash, now, sizeof( now ) );
		if ( nbFigure_GetState( scene.figure ) != nb_figureTracked )
		{
			*tracked = false;
			break;
		}
		// how far the pose is from the motion's: the angle between the two of every bone against the root
		*worst = 0.0f;
		for ( int i = 1; i < TRACK_BONES; ++i )
		{
			b3Quat is = b3InvMulQuat( now[0].q, now[i].q );
			b3Quat shall = b3InvMulQuat( stand[0].q, stand[i].q );
			b3Quat apart = b3InvMulQuat( shall, is );
			*worst = b3MaxFloat( *worst, 2.0f * atan2f( b3Length( apart.v ), fabsf( apart.s ) ) );
		}
	}

	DestroyTrackScene( &scene );
	nbDestroyTracker( tracker );
	free( transforms );
	free( velocities );
	free( net.data );
	return fine ? hash : 0u;
}

static int TrackResidualTest( void )
{
	// the file: version 2 is taken without offsets only, they would turn every joint on for good, and a version after
	// it is not taken
	TrackNet net;
	MakeTrackNet( &net );
	int version = 2;
	memcpy( net.data + 8, &version, sizeof( int ) );
	ENSURE( nbCreateTracker( net.data, net.size ) == NULL );
	float* offsets = (float*)( net.data + 8 + 6 * sizeof( int ) + 3 * sizeof( int ) ) + 3 + 2 * net.inputs;
	memset( offsets, 0, sizeof( float ) * (size_t)net.dofs );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	ENSURE( tracker != NULL );
	nbDestroyTracker( tracker );
	version = 3;
	memcpy( net.data + 8, &version, sizeof( int ) );
	ENSURE( nbCreateTracker( net.data, net.size ) == NULL );
	free( net.data );

	float residual, absolute, again, four, signs;
	bool held, heldAbsolute, heldAgain, heldFour, heldSigns;
	uint32_t one = RunTrackResidualScenario( 2, 1, false, &residual, &held );
	uint32_t two = RunTrackResidualScenario( 2, 1, false, &again, &heldAgain );
	uint32_t many = RunTrackResidualScenario( 2, 4, false, &four, &heldFour );
	uint32_t other = RunTrackResidualScenario( 1, 1, false, &absolute, &heldAbsolute );
	uint32_t turned = RunTrackResidualScenario( 2, 1, true, &signs, &heldSigns );
	printf( "  track residual: after a second the bone turned farthest from its motion %.4f rad, as version 1 %.4f rad%s, "
			"with other signs of the rotations %.4f rad%s\n",
			residual, absolute, heldAbsolute ? "" : " and lost", signs, heldSigns ? "" : " and lost" );
	ENSURE( one != 0u && other != 0u );
	ENSURE( one == two && one == many );
	ENSURE( one != other );
	// by the springs alone the figure stays in the pose of its motion
	ENSURE( held && residual < RESIDUAL_STANDS );
	// whichever of its two quaternions the motion has for a rotation: the angle of a hinge is no full turn off
	ENSURE( turned != 0u && heldSigns && signs < RESIDUAL_STANDS );
	// and the offsets of version 1 are another pose
	ENSURE( heldAbsolute == false || absolute > 0.1f );
	return 0;
}

// A figure that follows its animation as it sets out to walk: the pose its network is shown at a decision is the one
// the animation had NB_TRACK_LEAD decisions before, and the velocity shown with it is how the animation went on from
// there, the least of the ways to the poses since, not how it came there
static int TrackAheadTest( void )
{
	enum
	{
		decisions = 7
	};
	TrackNet net;
	MakeTrackNet( &net );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	TrackScene scene;
	CreateTrackScene( &scene, 1, true );
	nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
	nbSteer walk = { { 0.0f, 0.0f, 2.0f }, 0.0f, true, false };
	nbFigure_Steer( scene.figure, &walk );
	b3WorldTransform unused;
	b3Vec3 none;
	ENSURE( nbTrackShownOf( scene.figure, 0, &unused, &none ) == false );
	ENSURE( tracker != NULL && nbFigure_TrackAnimation( scene.figure, tracker ) );

	int bones[] = { nb_humanoidPelvis, nb_humanoidFootLeft, nb_humanoidFootRight, nb_humanoidHandLeft };
	b3WorldTransform ghost[decisions][TRACK_BONES];
	float worst = 0.0f, apart = 0.0f;
	for ( int k = 0; k < decisions; ++k )
	{
		if ( k > 0 )
		{
			nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
			nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
		}
		ENSURE( nbFigure_GetState( scene.figure ) == nb_figureTracked );
		ENSURE( nbFigure_GetTargetTransforms( scene.figure, ghost[k], TRACK_BONES ) == TRACK_BONES );
		if ( k < NB_TRACK_LEAD + 1 )
		{
			continue;
		}
		for ( int b = 0; b < 4; ++b )
		{
			int bone = bones[b];
			b3WorldTransform shown;
			b3Vec3 velocity;
			ENSURE( nbTrackShownOf( scene.figure, bone, &shown, &velocity ) );
			const b3WorldTransform* from = ghost[k - NB_TRACK_LEAD] + bone;
			ENSURE( b3LengthSquared( b3SubPos( shown.p, from->p ) ) == 0.0f );
			ENSURE( b3DotQuat( shown.q, from->q ) == b3DotQuat( from->q, from->q ) );
			b3Vec3 goesOn = b3Vec3_zero;
			for ( int h = 1; h <= NB_TRACK_LEAD; ++h )
			{
				b3Vec3 way = b3MulSV( 30.0f / (float)h, b3SubPos( ghost[k - NB_TRACK_LEAD + h][bone].p, from->p ) );
				if ( h == 1 || b3Length( way ) < b3Length( goesOn ) )
				{
					goesOn = way;
				}
			}
			b3Vec3 came = b3MulSV( 30.0f, b3SubPos( from->p, ghost[k - NB_TRACK_LEAD - 1][bone].p ) );
			worst = b3MaxFloat( worst, b3Length( b3Sub( velocity, goesOn ) ) );
			apart = b3MaxFloat( apart, b3Length( b3Sub( came, goesOn ) ) );
		}
	}
	printf( "  shown velocity %.4f m/s from how the animation goes on, which is up to %.3f m/s from how it came\n", worst, apart );
	// but for what the ghost went after the bones, little this early
	ENSURE( worst < 0.05f );
	ENSURE( apart > 0.3f );

	DestroyTrackScene( &scene );
	nbDestroyTracker( tracker );
	free( net.data );
	return 0;
}

static int TrackAnimationTest( void )
{
	uint32_t one = RunTrackAnimationScenario( 1 );
	uint32_t again = RunTrackAnimationScenario( 1 );
	uint32_t four = RunTrackAnimationScenario( 4 );
	printf( "  track animation hash: 0x%08x\n", one );
	ENSURE( one != 0u );
	ENSURE( one == again );
	ENSURE( one == four );
	ENSURE( one == NB_EXPECTED_TRACK_ANIMATION_HASH );
	return 0;
}

// The optional preview follows live steering, then lets go of the moving spring targets at knockdown.
static int TrackPreviewTest( void )
{
	TrackNet net;
	MakeTrackNet( &net );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	TrackScene scene;
	CreateTrackScene( &scene, 1, true );
	nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
	nbSteer walk = { { 1.0f, 0.0f, 1.0f }, 0.4f, true, false };
	nbFigure_Steer( scene.figure, &walk );
	ENSURE( tracker != NULL );
	ENSURE( !nbFigure_TrackAnimationWithPreview( scene.figure, NULL ) );
	ENSURE( nbFigure_TrackAnimationWithPreview( scene.figure, tracker ) );
	ENSURE( !nbFigure_TrackAnimationWithPreview( scene.figure, tracker ) );
	for ( int i = 0; i < 12; ++i )
	{
		nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
	}
	ENSURE( nbFigure_GetState( scene.figure ) == nb_figureTracked );
	ENSURE( isfinite( nbFigure_GetTrackError( scene.figure ) ) );
	b3JointId hip = nbFigure_GetJoint( scene.figure, nb_humanoidThighLeft );
	b3JointId knee = nbFigure_GetJoint( scene.figure, nb_humanoidShinLeft );
	ENSURE( b3Length( b3SphericalJoint_GetTargetVelocity( hip ) ) > 0.0f );
	nbFigure_Knockdown( scene.figure );
	ENSURE( nbFigure_GetState( scene.figure ) == nb_figureRagdoll );
	ENSURE( b3Length( b3SphericalJoint_GetTargetVelocity( hip ) ) == 0.0f );
	ENSURE( b3RevoluteJoint_GetTargetSpeed( knee ) == 0.0f );
	ENSURE( !nbFigure_TrackAnimationWithPreview( scene.figure, tracker ) );
	nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
	ENSURE( nbFigure_GetTrackError( scene.figure ) == 0.0f );
	DestroyTrackScene( &scene );
	nbDestroyTracker( tracker );
	free( net.data );
	return 0;
}

// A disturbance immediately releases the moving joint targets, including in the
// middle of a network interval. Repeated hits must not leave the extra speeds latched.
static int TrackPreviewHitTest( void )
{
	TrackNet net;
	MakeTrackNet( &net );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	TrackScene scene;
	CreateTrackScene( &scene, 1, true );
	nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
	nbSteer walk = { { 1.0f, 0.0f, 1.0f }, 0.4f, true, false };
	nbFigure_Steer( scene.figure, &walk );
	ENSURE( tracker != NULL );
	ENSURE( nbFigure_TrackAnimationWithPreview( scene.figure, tracker ) );
	for ( int i = 0; i < 13; ++i )
	{
		nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
	}
	b3JointId hip = nbFigure_GetJoint( scene.figure, nb_humanoidThighLeft );
	b3JointId knee = nbFigure_GetJoint( scene.figure, nb_humanoidShinLeft );
	b3BodyId chest = nbFigure_GetBody( scene.figure, nb_humanoidChest );
	ENSURE( b3Length( b3SphericalJoint_GetTargetVelocity( hip ) ) > 0.0f );
	ENSURE( nbFigure_GetPreviewWeight( scene.figure ) == 1.0f );
	float speed = b3Body_GetLinearVelocity( chest ).x;
	nbHitDef impact = { 1, nb_humanoidChest, { 60.0f, 0.0f, 0.0f }, b3Body_GetWorldCenter( chest ) };
	ENSURE( nbFigure_ApplyHit( scene.figure, &impact ) );
	ENSURE( b3Body_GetLinearVelocity( chest ).x > speed );
	for ( int i = 0; i < 6; ++i )
	{
		ENSURE( nbFigure_GetState( scene.figure ) == nb_figureTracked );
		ENSURE( nbFigure_GetPreviewWeight( scene.figure ) == 0.0f );
		ENSURE( b3Length( b3SphericalJoint_GetTargetVelocity( hip ) ) == 0.0f );
		ENSURE( b3RevoluteJoint_GetTargetSpeed( knee ) == 0.0f );
		if ( i == 2 )
		{
			nbHitDef small = { 2, nb_humanoidChest, { 1.0f, 0.0f, 0.0f }, b3Body_GetWorldCenter( chest ) };
			ENSURE( nbFigure_ApplyHit( scene.figure, &small ) );
		}
		nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
	}
	DestroyTrackScene( &scene );
	nbDestroyTracker( tracker );
	free( net.data );
	return 0;
}

// Even a long interval cannot reactivate the preview on an airborne or unstable
// character. A supported and steady character blends back in, a setback undoes progress.
static int TrackRecoveryTest( void )
{
	float evidence = 0.0f, share = 0.0f;
	float dt = 1.0f / 30.0f;
	for ( int i = 0; i < 180; ++i )
	{
		share = nbAdvanceRecovery( share, &evidence, 0.0f, 0.0f, false, dt );
		ENSURE( share == 0.0f && evidence == 0.0f );
		share = nbAdvanceRecovery( share, &evidence, 0.0f, 2.5f, true, dt );
		ENSURE( share == 0.0f && evidence == 0.0f );
	}
	for ( int i = 0; i < 25; ++i )
	{
		share = nbAdvanceRecovery( share, &evidence, 0.0f, 0.25f, true, dt );
	}
	ENSURE( share > 0.0f && share < 1.0f );
	ENSURE( nbAdvanceRecovery( share, &evidence, 0.0f, 0.0f, false, dt ) == share );
	for ( int i = 0; i < 30; ++i )
	{
		share = nbAdvanceRecovery( share, &evidence, 0.0f, 2.5f, true, dt );
	}
	ENSURE( share == 0.0f && evidence == 0.0f );
	for ( int i = 0; i < 90; ++i )
	{
		share = nbAdvanceRecovery( share, &evidence, 1.0f, 0.2f, i % 2 == 0, dt );
	}
	ENSURE( share == 1.0f );
	return 0;
}

// Exercise version 2 on a live animation and release assistance at the
// half-step between decisions. Releasing it must not inject momentum.
static int TrackPreviewResidualTest( void )
{
	TrackNet net;
	MakeTrackNet( &net );
	int version = 2;
	memcpy( net.data + 8, &version, sizeof( int ) );
	memset( (float*)net.weights[1], 0, sizeof( float ) * TRACK_HIDDEN * (size_t)net.dofs );
	memset( (float*)net.biases[1], 0, sizeof( float ) * (size_t)net.dofs );
	float* offsets = (float*)( net.data + 8 + 6 * sizeof( int ) + 3 * sizeof( int ) ) + 3 + 2 * net.inputs;
	memset( offsets, 0, sizeof( float ) * (size_t)net.dofs );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	ENSURE( tracker != NULL );
	for ( int assist = 0; assist <= 1; ++assist )
	{
		TrackScene scene;
		CreateTrackScene( &scene, 1, true );
		nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
		nbSteer walk = { { 0.0f, 0.0f, 1.5f }, 0.0f, true, false };
		nbFigure_Steer( scene.figure, &walk );
		bool started = assist ? nbFigure_TrackAnimationWithPreview( scene.figure, tracker )
							  : nbFigure_TrackAnimation( scene.figure, tracker );
		ENSURE( started );
		for ( int step = 0; step < 5; ++step )
		{
			nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
		}
		ENSURE( nbFigure_GetState( scene.figure ) == nb_figureTracked );
		ENSURE( nbFigure_GetPreviewWeight( scene.figure ) == (float)assist );
		b3BodyId body = nbFigure_GetBody( scene.figure, nb_humanoidChest );
		b3Vec3 before = b3Body_GetLinearVelocity( body );
		b3Vec3 spin = b3Body_GetAngularVelocity( body );
		nbFigure_ReleasePreview( scene.figure );
		nbFigure_ReleasePreview( scene.figure );
		ENSURE( nbFigure_GetPreviewWeight( scene.figure ) == 0.0f );
		ENSURE( b3LengthSquared( b3Sub( b3Body_GetLinearVelocity( body ), before ) ) == 0.0f );
		ENSURE( b3LengthSquared( b3Sub( b3Body_GetAngularVelocity( body ), spin ) ) == 0.0f );
		nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
		ENSURE( isfinite( nbFigure_GetTrackError( scene.figure ) ) );
		ENSURE( nbFigure_GetPreviewWeight( scene.figure ) == 0.0f );
		DestroyTrackScene( &scene );
	}
	nbDestroyTracker( tracker );
	free( net.data );
	return 0;
}

int TrackTest( void );

int TrackTest( void )
{
	RUN_TEST( TrackerFileTest );
	RUN_TEST( TrackerActTest );
	RUN_TEST( TrackFigureTest );
	RUN_TEST( TrackAnimationTest );
	RUN_TEST( TrackLostTest );
	RUN_TEST( TrackHitTest );
	RUN_TEST( TrackReachTest );
	RUN_TEST( TrackFollowTest );
	RUN_TEST( TrackPreviewTest );
	RUN_TEST( TrackPreviewHitTest );
	RUN_TEST( TrackPreviewResidualTest );
	RUN_TEST( TrackRecoveryTest );
	RUN_TEST( TrackPullTest );
	RUN_TEST( TrackResidualTest );
	RUN_TEST( TrackAheadTest );
	return 0;
}

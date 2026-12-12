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
static void MakeTrackNet( TrackNet* net, const float* feedback )
{
	int dofs = TrackDofs();
	int inputs = 1 + 15 * TRACK_BONES - 3 + 24 * TRACK_BONES + dofs;
	int head[6] = { feedback == NULL ? 1 : 4, TRACK_BONES, dofs, inputs, 0, 2 };
	int sizes[3] = { inputs, TRACK_HIDDEN, dofs };
	size_t floats = 3 + 2 * (size_t)inputs + 2 * (size_t)dofs + 4 * TRACK_BONES + (size_t)inputs * TRACK_HIDDEN + TRACK_HIDDEN +
					TRACK_HIDDEN * (size_t)dofs + (size_t)dofs;
	if ( feedback != NULL )
	{
		floats += 7 + TRACK_BONES;
	}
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
		float offset = TrackNumber( &seed, 0.2f );
		*p++ = feedback == NULL ? offset : 0.0f;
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
	if ( feedback != NULL )
	{
		memcpy( p, feedback, sizeof( float ) * ( 7 + TRACK_BONES ) );
	}
}

// The file is taken whole and only as it is meant
static int TrackerFileTest( void )
{
	TrackNet net;
	MakeTrackNet( &net, NULL );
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
	MakeTrackNet( &net, NULL );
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
static uint32_t RunTrackScenario( int threadCount, const float* feedback )
{
	TrackNet net;
	MakeTrackNet( &net, feedback );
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
	uint32_t one = RunTrackScenario( 1, NULL );
	uint32_t again = RunTrackScenario( 1, NULL );
	uint32_t four = RunTrackScenario( 4, NULL );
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
static uint32_t RunTrackAnimationScenario( int threadCount, const float* feedback )
{
	TrackNet net;
	MakeTrackNet( &net, feedback );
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

// The made-up network of MakeTrackNet drives a steered figure toward its animation as it is steered to walk until it
// falls, and it gets up, in the same bits with one thread and with four, on every platform. Round 251. Round 252: the
// trunk of the animation turns by what each joint has room for, see nbTurnTrunk.
#define NB_EXPECTED_TRACK_ANIMATION_HASH 0x4e26d4ecu

// A figure that follows its animation falls where a bone stays past half a meter for a fifth of a second, at once where
// a bone goes past 0.75 m or its anchor bone past half a meter, and the time starts again where the bone comes back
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
	// eleven steps of 1/60 s it holds, the twelfth makes a fifth of a second and it falls
	ENSURE( steps == 11 );
	held = 0.0f;
	for ( int i = 0; i < 10; ++i )
	{
		ENSURE( nbTrackLostRule( 0.6f, 0.1f, &held, step ) == false );
	}
	ENSURE( nbTrackLostRule( 0.3f, 0.1f, &held, step ) == false && held == 0.0f );
	for ( int i = 0; i < 10; ++i )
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

static int TrackAnimationTest( void )
{
	uint32_t one = RunTrackAnimationScenario( 1, NULL );
	uint32_t again = RunTrackAnimationScenario( 1, NULL );
	uint32_t four = RunTrackAnimationScenario( 4, NULL );
	printf( "  track animation hash: 0x%08x\n", one );
	ENSURE( one != 0u );
	ENSURE( one == again );
	ENSURE( one == four );
	ENSURE( one == NB_EXPECTED_TRACK_ANIMATION_HASH );
	return 0;
}

// A motion base as tools/protomotions/export_motionbase.py writes one, of two made-up motions of four seconds at 30
// frames per second: standing still, and walking straight ahead at 1.2 m/s with the legs swinging once a second
#define MATCH_FRAMES 120
#define MATCH_ROW ( 7 + 4 * TRACK_BONES )

static void MatchPut( unsigned char** at, const void* data, size_t size )
{
	memcpy( *at, data, size );
	*at += size;
}

static unsigned char* MakeMotionBase( size_t* size )
{
	*size = 24 + 2 * ( 32 + sizeof( int ) + MATCH_FRAMES * MATCH_ROW * sizeof( float ) );
	unsigned char* data = calloc( *size, 1 );
	unsigned char* at = data;
	MatchPut( &at, "NBMBASE1", 8 );
	int head[3] = { 1, TRACK_BONES, 2 };
	MatchPut( &at, head, sizeof( head ) );
	float rate = 30.0f;
	MatchPut( &at, &rate, sizeof( rate ) );
	const char* names[2] = { "stand", "walk" };
	for ( int m = 0; m < 2; ++m )
	{
		char name[32] = { 0 };
		strcpy( name, names[m] );
		MatchPut( &at, name, sizeof( name ) );
		int frames = MATCH_FRAMES;
		MatchPut( &at, &frames, sizeof( frames ) );
		for ( int i = 0; i < MATCH_FRAMES; ++i )
		{
			float t = (float)i / rate;
			float row[MATCH_ROW] = { 0 };
			row[1] = 0.95f;
			row[2] = m == 1 ? 1.2f * t : 0.0f;
			row[6] = 1.0f;
			for ( int k = 0; k < TRACK_BONES; ++k )
			{
				row[7 + 4 * k + 3] = 1.0f;
			}
			if ( m == 1 )
			{
				// the thighs swing against each other about their x axis, the shins bend as their thigh comes forward
				// Use Box3D trigonometry so the test motion itself has identical bits across platforms.
				float swing = 0.35f * b3Sin( 2.0f * 3.14159265f * t );
				const int thighs[2] = { nb_humanoidThighLeft, nb_humanoidThighRight };
				for ( int side = 0; side < 2; ++side )
				{
					float angle = side == 0 ? swing : -swing;
					float* thigh = row + 7 + 4 * thighs[side];
					thigh[0] = b3Sin( 0.5f * angle );
					thigh[3] = b3Cos( 0.5f * angle );
					float bend = 0.3f + 0.3f * fmaxf( angle, 0.0f );
					float* shin = row + 7 + 4 * ( thighs[side] + 1 );
					shin[0] = -b3Sin( 0.5f * bend );
					shin[3] = b3Cos( 0.5f * bend );
				}
			}
			MatchPut( &at, row, sizeof( row ) );
		}
	}
	return data;
}

// The file of a motion base: its motions, frames and names, and what is wrong is refused
static int MotionBaseFileTest( void )
{
	size_t size;
	unsigned char* data = MakeMotionBase( &size );
	nbMotionBase* base = nbCreateMotionBase( data, size );
	ENSURE( base != NULL );
	ENSURE( nbMotionBase_GetMotionCount( base ) == 2 );
	ENSURE( nbMotionBase_GetFrameCount( base ) == 2 * MATCH_FRAMES );
	ENSURE( nbMotionBase_GetFrameRate( base ) == 30.0f );
	ENSURE( strcmp( nbMotionBase_GetMotionName( base, 1 ), "walk" ) == 0 );
	nbDestroyMotionBase( base );

	// cut short, one byte too many, another version, other bones
	ENSURE( nbCreateMotionBase( data, size - 1 ) == NULL );
	unsigned char* longer = calloc( size + 1, 1 );
	memcpy( longer, data, size );
	ENSURE( nbCreateMotionBase( longer, size + 1 ) == NULL );
	free( longer );
	int wrong = 2;
	memcpy( data + 8, &wrong, sizeof( int ) );
	ENSURE( nbCreateMotionBase( data, size ) == NULL );
	wrong = 1;
	memcpy( data + 8, &wrong, sizeof( int ) );
	wrong = TRACK_BONES - 1;
	memcpy( data + 12, &wrong, sizeof( int ) );
	ENSURE( nbCreateMotionBase( data, size ) == NULL );
	ENSURE( nbCreateMotionBase( NULL, 0 ) == NULL );
	free( data );
	return 0;
}

// A steered figure takes its motion from the motion base, see nbFigure_SetMotionBase: steered to walk it plays the walk
// and goes ahead as the walk goes, steered to stand it plays the standing and stays; without the base it walks as the
// library computes. Returns a hash of where its bones are at every second step, 0 if something is off.
static uint32_t RunMatchScenario( int threadCount )
{
	size_t size;
	unsigned char* data = MakeMotionBase( &size );
	nbMotionBase* base = nbCreateMotionBase( data, size );
	TrackScene scene;
	CreateTrackScene( &scene, threadCount, true );

	b3Vec3 ahead = { sinf( 0.4f ), 0.0f, cosf( 0.4f ) };
	nbSteer walk = { b3MulSV( 1.2f, ahead ), 0.4f, true, false };
	nbSteer stand = { b3Vec3_zero, 0.4f, true, false };
	int motion = -1, searches = 0, changes = 0;
	float seconds = -1.0f;
	bool fine = base != NULL && nbFigure_GetMotionMatch( scene.figure, &motion, &seconds, &searches, &changes ) == false &&
				nbFigure_SetMotionBase( scene.figure, base );
	nbFigure_Steer( scene.figure, &walk );
	b3Pos start = nbFigure_GetFrame( scene.figure ).p;

	uint32_t hash = 2166136261u;
	b3Pos stopped = start;
	for ( int step = 0; fine && step < 360; ++step )
	{
		if ( step == 180 )
		{
			// two seconds of walking: the walk plays, and the figure went ahead nearly as far as the walk goes
			b3Pos now = nbFigure_GetFrame( scene.figure ).p;
			float went = b3Dot( b3SubPos( now, start ), ahead );
			fine = nbFigure_GetMotionMatch( scene.figure, &motion, &seconds, &searches, &changes ) && motion == 1 &&
				   searches > 10 && went > 2.5f && went < 3.7f;
			nbFigure_Steer( scene.figure, &stand );
		}
		if ( step == 300 )
		{
			stopped = nbFigure_GetFrame( scene.figure ).p;
		}
		nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
		if ( step % 2 == 1 )
		{
			b3WorldTransform now[TRACK_BONES];
			nbFigure_GetBoneTransforms( scene.figure, now, TRACK_BONES );
			hash = TrackHash( hash, now, sizeof( now ) );
		}
	}

	// two seconds after the stop it stands and plays the standing
	b3Pos end = nbFigure_GetFrame( scene.figure ).p;
	fine = fine && nbFigure_GetState( scene.figure ) == nb_figureAnimated &&
		   nbFigure_GetMotionMatch( scene.figure, &motion, &seconds, &searches, &changes ) && motion == 0 &&
		   b3Length( b3SubPos( end, stopped ) ) < 0.05f;

	// without the base the library computes the gait again
	fine = fine && nbFigure_SetMotionBase( scene.figure, NULL ) &&
		   nbFigure_GetMotionMatch( scene.figure, &motion, &seconds, &searches, &changes ) == false;

	DestroyTrackScene( &scene );
	nbDestroyMotionBase( base );
	free( data );
	return fine ? hash : 0u;
}

// A steered figure walks and stops on two made-up motions, in the same bits with one thread and with four, on every
// platform. Branch motion-matching-1.
#define NB_EXPECTED_MATCH_HASH 0x15575e1au

static int MatchTest( void )
{
	uint32_t one = RunMatchScenario( 1 );
	uint32_t again = RunMatchScenario( 1 );
	uint32_t four = RunMatchScenario( 4 );
	printf( "  match hash: 0x%08x\n", one );
	ENSURE( one != 0u );
	ENSURE( one == again );
	ENSURE( one == four );
	ENSURE( one == NB_EXPECTED_MATCH_HASH );
	return 0;
}

// The heading a figure faces, radians about up, zero facing +z
static float MatchHeading( nbFigureId figure )
{
	b3Quat q = nbFigure_GetFrame( figure ).q;
	return 2.0f * atan2f( q.v.y, q.s );
}

// A steered figure on the made-up motions, which never turn, is steered to turn 170 degrees on the spot: the layer turns
// it on top of its recording, never faster than a radian per second (NB_MATCH_TURN_SPEED in figure_match.c), and it
// faces the new heading within 4 s
static int MatchTurnTest( void )
{
	size_t size;
	unsigned char* data = MakeMotionBase( &size );
	nbMotionBase* base = nbCreateMotionBase( data, size );
	TrackScene scene;
	CreateTrackScene( &scene, 1, true );
	ENSURE( base != NULL && nbFigure_SetMotionBase( scene.figure, base ) );
	float want = 0.4f + 170.0f * B3_PI / 180.0f;
	nbSteer turn = { b3Vec3_zero, want, false, false };
	nbFigure_Steer( scene.figure, &turn );
	// how fast it turned over every tenth of a second; its frame holds its heading only to the bits of b3ComputeCosSin,
	// which takes up to 2 % off and on, so the turn after 2.7 s tells the bound: at a radian per second 2.7 of 2.97
	float before = MatchHeading( scene.figure ), fastest = 0.0f, late = 0.0f;
	for ( int step = 0; step < 240; ++step )
	{
		nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
		if ( step % 6 == 5 )
		{
			float now = MatchHeading( scene.figure );
			fastest = b3MaxFloat( fastest, fabsf( atan2f( sinf( now - before ), cosf( now - before ) ) ) * 10.0f );
			before = now;
		}
		if ( step == 161 )
		{
			late = atan2f( sinf( want - before ), cosf( want - before ) );
		}
	}
	float gap = atan2f( sinf( want - before ), cosf( want - before ) );
	printf( "  turned at most %.3f rad/s, %.1f degrees short after 2.7 s, %.1f after 4 s\n", (double)fastest,
			(double)( late * 180.0f / B3_PI ), (double)( gap * 180.0f / B3_PI ) );
	ENSURE( fastest > 0.9f && fastest < 1.03f );
	ENSURE( late > 0.2f );
	ENSURE( fabsf( gap ) < 10.0f * B3_PI / 180.0f );
	DestroyTrackScene( &scene );
	nbDestroyMotionBase( base );
	free( data );
	return 0;
}

// A steered figure tracks its own animation on the made-up motions with the made-up network, see nbFigure_TrackAnimation
// and nbFigure_SetMotionBase, steered to stand. The network holds the made-up standing badly, and the bones drift; the
// animation, which plays the standing in place, goes after them over the ground, see NB_TRACK_PULL in figure.c. Returns a
// hash of where its bones are at every second step, 0 if something is off.
static uint32_t RunTrackMatchScenario( int threadCount )
{
	TrackNet net;
	MakeTrackNet( &net, NULL );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	size_t size;
	unsigned char* data = MakeMotionBase( &size );
	nbMotionBase* base = nbCreateMotionBase( data, size );
	TrackScene scene;
	CreateTrackScene( &scene, threadCount, true );

	nbSteer stand = { b3Vec3_zero, 0.4f, true, false };
	bool fine = tracker != NULL && base != NULL && nbFigure_SetMotionBase( scene.figure, base );
	nbFigure_Steer( scene.figure, &stand );
	// a step animated first, so that its animation is a step ahead of its bones
	nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
	fine = fine && nbFigure_TrackAnimation( scene.figure, tracker ) && nbFigure_GetState( scene.figure ) == nb_figureTracked;

	b3Pos ghost = nbFigure_GetFrame( scene.figure ).p;
	b3Pos pelvis = b3Body_GetPosition( nbFigure_GetBody( scene.figure, 0 ) );
	uint32_t hash = 2166136261u;
	for ( int step = 0; fine && step < 30; ++step )
	{
		nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
		if ( step % 2 == 1 )
		{
			b3WorldTransform now[TRACK_BONES];
			nbFigure_GetBoneTransforms( scene.figure, now, TRACK_BONES );
			hash = TrackHash( hash, now, sizeof( now ) );
		}
	}

	// half a second in, still tracked, the pelvis went more than ten centimeters over the ground, and the animation a good
	// part of the way after it; on its own the standing would have stayed where it began
	b3Vec3 drift = b3SubPos( b3Body_GetPosition( nbFigure_GetBody( scene.figure, 0 ) ), pelvis );
	drift.y = 0.0f;
	float bones = b3Length( drift );
	float went = b3Dot( b3SubPos( nbFigure_GetFrame( scene.figure ).p, ghost ), b3Normalize( drift ) );
	fine = fine && nbFigure_GetState( scene.figure ) == nb_figureTracked && bones > 0.1f && went > 0.3f * bones &&
		   went < 0.7f * bones;

	DestroyTrackScene( &scene );
	nbDestroyMotionBase( base );
	free( data );
	nbDestroyTracker( tracker );
	free( net.data );
	return fine ? hash : 0u;
}

// The animation of a figure that tracks it on recorded motions goes after its bones, in the same bits with one thread
// and with four, including the live reach correction for the hands and feet.
#define NB_EXPECTED_TRACK_MATCH_HASH 0x91a14577u

static int TrackMatchTest( void )
{
	uint32_t one = RunTrackMatchScenario( 1 );
	uint32_t again = RunTrackMatchScenario( 1 );
	uint32_t four = RunTrackMatchScenario( 4 );
	printf( "  track match hash: 0x%08x\n", one );
	ENSURE( one != 0u );
	ENSURE( one == again );
	ENSURE( one == four );
	ENSURE( one == NB_EXPECTED_TRACK_MATCH_HASH );
	return 0;
}

// At an intermediate physics step the overlay must draw the recording at that time, including world translation.
static int TrackReferenceTest( void )
{
	TrackNet net;
	MakeTrackNet( &net, NULL );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	TrackScene scene;
	CreateTrackScene( &scene, 1, false );
	b3WorldTransform poses[2 * TRACK_BONES];
	b3Vec3 velocities[2 * TRACK_BONES] = { 0 };
	ENSURE( nbFigure_GetBoneTransforms( scene.figure, poses, TRACK_BONES ) == TRACK_BONES );
	for ( int i = 0; i < TRACK_BONES; ++i )
	{
		poses[i + TRACK_BONES] = poses[i];
		poses[i + TRACK_BONES].p.x += 0.06f;
	}
	nbTrackMotion motion = { poses, velocities, velocities, 2, 30.0f, 0.0f };
	ENSURE( nbFigure_TrackMotion( scene.figure, tracker, &motion ) );
	b3WorldTransform root;
	ENSURE( nbFigure_GetTargetTransforms( scene.figure, &root, 0 ) == 0 );
	nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
	ENSURE( nbFigure_GetTargetTransforms( scene.figure, &root, 1 ) == 1 );
	ENSURE( fabs( root.p.x - ( poses[0].p.x + 0.03 ) ) < 1.0e-5 );
	nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
	nbWorld_Step( scene.world, 1.0f / 60.0f, 4 );
	ENSURE( nbFigure_GetTargetTransforms( scene.figure, &root, 1 ) == 1 );
	ENSURE( fabs( root.p.x - poses[TRACK_BONES].p.x ) < 1.0e-5 );
	DestroyTrackScene( &scene );
	nbDestroyTracker( tracker );
	free( net.data );
	return 0;
}

// A profile adds feedback only while a figure tracks recorded motion. The legacy animation path
// and its determinism remain covered by the same fixture.
static int TrackFeedbackTest( void )
{
	float profile[7 + TRACK_BONES] = { 0.5f, 0.15f, 0.12f, 0.36f };
	profile[4 + nb_humanoidUpperArmLeft] = 0.6f;
	profile[4 + nb_humanoidThighRight] = 0.2f;
	TrackNet net;
	MakeTrackNet( &net, profile );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	ENSURE( tracker != NULL );
	nbDestroyTracker( tracker );
	ENSURE( nbCreateTracker( net.data, net.size - sizeof( float ) ) == NULL );

	for ( int version = 2; version <= 3; ++version )
	{
		memcpy( net.data + 8, &version, sizeof( version ) );
		size_t oldSize = net.size - ( version == 2 ? 3u : 2u ) * sizeof( float );
		tracker = nbCreateTracker( net.data, oldSize );
		ENSURE( tracker != NULL );
		nbDestroyTracker( tracker );
	}
	int version = 4;
	memcpy( net.data + 8, &version, sizeof( version ) );

	float* trailer = (float*)( net.data + net.size - sizeof( profile ) );
	trailer[3] = trailer[2];
	ENSURE( nbCreateTracker( net.data, net.size ) == NULL );
	trailer[3] = profile[3];
	trailer[4 + nb_humanoidThighRight] = 1.01f;
	ENSURE( nbCreateTracker( net.data, net.size ) == NULL );
	trailer[4 + nb_humanoidThighRight] = profile[4 + nb_humanoidThighRight];
	trailer[4 + TRACK_BONES] = -0.01f;
	ENSURE( nbCreateTracker( net.data, net.size ) == NULL );
	trailer[4 + TRACK_BONES] = 0.0f;
	trailer[5 + TRACK_BONES] = -1.0f;
	ENSURE( nbCreateTracker( net.data, net.size ) == NULL );
	trailer[5 + TRACK_BONES] = 0.0f;
	trailer[6 + TRACK_BONES] = NAN;
	ENSURE( nbCreateTracker( net.data, net.size ) == NULL );
	trailer[6 + TRACK_BONES] = 0.0f;
	trailer[1] = NAN;
	ENSURE( nbCreateTracker( net.data, net.size ) == NULL );
	free( net.data );

	float neutral[7 + TRACK_BONES] = { 0.0f, 0.0f, 0.12f, 0.36f };
	uint32_t assisted = RunTrackScenario( 1, profile );
	ENSURE( assisted != 0u && assisted != RunTrackScenario( 1, neutral ) );
	ENSURE( assisted == RunTrackScenario( 4, profile ) );
	profile[4 + TRACK_BONES] = 0.5f;
	uint32_t symmetric = RunTrackScenario( 1, profile );
	ENSURE( symmetric != 0u && symmetric != assisted );
	ENSURE( symmetric == RunTrackScenario( 4, profile ) );
	profile[5 + TRACK_BONES] = 0.8f;
	profile[6 + TRACK_BONES] = 0.45f;
	uint32_t reach = RunTrackScenario( 1, profile );
	ENSURE( reach != 0u && reach != symmetric && reach == RunTrackScenario( 4, profile ) );
	uint32_t live = RunTrackAnimationScenario( 1, profile );
	ENSURE( live != 0u && live == RunTrackAnimationScenario( 1, neutral ) );
	return 0;
}

int TrackTest( void );

int TrackTest( void )
{
	RUN_TEST( TrackerFileTest );
	RUN_TEST( TrackerActTest );
	RUN_TEST( TrackFigureTest );
	RUN_TEST( TrackLostTest );
	RUN_TEST( TrackReachTest );
	RUN_TEST( TrackAnimationTest );
	RUN_TEST( TrackFeedbackTest );
	RUN_TEST( TrackReferenceTest );
	RUN_TEST( MotionBaseFileTest );
	RUN_TEST( MatchTest );
	RUN_TEST( MatchTurnTest );
	RUN_TEST( TrackMatchTest );
	return 0;
}

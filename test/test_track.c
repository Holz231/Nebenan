// SPDX-License-Identifier: MIT

// A figure driven by a learned network, F99 in the roadmap, see figure_track.c: the file of a network as
// tools/protomotions/export_tracker.py writes it, here a small one of made-up weights, what the network sees and gives
// out, and a figure that tracks a motion with it, the same to the bit with any number of threads. That the library
// computes what ProtoMotions computes for a trained network checks export_tracker.py, that a figure of the library
// tracks as in the training tools/protomotions/sim/track_check.c.

#include "test_macros.h"

#include "figure.h"
#include "nebenan/nebenan.h"

#include <limits.h>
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

// How many of its inputs a network has of the later poses of its motion, each
#define TRACK_POSE ( 18 * TRACK_BONES )

// The file of a network of two layers with made-up weights that sees so many poses of its motion: the inputs as they
// are, the output as it is over the joints
static void MakePosesNet( TrackNet* net, int poses )
{
	int dofs = TrackDofs();
	int inputs = 1 + 15 * TRACK_BONES - 3 + 24 * TRACK_BONES + dofs + TRACK_POSE * ( poses - 1 );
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

// The network most tests take, which sees one pose of its motion
static void MakeTrackNet( TrackNet* net )
{
	MakePosesNet( net, 1 );
}

// The file of the made-up network for the tests of the bank, see test_bank.c. Free the bytes.
unsigned char* MakeTestTrackerFile( size_t* size );

unsigned char* MakeTestTrackerFile( size_t* size )
{
	TrackNet net;
	MakeTrackNet( &net );
	*size = net.size;
	return net.data;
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
	nbTrackerInfo info = nbTracker_GetInfo( tracker );
	ENSURE( info.dofCount == net.dofs && info.inputCount == net.inputs && info.poseCount == 1 );
	ENSURE( info.residual == false && info.physics == false && info.stepRate == 0.0f && info.mass == 0.0f );
	nbTrackerInfo none = nbTracker_GetInfo( NULL );
	ENSURE( none.dofCount == 0 && none.poseCount == 0 && none.physics == false );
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

	// and the joints no more than the bones can have, however many the file says
	memcpy( copy, net.data, net.size );
	int most = INT_MAX;
	memcpy( copy + 8 + 2 * sizeof( int ), &most, sizeof( int ) );
	ENSURE( nbCreateTracker( copy, net.size ) == NULL );

	free( copy );
	free( net.data );

	// A network sees one, two or three poses of its motion, told by how many inputs it has; more the library does not
	// keep of an animation, see NB_TRACK_LEAD
	for ( int poses = 1; poses <= 4; ++poses )
	{
		MakePosesNet( &net, poses );
		tracker = nbCreateTracker( net.data, net.size );
		ENSURE( ( tracker != NULL ) == ( poses <= NB_TRACK_LEAD + 1 ) );
		info = nbTracker_GetInfo( tracker );
		ENSURE( info.poseCount == ( tracker != NULL ? poses : 0 ) );
		ENSURE( info.inputCount == ( tracker != NULL ? net.inputs : 0 ) );
		nbDestroyTracker( tracker );
		free( net.data );
	}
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

// A network that sees three poses of its motion sees the first as one that sees no other, to the bit, and of each later
// one what that network sees of the pose of its motion; the same wherever on the ground and however turned about up;
// and what it gives out depends on the last of them
static int TrackerPosesTest( void )
{
	enum
	{
		poses = 3,
		row = TRACK_BONES * TRACK_BODY
	};
	TrackNet net, first;
	MakePosesNet( &net, poses );
	MakeTrackNet( &first );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	nbTracker* one = nbCreateTracker( first.data, first.size );
	ENSURE( tracker != NULL && one != NULL );
	ENSURE( net.inputs == first.inputs + ( poses - 1 ) * TRACK_POSE );

	uint32_t seed = 21;
	float bodies[row], motion[poses * row], bodiesMoved[row], motionMoved[poses * row];
	TrackBodies( &seed, bodies );
	TrackMove( bodies, -1.9f, 14.0f, 25.0f, bodiesMoved );
	for ( int k = 0; k < poses; ++k )
	{
		TrackBodies( &seed, motion + k * row );
		TrackMove( motion + k * row, -1.9f, 14.0f, 25.0f, motionMoved + k * row );
	}
	float* previous = malloc( sizeof( float ) * (size_t)net.dofs );
	for ( int k = 0; k < net.dofs; ++k )
	{
		previous[k] = TrackNumber( &seed, 1.0f );
	}
	float* seen = malloc( sizeof( float ) * (size_t)net.inputs );
	float* moved = malloc( sizeof( float ) * (size_t)net.inputs );
	float* alone = malloc( sizeof( float ) * (size_t)first.inputs );
	float* action = malloc( sizeof( float ) * (size_t)net.dofs );
	float* other = malloc( sizeof( float ) * (size_t)net.dofs );
	nbTracker_Act( tracker, bodies, motion, 0.1f, previous, seen, action, NULL );

	nbTracker_Act( one, bodies, motion, 0.1f, previous, alone, NULL, NULL );
	ENSURE( memcmp( seen, alone, sizeof( float ) * (size_t)first.inputs ) == 0 );
	int state = 1 + 15 * TRACK_BONES - 3;
	for ( int k = 1; k < poses; ++k )
	{
		nbTracker_Act( one, bodies, motion + k * row, 0.1f, previous, alone, NULL, NULL );
		const float* later = seen + first.inputs + ( k - 1 ) * TRACK_POSE;
		ENSURE( memcmp( later, alone + state, sizeof( float ) * TRACK_POSE ) == 0 );
	}

	nbTracker_Act( tracker, bodiesMoved, motionMoved, 0.1f, previous, moved, NULL, NULL );
	float apart = 0.0f;
	for ( int i = 0; i < net.inputs; ++i )
	{
		apart = fmaxf( apart, fabsf( seen[i] - moved[i] ) );
	}
	printf( "  turned and moved a network of three poses sees up to %g more or less\n", (double)apart );
	ENSURE( apart < 1.0e-4f );

	// The velocities of the later poses it does not see, their places it does
	motion[2 * row + 9 * TRACK_BODY + 7] += 1.0f;
	nbTracker_Act( tracker, bodies, motion, 0.1f, previous, NULL, other, NULL );
	ENSURE( memcmp( action, other, sizeof( float ) * (size_t)net.dofs ) == 0 );
	motion[2 * row + 9 * TRACK_BODY] += 1.0f;
	nbTracker_Act( tracker, bodies, motion, 0.1f, previous, NULL, other, NULL );
	ENSURE( memcmp( action, other, sizeof( float ) * (size_t)net.dofs ) != 0 );

	free( previous );
	free( seen );
	free( moved );
	free( alone );
	free( action );
	free( other );
	nbDestroyTracker( tracker );
	nbDestroyTracker( one );
	free( net.data );
	free( first.data );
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
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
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
// seconds, in the same bits with one thread and with four, on every platform. Round 249. Since 24 December 2026 the
// swing limits turn their axis in every substep, see SwingLimitThinTest. That changed it from 0x4098caa7.
// Since 26 December 2026 a step has 8 substeps, see nbGetSubStepCount. That changed it from 0x13dc00d9.
#define NB_EXPECTED_TRACK_HASH 0x1963e17au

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

// The network is shown the root over the ground straight under the anchor bone, as the training has it, see
// nbTrackSetGround: a motion that says its ground is 0.3 m lower than the ground the figure stands on, and one 5 m up in
// the air over a ground it says is there, where the figure finds none and keeps what the motion says
static int TrackGroundTest( void )
{
	TrackNet net;
	MakeTrackNet( &net );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	ENSURE( tracker != NULL );
	float found[2];
	for ( int c = 0; c < 2; ++c )
	{
		TrackScene scene;
		CreateTrackScene( &scene, 1, false );
		enum
		{
			frames = 31
		};
		b3WorldTransform stand[TRACK_BONES];
		nbFigure_GetBoneTransforms( scene.figure, stand, TRACK_BONES );
		float rise = c == 0 ? 0.0f : 5.0f;
		for ( int i = 0; i < TRACK_BONES; ++i )
		{
			stand[i].p.y += rise;
		}
		b3WorldTransform* transforms = malloc( sizeof( b3WorldTransform ) * frames * TRACK_BONES );
		b3Vec3* velocities = calloc( frames * TRACK_BONES, sizeof( b3Vec3 ) );
		for ( int k = 0; k < frames; ++k )
		{
			memcpy( transforms + k * TRACK_BONES, stand, sizeof( stand ) );
		}
		float said = c == 0 ? -0.3f : 4.0f;
		nbTrackMotion motion = { transforms, velocities, velocities, frames, 30.0f, said };
		ENSURE( nbFigure_TrackMotion( scene.figure, tracker, &motion ) );
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
		ENSURE( nbFigure_GetState( scene.figure ) == nb_figureTracked );
		found[c] = nbFigureTrackGround( scene.figure );
		DestroyTrackScene( &scene );
		free( transforms );
		free( velocities );
	}
	printf( "  the ground under the anchor bone at %.4f m where the motion says -0.3, kept at %.4f m over none\n",
			found[0], found[1] );
	ENSURE( fabsf( found[0] ) < 1.0e-4f );
	ENSURE( found[1] == 4.0f );
	nbDestroyTracker( tracker );
	free( net.data );
	return 0;
}

// Since 14 December 2026 the bones are measured against the pose the animation caught in the decision after a catch,
// see TrackCatchAimTest: as many catches as far apart, the ghost as close to the pose. That changed it from 0xae376ff2.
// Since 15 December 2026 a body caught leaning more than 75 degrees over is measured against the aim from before the
// catch, see TrackCatchLeanTest: as many catches as far apart, the ghost as close. That changed it from 0xe244f7cf.
// Since 24 December 2026 the swing limits turn their axis in every substep, see SwingLimitThinTest. That changed it
// from 0xa4d1589b. Since 25 December 2026 what the ghost went after the bones before a catch is forgotten with the
// poses from before it, see nbTrackTakeCatch: as many catches as far apart, the ghost as close. That changed it from
// 0x50d3b049.
// Since 26 December 2026 a step has 8 substeps, see nbGetSubStepCount. That changed it from 0xdef6bcae.
// Since 29 December 2026 the legs are the network's alone, see NB_TRACK_REACH_HAND. That changed it from 0x04ec3063.
// Since 31 December 2026 the animation goes on at once after a catch, see nbGhostGoesOnFromCatch: as many catches as
// far apart, the ghost as close. That changed it from 0x88a9fa8b.
#define NB_EXPECTED_TRACK_CATCH_HASH 0x841f03afu

// A bank of one motion of frames at 30 frames a second in the rest pose, both feet down, its root standing for the
// first frames given and then going ahead along +z, faster by 2 m/s every second up to speed, in the format of
// nbCreateMotionBank
static unsigned char* MakeMoveBank( size_t* size, int frames, int standing, float speed )
{
	enum
	{
		width = 3 + 4 + 4 * ( TRACK_BONES - 1 ) + 2
	};
	int head[4] = { 1, TRACK_BONES, 1, 0 };
	int count = frames;
	float rate = 30.0f;
	*size = 8 + sizeof( head ) + sizeof( float ) + sizeof( int ) + 32 + sizeof( float ) * width * frames;
	unsigned char* data = calloc( 1, *size );
	memcpy( data, "NBBANK01", 8 );
	memcpy( data + 8, head, sizeof( head ) );
	memcpy( data + 24, &rate, sizeof( float ) );
	memcpy( data + 28, &count, sizeof( int ) );
	memcpy( data + 32, "Stand_ID", 8 );
	float* rows = (float*)( data + 28 + 36 );
	for ( int i = 0; i < frames; ++i )
	{
		float* row = rows + (size_t)i * width;
		row[1] = 0.98f;
		float t = (float)( i > standing ? i - standing : 0 ) / rate, rise = speed / 2.0f;
		row[2] = t < rise ? t * t : speed * t - speed * rise / 2.0f;
		row[6] = 1.0f;
		for ( int b = 1; b < TRACK_BONES; ++b )
		{
			row[7 + 4 * ( b - 1 ) + 3] = 1.0f;
		}
		row[width - 2] = 1.0f;
		row[width - 1] = 1.0f;
	}
	return data;
}

// A bank of one motion of two seconds that stands in the rest pose
static unsigned char* MakeStandBank( size_t* size )
{
	return MakeMoveBank( size, 60, 0, 0.0f );
}

// A figure that stands after a bank follows its animation with the made-up network and takes a hit of 80 N s on its
// chest. Where a bone got more than half a meter from where the network sent it, the animation catches the body, see
// NB_MATCH_CATCH_GAP in figure_match.c: right after, its pose is that of the bones, no catch comes sooner than 0.1 s
// after another, and none before a bone was that far. Returns a hash of where the bones are, 0 if something is off.
static uint32_t RunTrackCatchScenario( int threadCount, int* catchCount, int* closest, float* shape )
{
	TrackNet net;
	MakeTrackNet( &net );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	size_t size;
	unsigned char* data = MakeStandBank( &size );
	nbMotionBank* bank = nbCreateMotionBank( data, size );
	free( data );
	TrackScene scene;
	CreateTrackScene( &scene, threadCount, true );
	nbFigure_SetMotionBank( scene.figure, bank );
	nbSteer stand = { b3Vec3_zero, 0.4f, true, false };
	for ( int step = 0; step < 6; ++step )
	{
		nbFigure_Steer( scene.figure, &stand );
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
	}

	uint32_t hash = 2166136261u;
	bool fine = tracker != NULL && bank != NULL && nbFigure_TrackAnimation( scene.figure, tracker );
	int catches = 0, last = -1000;
	*closest = 1000;
	*shape = 0.0f;
	for ( int step = 0; fine && step < 240 && nbFigure_GetState( scene.figure ) == nb_figureTracked; ++step )
	{
		nbFigure_Steer( scene.figure, &stand );
		if ( step == 20 )
		{
			b3Body_ApplyLinearImpulseToCenter( nbFigure_GetBody( scene.figure, nb_humanoidChest ),
											   ( b3Vec3 ){ 80.0f, 0.0f, 0.0f }, true );
		}
		float before = nbFigure_GetTrackError( scene.figure );
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
		b3WorldTransform bones[TRACK_BONES];
		nbFigure_GetBoneTransforms( scene.figure, bones, TRACK_BONES );
		hash = TrackHash( hash, bones, sizeof( bones ) );
		nbFigureInfo info = nbFigure_GetInfo( scene.figure );
		if ( info.matchCatches > catches )
		{
			fine = fine && info.matchCatches == catches + 1 && before > 0.5f;
			catches = info.matchCatches;
			*closest = step - last < *closest ? step - last : *closest;
			last = step;
			// The pose of the ghost about its root, that of the bones about theirs
			b3WorldTransform ghost[TRACK_BONES];
			nbFigure_GetTargetTransforms( scene.figure, ghost, TRACK_BONES );
			for ( int i = 1; i < TRACK_BONES; ++i )
			{
				b3Vec3 off = b3Sub( b3SubPos( ghost[i].p, ghost[0].p ), b3SubPos( bones[i].p, bones[0].p ) );
				*shape = fmaxf( *shape, b3Length( off ) );
			}
		}
	}
	*catchCount = catches;

	DestroyTrackScene( &scene );
	nbDestroyTracker( tracker );
	nbDestroyMotionBank( bank );
	free( net.data );
	return fine ? hash : 0u;
}

static int TrackCatchTest( void )
{
	int catches, again, four, closest, closestAgain, closestFour;
	float shape, shapeAgain, shapeFour;
	uint32_t one = RunTrackCatchScenario( 1, &catches, &closest, &shape );
	uint32_t second = RunTrackCatchScenario( 1, &again, &closestAgain, &shapeAgain );
	uint32_t threads = RunTrackCatchScenario( 4, &four, &closestFour, &shapeFour );
	printf( "  track catch hash: 0x%08x, %d catches, at least %d steps apart, the ghost within %.3f m of the pose\n", one,
			catches, closest, (double)shape );
	ENSURE( one != 0u );
	ENSURE( catches >= 1 );
	ENSURE( closest >= 6 );
	ENSURE( shape < 0.1f );
	ENSURE( one == second && catches == again && shape == shapeAgain );
	ENSURE( one == threads && catches == four && shape == shapeFour );
	ENSURE( one == NB_EXPECTED_TRACK_CATCH_HASH );
	return 0;
}

// Since 15 December 2026 a figure that falls out of the network gets the armature of its joints back and its bones may
// sleep, see TrackLeaveTest. That changed it from 0xb7a6c542. Since 24 December 2026 the swing limits turn their axis
// in every substep, see SwingLimitThinTest. That changed it from 0x229c30dc.
// Since 26 December 2026 a step has 8 substeps, see nbGetSubStepCount. That changed it from 0x47522284.
// Since 29 December 2026 the legs are the network's alone, see NB_TRACK_REACH_HAND. That changed it from 0x0f150571.
#define NB_EXPECTED_TRACK_STOP_HASH 0x102c87d6u

// The largest step of a bone between two sets of transforms, in meters
static float TrackMost( const b3WorldTransform* a, const b3WorldTransform* b )
{
	float most = 0.0f;
	for ( int i = 0; i < TRACK_BONES; ++i )
	{
		most = fmaxf( most, b3Length( b3SubPos( a[i].p, b[i].p ) ) );
	}
	return most;
}

// A figure that stands after a bank follows its animation with the made-up network and is asked at every update to go
// back to it, see nbFigure_StopTracking, F103 E4: in vain while it was not yet calm for half a second, then it goes at
// the next update, its bones kinematic, without a jump: across the step of the switch and the two after, no bone moves
// farther than *jump from where it went the step before. The network takes it again, and a knockdown between the ask
// and the update keeps it from going back. Returns a hash of where the bones are at every step, 0 if something is off.
static uint32_t RunTrackStopScenario( int threadCount, int* askedFor, float* jump )
{
	// A network that corrects nothing, as RunTrackResidualScenario has it: the springs hold the pose of the animation
	TrackNet net;
	MakeTrackNet( &net );
	int version = 2;
	memcpy( net.data + 8, &version, sizeof( int ) );
	memset( (float*)net.weights[1], 0, sizeof( float ) * TRACK_HIDDEN * (size_t)net.dofs );
	memset( (float*)net.biases[1], 0, sizeof( float ) * (size_t)net.dofs );
	float* offsets = (float*)( net.data + 8 + 6 * sizeof( int ) + 3 * sizeof( int ) ) + 3 + 2 * net.inputs;
	memset( offsets, 0, sizeof( float ) * (size_t)net.dofs );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	size_t size;
	unsigned char* data = MakeStandBank( &size );
	nbMotionBank* bank = nbCreateMotionBank( data, size );
	free( data );
	TrackScene scene;
	CreateTrackScene( &scene, threadCount, true );
	nbFigure_SetMotionBank( scene.figure, bank );
	nbSteer stand = { b3Vec3_zero, 0.4f, true, false };
	for ( int step = 0; step < 6; ++step )
	{
		nbFigure_Steer( scene.figure, &stand );
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
	}

	// Animated it does not follow a network to go back from
	uint32_t hash = 2166136261u;
	bool fine = tracker != NULL && bank != NULL && nbFigure_StopTracking( scene.figure ) == false &&
				nbFigure_TrackAnimation( scene.figure, tracker );
	b3WorldTransform earlier[TRACK_BONES], last[TRACK_BONES], now[TRACK_BONES];
	nbFigure_GetBoneTransforms( scene.figure, last, TRACK_BONES );
	memcpy( earlier, last, sizeof( last ) );
	int asked = -1, stopped = -1, round = 0;
	*jump = 0.0f;
	for ( int step = 0; fine && step < 600 && round < 2; ++step )
	{
		nbFigure_Steer( scene.figure, &stand );
		int state = nbFigure_GetState( scene.figure );
		if ( state == nb_figureTracked && nbFigure_StopTracking( scene.figure ) )
		{
			// It goes at the next update, not now
			fine = fine && nbFigure_GetState( scene.figure ) == nb_figureTracked;
			asked = round == 0 ? step : asked;
			stopped = step;
			if ( round == 1 )
			{
				nbFigure_Knockdown( scene.figure );
				fine = fine && nbFigure_GetState( scene.figure ) == nb_figureRagdoll;
			}
		}
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
		nbFigure_GetBoneTransforms( scene.figure, now, TRACK_BONES );
		hash = TrackHash( hash, now, sizeof( now ) );
		if ( stopped == step && round == 0 )
		{
			fine = fine && nbFigure_GetState( scene.figure ) == nb_figureAnimated;
			for ( int i = 0; i < TRACK_BONES; ++i )
			{
				fine = fine && b3Body_GetType( nbFigure_GetBody( scene.figure, i ) ) == b3_kinematicBody;
			}
		}
		if ( stopped >= 0 && step - stopped <= 2 && round == 0 )
		{
			// where it went had it gone on as the step before
			b3WorldTransform ahead[TRACK_BONES];
			for ( int i = 0; i < TRACK_BONES; ++i )
			{
				ahead[i] = last[i];
				ahead[i].p = b3OffsetPos( last[i].p, b3SubPos( last[i].p, earlier[i].p ) );
			}
			*jump = fmaxf( *jump, TrackMost( now, ahead ) );
		}
		if ( stopped >= 0 && step - stopped == 30 && round == 0 )
		{
			// Half a second animated, the network takes it again
			fine = fine && nbFigure_GetState( scene.figure ) == nb_figureAnimated &&
				   nbFigure_TrackAnimation( scene.figure, tracker ) &&
				   nbFigure_GetState( scene.figure ) == nb_figureTracked;
			round = 1;
			stopped = -1;
		}
		if ( stopped == step && round == 1 )
		{
			fine = fine && nbFigure_GetState( scene.figure ) == nb_figureRagdoll;
			round = 2;
		}
		memcpy( earlier, last, sizeof( last ) );
		memcpy( last, now, sizeof( now ) );
	}
	*askedFor = asked;
	fine = fine && round == 2;

	DestroyTrackScene( &scene );
	nbDestroyTracker( tracker );
	nbDestroyMotionBank( bank );
	free( net.data );
	return fine ? hash : 0u;
}

static int TrackStopTest( void )
{
	int asked, askedAgain, askedFour;
	float jump, jumpAgain, jumpFour;
	uint32_t one = RunTrackStopScenario( 1, &asked, &jump );
	uint32_t again = RunTrackStopScenario( 1, &askedAgain, &jumpAgain );
	uint32_t four = RunTrackStopScenario( 4, &askedFour, &jumpFour );
	printf( "  track stop hash: 0x%08x, back to its animation after %d steps, bones at most %.4f m off their way\n", one,
			asked, (double)jump );
	ENSURE( one != 0u );
	// calm for half a second at 30 decisions a second: not before the sixteenth decision
	ENSURE( asked >= 28 );
	ENSURE( jump < 0.01f );
	ENSURE( one == again && asked == askedAgain && jump == jumpAgain );
	ENSURE( one == four && asked == askedFour && jump == jumpFour );
	ENSURE( one == NB_EXPECTED_TRACK_STOP_HASH );
	return 0;
}

// A steered figure tracks its own animation with the made-up network as it is steered to walk ahead after a bank of a
// motion that goes ahead at 2 m/s, see nbFigure_TrackAnimation, until the network lost the body and the figure fell,
// holding the full strength of its fall for its first second; it gets up animated, and follows its animation again.
// Without a bank it is not taken: it would walk after the gait of the library, whose feet the old foot system places,
// and the network follows animations only. With unbank the game takes its bank away as the network takes it, which
// it keeps. The network sees so many poses of its animation. Returns a hash of where its bones are at every decision, 0
// if something is off.
static uint32_t RunTrackAnimationScenario( int threadCount, bool unbank, bool plain, int poses )
{
	TrackNet net;
	MakePosesNet( &net, poses );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	size_t size;
	unsigned char* data = MakeMoveBank( &size, 120, 0, 2.0f );
	nbMotionBank* bank = nbCreateMotionBank( data, size );
	free( data );
	TrackScene scene;
	CreateTrackScene( &scene, threadCount, true );
	bool refused = nbFigure_TrackAnimation( scene.figure, tracker ) == false;
	nbFigure_SetMotionBank( scene.figure, bank );
	if ( plain )
	{
		nbFigure_SetTrackCorrections( scene.figure, false, false );
	}

	// a step animated first, so that its animation is a step ahead of its bones
	nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
	b3Vec3 ahead = { sinf( 0.4f ), 0.0f, cosf( 0.4f ) };
	nbSteer walk = { b3MulSV( 2.0f, ahead ), 0.4f, true, false };
	nbSteer stand = { b3Vec3_zero, 0.4f, true, false };
	nbFigure_Steer( scene.figure, &walk );
	b3Pos start = nbFigure_GetFrame( scene.figure ).p;

	uint32_t hash = 2166136261u;
	bool fine = tracker != NULL && bank != NULL && refused && nbFigure_TrackAnimation( scene.figure, NULL ) == false &&
				nbFigure_GetState( scene.figure ) == nb_figureAnimated && nbFigure_TrackAnimation( scene.figure, tracker ) &&
				nbFigure_GetState( scene.figure ) == nb_figureTracked;
	if ( unbank )
	{
		nbFigure_SetMotionBank( scene.figure, NULL );
	}
	// only a figure that stands animated tracks its animation
	fine = fine && nbFigure_TrackAnimation( scene.figure, tracker ) == false;
	b3Pos ghost = start;
	int fell = -1, stood = -1, strong = 0, weak = 0;
	float fallStrength = nbDefaultFigureDef().motors.fallStrength;
	for ( int step = 0; fine && step < 600 && stood < 0; ++step )
	{
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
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
		else if ( state == nb_figureRagdoll )
		{
			// for its first second the full strength of its fall, however slowly it moves
			nbFigureInfo info = nbFigure_GetInfo( scene.figure );
			if ( info.stateTime > 0.1f && info.stateTime < 0.9f )
			{
				strong += info.strength == fallStrength ? 1 : 0;
				weak += info.strength == fallStrength ? 0 : 1;
			}
		}
		else if ( state == nb_figureAnimated )
		{
			// up again it follows its animation again
			stood = step;
			fine = nbFigure_TrackAnimation( scene.figure, tracker ) && nbFigure_GetState( scene.figure ) == nb_figureTracked;
		}
	}
	if ( getenv( "NB_TEST_DEBUG" ) != NULL )
	{
		printf( "  track animation: fell at %d, stood at %d, %d strong, %d weak, ghost %.3f m ahead\n", fell, stood, strong,
				weak, (double)b3Dot( b3SubPos( ghost, start ), ahead ) );
	}
	fine = fine && fell > 11 && stood > fell && strong > 30 && weak == 0;

	DestroyTrackScene( &scene );
	nbDestroyTracker( tracker );
	nbDestroyMotionBank( bank );
	free( net.data );
	return fine ? hash : 0u;
}

// A figure the network drives after a bank that stands takes a hit on its bones where it hits, over the next step, see
// nbPressHit: one below the knockdown impulse moves its chest not before the step and pushes it over it, and one above
// it does not make it fall at once, the network has its chance to catch it
static int TrackHitTest( void )
{
	TrackNet net;
	MakeTrackNet( &net );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	size_t size;
	unsigned char* data = MakeStandBank( &size );
	nbMotionBank* bank = nbCreateMotionBank( data, size );
	free( data );
	TrackScene scene;
	CreateTrackScene( &scene, 1, true );
	nbFigure_SetMotionBank( scene.figure, bank );
	nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
	nbSteer stand = { b3Vec3_zero, 0.4f, true, false };
	nbFigure_Steer( scene.figure, &stand );
	bool fine = tracker != NULL && nbFigure_TrackAnimation( scene.figure, tracker );
	for ( int step = 0; fine && step < 6; ++step )
	{
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
	}
	fine = fine && nbFigure_GetState( scene.figure ) == nb_figureTracked;

	b3BodyId chest = nbFigure_GetBody( scene.figure, nb_humanoidChest );
	float before = b3Body_GetLinearVelocity( chest ).x;
	nbHitDef soft = { 1, nb_humanoidChest, { 20.0f, 0.0f, 0.0f }, b3Body_GetWorldCenter( chest ) };
	fine = fine && nbFigure_ApplyHit( scene.figure, &soft );
	float early = b3Body_GetLinearVelocity( chest ).x - before;
	nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
	float pushed = b3Body_GetLinearVelocity( chest ).x - before;
	fine = fine && nbFigure_GetState( scene.figure ) == nb_figureTracked;

	nbHitDef hard = { 2, nb_humanoidChest, { 60.0f, 0.0f, 0.0f }, b3Body_GetWorldCenter( chest ) };
	fine = fine && nbFigure_ApplyHit( scene.figure, &hard );
	bool stayed = nbFigure_GetState( scene.figure ) == nb_figureTracked;
	printf( "  a hit of 20 N s pushed the chest by %.2f m/s over the next step, %.2f before it, after one of 60 N s it "
			"still tracks: %d\n",
			(double)pushed, (double)early, stayed ? 1 : 0 );

	DestroyTrackScene( &scene );
	nbDestroyTracker( tracker );
	nbDestroyMotionBank( bank );
	free( net.data );
	ENSURE( fine && stayed );
	ENSURE( pushed > 0.2f && early == 0.0f );
	return 0;
}

// A figure that stands after a bank and follows its animation with a network that corrects nothing, as the scenario of
// TrackStopTest has it, so that it gets calm
typedef struct HitStepRun
{
	TrackNet net;
	nbTracker* tracker;
	nbMotionBank* bank;
	TrackScene scene;
} HitStepRun;

static bool StartHitStepRun( HitStepRun* run )
{
	MakeTrackNet( &run->net );
	int version = 2;
	memcpy( run->net.data + 8, &version, sizeof( int ) );
	memset( (float*)run->net.weights[1], 0, sizeof( float ) * TRACK_HIDDEN * (size_t)run->net.dofs );
	memset( (float*)run->net.biases[1], 0, sizeof( float ) * (size_t)run->net.dofs );
	float* offsets = (float*)( run->net.data + 8 + 6 * sizeof( int ) + 3 * sizeof( int ) ) + 3 + 2 * run->net.inputs;
	memset( offsets, 0, sizeof( float ) * (size_t)run->net.dofs );
	run->tracker = nbCreateTracker( run->net.data, run->net.size );
	size_t size;
	unsigned char* data = MakeStandBank( &size );
	run->bank = nbCreateMotionBank( data, size );
	free( data );
	CreateTrackScene( &run->scene, 1, true );
	nbFigure_SetMotionBank( run->scene.figure, run->bank );
	nbSteer stand = { b3Vec3_zero, 0.4f, true, false };
	for ( int step = 0; step < 6; ++step )
	{
		nbFigure_Steer( run->scene.figure, &stand );
		nbWorld_Step( run->scene.world, 1.0f / 60.0f, 8 );
	}
	return run->tracker != NULL && run->bank != NULL && nbFigure_TrackAnimation( run->scene.figure, run->tracker );
}

static void EndHitStepRun( HitStepRun* run )
{
	DestroyTrackScene( &run->scene );
	nbDestroyTracker( run->tracker );
	nbDestroyMotionBank( run->bank );
	free( run->net.data );
}

// A step of the world: 0 with nbWorld_Step, 1 with nbWorld_LayHits, b3World_Step and nbWorld_Update as a program that
// steps the Box3D world itself, 2 the same without nbWorld_LayHits
static void StepHitStepRun( HitStepRun* run, int way )
{
	nbSteer stand = { b3Vec3_zero, 0.4f, true, false };
	nbFigure_Steer( run->scene.figure, &stand );
	if ( way == 0 )
	{
		nbWorld_Step( run->scene.world, 1.0f / 60.0f, 8 );
		return;
	}
	if ( way == 1 )
	{
		nbWorld_LayHits( run->scene.world, 1.0f / 60.0f );
	}
	b3World_Step( run->scene.physicsWorld, 1.0f / 60.0f, 8 );
	nbWorld_Update( run->scene.world, 1.0f / 60.0f );
}

// A hit of 30 N s on the chest, 8 cm off its center, on a figure that follows its animation: kind 0 none, 1 the hit, 2
// the hit and then nbFigure_DropHits. Stepped the given way, see StepHitStepRun. Returns a hash of where the bones are
// at every step, 0 if something is off.
static uint32_t RunHitStepScenario( int way, int kind )
{
	HitStepRun run;
	bool fine = StartHitStepRun( &run );
	uint32_t hash = 2166136261u;
	b3WorldTransform now[TRACK_BONES];
	for ( int step = 0; fine && step < 40; ++step )
	{
		if ( step == 10 && kind > 0 )
		{
			b3BodyId chest = nbFigure_GetBody( run.scene.figure, nb_humanoidChest );
			nbHitDef hit = { 1, nb_humanoidChest, { 30.0f, 0.0f, 0.0f },
							 b3Body_GetWorldPoint( chest, ( b3Vec3 ){ 0.0f, 0.08f, 0.0f } ) };
			fine = nbFigure_ApplyHit( run.scene.figure, &hit );
			if ( kind == 2 )
			{
				nbFigure_DropHits( run.scene.figure );
			}
		}
		StepHitStepRun( &run, way );
		fine = fine && nbFigure_GetState( run.scene.figure ) == nb_figureTracked;
		nbFigure_GetBoneTransforms( run.scene.figure, now, TRACK_BONES );
		hash = TrackHash( hash, now, sizeof( now ) );
	}
	EndHitStepRun( &run );
	return fine ? hash : 0u;
}

// A program that steps the Box3D world itself and calls nbWorld_LayHits right before every step ends to the bit where
// nbWorld_Step ends after a hit on a figure a network drives; without it the hit waits, the figure steps as without it.
// nbFigure_DropHits drops a hit pressed on a figure: it steps to the bit as without it. A figure with a hit pressed on
// it does not go back to its animation: nbFigure_StopTracking refuses where it went just so without the hit, and where
// it was asked to before the hit, it follows its network on through the update.
static int TrackHitStepTest( void )
{
	uint32_t stepped = RunHitStepScenario( 0, 1 );
	uint32_t laid = RunHitStepScenario( 1, 1 );
	uint32_t waited = RunHitStepScenario( 2, 1 );
	uint32_t none = RunHitStepScenario( 0, 0 );
	uint32_t dropped = RunHitStepScenario( 0, 2 );

	// The step at which the calm figure goes back to its animation as asked at every step
	HitStepRun ask;
	bool fine = StartHitStepRun( &ask );
	int calm = -1;
	for ( int step = 0; fine && step < 600 && calm < 0; ++step )
	{
		if ( nbFigure_StopTracking( ask.scene.figure ) )
		{
			calm = step;
		}
		StepHitStepRun( &ask, 0 );
	}
	EndHitStepRun( &ask );

	// The same with a hit of 1 N s pressed at that step, before the ask and after it, and plain without either
	HitStepRun before, after, plain;
	bool refused = false, stayed = false, tookIt = false;
	fine = fine && calm > 0 && StartHitStepRun( &before ) && StartHitStepRun( &after ) && StartHitStepRun( &plain );
	for ( int step = 0; fine && step < calm; ++step )
	{
		StepHitStepRun( &before, 0 );
		StepHitStepRun( &after, 0 );
		StepHitStepRun( &plain, 0 );
	}
	if ( fine )
	{
		b3BodyId chest = nbFigure_GetBody( before.scene.figure, nb_humanoidChest );
		nbFigure_PressHit( before.scene.figure, nb_humanoidChest, ( b3Vec3 ){ 1.0f, 0.0f, 0.0f },
						   b3Body_GetWorldCenter( chest ) );
		refused = nbFigure_StopTracking( before.scene.figure ) == false;

		chest = nbFigure_GetBody( after.scene.figure, nb_humanoidChest );
		bool asked = nbFigure_StopTracking( after.scene.figure );
		nbFigure_PressHit( after.scene.figure, nb_humanoidChest, ( b3Vec3 ){ 1.0f, 0.0f, 0.0f },
						   b3Body_GetWorldCenter( chest ) );
		// stepped without laying the hit on, so that it is still pressed in the update, then laying it on
		StepHitStepRun( &after, 2 );
		stayed = asked && nbFigure_GetState( after.scene.figure ) == nb_figureTracked;
		StepHitStepRun( &after, 1 );
		StepHitStepRun( &plain, 2 );
		StepHitStepRun( &plain, 1 );
		b3BodyId plainChest = nbFigure_GetBody( plain.scene.figure, nb_humanoidChest );
		tookIt = nbFigure_GetState( after.scene.figure ) == nb_figureTracked &&
				 b3Body_GetLinearVelocity( chest ).x - b3Body_GetLinearVelocity( plainChest ).x > 0.005f;
		EndHitStepRun( &before );
		EndHitStepRun( &after );
		EndHitStepRun( &plain );
	}
	printf( "  hits stepped by nbWorld_Step 0x%08x, with nbWorld_LayHits 0x%08x, without 0x%08x, none 0x%08x, dropped "
			"0x%08x; calm at step %d, with a hit pressed the ask refused: %d, asked before it stays: %d, takes it: %d\n",
			stepped, laid, waited, none, dropped, calm, refused ? 1 : 0, stayed ? 1 : 0, tookIt ? 1 : 0 );
	ENSURE( stepped != 0u && laid != 0u && waited != 0u && none != 0u && dropped != 0u );
	ENSURE( stepped == laid && stepped != none );
	ENSURE( waited == none && dropped == none );
	ENSURE( fine && calm > 0 && refused && stayed && tookIt );
	return 0;
}

// The bones of the arms do not make a figure that follows its animation fall, see NB_TRACK_LOST: a hand or a forearm
// held a meter to the side for four steps leaves it tracking, past the 0.75 m at which any other bone makes it fall at
// once, and a shin or the head held there makes it fall
static int TrackLostArmsTest( void )
{
	int bones[5] = { nb_humanoidHandRight, nb_humanoidHandLeft, nb_humanoidForearmRight, nb_humanoidShinLeft,
					 nb_humanoidHead };
	TrackNet net;
	MakeTrackNet( &net );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	size_t size;
	unsigned char* data = MakeStandBank( &size );
	nbMotionBank* bank = nbCreateMotionBank( data, size );
	free( data );
	for ( int k = 0; k < 5; ++k )
	{
		TrackScene scene;
		CreateTrackScene( &scene, 1, true );
		nbFigure_SetMotionBank( scene.figure, bank );
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
		nbSteer stand = { b3Vec3_zero, 0.4f, true, false };
		nbFigure_Steer( scene.figure, &stand );
		ENSURE( tracker != NULL && nbFigure_TrackAnimation( scene.figure, tracker ) );
		for ( int step = 0; step < 30; ++step )
		{
			nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
		}
		ENSURE( nbFigure_GetState( scene.figure ) == nb_figureTracked );
		b3BodyId body = nbFigure_GetBody( scene.figure, bones[k] );
		b3Pos away = b3OffsetPos( b3Body_GetPosition( body ), ( b3Vec3 ){ 1.0f, 0.0f, 0.0f } );
		float farthest = 0.0f;
		int tracked = 0;
		for ( int step = 0; step < 4; ++step )
		{
			b3Body_SetTransform( body, away, b3Body_GetRotation( body ) );
			b3Body_SetLinearVelocity( body, b3Vec3_zero );
			nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
			farthest = b3MaxFloat( farthest, nbFigure_GetTrackError( scene.figure ) );
			tracked += nbFigure_GetState( scene.figure ) == nb_figureTracked ? 1 : 0;
		}
		printf( "  bone %d held a meter off: the farthest bone up to %.2f m, tracking in %d of 4 steps\n", bones[k],
				(double)farthest, tracked );
		DestroyTrackScene( &scene );
		if ( k < 3 )
		{
			ENSURE( tracked == 4 && farthest > 0.75f );
		}
		else
		{
			ENSURE( tracked < 4 );
		}
	}
	nbDestroyTracker( tracker );
	nbDestroyMotionBank( bank );
	free( net.data );
	return 0;
}

// After the animation catches a figure that follows it, see NB_MATCH_CATCH_GAP, the bones are measured against the pose
// it caught in the next decision, not against where the network sent them before: a leg swung about the hip until the
// foot is half a meter off makes the animation catch the body, and swung on until the foot is past the 0.75 m of
// NB_TRACK_FAR from where it stood leaves the figure tracking, the foot near the pose that was caught. Measured against
// the old aim it fell in that decision.
static int TrackCatchAimTest( void )
{
	TrackNet net;
	MakeTrackNet( &net );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	size_t size;
	unsigned char* data = MakeStandBank( &size );
	nbMotionBank* bank = nbCreateMotionBank( data, size );
	free( data );
	TrackScene scene;
	CreateTrackScene( &scene, 1, true );
	nbFigure_SetMotionBank( scene.figure, bank );
	nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
	nbSteer stand = { b3Vec3_zero, 0.4f, true, false };
	nbFigure_Steer( scene.figure, &stand );
	ENSURE( tracker != NULL && nbFigure_TrackAnimation( scene.figure, tracker ) );
	for ( int step = 0; step < 30; ++step )
	{
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
	}
	ENSURE( nbFigure_GetState( scene.figure ) == nb_figureTracked );
	int leg[3] = { nb_humanoidThighRight, nb_humanoidShinRight, nb_humanoidFootRight };
	b3WorldTransform start[3];
	for ( int i = 0; i < 3; ++i )
	{
		start[i] = b3Body_GetTransform( nbFigure_GetBody( scene.figure, leg[i] ) );
	}
	b3Pos hip = start[0].p;
	int catchesBefore = nbFigure_GetInfo( scene.figure ).matchCatches;
	int caughtAt = -1, trackedAfter = 0;
	float footOff = 0.0f, errorAfter = 0.0f;
	for ( int step = 0; step < 16; ++step )
	{
		// About 40 degrees, the foot about 0.55 m from where it stood, and 60 degrees once caught, about 0.8 m
		float angle = caughtAt >= 0 ? 1.05f : 0.7f;
		b3Quat turn = b3MakeQuatFromAxisAngle( ( b3Vec3 ){ 1.0f, 0.0f, 0.0f }, angle );
		for ( int i = 0; i < 3; ++i )
		{
			b3BodyId body = nbFigure_GetBody( scene.figure, leg[i] );
			b3Pos at = b3OffsetPos( hip, b3RotateVector( turn, b3SubPos( start[i].p, hip ) ) );
			b3Body_SetTransform( body, at, b3MulQuat( turn, start[i].q ) );
			b3Body_SetLinearVelocity( body, b3Vec3_zero );
			b3Body_SetAngularVelocity( body, b3Vec3_zero );
		}
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
		bool tracked = nbFigure_GetState( scene.figure ) == nb_figureTracked;
		if ( caughtAt >= 0 && step - caughtAt <= 6 )
		{
			trackedAfter += tracked ? 1 : 0;
			footOff = b3MaxFloat( footOff, b3Length( b3SubPos( b3Body_GetPosition( nbFigure_GetBody( scene.figure, leg[2] ) ),
															   start[2].p ) ) );
			errorAfter = b3MaxFloat( errorAfter, nbFigure_GetTrackError( scene.figure ) );
		}
		if ( caughtAt < 0 && tracked && nbFigure_GetInfo( scene.figure ).matchCatches > catchesBefore )
		{
			caughtAt = step;
		}
		if ( tracked == false )
		{
			break;
		}
	}
	printf( "  a leg swung aside was caught in step %d; in the 6 steps after, the foot up to %.2f m from where it stood, the "
			"farthest bone up to %.2f m off, tracking in %d of 6\n",
			caughtAt, (double)footOff, (double)errorAfter, trackedAfter );
	DestroyTrackScene( &scene );
	nbDestroyTracker( tracker );
	nbDestroyMotionBank( bank );
	free( net.data );
	ENSURE( caughtAt >= 0 && footOff > 0.75f && trackedAfter == 6 );
	return 0;
}

// An arm alone far from where the network sent it does not make the animation catch the body, see nbTrackStraying: the
// right arm swung about the shoulder until the hand is more than half a meter off, and held there, leaves the figure
// tracking and its animation where it was, though the farthest bone is past NB_TRACK_LOST. Until 17 December 2026 the
// animation caught it twice in that half second.
static int TrackCatchArmTest( void )
{
	TrackNet net;
	MakeTrackNet( &net );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	size_t size;
	unsigned char* data = MakeStandBank( &size );
	nbMotionBank* bank = nbCreateMotionBank( data, size );
	free( data );
	TrackScene scene;
	CreateTrackScene( &scene, 1, true );
	nbFigure_SetMotionBank( scene.figure, bank );
	nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
	nbSteer stand = { b3Vec3_zero, 0.4f, true, false };
	nbFigure_Steer( scene.figure, &stand );
	ENSURE( tracker != NULL && nbFigure_TrackAnimation( scene.figure, tracker ) );
	for ( int step = 0; step < 30; ++step )
	{
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
	}
	ENSURE( nbFigure_GetState( scene.figure ) == nb_figureTracked );
	int arm[3] = { nb_humanoidUpperArmRight, nb_humanoidForearmRight, nb_humanoidHandRight };
	b3WorldTransform start[3];
	for ( int i = 0; i < 3; ++i )
	{
		start[i] = b3Body_GetTransform( nbFigure_GetBody( scene.figure, arm[i] ) );
	}
	b3Pos shoulder = start[0].p;
	int catchesBefore = nbFigure_GetInfo( scene.figure ).matchCatches;
	int tracked = 0;
	float handOff = 0.0f, errorMost = 0.0f;
	// About 100 degrees about the axis ahead of the world
	b3Quat turn = b3MakeQuatFromAxisAngle( ( b3Vec3 ){ 1.0f, 0.0f, 0.0f }, 1.75f );
	for ( int step = 0; step < 30; ++step )
	{
		for ( int i = 0; i < 3; ++i )
		{
			b3BodyId body = nbFigure_GetBody( scene.figure, arm[i] );
			b3Pos at = b3OffsetPos( shoulder, b3RotateVector( turn, b3SubPos( start[i].p, shoulder ) ) );
			b3Body_SetTransform( body, at, b3MulQuat( turn, start[i].q ) );
			b3Body_SetLinearVelocity( body, b3Vec3_zero );
			b3Body_SetAngularVelocity( body, b3Vec3_zero );
		}
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
		tracked += nbFigure_GetState( scene.figure ) == nb_figureTracked ? 1 : 0;
		handOff = b3MaxFloat( handOff, b3Length( b3SubPos( b3Body_GetPosition( nbFigure_GetBody( scene.figure, arm[2] ) ),
														   start[2].p ) ) );
		errorMost = b3MaxFloat( errorMost, nbFigure_GetTrackError( scene.figure ) );
	}
	int catches = nbFigure_GetInfo( scene.figure ).matchCatches - catchesBefore;
	printf( "  the right arm swung away and held for 0.5 s: the hand up to %.2f m from where it was, the farthest bone up "
			"to %.2f m off, caught %d times, tracking in %d of 30 steps\n",
			(double)handOff, (double)errorMost, catches, tracked );
	DestroyTrackScene( &scene );
	nbDestroyTracker( tracker );
	nbDestroyMotionBank( bank );
	free( net.data );
	ENSURE( handOff > 0.5f && errorMost > 0.5f && catches == 0 && tracked == 30 );
	return 0;
}

// How far a bone of a figure may be turned from its animation against the root in TrackResidualTest, in radians
#define RESIDUAL_STANDS 0.02f

// The made-up network of MakeTrackNet drives a steered figure toward its animation as it is steered to walk until it
// falls, and it gets up, in the same bits with one thread and with four, on every platform. Round 251. Round 252: the
// trunk of the animation turns by what each joint has room for, see nbTurnTrunk. December 2026: hands and feet turn
// toward the animation behind the network, and the figure falls only after a bone stays past half a meter. Since
// training 6 for 0.3 s instead of 0.2, which changed the hash from 0x1b0d3c92. Since F103 E3 the figure holds the full
// strength of its fall for its first second, which changed it from 0xfbcd2aca. On 14 December 2026 after a bank of a
// motion that goes ahead at 2 m/s, as the network takes no steered figure without a bank any more: that one walked
// after the gait of the library, whose feet the old foot system places. That changed it from 0xbbaafe48. Since the same
// day the bones are measured against the pose the animation caught in the decision after a catch, see
// TrackCatchAimTest: the figure falls in the same step after three catches, but right after its first catch the
// farthest bone measures 0.24 instead of 0.56 m, which the ghost goes after, see nbTrackPullWeight. That changed it
// from 0xb03fcac9. Since 15 December 2026 a figure that falls out of the network gets the armature of its joints back,
// see TrackLeaveTest. That changed it from 0x5086a2c9. Since 24 December 2026 the swing limits turn their axis in every
// substep, see SwingLimitThinTest. That changed it from 0x78b650fb. Since 25 December 2026 what the ghost went after
// the bones before a catch is forgotten with the poses from before it, see nbTrackTakeCatch. That changed it from
// 0x36fc0f6e.
// Since 26 December 2026 a step has 8 substeps, see nbGetSubStepCount. That changed it from 0x7e9439a1.
// Since 29 December 2026 the legs are the network's alone, see NB_TRACK_REACH_HAND. That changed it from 0x4f4746cb.
// Since 31 December 2026 the animation goes on at once after a catch, see nbGhostGoesOnFromCatch. That changed it
// from 0x73fc3753.
#define NB_EXPECTED_TRACK_ANIMATION_HASH 0x1f60f82eu

// A figure that follows its animation falls where a bone stays past half a meter for 0.3 s, at once where a bone goes
// past 0.75 m or its anchor bone past half a meter, and the time starts again where the bone comes back. The bones of
// the arms do not count, see TrackLostArmsTest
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

// The turn that brings a hand closer: none without an error, across the lever and the error, padded where the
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

// The target of the joint between a bone and its parent as Box3D has it, that of a hinge as a turn about z
static b3Quat TrackTargetOf( nbFigureId figure, int bone, int parent )
{
	b3BodyId body = nbFigure_GetBody( figure, bone ), other = nbFigure_GetBody( figure, parent );
	b3JointId joints[8];
	int count = b3Body_GetJoints( body, joints, 8 );
	for ( int i = 0; i < count; ++i )
	{
		b3BodyId a = b3Joint_GetBodyA( joints[i] ), b = b3Joint_GetBodyB( joints[i] );
		if ( B3_ID_EQUALS( a, other ) || B3_ID_EQUALS( b, other ) )
		{
			return b3Joint_GetType( joints[i] ) == b3_revoluteJoint
					   ? ( b3Quat ){ { 0.0f, 0.0f, b3RevoluteJoint_GetTargetAngle( joints[i] ) }, 0.0f }
					   : b3SphericalJoint_GetTargetRotation( joints[i] );
		}
	}
	return ( b3Quat ){ b3Vec3_zero, 0.0f };
}

// The corrections behind the network turn the targets of arms and trunk, never those of the legs, see
// NB_TRACK_REACH_HAND: a walking figure at its first decision, with them and without
static int TrackLegsTest( void )
{
	TrackNet net;
	MakePosesNet( &net, 1 );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	size_t size;
	unsigned char* data = MakeMoveBank( &size, 120, 0, 2.0f );
	nbMotionBank* bank = nbCreateMotionBank( data, size );
	free( data );
	b3Quat targets[2][TRACK_BONES] = { 0 };
	for ( int plain = 0; plain < 2; ++plain )
	{
		TrackScene scene;
		CreateTrackScene( &scene, 1, true );
		nbFigure_SetMotionBank( scene.figure, bank );
		nbFigure_SetTrackCorrections( scene.figure, plain == 0, plain == 0 );
		nbSteer walk = { b3MulSV( 2.0f, ( b3Vec3 ){ sinf( 0.4f ), 0.0f, cosf( 0.4f ) } ), 0.4f, true, false };
		nbFigure_Steer( scene.figure, &walk );
		for ( int step = 0; step < 30; ++step )
		{
			nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
		}
		ENSURE( nbFigure_TrackAnimation( scene.figure, tracker ) );
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
		for ( int i = 1; i < TRACK_BONES; ++i )
		{
			targets[plain][i] = TrackTargetOf( scene.figure, i, scene.bones[i].parent );
			ENSURE( targets[plain][i].s != 0.0f || targets[plain][i].v.z != 0.0f );
		}
		DestroyTrackScene( &scene );
	}
	for ( int i = nb_humanoidThighLeft; i <= nb_humanoidFootRight; ++i )
	{
		ENSURE( memcmp( &targets[0][i], &targets[1][i], sizeof( b3Quat ) ) == 0 );
	}
	ENSURE( memcmp( &targets[0][nb_humanoidUpperArmLeft], &targets[1][nb_humanoidUpperArmLeft], sizeof( b3Quat ) ) != 0 );
	ENSURE( memcmp( &targets[0][nb_humanoidUpperArmRight], &targets[1][nb_humanoidUpperArmRight], sizeof( b3Quat ) ) != 0 );
	nbDestroyTracker( tracker );
	nbDestroyMotionBank( bank );
	free( net.data );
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
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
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

// The made-up network as a file of version 3: what MakeTrackNet writes, with the world and the figure it learnt in after
// its first three numbers: steps a second, substeps, gravity down, height standing and mass. Free the bytes.
static unsigned char* TrackPhysicsNet( const TrackNet* net, const float physics[5], size_t* size )
{
	size_t head = 8 + 6 * sizeof( int ) + 3 * sizeof( int ) + 3 * sizeof( float );
	*size = net->size + 5 * sizeof( float );
	unsigned char* data = malloc( *size );
	memcpy( data, net->data, head );
	memcpy( data + head, physics, 5 * sizeof( float ) );
	memcpy( data + head + 5 * sizeof( float ), net->data + head, net->size - head );
	int version = 3;
	memcpy( data + 8, &version, sizeof( int ) );
	return data;
}

// The made-up network as a file of version 3 that learnt in the world and with the figure of physics, see
// TrackPhysicsNet, for the tests of the bank. Free the bytes.
unsigned char* MakeTestTrackerFileIn( const float physics[5], size_t* size );

unsigned char* MakeTestTrackerFileIn( const float physics[5], size_t* size )
{
	TrackNet net;
	MakeTrackNet( &net );
	unsigned char* data = TrackPhysicsNet( &net, physics, size );
	free( net.data );
	return data;
}

// A file of version 3 or 4 says the world and the figure its network learnt in, and a figure tracks with it only in such
// a world at such a size and mass, each within a percent: not at 30 steps a second, on the moon, 10 % taller or heavier
static int TrackerPhysicsTest( void )
{
	TrackNet net;
	MakeTrackNet( &net );
	nbBoneDef bones[TRACK_BONES];
	float stand = nbMakeHumanoidBones( 1.8f, 74.0f, bones, TRACK_BONES );
	float mass = 0.0f;
	for ( int i = 0; i < TRACK_BONES; ++i )
	{
		mass += bones[i].mass;
	}
	const float fits[5] = { 60.0f, 8.0f, 10.0f, stand, mass };
	const float off[5][5] = { { 30.0f, 16.0f, 10.0f, stand, mass },
							  { 60.0f, 4.0f, 10.0f, stand, mass },
							  { 60.0f, 8.0f, 1.62f, stand, mass },
							  { 60.0f, 8.0f, 10.0f, 1.1f * stand, mass },
							  { 60.0f, 8.0f, 10.0f, stand, 1.1f * mass } };
	size_t size;
	unsigned char* data = TrackPhysicsNet( &net, fits, &size );
	nbTracker* tracker = nbCreateTracker( data, size );
	ENSURE( tracker != NULL );
	ENSURE( nbTracker_GetDofCount( tracker ) == net.dofs );
	nbTrackerInfo info = nbTracker_GetInfo( tracker );
	ENSURE( info.physics && info.stepRate == 60.0f && info.subSteps == 8 && info.gravity == 10.0f );
	ENSURE( info.standHeight == stand && info.mass == mass && info.residual == false );
	// a file of version 3 without the five numbers, and one with gravity zero, are none
	ENSURE( nbCreateTracker( data, size - 5 * sizeof( float ) ) == NULL );
	int version = 3;
	memcpy( net.data + 8, &version, sizeof( int ) );
	ENSURE( nbCreateTracker( net.data, net.size ) == NULL );
	version = 1;
	memcpy( net.data + 8, &version, sizeof( int ) );
	float zero[5] = { 60.0f, 8.0f, 0.0f, stand, mass };
	unsigned char* bad = TrackPhysicsNet( &net, zero, &size );
	ENSURE( nbCreateTracker( bad, size ) == NULL );
	free( bad );

	TrackScene scene;
	CreateTrackScene( &scene, 1, false );
	enum
	{
		frames = 31
	};
	b3WorldTransform pose[TRACK_BONES];
	nbFigure_GetBoneTransforms( scene.figure, pose, TRACK_BONES );
	b3WorldTransform* transforms = malloc( sizeof( b3WorldTransform ) * frames * TRACK_BONES );
	b3Vec3* velocities = calloc( frames * TRACK_BONES, sizeof( b3Vec3 ) );
	for ( int k = 0; k < frames; ++k )
	{
		memcpy( transforms + k * TRACK_BONES, pose, sizeof( pose ) );
	}
	nbTrackMotion motion = { transforms, velocities, velocities, frames, 30.0f, 0.0f };

	// nbFigure_CheckTracker says why, in the order of the five numbers
	const nbTrackFit why[5] = { nb_trackOtherStepRate, nb_trackOtherStepRate, nb_trackOtherGravity, nb_trackOtherHeight,
								nb_trackOtherMass };
	bool fine = nbFigure_CheckTracker( scene.figure, NULL ) == nb_trackNoNetwork &&
				nbFigure_CheckTracker( scene.figure, tracker ) == nb_trackFits;
	for ( int k = 0; k < 5; ++k )
	{
		unsigned char* other = TrackPhysicsNet( &net, off[k], &size );
		nbTracker* t = nbCreateTracker( other, size );
		fine = fine && t != NULL && nbFigure_CheckTracker( scene.figure, t ) == why[k] &&
			   nbFigure_TrackMotion( scene.figure, t, &motion ) == false &&
			   nbFigure_TrackAnimation( scene.figure, t ) == false && nbFigure_GetState( scene.figure ) == nb_figureAnimated;
		nbDestroyTracker( t );
		free( other );
	}
	// the world at another rate does not fit the network either, at its own it does
	nbWorld_SetStepRate( scene.world, 30.0f );
	fine = fine && nbFigure_CheckTracker( scene.figure, tracker ) == nb_trackOtherStepRate &&
		   nbFigure_TrackMotion( scene.figure, tracker, &motion ) == false;
	nbWorld_SetStepRate( scene.world, 60.0f );
	fine = fine && nbFigure_GetState( scene.figure ) == nb_figureAnimated &&
		   nbFigure_TrackMotion( scene.figure, tracker, &motion ) && nbFigure_GetState( scene.figure ) == nb_figureTracked &&
		   nbFigure_CheckTracker( scene.figure, tracker ) == nb_trackFits;
	printf( "  a network of version 3 for 60 steps of 8 substeps a second, gravity 10, %.3f m and %.1f kg: tracks %s, "
			"refused at 30 steps, 4 substeps, on the moon, 10 %% taller and heavier %s\n",
			stand, mass, fine ? "where it fits" : "wrong", fine ? "" : "not all" );
	ENSURE( fine );

	DestroyTrackScene( &scene );
	nbDestroyTracker( tracker );
	free( transforms );
	free( velocities );
	free( data );
	free( net.data );
	return 0;
}

static int TrackResidualTest( void )
{
	// the file: version 2 is taken without offsets only, they would turn every joint on for good, and a version after
	// the last, 4, is not taken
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
	version = 5;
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

// A figure that follows its animation after a bank as it sets out to walk: the pose its network is shown at a decision is the one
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
	size_t size;
	unsigned char* data = MakeMoveBank( &size, 180, 60, 2.0f );
	nbMotionBank* bank = nbCreateMotionBank( data, size );
	free( data );
	TrackScene scene;
	CreateTrackScene( &scene, 1, true );
	nbFigure_SetMotionBank( scene.figure, bank );
	nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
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
			nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
			nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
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
	// but for what the ghost went after the bones, little this early; and how it came is far from that as it sets out:
	// 0.28 m/s after the made-up bank that sets out at 2 m/s squared, on 14 December 2026; more than 0.3 after the gait of
	// the library, which the network no longer takes
	ENSURE( worst < 0.05f );
	ENSURE( apart > 0.2f && apart > 5.0f * worst );

	DestroyTrackScene( &scene );
	nbDestroyTracker( tracker );
	nbDestroyMotionBank( bank );
	free( net.data );
	return 0;
}

// A network that sees three poses is shown the one its bones go after, see TrackAheadTest, and the two its animation
// had after it, turned as the animation had them, their places without what the ghost went after the bones on the way:
// at every decision the velocity shown with the first is the least of the ways to the two, also while the ghost goes
// after a figure its network loses. Once the animation has caught the body, the poses from before are gone, see
// nbTrackTakeCatch, and what the ghost went after the bones until then with them; the animation goes on from the pose
// caught at once, so already at the decision after the catch the three are poses on its way. Until 31 December 2026
// they were the same pose three times. Of a recorded motion it is shown the poses of the decisions after, the last
// frame where the motion has ended.
static int TrackPosesTest( void )
{
	enum
	{
		poses = 3,
		frames = 21,
		most = 200
	};
	TrackNet net;
	MakePosesNet( &net, poses );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	size_t size;
	unsigned char* data = MakeMoveBank( &size, 180, 60, 2.0f );
	nbMotionBank* bank = nbCreateMotionBank( data, size );
	free( data );
	TrackScene scene;
	CreateTrackScene( &scene, 1, true );
	nbFigure_SetMotionBank( scene.figure, bank );
	nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
	nbSteer walk = { { 0.0f, 0.0f, 2.0f }, 0.0f, true, false };
	nbFigure_Steer( scene.figure, &walk );
	b3Transform shown[poses];
	ENSURE( nbTrackShownPoseOf( scene.figure, 0, 0, shown ) == false );
	ENSURE( tracker != NULL && nbFigure_TrackAnimation( scene.figure, tracker ) );

	b3WorldTransform( *ghost )[TRACK_BONES] = malloc( sizeof( *ghost ) * most );
	b3Quat before[TRACK_BONES][poses];
	float worst = 0.0f, left = 0.0f, farthest = 0.0f, slowest = 1000.0f;
	int decisions = 0, catches = 0, caught = 0;
	for ( ; decisions < most; ++decisions )
	{
		if ( decisions > 0 )
		{
			nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
			nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
		}
		if ( nbFigure_GetState( scene.figure ) != nb_figureTracked )
		{
			break;
		}
		ENSURE( nbFigure_GetTargetTransforms( scene.figure, ghost[decisions], TRACK_BONES ) == TRACK_BONES );
		ENSURE( nbTrackShownPoseOf( scene.figure, 0, poses, shown ) == false );
		nbFigureInfo info = nbFigure_GetInfo( scene.figure );
		if ( info.matchCatches != catches )
		{
			catches = info.matchCatches;
			caught = decisions;
		}
		if ( decisions < NB_TRACK_LEAD + 1 )
		{
			continue;
		}
		int oldest = decisions - NB_TRACK_LEAD;
		for ( int bone = 0; bone < TRACK_BONES; ++bone )
		{
			b3WorldTransform first;
			b3Vec3 velocity, goesOn = b3Vec3_zero;
			ENSURE( nbTrackShownOf( scene.figure, bone, &first, &velocity ) );
			for ( int k = 0; k < poses; ++k )
			{
				ENSURE( nbTrackShownPoseOf( scene.figure, bone, k, shown + k ) );
				// The poses on the way ahead of a catch are gone within its update: each is shown again one place
				// earlier at the next decision
				const b3WorldTransform* kept = ghost[oldest + k] + bone;
				ENSURE( oldest + k < caught || memcmp( &shown[k].q, &kept->q, sizeof( b3Quat ) ) == 0 );
				ENSURE( oldest + k >= caught || decisions == caught ||
						memcmp( &shown[k].q, &before[bone][k + 1], sizeof( b3Quat ) ) == 0 );
				if ( k > 0 )
				{
					b3Vec3 way = b3Sub( shown[k].p, shown[0].p );
					b3Vec3 went = b3SubPos( kept->p, ghost[oldest][bone].p );
					bool goesFromCatch = catches > 0 && decisions == caught && bone == 0;
					slowest = goesFromCatch ? b3MinFloat( slowest, 30.0f / (float)k * b3Length( way ) ) : slowest;
					left = oldest < caught ? left : b3MaxFloat( left, b3Length( b3Sub( went, way ) ) );
					farthest = b3MaxFloat( farthest, b3Length( way ) );
					way = b3MulSV( 30.0f / (float)k, way );
					goesOn = k == 1 || b3Length( way ) < b3Length( goesOn ) ? way : goesOn;
				}
			}
			worst = b3MaxFloat( worst, b3Length( b3Sub( velocity, goesOn ) ) );
			for ( int k = 0; k < poses; ++k )
			{
				before[bone][k] = shown[k].q;
			}
		}
	}
	printf( "  %d decisions with three poses, %d catches, the pelvis shown going at %.2f m/s or more right after, the last "
			"pose up to %.3f m from the first, %.4f m of the ghost left out, the velocity %.5f m/s off\n",
			decisions, catches, (double)slowest, (double)farthest, (double)left, (double)worst );
	ENSURE( decisions > 10 && decisions < most && catches > 0 && slowest > 0.3f );
	ENSURE( worst < 1.0e-3f && left > 5.0e-3f && farthest > 0.1f );
	free( ghost );
	DestroyTrackScene( &scene );
	nbDestroyMotionBank( bank );

	// A recorded motion that goes 2 cm a frame, a frame a decision
	CreateTrackScene( &scene, 1, false );
	b3WorldTransform stand[TRACK_BONES];
	nbFigure_GetBoneTransforms( scene.figure, stand, TRACK_BONES );
	b3WorldTransform* transforms = malloc( sizeof( b3WorldTransform ) * frames * TRACK_BONES );
	b3Vec3* velocities = calloc( frames * TRACK_BONES, sizeof( b3Vec3 ) );
	for ( int k = 0; k < frames; ++k )
	{
		for ( int i = 0; i < TRACK_BONES; ++i )
		{
			transforms[k * TRACK_BONES + i] = stand[i];
			transforms[k * TRACK_BONES + i].p = b3OffsetPos( stand[i].p, ( b3Vec3 ){ 0.0f, 0.0f, 0.02f * (float)k } );
		}
	}
	nbTrackMotion motion = { transforms, velocities, velocities, frames, 30.0f, 0.0f };
	ENSURE( nbFigure_TrackMotion( scene.figure, tracker, &motion ) );
	float off = 0.0f;
	for ( int k = 0; k < frames + 3; ++k )
	{
		// decision k has seen the motion a decision ahead and the two after
		for ( int i = 1; i < poses; ++i )
		{
			ENSURE( nbTrackShownPoseOf( scene.figure, nb_humanoidHead, 0, shown ) );
			ENSURE( nbTrackShownPoseOf( scene.figure, nb_humanoidHead, i, shown + i ) );
			int from = b3MinInt( k + 1, frames - 1 ), to = b3MinInt( k + 1 + i, frames - 1 );
			b3Vec3 way = b3Sub( shown[i].p, shown[0].p );
			off = b3MaxFloat( off, b3Length( b3Sub( way, ( b3Vec3 ){ 0.0f, 0.0f, 0.02f * (float)( to - from ) } ) ) );
		}
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
		ENSURE( nbFigure_GetState( scene.figure ) == nb_figureTracked );
	}
	printf( "  the poses of a recorded motion %g m off\n", (double)off );
	ENSURE( off < 1.0e-5f );

	DestroyTrackScene( &scene );
	nbDestroyTracker( tracker );
	free( transforms );
	free( velocities );
	free( net.data );
	return 0;
}

// The figure of RunTrackAnimationScenario with a made-up network that sees three poses of its animation, in the same
// bits with one thread and with four, on every platform. Since the day it was written what the ghost went after the
// bones before a catch is forgotten with the poses from before it, see nbTrackTakeCatch. That changed it from
// 0x7b0e5b4c.
// Since 26 December 2026 a step has 8 substeps, see nbGetSubStepCount. That changed it from 0xcd44c863.
// Since 29 December 2026 the legs are the network's alone, see NB_TRACK_REACH_HAND. That changed it from 0x46e58aab.
// Since 31 December 2026 the animation goes on at once after a catch, see nbGhostGoesOnFromCatch. That changed it
// from 0xd071c3cd.
#define NB_EXPECTED_TRACK_POSES_HASH 0x9c307225u

static int TrackAnimationTest( void )
{
	uint32_t one = RunTrackAnimationScenario( 1, false, false, 1 );
	uint32_t again = RunTrackAnimationScenario( 1, false, false, 1 );
	uint32_t four = RunTrackAnimationScenario( 4, false, false, 1 );
	uint32_t unbanked = RunTrackAnimationScenario( 1, true, false, 1 );
	// Without the corrections behind the network, see nbFigure_SetTrackCorrections, the bones go elsewhere, alike with
	// four threads
	uint32_t plain = RunTrackAnimationScenario( 1, false, true, 1 );
	uint32_t plainFour = RunTrackAnimationScenario( 4, false, true, 1 );
	printf( "  track animation hash: 0x%08x, without the corrections 0x%08x\n", one, plain );
	ENSURE( one != 0u );
	ENSURE( one == again );
	ENSURE( one == four );
	ENSURE( one == unbanked );
	ENSURE( plain != 0u && plain != one && plain == plainFour );
	ENSURE( one == NB_EXPECTED_TRACK_ANIMATION_HASH );

	uint32_t poses = RunTrackAnimationScenario( 1, false, false, 3 );
	uint32_t posesFour = RunTrackAnimationScenario( 4, false, false, 3 );
	printf( "  track poses hash: 0x%08x\n", poses );
	ENSURE( poses != 0u && poses == posesFour );
	ENSURE( poses == NB_EXPECTED_TRACK_POSES_HASH );
	return 0;
}

// Six steered figures track their animation with the made-up network in one world, each steered its own way after a
// bank of a motion that stands for two seconds and then goes ahead at 2 m/s, until the network lost the body of every
// one and it fell; up again they track again. The networks of the figures that decide in
// an update think at once on the threads of the world, see nbThinkTracked in figure.c, F103 E5, and where the network
// lost a figure it thinks before the figure falls. Returns a hash of where the bones of all figures are at every
// decision, 0 if something is off.
// After a bank since 14 December 2026, which changed the hash from 0xa1dfa1f9. Since that day the arms do not make a
// figure fall, see NB_TRACK_LOST, which changed it from 0x4834b78b; the figures fall and track again as often.
#define TRACK_MANY 6
// Since the same day the bones are measured against the pose the animation caught in the decision after a catch, see
// TrackCatchAimTest, as many falls and as many times tracking again. That changed it from 0x81f7eae2. Since 15 December
// 2026 a figure that falls out of the network gets the armature of its joints back and its bones may sleep, see
// TrackLeaveTest, as many falls and as many times tracking again. That changed it from 0xb7e1ddbb. Since 24 December
// 2026 one that gets up beside another that lies there does so with dynamic bones, see nbDriveGettingUp, as many falls
// and as many times tracking again. That changed it from 0x964b2499. And since then one gets up under another that
// presses on it with less than 400 N, see nbFindLoads, here at step 856 under 312 N, as many falls and as many times
// tracking again. That changed it from 0x08117ad1. Since 24 December 2026 the swing limits turn their axis in every
// substep, see SwingLimitThinTest. That changed it from 0xdf89eeed. Since 25 December 2026 what the ghost went after
// the bones before a catch is forgotten with the poses from before it, see nbTrackTakeCatch, as many falls and as many
// times tracking again. That changed it from 0x9657d19e.
// Since 26 December 2026 a step has 8 substeps, see nbGetSubStepCount. That changed it from 0x9b0527eb.
// Since 29 December 2026 the legs are the network's alone, see NB_TRACK_REACH_HAND. That changed it from 0x065730e1.
// Since 31 December 2026 the animation goes on at once after a catch, see nbGhostGoesOnFromCatch: as many falls and
// as many times tracking again. That changed it from 0xc1430b07.
#define NB_EXPECTED_TRACK_MANY_HASH 0xc1ffafdfu

static uint32_t RunTrackManyScenario( int threadCount, int* fellCount, int* trackedAgain )
{
	TrackNet net;
	MakeTrackNet( &net );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	size_t size;
	unsigned char* data = MakeMoveBank( &size, 180, 60, 2.0f );
	nbMotionBank* bank = nbCreateMotionBank( data, size );
	free( data );
	TrackScene scene;
	CreateTrackScene( &scene, threadCount, true );

	nbFigureId figures[TRACK_MANY];
	nbSteer steers[TRACK_MANY];
	bool wasTracked[TRACK_MANY];
	figures[0] = scene.figure;
	nbBoneDef bones[TRACK_BONES];
	float stand = nbMakeHumanoidBones( 1.8f, 74.0f, bones, TRACK_BONES );
	bool fine = tracker != NULL && bank != NULL;
	for ( int i = 0; i < TRACK_MANY; ++i )
	{
		float heading = 0.4f + 0.9f * (float)i;
		if ( i > 0 )
		{
			nbFigureDef figureDef = nbDefaultFigureDef();
			figureDef.rig = &scene.rig;
			figureDef.standHeight = stand;
			figureDef.heading = heading;
			figureDef.steered = true;
			figureDef.position = b3ToPos( ( b3Vec3 ){ 4.0f * (float)i, 0.0f, 0.0f } );
			figures[i] = nbCreateFigure( scene.world, &figureDef );
			fine = fine && nbFigure_IsValid( figures[i] );
		}
		nbFigure_SetMotionBank( figures[i], bank );
		// the first stands, the others walk and run where they face, the last holds its heading
		float speed = 0.6f * (float)i;
		steers[i] = ( nbSteer ){ { speed * sinf( heading ), 0.0f, speed * cosf( heading ) }, heading, i != TRACK_MANY - 1, false };
	}

	// a step animated first, so that the animations are a step ahead of the bones
	nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
	for ( int i = 0; fine && i < TRACK_MANY; ++i )
	{
		nbFigure_Steer( figures[i], &steers[i] );
		fine = nbFigure_TrackAnimation( figures[i], tracker ) && nbFigure_GetState( figures[i] ) == nb_figureTracked;
		wasTracked[i] = true;
	}

	uint32_t hash = 2166136261u;
	int fell = 0, again = 0, together = 0;
	for ( int step = 0; fine && step < 900; ++step )
	{
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
		int tracked = 0;
		for ( int i = 0; i < TRACK_MANY; ++i )
		{
			if ( step % 2 == 1 )
			{
				b3WorldTransform now[TRACK_BONES];
				nbFigure_GetBoneTransforms( figures[i], now, TRACK_BONES );
				hash = TrackHash( hash, now, sizeof( now ) );
			}
			nbFigureState state = nbFigure_GetState( figures[i] );
			tracked += state == nb_figureTracked ? 1 : 0;
			if ( wasTracked[i] && state != nb_figureTracked )
			{
				// the network lost the body, the figure fell
				fell += 1;
				wasTracked[i] = false;
				fine = fine && state == nb_figureRagdoll;
			}
			else if ( wasTracked[i] == false && state == nb_figureAnimated )
			{
				// up again it follows its animation again
				again += 1;
				wasTracked[i] = true;
				fine = fine && nbFigure_TrackAnimation( figures[i], tracker );
			}
		}
		together = tracked > together ? tracked : together;
		if ( step == 5 )
		{
			// all of them decided together three times
			fine = fine && tracked == TRACK_MANY;
		}
	}
	fine = fine && together == TRACK_MANY;
	*fellCount = fell;
	*trackedAgain = again;

	DestroyTrackScene( &scene );
	nbDestroyTracker( tracker );
	nbDestroyMotionBank( bank );
	free( net.data );
	return fine ? hash : 0u;
}

static int TrackManyTest( void )
{
	int fell = 0, again = 0, fellFour = 0, againFour = 0, fellEight = 0, againEight = 0;
	uint32_t one = RunTrackManyScenario( 1, &fell, &again );
	uint32_t four = RunTrackManyScenario( 4, &fellFour, &againFour );
	uint32_t eight = RunTrackManyScenario( 8, &fellEight, &againEight );
	printf( "  track many hash: 0x%08x, %d figures fell %d times and tracked again %d times\n", one, TRACK_MANY, fell, again );
	ENSURE( one != 0u );
	ENSURE( one == four && fell == fellFour && again == againFour );
	ENSURE( one == eight && fell == fellEight && again == againEight );
	ENSURE( fell >= TRACK_MANY && again >= 2 );
	ENSURE( one == NB_EXPECTED_TRACK_MANY_HASH );
	return 0;
}

// The armature of the joint of a bone as Box3D has it, see nbBoneDef::armature
static float TrackJointArmature( nbFigureId figure, int bone )
{
	b3JointId joint = nbFigure_GetJoint( figure, bone );
	if ( bone == 0 || b3Joint_IsValid( joint ) == false )
	{
		return 0.0f;
	}
	b3JointType type = b3Joint_GetType( joint );
	return type == b3_revoluteJoint ? b3RevoluteJoint_GetArmature( joint )
		   : type == b3_sphericalJoint ? b3SphericalJoint_GetArmature( joint )
									   : 0.0f;
}

// A figure that fell out of the network has the armature on its joints it had before the network and its bones may sleep,
// and got up it stands animated without its animation catching it: until 14 December 2026 its joints kept the armature
// of the training, its bones never slept, and the animation caught it every 0.1 s after the error of its last decision
static int TrackLeaveTest( void )
{
	TrackNet net;
	MakeTrackNet( &net );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	size_t size;
	unsigned char* data = MakeStandBank( &size );
	nbMotionBank* bank = nbCreateMotionBank( data, size );
	free( data );
	TrackScene scene;
	CreateTrackScene( &scene, 1, true );
	nbFigure_SetMotionBank( scene.figure, bank );
	nbSteer stand = { b3Vec3_zero, 0.4f, true, false };
	for ( int step = 0; step < 6; ++step )
	{
		nbFigure_Steer( scene.figure, &stand );
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
	}
	float before[TRACK_BONES];
	for ( int i = 0; i < TRACK_BONES; ++i )
	{
		before[i] = TrackJointArmature( scene.figure, i );
	}
	bool tracked = nbFigure_TrackAnimation( scene.figure, tracker );
	float hand = TrackJointArmature( scene.figure, nb_humanoidHandLeft );
	int fellAt = -1, stoodAt = -1, catches = 0, caught = -1;
	bool armatureBack = false, sleeps = false;
	float lastError = 0.0f;
	for ( int step = 0; tracked && step < 60 * 40; ++step )
	{
		nbFigure_Steer( scene.figure, &stand );
		if ( step == 600 && fellAt < 0 )
		{
			nbFigure_Knockdown( scene.figure );
		}
		int stateBefore = nbFigure_GetState( scene.figure );
		if ( stateBefore == nb_figureTracked )
		{
			lastError = nbFigure_GetTrackError( scene.figure );
		}
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
		int state = nbFigure_GetState( scene.figure );
		if ( fellAt < 0 && state == nb_figureRagdoll )
		{
			fellAt = step;
			armatureBack = true;
			for ( int i = 1; i < TRACK_BONES; ++i )
			{
				armatureBack = armatureBack && TrackJointArmature( scene.figure, i ) == before[i];
			}
			sleeps = b3Body_IsSleepEnabled( nbFigure_GetBody( scene.figure, 0 ) );
		}
		if ( fellAt >= 0 && stoodAt < 0 && state == nb_figureAnimated )
		{
			stoodAt = step;
			catches = nbFigure_GetInfo( scene.figure ).matchCatches;
		}
		if ( stoodAt >= 0 && step == stoodAt + 180 )
		{
			caught = nbFigure_GetInfo( scene.figure ).matchCatches - catches;
			break;
		}
	}
	printf( "  left the network: hand armature %.4f before, %.4f in the network; fell at step %d after an error of %.3f m, armature as "
			"before %d, sleep %d; stood at step %d, caught %d times in the 3 s after\n",
			(double)before[nb_humanoidHandLeft], (double)hand, fellAt, (double)lastError, armatureBack, sleeps, stoodAt, caught );
	DestroyTrackScene( &scene );
	nbDestroyTracker( tracker );
	nbDestroyMotionBank( bank );
	free( net.data );
	ENSURE( tracked && hand != before[nb_humanoidHandLeft] );
	ENSURE( fellAt >= 0 && armatureBack && sleeps );
	ENSURE( stoodAt >= 0 && caught == 0 );
	return 0;
}

// A calm figure asked to go back to its animation, hit hard before the next step: it stays in the network and takes the
// hit, as nbFigure_StopTracking says. Until 14 December 2026 the step laid the hit on and the update made its bones
// kinematic, the pelvis moved 2 cm.
static int TrackStopHitTest( void )
{
	HitStepRun run;
	bool fine = StartHitStepRun( &run );
	int asked = -1;
	for ( int step = 0; fine && step < 300; ++step )
	{
		if ( nbFigure_StopTracking( run.scene.figure ) )
		{
			asked = step;
			break;
		}
		StepHitStepRun( &run, 0 );
	}
	int after = -1;
	float most = 0.0f;
	if ( asked >= 0 )
	{
		b3Pos start = b3Body_GetPosition( nbFigure_GetBody( run.scene.figure, 0 ) );
		b3Pos at = b3Body_GetWorldCenter( nbFigure_GetBody( run.scene.figure, nb_humanoidChest ) );
		nbHitDef hit = { 0, nb_humanoidChest, { 0.0f, 0.0f, 300.0f }, at };
		nbFigure_ApplyHit( run.scene.figure, &hit );
		StepHitStepRun( &run, 0 );
		after = nbFigure_GetState( run.scene.figure );
		for ( int step = 0; step < 120; ++step )
		{
			most = b3MaxFloat( most, b3Length( b3SubPos( b3Body_GetPosition( nbFigure_GetBody( run.scene.figure, 0 ) ), start ) ) );
			StepHitStepRun( &run, 0 );
		}
	}
	printf( "  asked to go back at step %d, hit with 300 N s: state after the step %d (tracked %d), the pelvis moved up to %.2f m\n",
			asked, after, nb_figureTracked, (double)most );
	EndHitStepRun( &run );
	ENSURE( fine && asked >= 0 );
	ENSURE( after == nb_figureTracked && most > 0.5f );
	return 0;
}

// A figure that catches itself after a hit, given a motion without frames to track or not: refused, it goes on to the
// bit as without the call. Until 14 December 2026 it lost its upright hold first.
static uint32_t RunTrackRefusedScenario( bool ask, int* stateAfterHit, bool* refused )
{
	TrackNet net;
	MakeTrackNet( &net );
	nbTracker* tracker = nbCreateTracker( net.data, net.size );
	TrackScene scene;
	CreateTrackScene( &scene, 1, false );
	for ( int step = 0; step < 6; ++step )
	{
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
	}
	b3Pos at = b3Body_GetWorldCenter( nbFigure_GetBody( scene.figure, nb_humanoidChest ) );
	nbHitDef hit = { 0, nb_humanoidChest, { 0.0f, 0.0f, 60.0f }, at };
	nbFigure_ApplyHit( scene.figure, &hit );
	*stateAfterHit = nbFigure_GetState( scene.figure );
	*refused = true;
	if ( ask )
	{
		b3WorldTransform stand[TRACK_BONES];
		nbFigure_GetBoneTransforms( scene.figure, stand, TRACK_BONES );
		b3Vec3 zero[TRACK_BONES] = { 0 };
		nbTrackMotion empty = { stand, zero, zero, 0, 30.0f, 0.0f };
		*refused = nbFigure_TrackMotion( scene.figure, tracker, &empty ) == false;
	}
	uint32_t hash = 2166136261u;
	for ( int step = 0; step < 120; ++step )
	{
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
		b3WorldTransform bones[TRACK_BONES];
		nbFigure_GetBoneTransforms( scene.figure, bones, TRACK_BONES );
		hash = TrackHash( hash, bones, sizeof( bones ) );
	}
	DestroyTrackScene( &scene );
	nbDestroyTracker( tracker );
	free( net.data );
	return hash;
}

static int TrackRefusedTest( void )
{
	int state, stateAsked;
	bool refused, refusedAsked;
	uint32_t plain = RunTrackRefusedScenario( false, &state, &refused );
	uint32_t asked = RunTrackRefusedScenario( true, &stateAsked, &refusedAsked );
	printf( "  refused a motion without frames while it catches itself (state %d, balancing %d): refused %d, 0x%08x as without "
			"the call 0x%08x\n",
			stateAsked, nb_figureBalancing, refusedAsked, asked, plain );
	ENSURE( state == nb_figureBalancing && stateAsked == nb_figureBalancing && refusedAsked );
	ENSURE( asked == plain );
	return 0;
}

// A figure walking after a bank plays a clip: it plays it as without the bank, standing where it stood. Until 14 December
// 2026 its capsule went on as fast as the bank had last sent it, 4 m in a clip of 2 s after walking at 2 m/s.
static float RunBankClipScenario( bool withBank )
{
	size_t size;
	unsigned char* data = MakeMoveBank( &size, 180, 0, 2.0f );
	nbMotionBank* bank = nbCreateMotionBank( data, size );
	free( data );
	TrackScene scene;
	CreateTrackScene( &scene, 1, true );
	if ( withBank )
	{
		nbFigure_SetMotionBank( scene.figure, bank );
	}
	nbSteer go = { { 1.5f * sinf( 0.4f ), 0.0f, 1.5f * cosf( 0.4f ) }, 0.4f, true, false };
	for ( int step = 0; step < 90; ++step )
	{
		nbFigure_Steer( scene.figure, &go );
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
	}
	static nbKeyframe keyframes[NB_HUMANOID_CLIP_KEYFRAMES];
	static b3Quat rotations[NB_HUMANOID_CLIP_KEYFRAMES * TRACK_BONES];
	nbClipDef clip;
	nbMakeHumanoidClip( nb_clipIdle, 1.8f, keyframes, rotations, NB_HUMANOID_CLIP_KEYFRAMES, &clip );
	clip.loop = true;
	b3WorldTransform before = nbFigure_GetFrame( scene.figure );
	nbFigure_PlayClip( scene.figure, &clip, 1.0f );
	for ( int step = 0; step < 120; ++step )
	{
		nbFigure_Steer( scene.figure, &go );
		nbWorld_Step( scene.world, 1.0f / 60.0f, 8 );
	}
	float moved = b3Length( b3SubPos( nbFigure_GetFrame( scene.figure ).p, before.p ) );
	DestroyTrackScene( &scene );
	nbDestroyMotionBank( bank );
	return moved;
}

// A figure that stands after a bank and follows its animation with a network that corrects nothing, hit on the chest
// with the given impulse in N s so that it topples: how often the animation caught it, the step it fell at and how high
// its pelvis was then
static void RunCatchLeanScenario( float impulse, int* catches, int* fellAt, float* pelvisAtFall )
{
	HitStepRun run;
	bool fine = StartHitStepRun( &run );
	int first = nbFigure_GetInfo( run.scene.figure ).matchCatches;
	*fellAt = -1;
	*pelvisAtFall = -1.0f;
	for ( int step = 0; fine && step < 240; ++step )
	{
		if ( step == 20 )
		{
			b3BodyId chest = nbFigure_GetBody( run.scene.figure, nb_humanoidChest );
			nbHitDef hit = { 1, nb_humanoidChest, { 0.0f, 0.0f, impulse }, b3Body_GetWorldCenter( chest ) };
			nbFigure_ApplyHit( run.scene.figure, &hit );
		}
		StepHitStepRun( &run, 0 );
		if ( nbFigure_GetState( run.scene.figure ) != nb_figureTracked )
		{
			*fellAt = step;
			*pelvisAtFall = (float)b3Body_GetPosition( nbFigure_GetBody( run.scene.figure, 0 ) ).y;
			break;
		}
	}
	*catches = nbFigure_GetInfo( run.scene.figure ).matchCatches - first;
	EndHitStepRun( &run );
}

// A body the animation catches leaning far over is measured against the aim from before the catch, see
// NB_TRACK_CATCH_UPRIGHT in figure_track.c, so it falls while its pelvis is still high. Until 15 December 2026 the
// decision after every catch measured against the pose caught, which is the pose of the body: the animation caught it
// every 0.1 s, and it fell with its pelvis 0.56, 0.63 and 0.60 m high after these hits, at steps 63, 47 and 43.
static int TrackCatchLeanTest( void )
{
	const float impulses[] = { 60.0f, 90.0f, 120.0f };
	bool high = true;
	for ( int k = 0; k < 3; ++k )
	{
		int catches, fellAt;
		float pelvis;
		RunCatchLeanScenario( impulses[k], &catches, &fellAt, &pelvis );
		printf( "  a hit of %.0f N s on the chest: caught %d times, fell at step %d with the pelvis %.3f m high\n",
				(double)impulses[k], catches, fellAt, (double)pelvis );
		high = high && fellAt >= 0 && pelvis > 0.7f;
	}
	ENSURE( high );
	return 0;
}


static int BankClipTest( void )
{
	float withBank = RunBankClipScenario( true ), without = RunBankClipScenario( false );
	printf( "  a clip of 2 s after walking at 2 m/s: the figure moved %.3f m with a bank, %.3f m without\n", (double)withBank,
			(double)without );
	ENSURE( withBank < 0.2f && without < 0.2f );
	return 0;
}

int TrackTest( void );

int TrackTest( void )
{
	RUN_TEST( TrackerFileTest );
	RUN_TEST( TrackerPhysicsTest );
	RUN_TEST( TrackerActTest );
	RUN_TEST( TrackerPosesTest );
	RUN_TEST( TrackFigureTest );
	RUN_TEST( TrackGroundTest );
	RUN_TEST( TrackAnimationTest );
	RUN_TEST( TrackManyTest );
	RUN_TEST( TrackCatchTest );
	RUN_TEST( TrackStopTest );
	RUN_TEST( TrackLostTest );
	RUN_TEST( TrackHitTest );
	RUN_TEST( TrackHitStepTest );
	RUN_TEST( TrackLeaveTest );
	RUN_TEST( TrackStopHitTest );
	RUN_TEST( TrackRefusedTest );
	RUN_TEST( BankClipTest );
	RUN_TEST( TrackCatchLeanTest );
	RUN_TEST( TrackLostArmsTest );
	RUN_TEST( TrackCatchAimTest );
	RUN_TEST( TrackCatchArmTest );
	RUN_TEST( TrackReachTest );
	RUN_TEST( TrackLegsTest );
	RUN_TEST( TrackFollowTest );
	RUN_TEST( TrackPullTest );
	RUN_TEST( TrackResidualTest );
	RUN_TEST( TrackAheadTest );
	RUN_TEST( TrackPosesTest );
	return 0;
}

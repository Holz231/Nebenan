// track_check.c: a figure of the library tracks a motion with a network that ProtoMotions trained, F99 in the roadmap,
// without ProtoMotions and without Python: nbFigure_TrackMotion with the two files export_tracker.py writes.
//   nebenan_track_check tracker.bin motion.bin [seconds [poses]] [--box] [--no-self-collision] [--score]
// With --score it runs once and writes JSON distances in metres for calibrating a recording.
// With poses it writes there the place and rotation of every bone at every decision of the first run, seven numbers
// float32 a bone, as export_tracker.py --dump writes those of ProtoMotions, to lay the two side by side.
// The world steps at 60 Hz with 4 substeps as in the training, on flat ground with the friction of the terrain of
// ProtoMotions, a mesh of triangles, or with --box on a box. The bones of the figure collide with each other as in the
// library, or with --no-self-collision pass through each other, as in the simulator before round 250. Prints how long the figure stays within half a meter of
// the motion, where the training ends an episode, how long one decision of the network takes, and runs it again and
// with four threads: both times every bone has to end where it ended before, to the bit. Returns 0 if it does.
#define _CRT_SECURE_NO_WARNINGS
#include "nebenan/nebenan.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BONES nb_humanoidBoneCount
#define BODY 13

// The flat mesh of the ground: GRID cells of CELL meters each way about the start of the motion
#define GRID 40
#define CELL 5.0f

// The ground a mesh of triangles as the terrain of the training, or a box
static int flatMesh = 1;

// Whether bones of the figure that are not joined collide with each other, as the library has it, or pass through each
// other, as in the simulator of the training before round 250, see nbRigDef::selfCollision
static int selfCollision = 1;

typedef struct Motion
{
	b3WorldTransform* transforms;
	b3Vec3* velocities;
	b3Vec3* spins;
	float* raw;
	int frames;
	float frameRate, groundHeight;
} Motion;

typedef struct Score
{
	double sum;
	int samples;
	float peak;
} Score;

typedef struct Result
{
	float lost, farthest, end;
	b3Pos places[BONES];
} Result;

static unsigned char* ReadFile( const char* path, size_t* size )
{
	FILE* file = fopen( path, "rb" );
	if ( file == NULL )
	{
		return NULL;
	}
	fseek( file, 0, SEEK_END );
	long length = ftell( file );
	fseek( file, 0, SEEK_SET );
	unsigned char* data = length > 0 ? malloc( (size_t)length ) : NULL;
	*size = data != NULL && fread( data, 1, (size_t)length, file ) == (size_t)length ? (size_t)length : 0;
	fclose( file );
	return data;
}

// The file of a motion as export_tracker.py writes it, its numbers already in the axes of the library
static int ReadMotion( const unsigned char* data, size_t size, Motion* m )
{
	int head[3];
	if ( size < 28 || memcmp( data, "NBMOTION", 8 ) != 0 )
	{
		return 0;
	}
	memcpy( head, data + 8, sizeof( head ) );
	memcpy( &m->frameRate, data + 20, sizeof( float ) );
	memcpy( &m->groundHeight, data + 24, sizeof( float ) );
	m->frames = head[2];
	size_t count = (size_t)m->frames * BONES;
	if ( head[0] != 1 || head[1] != BONES || m->frames < 1 || m->frameRate <= 0.0f || size != 28 + count * BODY * sizeof( float ) )
	{
		return 0;
	}
	m->raw = malloc( count * BODY * sizeof( float ) );
	memcpy( m->raw, data + 28, count * BODY * sizeof( float ) );
	m->transforms = malloc( count * sizeof( b3WorldTransform ) );
	m->velocities = malloc( count * sizeof( b3Vec3 ) );
	m->spins = malloc( count * sizeof( b3Vec3 ) );
	for ( size_t k = 0; k < count; ++k )
	{
		const float* b = m->raw + BODY * k;
		m->transforms[k].p = b3ToPos( ( b3Vec3 ){ b[0], b[1], b[2] } );
		m->transforms[k].q = b3NormalizeQuat( ( b3Quat ){ { b[3], b[4], b[5] }, b[6] } );
		m->velocities[k] = ( b3Vec3 ){ b[7], b[8], b[9] };
		m->spins[k] = ( b3Vec3 ){ b[10], b[11], b[12] };
	}
	return 1;
}

static void WritePose( FILE* file, nbFigureId figure )
{
	for ( int i = 0; file != NULL && i < BONES; ++i )
	{
		b3WorldTransform t = b3Body_GetTransform( nbFigure_GetBody( figure, i ) );
		float row[7] = { (float)t.p.x, (float)t.p.y, (float)t.p.z, t.q.v.x, t.q.v.y, t.q.v.z, t.q.s };
		fwrite( row, sizeof( float ), 7, file );
	}
}

// Sample the mean on the 30 Hz control ticks and the peak on all 60 Hz physics ticks.
static int MeasurePose( nbFigureId figure, Score* score, bool sampleMean )
{
	b3WorldTransform targets[BONES];
	if ( nbFigure_GetTargetTransforms( figure, targets, BONES ) != BONES )
	{
		return 0;
	}
	for ( int i = 0; i < BONES; ++i )
	{
		b3Pos p = b3Body_GetPosition( nbFigure_GetBody( figure, i ) );
		float distance = b3Length( b3SubPos( p, targets[i].p ) );
		if ( !isfinite( distance ) )
		{
			return 0;
		}
		score->peak = fmaxf( score->peak, distance );
		if ( sampleMean )
		{
			score->sum += distance;
		}
	}
	score->samples += sampleMean ? 1 : 0;
	return 1;
}

// One figure tracks the motion for the seconds given, in a world with threads threads
static int Run( const nbTracker* tracker, const Motion* m, float seconds, int threads, FILE* poses, Result* r, Score* score )
{
	b3WorldDef worldDef = b3DefaultWorldDef();
	worldDef.enableSleep = false;
	nbTaskSystem* pool = NULL;
	if ( threads > 1 )
	{
		pool = nbCreateTaskSystem( threads - 1 );
		worldDef.workerCount = (uint32_t)threads;
		worldDef.enqueueTask = nbEnqueueTask;
		worldDef.finishTask = nbFinishTask;
		worldDef.userTaskContext = pool;
	}
	b3WorldId physics = b3CreateWorld( &worldDef );

	// the ground as the training had it: the terrain of ProtoMotions is a mesh of triangles, here a flat one at the height
	// of the ground, with friction 1. On a box the feet sit about 5 mm lower and the figure loses the motion sooner.
	b3BodyDef bodyDef = b3DefaultBodyDef();
	if ( flatMesh == 0 )
	{
		bodyDef.position = b3ToPos( ( b3Vec3 ){ 0.0f, m->groundHeight - 1.0f, 0.0f } );
	}
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	shapeDef.baseMaterial.friction = 1.0f;
	b3BodyId ground = b3CreateBody( physics, &bodyDef );
	b3MeshData* mesh = NULL;
	if ( flatMesh )
	{
		b3Vec3 points[( GRID + 1 ) * ( GRID + 1 )];
		int corners[GRID * GRID * 6];
		for ( int j = 0; j <= GRID; ++j )
		{
			for ( int i = 0; i <= GRID; ++i )
			{
				points[j * ( GRID + 1 ) + i] = ( b3Vec3 ){ CELL * (float)( i - GRID / 2 ) + (float)m->transforms[0].p.x,
														   m->groundHeight,
														   CELL * (float)( j - GRID / 2 ) + (float)m->transforms[0].p.z };
			}
		}
		for ( int j = 0; j < GRID; ++j )
		{
			for ( int i = 0; i < GRID; ++i )
			{
				int a = j * ( GRID + 1 ) + i, b = a + 1, c = a + GRID + 1, d = c + 1;
				int* t = corners + 6 * ( j * GRID + i );
				// counter-clockwise seen from above, y up
				t[0] = a, t[1] = c, t[2] = d;
				t[3] = a, t[4] = d, t[5] = b;
			}
		}
		b3MeshDef md = { 0 };
		md.vertices = points;
		md.indices = (int32_t*)corners;
		md.vertexCount = ( GRID + 1 ) * ( GRID + 1 );
		md.triangleCount = GRID * GRID * 2;
		md.identifyEdges = true;
		mesh = b3CreateMesh( &md, NULL, 0 );
		b3CreateMeshShape( ground, &shapeDef, mesh, ( b3Vec3 ){ 1.0f, 1.0f, 1.0f } );
	}
	else
	{
		b3BoxHull box = b3MakeBoxHull( 4000.0f, 1.0f, 4000.0f );
		b3CreateHullShape( ground, &shapeDef, &box.base );
	}

	nbWorldDef def = nbDefaultWorldDef();
	def.physicsWorld = physics;
	def.workerCount = threads;
	def.taskSystem = pool;
	def.asyncStep = false;
	nbWorldId world = nbCreateWorld( &def );

	nbBoneDef bones[BONES];
	float stand = nbMakeHumanoidBones( 1.8f, 74.0f, bones, BONES );
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = BONES;
	rig.selfCollision = selfCollision != 0;
	nbFigureDef figureDef = nbDefaultFigureDef();
	figureDef.rig = &rig;
	figureDef.standHeight = stand;
	b3Pos root = m->transforms[0].p;
	figureDef.position = b3ToPos( ( b3Vec3 ){ (float)root.x, m->groundHeight, (float)root.z } );
	nbFigureId figure = nbCreateFigure( world, &figureDef );

	nbTrackMotion motion = { m->transforms, m->velocities, m->spins, m->frames, m->frameRate, m->groundHeight };
	int fine = nbFigure_IsValid( figure ) && nbFigure_TrackMotion( figure, tracker, &motion );
	r->lost = -1.0f;
	r->farthest = 0.0f;
	int steps = (int)( seconds * 60.0f + 0.5f );
	if ( fine )
	{
		WritePose( poses, figure );
		fine = score == NULL || MeasurePose( figure, score, true );
	}
	for ( int step = 0; fine && step < steps; ++step )
	{
		nbWorld_Step( world, 1.0f / 60.0f, 4 );
		if ( step % 2 == 1 )
		{
			// a decision every second step, taken from the bones as they are now
			WritePose( poses, figure );
		}
		if ( score != NULL )
		{
			fine = MeasurePose( figure, score, step % 2 == 1 );
			continue;
		}
		float error = nbFigure_GetTrackError( figure );
		if ( r->lost < 0.0f && error > 0.5f )
		{
			r->lost = nbFigure_GetTrackTime( figure );
		}
		if ( r->lost < 0.0f )
		{
			r->farthest = fmaxf( r->farthest, error );
		}
	}
	r->end = nbFigure_GetTrackError( figure );
	for ( int i = 0; i < BONES; ++i )
	{
		r->places[i] = b3Body_GetPosition( nbFigure_GetBody( figure, i ) );
		fine = fine && isfinite( r->places[i].x ) && isfinite( r->places[i].y ) && isfinite( r->places[i].z );
	}

	nbDestroyWorld( world );
	b3DestroyWorld( physics );
	if ( mesh != NULL )
	{
		b3DestroyMesh( mesh );
	}
	if ( pool != NULL )
	{
		nbDestroyTaskSystem( pool );
	}
	return fine;
}

static int Verify( const nbTracker* tracker, const Motion* m, float seconds, float length, const char* posePath )
{
	// One decision of the network alone, from the first frame of the motion
	int dofs = nbTracker_GetDofCount( tracker );
	float* previous = calloc( (size_t)dofs, sizeof( float ) );
	float* targets = malloc( (size_t)dofs * sizeof( float ) );
	int repeats = 60;
	uint64_t start = b3GetTicks();
	for ( int k = 0; k < repeats; ++k )
	{
		nbTracker_Act( tracker, m->raw, m->raw + ( m->frames > 1 ? BONES * BODY : 0 ), m->groundHeight, previous, NULL, NULL, targets );
	}
	double decisionMs = (double)b3GetMilliseconds( start ) / (double)repeats;
	free( previous );
	free( targets );

	Result a, b, c;
	FILE* poses = posePath != NULL ? fopen( posePath, "wb" ) : NULL;
	start = b3GetTicks();
	int fine = Run( tracker, m, seconds, 1, poses, &a, NULL );
	double run = 0.001 * (double)b3GetMilliseconds( start );
	if ( poses != NULL )
	{
		fclose( poses );
	}
	fine = fine && Run( tracker, m, seconds, 1, NULL, &b, NULL ) && Run( tracker, m, seconds, 4, NULL, &c, NULL );
	if ( fine == 0 )
	{
		printf( "the figure could not track the motion or left the numbers\n" );
		return 1;
	}
	int again = memcmp( a.places, b.places, sizeof( a.places ) ) == 0;
	int threads = memcmp( a.places, c.places, sizeof( a.places ) ) == 0;
	const char* ground = flatMesh ? "a mesh" : "a box";
	if ( a.lost < 0.0f )
	{
		printf( "on %s the figure tracks the motion for all of %.2f s of its %.2f s within 0.5 m, at most %.3f m away\n",
				ground, (double)seconds, (double)length, (double)a.farthest );
	}
	else
	{
		printf( "on %s the figure tracks the motion for %.2f s of its %.2f s within 0.5 m, at most %.3f m away until then\n",
				ground, (double)a.lost, (double)length, (double)a.farthest );
	}
	printf( "one decision of the network %.2f ms, %.1f s of the world in %.2f s; at the end %.2f m from the motion; a second "
			"run the same to the bit: %s, with four threads: %s\n",
			decisionMs, (double)seconds, run, (double)a.end, again ? "yes" : "no", threads ? "yes" : "no" );

	return again && threads ? 0 : 1;
}

int main( int argc, char** argv )
{
	// --box anywhere puts the figure on a box instead of the mesh of the training, --no-self-collision lets its bones
	// pass through each other
	const char* args[4] = { NULL, NULL, NULL, NULL };
	int count = 0;
	bool scoreOnly = false;
	for ( int i = 1; i < argc; ++i )
	{
		if ( strcmp( argv[i], "--box" ) == 0 )
		{
			flatMesh = 0;
		}
		else if ( strcmp( argv[i], "--no-self-collision" ) == 0 )
		{
			selfCollision = 0;
		}
		else if ( strcmp( argv[i], "--score" ) == 0 )
		{
			scoreOnly = true;
		}
		else if ( count < 4 )
		{
			args[count++] = argv[i];
		}
	}
	if ( count < 2 || ( scoreOnly && count > 3 ) )
	{
		printf( "nebenan_track_check tracker.bin motion.bin [seconds [poses]] [--box] [--no-self-collision] [--score]: the files of "
				"export_tracker.py\n" );
		return 1;
	}
	size_t networkSize = 0, motionSize = 0;
	unsigned char* network = ReadFile( args[0], &networkSize );
	unsigned char* motionData = ReadFile( args[1], &motionSize );
	nbTracker* tracker = network != NULL ? nbCreateTracker( network, networkSize ) : NULL;
	Motion m = { 0 };
	if ( tracker == NULL || motionData == NULL || ReadMotion( motionData, motionSize, &m ) == 0 )
	{
		printf( "the library does not take %s\n", tracker == NULL ? args[0] : args[1] );
		return 1;
	}
	float length = (float)( m.frames - 1 ) / m.frameRate;
	float seconds = count > 2 ? (float)atof( args[2] ) : length;

	int result;
	if ( !isfinite( seconds ) || seconds < 0.0f )
	{
		result = 1;
	}
	else if ( scoreOnly )
	{
		Result run;
		Score score = { 0 };
		result = Run( tracker, &m, seconds, 1, NULL, &run, &score ) ? 0 : 2;
		if ( result == 0 )
		{
			printf( "{\"mean\":%.12g,\"peak\":%.9g}\n", score.sum / ( BONES * (double)score.samples ), (double)score.peak );
		}
	}
	else
	{
		result = Verify( tracker, &m, seconds, length, args[3] );
	}
	nbDestroyTracker( tracker );
	free( network );
	free( motionData );
	free( m.raw );
	free( m.transforms );
	free( m.velocities );
	free( m.spins );
	return result;
}

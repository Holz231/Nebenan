// SPDX-License-Identifier: MIT

// A bank of recorded motions, F101 in the roadmap, see motion_bank.c: the file as tools/protomotions/export_bank.py
// writes it, here two small motions made up in place, taken whole and only as it is meant, every frame back to the bit,
// and the features the bank finds frames by, the same on every load. That a bank of 100STYLE loads checks
// tools/protomotions/sim/bank_check.c.

#include "test_macros.h"

#include "figure.h"
#include "world.h"

#include "nebenan/nebenan.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BANK_BONES nb_humanoidBoneCount
#define BANK_WIDTH ( 3 + 4 + 4 * ( BANK_BONES - 1 ) + 2 )

typedef struct BankFile
{
	unsigned char* data;
	size_t size;
	int frames[2];
} BankFile;

// Two motions at 30 frames a second: the first goes ahead along +z at the given speed, upright, in the rest pose, the
// feet standing in turns; the second stands, turned a quarter to the left or as the first faces
static void MakeBankFileOf( BankFile* file, int walkFrames, int standFrames, float speed, bool turned )
{
	file->frames[0] = walkFrames;
	file->frames[1] = standFrames;
	int total = file->frames[0] + file->frames[1];
	int head[4] = { 1, BANK_BONES, 2, 0 };
	float rate = 30.0f;
	file->size = 8 + sizeof( head ) + sizeof( float ) + 2 * ( sizeof( int ) + 32 ) + sizeof( float ) * BANK_WIDTH * (size_t)total;
	file->data = calloc( 1, file->size );
	unsigned char* p = file->data;
	memcpy( p, "NBBANK01", 8 );
	memcpy( p + 8, head, sizeof( head ) );
	memcpy( p + 24, &rate, sizeof( float ) );
	const char* names[2] = { "Test_FW", "Test_ID" };
	for ( int m = 0; m < 2; ++m )
	{
		memcpy( p + 28 + m * 36, &file->frames[m], sizeof( int ) );
		memcpy( p + 28 + m * 36 + 4, names[m], strlen( names[m] ) );
	}
	float* f = (float*)( p + 28 + 2 * 36 );
	for ( int i = 0; i < total; ++i )
	{
		float* row = f + (size_t)i * BANK_WIDTH;
		bool walk = i < file->frames[0];
		row[0] = 0.0f;
		row[1] = 0.98f;
		row[2] = walk ? speed * (float)i / 30.0f : 0.0f;
		// A quarter turn about up, x y z w
		row[3] = 0.0f;
		row[4] = walk || turned == false ? 0.0f : 0.70710678f;
		row[5] = 0.0f;
		row[6] = walk || turned == false ? 1.0f : 0.70710678f;
		for ( int b = 1; b < BANK_BONES; ++b )
		{
			row[7 + 4 * ( b - 1 ) + 3] = 1.0f;
		}
		row[BANK_WIDTH - 2] = walk ? (float)( ( i / 10 ) % 2 ) : 1.0f;
		row[BANK_WIDTH - 1] = walk ? (float)( 1 - ( i / 10 ) % 2 ) : 1.0f;
	}
}

// The bank of most tests: it walks at 1 m/s for 40 frames and stands for 5, turned a quarter to the left
static void MakeBankFile( BankFile* file )
{
	MakeBankFileOf( file, 40, 5, 1.0f, true );
}

// The file is taken whole and only as it is meant, and every frame comes back as the file has it
static int BankFileTest( void )
{
	BankFile file;
	MakeBankFile( &file );

	ENSURE( nbCreateMotionBank( NULL, file.size ) == NULL );
	ENSURE( nbCreateMotionBank( file.data, file.size - 4 ) == NULL );
	ENSURE( nbCreateMotionBank( file.data, 20 ) == NULL );
	unsigned char* copy = malloc( file.size );
	memcpy( copy, file.data, file.size );
	copy[7] = '2';
	ENSURE( nbCreateMotionBank( copy, file.size ) == NULL );
	memcpy( copy, file.data, file.size );
	int bones = 12;
	memcpy( copy + 12, &bones, sizeof( int ) );
	ENSURE( nbCreateMotionBank( copy, file.size ) == NULL );
	memcpy( copy, file.data, file.size );
	float nan = NAN;
	memcpy( copy + file.size - 8, &nan, sizeof( float ) );
	ENSURE( nbCreateMotionBank( copy, file.size ) == NULL );
	free( copy );

	nbMotionBank* bank = nbCreateMotionBank( file.data, file.size );
	ENSURE( bank != NULL );
	nbMotionBankInfo info = nbMotionBank_GetInfo( bank );
	ENSURE( info.motionCount == 2 );
	ENSURE( info.frameCount == 45 );
	ENSURE( info.frameRate == 30.0f );
	// A frame with a whole second of its motion ahead of it: the first 10 of the walk, none of the 5 that stand
	ENSURE( info.searchCount == 10 );
	// The rest pose lies within every limit
	ENSURE( info.pastCount == 0 );
	ENSURE( info.bytes > sizeof( float ) * BANK_WIDTH * 45 );
	ENSURE( strcmp( nbMotionBank_GetMotionName( bank, 0 ), "Test_FW" ) == 0 );
	ENSURE( strcmp( nbMotionBank_GetMotionName( bank, 1 ), "Test_ID" ) == 0 );
	ENSURE( nbMotionBank_GetMotionName( bank, 2 ) == NULL );
	ENSURE( nbMotionBank_GetMotionStart( bank, 1 ) == 40 );
	ENSURE( nbMotionBank_GetMotionFrames( bank, 1 ) == 5 );

	const float* f = (const float*)( file.data + 28 + 2 * 36 );
	for ( int i = 0; i < info.frameCount; ++i )
	{
		b3Quat rotations[BANK_BONES];
		b3Transform root;
		bool feet[2];
		ENSURE( nbMotionBank_GetFrame( bank, i, rotations, BANK_BONES, &root, feet ) );
		const float* row = f + (size_t)i * BANK_WIDTH;
		ENSURE( memcmp( &root.p.x, row + 0, sizeof( float ) ) == 0 );
		ENSURE( memcmp( &root.p.z, row + 2, sizeof( float ) ) == 0 );
		ENSURE( memcmp( &root.q.v.y, row + 4, sizeof( float ) ) == 0 );
		ENSURE( memcmp( &root.q.s, row + 6, sizeof( float ) ) == 0 );
		ENSURE( rotations[0].s == 1.0f && rotations[BANK_BONES - 1].s == 1.0f );
		ENSURE( feet[0] == ( row[BANK_WIDTH - 2] > 0.5f ) && feet[1] == ( row[BANK_WIDTH - 1] > 0.5f ) );
	}
	ENSURE( nbMotionBank_GetFrame( bank, 45, NULL, 0, NULL, NULL ) == false );
	ENSURE( nbMotionBank_GetFrame( bank, -1, NULL, 0, NULL, NULL ) == false );

	nbDestroyMotionBank( bank );
	free( file.data );
	return 0;
}

// The features of the walk are where it goes, and every load works them out to the bit alike
static int BankFeatureTest( void )
{
	BankFile file;
	MakeBankFile( &file );
	nbMotionBank* bank = nbCreateMotionBank( file.data, file.size );
	nbMotionBank* again = nbCreateMotionBank( file.data, file.size );
	ENSURE( bank != NULL && again != NULL );

	float features[NB_BANK_FEATURES];
	bool search;
	ENSURE( nbMotionBank_GetFeatures( bank, 5, features, NB_BANK_FEATURES, &search ) );
	ENSURE( search );
	// A third, two thirds and a whole second ahead it is that far ahead, facing ahead
	for ( int a = 0; a < 3; ++a )
	{
		ENSURE_SMALL( features[4 * a + 0], 1.0e-6f );
		ENSURE_SMALL( features[4 * a + 1] - (float)( a + 1 ) / 3.0f, 1.0e-5f );
		ENSURE_SMALL( features[4 * a + 2], 1.0e-6f );
		ENSURE_SMALL( features[4 * a + 3] - 1.0f, 1.0e-6f );
	}
	// The left foot on its left, the right one on its right, both near the ground, neither moving but with the root
	ENSURE( features[12] > 0.05f && features[15] < -0.05f );
	ENSURE_SMALL( features[12] + features[15], 1.0e-5f );
	ENSURE( features[13] < 0.2f && features[16] < 0.2f );
	ENSURE_SMALL( features[20] - 1.0f, 1.0e-4f );
	ENSURE_SMALL( features[23] - 1.0f, 1.0e-4f );
	// The root goes ahead at 1 m/s
	ENSURE_SMALL( features[24], 1.0e-5f );
	ENSURE_SMALL( features[26] - 1.0f, 1.0e-4f );

	// Nearer the end it looks ahead to the last frame and is no frame to go on from
	ENSURE( nbMotionBank_GetFeatures( bank, 30, features, NB_BANK_FEATURES, &search ) );
	ENSURE( search == false );
	ENSURE_SMALL( features[9] - 9.0f / 30.0f, 1.0e-5f );

	// The turned stand: it faces its own ahead, and goes nowhere
	ENSURE( nbMotionBank_GetFeatures( bank, 42, features, NB_BANK_FEATURES, &search ) );
	ENSURE( search == false );
	ENSURE_SMALL( features[3] - 1.0f, 1.0e-5f );
	ENSURE_SMALL( features[1], 1.0e-6f );
	ENSURE_SMALL( features[26], 1.0e-6f );

	nbMotionBankInfo info = nbMotionBank_GetInfo( bank );
	for ( int i = 0; i < info.frameCount; ++i )
	{
		float a[NB_BANK_FEATURES], b[NB_BANK_FEATURES];
		ENSURE( nbMotionBank_GetFeatures( bank, i, a, NB_BANK_FEATURES, NULL ) );
		ENSURE( nbMotionBank_GetFeatures( again, i, b, NB_BANK_FEATURES, NULL ) );
		ENSURE( memcmp( a, b, sizeof( a ) ) == 0 );
	}

	nbDestroyMotionBank( bank );
	nbDestroyMotionBank( again );
	free( file.data );
	return 0;
}

// A steered figure that walks after the made-up bank, see nbFigure_SetMotionBank: steered ahead at 1 m/s for two
// seconds it goes ahead as the walk of the bank goes, stands animated throughout, and its bones end alike to the bit
// in a second run and with four threads. The search of round 261, NB_MATCH_REWIND and NB_MATCH_START, changed the hash
// from 0x72cd1d14, the way the same. Since training 6 it looks for its first frame from the body it has and its way
// ahead changes no faster than 3 m/s2, which changed it from 0x3f1f5fef.
#define NB_EXPECTED_MATCH_HASH 0x1b6367beu

static uint32_t RunMatchScenario( int threadCount, float* ahead, int* animated )
{
	BankFile file;
	MakeBankFile( &file );
	nbMotionBank* bank = nbCreateMotionBank( file.data, file.size );
	free( file.data );

	b3WorldDef worldDef = b3DefaultWorldDef();
	nbTaskSystem* pool = NULL;
	if ( threadCount > 1 )
	{
		pool = nbCreateTaskSystem( threadCount - 1 );
		worldDef.workerCount = (uint32_t)threadCount;
		worldDef.enqueueTask = nbEnqueueTask;
		worldDef.finishTask = nbFinishTask;
		worldDef.userTaskContext = pool;
	}
	b3WorldId physics = b3CreateWorld( &worldDef );
	b3BodyDef bodyDef = b3DefaultBodyDef();
	bodyDef.position = ( b3Vec3 ){ 0.0f, -1.0f, 0.0f };
	b3BoxHull box = b3MakeBoxHull( 50.0f, 1.0f, 50.0f );
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	b3CreateHullShape( b3CreateBody( physics, &bodyDef ), &shapeDef, &box.base );
	nbWorldDef def = nbDefaultWorldDef();
	def.physicsWorld = physics;
	def.workerCount = threadCount;
	def.taskSystem = pool;
	nbWorldId world = nbCreateWorld( &def );

	nbBoneDef bones[BANK_BONES];
	float stand = nbMakeHumanoidBones( 1.8f, 74.0f, bones, BANK_BONES );
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = BANK_BONES;
	nbFigureDef figureDef = nbDefaultFigureDef();
	figureDef.rig = &rig;
	figureDef.standHeight = stand;
	figureDef.steered = true;
	nbFigureId figure = nbCreateFigure( world, &figureDef );
	nbFigure_SetMotionBank( figure, bank );

	b3Pos start = b3Body_GetPosition( nbFigure_GetBody( figure, 0 ) );
	nbSteer steer = { { 0.0f, 0.0f, 1.0f }, 0.0f, true, false };
	*animated = 1;
	for ( int step = 0; step < 120; ++step )
	{
		nbFigure_Steer( figure, &steer );
		nbWorld_Step( world, 1.0f / 60.0f, 4 );
		*animated = *animated && nbFigure_GetState( figure ) == nb_figureAnimated;
	}
	b3Pos end = b3Body_GetPosition( nbFigure_GetBody( figure, 0 ) );
	*ahead = (float)( end.z - start.z );

	uint32_t hash = 2166136261u;
	for ( int i = 0; i < BANK_BONES; ++i )
	{
		b3WorldTransform t = b3Body_GetTransform( nbFigure_GetBody( figure, i ) );
		const unsigned char* bytes = (const unsigned char*)&t;
		for ( size_t k = 0; k < sizeof( t ); ++k )
		{
			hash = ( hash ^ bytes[k] ) * 16777619u;
		}
	}
	nbDestroyWorld( world );
	b3DestroyWorld( physics );
	if ( pool != NULL )
	{
		nbDestroyTaskSystem( pool );
	}
	nbDestroyMotionBank( bank );
	return hash;
}

static int MatchFigureTest( void )
{
	float ahead, again, four;
	int animated, animatedAgain, animatedFour;
	uint32_t one = RunMatchScenario( 1, &ahead, &animated );
	uint32_t second = RunMatchScenario( 1, &again, &animatedAgain );
	uint32_t threads = RunMatchScenario( 4, &four, &animatedFour );
	printf( "  match hash: 0x%08x, %.3f m ahead\n", one, (double)ahead );
	ENSURE( animated && animatedAgain && animatedFour );
	// The walk of the bank goes 1 m/s: in two seconds about two meters ahead
	ENSURE( ahead > 1.0f && ahead < 2.2f );
	ENSURE( one == second );
	ENSURE( one == threads );
	ENSURE( one == NB_EXPECTED_MATCH_HASH );
	return 0;
}

// A figure that stands and is given a bank looks for its first frame from the body it has, see nbMatchOwnFeatures:
// steered nowhere after a bank that runs at 3 m/s and stands, it stays where it is. Looking from the first frame of the
// bank, which runs, it went 1.45 m ahead in that half second.
static float RunMatchFreshScenario( float steerAhead, int steps )
{
	BankFile file;
	MakeBankFileOf( &file, 60, 60, 3.0f, false );
	nbMotionBank* bank = nbCreateMotionBank( file.data, file.size );
	free( file.data );

	b3WorldDef worldDef = b3DefaultWorldDef();
	b3WorldId physics = b3CreateWorld( &worldDef );
	b3BodyDef bodyDef = b3DefaultBodyDef();
	bodyDef.position = ( b3Vec3 ){ 0.0f, -1.0f, 0.0f };
	b3BoxHull box = b3MakeBoxHull( 50.0f, 1.0f, 50.0f );
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	b3CreateHullShape( b3CreateBody( physics, &bodyDef ), &shapeDef, &box.base );
	nbWorldDef def = nbDefaultWorldDef();
	def.physicsWorld = physics;
	nbWorldId world = nbCreateWorld( &def );

	nbBoneDef bones[BANK_BONES];
	float stand = nbMakeHumanoidBones( 1.8f, 74.0f, bones, BANK_BONES );
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = BANK_BONES;
	nbFigureDef figureDef = nbDefaultFigureDef();
	figureDef.rig = &rig;
	figureDef.standHeight = stand;
	figureDef.steered = true;
	nbFigureId figure = nbCreateFigure( world, &figureDef );

	nbFigure_SetMotionBank( figure, bank );
	nbSteer steer = { { 0.0f, 0.0f, steerAhead }, 0.0f, true, false };
	b3Pos start = b3Body_GetPosition( nbFigure_GetBody( figure, 0 ) );
	for ( int step = 0; step < steps; ++step )
	{
		nbFigure_Steer( figure, &steer );
		nbWorld_Step( world, 1.0f / 60.0f, 4 );
	}
	b3Pos end = b3Body_GetPosition( nbFigure_GetBody( figure, 0 ) );
	nbDestroyWorld( world );
	b3DestroyWorld( physics );
	nbDestroyMotionBank( bank );
	return (float)( end.z - start.z );
}

static int MatchFreshTest( void )
{
	float stood = RunMatchFreshScenario( 0.0f, 30 );
	printf( "  given a bank it stood %.3f m ahead after half a second\n", (double)stood );
	ENSURE( fabsf( stood ) < 0.02f );
	return 0;
}

// The way ahead of a search changes its velocity no faster than 3 m/s2, NB_MATCH_ACCEL in figure_match.c: running
// ahead at 2.5 m/s and turned around, it gets to 2.5 m/s backward in about a second and a half and never by more than
// 3 m/s2 in a step of 1/30 s; a small change still eases with the time constant of 0.1 s, a third of the way in such a
// step
static int MatchEaseTest( void )
{
	const float dt = 1.0f / 30.0f;
	float vx = 0.0f, vz = 2.5f;
	int steps = 0;
	while ( vz > -2.45f && steps < 100 )
	{
		float before = vz;
		nbMatchEaseVelocity( &vx, &vz, 0.0f, -2.5f, dt );
		ENSURE( before - vz <= 3.0f * dt * 1.0001f );
		ENSURE( vx == 0.0f );
		steps += 1;
	}
	printf( "  turned around in %d steps of 1/30 s\n", steps );
	// 4.7 m/s at 3 m/s2 in 47 steps, then the time constant takes the last 0.3 m/s to 0.05 in 5 more
	ENSURE( steps >= 49 && steps <= 55 );

	float sx = 0.0f, sz = 1.0f;
	nbMatchEaseVelocity( &sx, &sz, 0.0f, 1.1f, dt );
	ENSURE( fabsf( sz - ( 1.0f + 0.1f / 3.0f ) ) < 1.0e-6f );
	return 0;
}

// How long until a figure looks in its bank again, as the library keeps it
static float MatchClock( nbWorldId world, nbFigureId figure )
{
	return ( nbGetWorldFromId( world )->figures.data + ( figure.index1 - 1 ) )->matchClock;
}

// A figure after a bank that walks at 1.5 m/s and stands, see NB_MATCH_STEERED in figure_match.c: it stands, steered
// nowhere, for wait updates of 1/60 s and is then steered as given. Tells after how many updates so steered it looked
// in its bank again, which sets the time until it looks next to its period, 0 where it did not within a quarter of a
// second.
static int RunMatchSteeredScenario( int wait, nbSteer then )
{
	BankFile file;
	MakeBankFileOf( &file, 90, 60, 1.5f, false );
	nbMotionBank* bank = nbCreateMotionBank( file.data, file.size );
	free( file.data );

	b3WorldDef worldDef = b3DefaultWorldDef();
	b3WorldId physics = b3CreateWorld( &worldDef );
	b3BodyDef bodyDef = b3DefaultBodyDef();
	bodyDef.position = ( b3Vec3 ){ 0.0f, -1.0f, 0.0f };
	b3BoxHull box = b3MakeBoxHull( 50.0f, 1.0f, 50.0f );
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	b3CreateHullShape( b3CreateBody( physics, &bodyDef ), &shapeDef, &box.base );
	nbWorldDef def = nbDefaultWorldDef();
	def.physicsWorld = physics;
	nbWorldId world = nbCreateWorld( &def );

	nbBoneDef bones[BANK_BONES];
	float stand = nbMakeHumanoidBones( 1.8f, 74.0f, bones, BANK_BONES );
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = BANK_BONES;
	nbFigureDef figureDef = nbDefaultFigureDef();
	figureDef.rig = &rig;
	figureDef.standHeight = stand;
	figureDef.steered = true;
	nbFigureId figure = nbCreateFigure( world, &figureDef );
	nbFigure_SetMotionBank( figure, bank );

	nbSteer still = { { 0.0f, 0.0f, 0.0f }, 0.0f, false, false };
	for ( int step = 0; step < wait; ++step )
	{
		nbFigure_Steer( figure, &still );
		nbWorld_Step( world, 1.0f / 60.0f, 4 );
	}
	int looked = 0;
	for ( int step = 1; step <= 15 && looked == 0; ++step )
	{
		nbFigure_Steer( figure, &then );
		nbWorld_Step( world, 1.0f / 60.0f, 4 );
		looked = MatchClock( world, figure ) == 0.15f ? step : 0;
	}
	nbDestroyWorld( world );
	b3DestroyWorld( physics );
	nbDestroyMotionBank( bank );
	return looked;
}

// Steered clearly elsewhere, a figure looks in its bank again within 0.05 s, in the third update of 1/60 s, instead of
// when its period of 0.15 s is over, which takes ten such updates: steered from standing to walk at 1.5 m/s or to hold
// a heading half a radian away, wherever in its period that comes. Steered 0.2 m/s or 0.2 radians elsewhere, or to face
// where it goes, which standing asks nothing of it, it looks when it would have.
static int MatchSteeredTest( void )
{
	nbSteer still = { { 0.0f, 0.0f, 0.0f }, 0.0f, false, false };
	nbSteer walk = { { 0.0f, 0.0f, 1.5f }, 0.0f, false, false };
	nbSteer creep = { { 0.0f, 0.0f, 0.2f }, 0.0f, false, false };
	nbSteer turned = { { 0.0f, 0.0f, 0.0f }, 0.5f, false, false };
	nbSteer leaned = { { 0.0f, 0.0f, 0.0f }, 0.2f, false, false };
	nbSteer facing = { { 0.0f, 0.0f, 0.0f }, 0.0f, true, false };
	int latest = 0, latestStill = 0;
	for ( int wait = 11; wait < 21; ++wait )
	{
		int asBefore = RunMatchSteeredScenario( wait, still );
		ENSURE( asBefore >= 1 && asBefore <= 10 );
		latestStill = asBefore > latestStill ? asBefore : latestStill;

		int soonest = asBefore < 3 ? asBefore : 3;
		int walking = RunMatchSteeredScenario( wait, walk );
		ENSURE( walking == soonest );
		ENSURE( RunMatchSteeredScenario( wait, turned ) == soonest );
		latest = walking > latest ? walking : latest;

		ENSURE( RunMatchSteeredScenario( wait, creep ) == asBefore );
		ENSURE( RunMatchSteeredScenario( wait, leaned ) == asBefore );
		ENSURE( RunMatchSteeredScenario( wait, facing ) == asBefore );
	}
	printf( "  steered elsewhere it looked again after %d updates at the latest, steered as before after %d\n", latest,
			latestStill );
	ENSURE( latest == 3 );
	ENSURE( latestStill == 10 );
	return 0;
}

// A bank to get up after, see nbFigure_SetGetUp, made of the get-up clips of the library, on the back and on the front,
// sampled at 30 frames a second: no recording needed, as tools/protomotions/export_cmu.py --bank writes one of CMU
static void MakeGetUpBankFile( BankFile* file )
{
	nbFigureClip which[2] = { nb_clipGetUpBack, nb_clipGetUpFront };
	static nbKeyframe keyframes[2][NB_HUMANOID_CLIP_KEYFRAMES];
	static b3Quat rotations[2][NB_HUMANOID_CLIP_KEYFRAMES * BANK_BONES];
	nbClipDef clips[2];
	int frames[2];
	for ( int m = 0; m < 2; ++m )
	{
		int count = nbMakeHumanoidClip( which[m], 1.8f, keyframes[m], rotations[m], NB_HUMANOID_CLIP_KEYFRAMES, &clips[m] );
		frames[m] = (int)( keyframes[m][count - 1].time * 30.0f ) + 1;
	}
	file->frames[0] = frames[0];
	file->frames[1] = frames[1];
	int total = frames[0] + frames[1];
	int head[4] = { 1, BANK_BONES, 2, 0 };
	float rate = 30.0f;
	file->size = 8 + sizeof( head ) + sizeof( float ) + 2 * ( sizeof( int ) + 32 ) + sizeof( float ) * BANK_WIDTH * (size_t)total;
	file->data = calloc( 1, file->size );
	unsigned char* p = file->data;
	memcpy( p, "NBBANK01", 8 );
	memcpy( p + 8, head, sizeof( head ) );
	memcpy( p + 24, &rate, sizeof( float ) );
	const char* names[2] = { "GetUpBack", "GetUpFront" };
	float* row = (float*)( p + 28 + 2 * 36 );
	for ( int m = 0; m < 2; ++m )
	{
		memcpy( p + 28 + m * 36, &frames[m], sizeof( int ) );
		memcpy( p + 28 + m * 36 + 4, names[m], strlen( names[m] ) );
		for ( int k = 0; k < frames[m]; ++k, row += BANK_WIDTH )
		{
			b3Quat pose[BANK_BONES];
			b3Transform root;
			nbSampleClip( &clips[m], (float)k / 30.0f, pose, &root, BANK_BONES );
			row[0] = root.p.x;
			row[1] = root.p.y;
			row[2] = root.p.z;
			row[3] = root.q.v.x;
			row[4] = root.q.v.y;
			row[5] = root.q.v.z;
			row[6] = root.q.s;
			for ( int b = 1; b < BANK_BONES; ++b )
			{
				float* q = row + 7 + 4 * ( b - 1 );
				q[0] = pose[b].v.x;
				q[1] = pose[b].v.y;
				q[2] = pose[b].v.z;
				q[3] = pose[b].s;
			}
		}
	}
}

// A steered figure knocked down that gets up after a bank to get up after, see nbFigure_SetGetUp, E11: it never goes
// through the get-up clips of the library (nb_figureGettingUp), stands again with its pelvis high, walks after its bank
// afterwards, steered at 1 m/s for two seconds two seconds after it got up, and its bones end alike to the bit in a
// second run and with four threads. Without the bank it gets up with the clips as before. It gets up facing as it lay,
// so the walk goes as far but not along +z: the distance over the ground counts.
#define NB_EXPECTED_GETUP_HASH 0x617b8864u

unsigned char* MakeTestTrackerFile( size_t* size );

// Where the figure stood animated again, after the bank to get up after or the clips, what nbFigure_CheckTracker said
// of the made-up network of test_track.c, and after the bank whether nbFigure_TrackAnimation took it: getting up
// after recordings without a network it does not, until it stands
static uint32_t RunGetUpScenario( int threadCount, bool afterBank, int* sawClips, float* high, float* ahead, int* getUps,
								  nbTrackFit* fit, bool* took )
{
	size_t probeSize;
	unsigned char* probeFile = MakeTestTrackerFile( &probeSize );
	nbTracker* probe = nbCreateTracker( probeFile, probeSize );
	free( probeFile );
	*fit = nb_trackFits;
	*took = false;
	BankFile file;
	MakeBankFile( &file );
	nbMotionBank* bank = nbCreateMotionBank( file.data, file.size );
	free( file.data );
	BankFile getUpFile;
	MakeGetUpBankFile( &getUpFile );
	nbMotionBank* getUp = nbCreateMotionBank( getUpFile.data, getUpFile.size );
	free( getUpFile.data );

	b3WorldDef worldDef = b3DefaultWorldDef();
	nbTaskSystem* pool = NULL;
	if ( threadCount > 1 )
	{
		pool = nbCreateTaskSystem( threadCount - 1 );
		worldDef.workerCount = (uint32_t)threadCount;
		worldDef.enqueueTask = nbEnqueueTask;
		worldDef.finishTask = nbFinishTask;
		worldDef.userTaskContext = pool;
	}
	b3WorldId physics = b3CreateWorld( &worldDef );
	b3BodyDef bodyDef = b3DefaultBodyDef();
	bodyDef.position = ( b3Vec3 ){ 0.0f, -1.0f, 0.0f };
	b3BoxHull box = b3MakeBoxHull( 50.0f, 1.0f, 50.0f );
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	b3CreateHullShape( b3CreateBody( physics, &bodyDef ), &shapeDef, &box.base );
	nbWorldDef def = nbDefaultWorldDef();
	def.physicsWorld = physics;
	def.workerCount = threadCount;
	def.taskSystem = pool;
	nbWorldId world = nbCreateWorld( &def );

	nbBoneDef bones[BANK_BONES];
	float stand = nbMakeHumanoidBones( 1.8f, 74.0f, bones, BANK_BONES );
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = BANK_BONES;
	nbFigureDef figureDef = nbDefaultFigureDef();
	figureDef.rig = &rig;
	figureDef.standHeight = stand;
	figureDef.steered = true;
	nbFigureId figure = nbCreateFigure( world, &figureDef );
	nbFigure_SetMotionBank( figure, bank );
	if ( afterBank )
	{
		nbFigure_SetGetUp( figure, getUp, NULL );
	}

	nbSteer still = { { 0.0f, 0.0f, 0.0f }, 0.0f, true, false };
	nbSteer walk = { { 0.0f, 0.0f, 1.0f }, 0.0f, true, false };
	*sawClips = 0;
	*high = 0.0f;
	bool fell = false, up = false;
	int upAt = -1;
	b3Pos from = b3Pos_zero;
	for ( int step = 0; step < 1500; ++step )
	{
		if ( step == 60 )
		{
			nbFigure_Knockdown( figure );
		}
		nbFigureState state = nbFigure_GetState( figure );
		fell = fell || state == nb_figureRagdoll;
		*sawClips = *sawClips || state == nb_figureGettingUp;
		if ( fell && up == false && state == nb_figureAnimated )
		{
			up = true;
			upAt = step;
			*fit = nbFigure_CheckTracker( figure, probe );
			*took = afterBank && nbFigure_TrackAnimation( figure, probe );
		}
		// Two seconds after it got up it is steered ahead for two seconds
		bool walking = up && step >= upAt + 360;
		if ( up && step == upAt + 360 )
		{
			from = b3Body_GetPosition( nbFigure_GetBody( figure, 0 ) );
		}
		nbFigure_Steer( figure, walking ? &walk : &still );
		nbWorld_Step( world, 1.0f / 60.0f, 4 );
		if ( up && step < upAt + 360 )
		{
			*high = b3MaxFloat( *high, (float)b3Body_GetPosition( nbFigure_GetBody( figure, 0 ) ).y );
		}
		if ( up && step == upAt + 480 )
		{
			break;
		}
	}
	b3Pos to = b3Body_GetPosition( nbFigure_GetBody( figure, 0 ) );
	*ahead = up ? sqrtf( (float)( ( to.x - from.x ) * ( to.x - from.x ) + ( to.z - from.z ) * ( to.z - from.z ) ) ) : 0.0f;
	*getUps = nbFigure_GetInfo( figure ).getUpCount;

	uint32_t hash = 2166136261u;
	for ( int i = 0; i < BANK_BONES; ++i )
	{
		b3WorldTransform t = b3Body_GetTransform( nbFigure_GetBody( figure, i ) );
		const unsigned char* bytes = (const unsigned char*)&t;
		for ( size_t k = 0; k < sizeof( t ); ++k )
		{
			hash = ( hash ^ bytes[k] ) * 16777619u;
		}
	}
	nbDestroyWorld( world );
	b3DestroyWorld( physics );
	if ( pool != NULL )
	{
		nbDestroyTaskSystem( pool );
	}
	nbDestroyMotionBank( getUp );
	nbDestroyMotionBank( bank );
	nbDestroyTracker( probe );
	return hash;
}

static int GetUpAfterBankTest( void )
{
	int clips, clipsAgain, clipsFour, clipsBefore;
	float high, highAgain, highFour, highBefore, ahead, aheadAgain, aheadFour, aheadBefore;
	int ups, upsAgain, upsFour, upsBefore;
	nbTrackFit fit, fitAgain, fitFour, fitBefore;
	bool took, tookAgain, tookFour, tookBefore;
	uint32_t one = RunGetUpScenario( 1, true, &clips, &high, &ahead, &ups, &fit, &took );
	uint32_t second = RunGetUpScenario( 1, true, &clipsAgain, &highAgain, &aheadAgain, &upsAgain, &fitAgain, &tookAgain );
	uint32_t threads = RunGetUpScenario( 4, true, &clipsFour, &highFour, &aheadFour, &upsFour, &fitFour, &tookFour );
	uint32_t before = RunGetUpScenario( 1, false, &clipsBefore, &highBefore, &aheadBefore, &upsBefore, &fitBefore,
										&tookBefore );
	printf( "  get-up hash: 0x%08x; after the bank the pelvis got %.2f m high, then it walked %.2f m; with the clips "
			"%.2f m and %.2f m over the ground\n",
			one, (double)high, (double)ahead, (double)highBefore, (double)aheadBefore );
	ENSURE( clips == 0 && clipsBefore == 1 );
	ENSURE( ups == 1 && upsBefore == 1 );
	// getting up after the bank without a network the network does not take it; standing after the clips it would
	ENSURE( fit == nb_trackNotStanding && took == false && fitBefore == nb_trackFits );
	ENSURE( high > 0.8f );
	ENSURE( ahead > 1.0f && ahead < 2.2f );
	ENSURE( one == second );
	ENSURE( one == threads );
	ENSURE( one != before );
	ENSURE( one == NB_EXPECTED_GETUP_HASH );
	return 0;
}

int BankTest( void );

int BankTest( void )
{
	RUN_TEST( BankFileTest );
	RUN_TEST( BankFeatureTest );
	RUN_TEST( MatchFigureTest );
	RUN_TEST( MatchFreshTest );
	RUN_TEST( MatchEaseTest );
	RUN_TEST( MatchSteeredTest );
	RUN_TEST( GetUpAfterBankTest );
	return 0;
}

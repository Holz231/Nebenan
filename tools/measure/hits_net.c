// hits_net.c: how often a figure that a network drives falls after the hits the buttons of the demo give it, by
// nbFigure_ApplyHit, standing, walking or running after banks, one after the other. 31 December 2026.
//   hits_net NETWORK IMPULSE KIND SPEED COUNT BURST GAP SEED BANK ...
// IMPULSE in N s; KIND 0 on the chest from the front, 1 on the chest from its right, 2 on the face, 3 on the right
// forearm from behind; SPEED in m/s it walks at, 0 stands; COUNT times a bank, each time BURST hits GAP seconds apart.
// It is hit again once the network has driven it for 1.5 to 2.5 s. Prints the network, IMPULSE, KIND, SPEED, how often
// it was hit, how often it fell within 2 s, its other falls, the seconds without a hit, and of the falls: how many
// began upright (pelvis above 0.8 of its height, chest less than 45 degrees over), and summed the height of the pelvis
// as a share of that before, the lean of the chest in degrees and the seconds since the hit. Last, after how many of
// the hits the animation caught the body within those 2 s, see nbFigureInfo::matchCatches, and how many of the falls
// came after a catch. hits_net.py adds it up.
#include "nebenan/nebenan.h"

#include "box3d/box3d.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STEP ( 1.0f / 60.0f )
#define FALL_WITHIN 2.0f

typedef struct Count
{
	int hits, falls, others, freeSteps, upright, caughtHits, caughtFalls;
	double height, lean, since;
} Count;

static void* ReadFile( const char* path, size_t* size )
{
	FILE* file = fopen( path, "rb" );
	if ( file == NULL )
	{
		return NULL;
	}
	fseek( file, 0, SEEK_END );
	*size = (size_t)ftell( file );
	fseek( file, 0, SEEK_SET );
	void* bytes = malloc( *size );
	*size = fread( bytes, 1, *size, file );
	fclose( file );
	return bytes;
}

static float Draw( uint32_t* seed, float low, float high )
{
	*seed = *seed * 1664525u + 1013904223u;
	return low + ( high - low ) * (float)( *seed >> 8 ) / 16777216.0f;
}

// The hit of a button of the demo, see "Brusttreffer" in demo/demo.cpp
static void Hit( nbFigureId figure, int kind, float impulse )
{
	static const int s_bones[4] = { nb_humanoidChest, nb_humanoidChest, nb_humanoidHead, nb_humanoidForearmRight };
	static const b3Vec3 s_points[4] = {
		{ 0.0f, 0.08f, 0.1f }, { 0.0f, 0.08f, 0.1f }, { 0.0f, 0.08f, 0.09f }, { 0.0f, 0.12f, -0.04f } };
	static const b3Vec3 s_ways[4] = {
		{ 0.0f, 0.0f, -1.0f }, { 1.0f, 0.0f, 0.0f }, { 0.0f, 0.0f, -1.0f }, { 0.0f, 0.0f, 1.0f } };
	b3Vec3 way = b3RotateVector( nbFigure_GetFrame( figure ).q, s_ways[kind] );
	b3Pos point = b3Body_GetWorldPoint( nbFigure_GetBody( figure, s_bones[kind] ), s_points[kind] );
	nbHitDef hit = { 0, s_bones[kind], b3MulSV( impulse, way ), point };
	nbFigure_ApplyHit( figure, &hit );
}

static void Play( const nbTracker* tracker, const nbMotionBank* bank, char** argv, uint32_t seed, Count* count )
{
	float impulse = (float)atof( argv[2] ), speed = (float)atof( argv[4] ), gap = (float)atof( argv[7] );
	int kind = atoi( argv[3] ), most = atoi( argv[5] ), burst = atoi( argv[6] );
	b3WorldDef worldDef = b3DefaultWorldDef();
	b3WorldId physics = b3CreateWorld( &worldDef );
	b3BodyDef bodyDef = b3DefaultBodyDef();
	bodyDef.position = b3ToPos( ( b3Vec3 ){ 0.0f, -1.0f, 0.0f } );
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	shapeDef.baseMaterial.friction = 1.0f;
	b3BoxHull box = b3MakeBoxHull( 900.0f, 1.0f, 900.0f );
	b3CreateHullShape( b3CreateBody( physics, &bodyDef ), &shapeDef, &box.base );
	nbWorldDef def = nbDefaultWorldDef();
	def.physicsWorld = physics;
	def.workerCount = 1;
	def.asyncStep = false;
	nbWorldId world = nbCreateWorld( &def );

	nbBoneDef bones[nb_humanoidBoneCount];
	nbRigDef rig = nbDefaultRigDef();
	nbFigureDef figureDef = nbDefaultFigureDef();
	figureDef.standHeight = nbMakeHumanoidBones( 1.8f, 74.0f, bones, nb_humanoidBoneCount );
	rig.bones = bones;
	rig.boneCount = nb_humanoidBoneCount;
	figureDef.rig = &rig;
	figureDef.steered = true;
	nbFigureId figure = nbCreateFigure( world, &figureDef );
	nbFigure_SetMotionBank( figure, bank );
	if ( nbFigure_CheckTracker( figure, tracker ) != nb_trackFits )
	{
		printf( "the network does not fit the figure\n" );
		exit( 1 );
	}

	b3WorldTransform at[nb_humanoidBoneCount];
	int done = 0, left = 0;
	float driven = 0.0f, since = 9.0f, next = 0.0f, stood = 1.0f, wait = 2.0f;
	float way = Draw( &seed, -3.14f, 3.14f );
	nbFigureState before = nb_figureAnimated;
	int catches = 0;
	bool caught = false;
	for ( int i = 0; i < 60 * 600 && ( done < most || since < FALL_WITHIN ); ++i )
	{
		nbSteer steer = { { speed * sinf( way ), 0.0f, speed * cosf( way ) }, way, true, false };
		nbFigure_Steer( figure, &steer );
		nbFigureState state = nbFigure_GetState( figure );
		if ( state == nb_figureAnimated )
		{
			nbFigure_TrackAnimation( figure, tracker );
			driven = 0.0f;
		}
		next -= STEP;
		bool starts = state == nb_figureTracked && driven > wait && since > FALL_WITHIN && done < most;
		if ( starts )
		{
			nbFigure_GetBoneTransforms( figure, at, nb_humanoidBoneCount );
			stood = (float)at[0].p.y;
			left = burst;
			next = since = 0.0f;
			catches = nbFigure_GetInfo( figure ).matchCatches;
			caught = false;
			done += 1;
			count->hits += 1;
		}
		left = state == nb_figureTracked ? left : 0;
		if ( left > 0 && next <= 0.0001f )
		{
			left -= 1;
			next = gap;
			wait = Draw( &seed, 1.5f, 2.5f );
			driven = 0.0f;
			Hit( figure, kind, impulse );
		}
		nbWorld_Step( world, STEP, nbGetSubStepCount( 60.0f ) );

		state = nbFigure_GetState( figure );
		since += STEP;
		if ( since < FALL_WITHIN && caught == false && state == nb_figureTracked &&
			 nbFigure_GetInfo( figure ).matchCatches > catches )
		{
			caught = true;
			count->caughtHits += 1;
		}
		driven = state == nb_figureTracked ? driven + STEP : 0.0f;
		bool fell = before == nb_figureTracked && state != nb_figureTracked;
		if ( fell && since < FALL_WITHIN )
		{
			nbFigure_GetBoneTransforms( figure, at, nb_humanoidBoneCount );
			float up = b3RotateVector( at[nb_humanoidChest].q, ( b3Vec3 ){ 0.0f, 1.0f, 0.0f } ).y;
			float lean = acosf( up > 1.0f ? 1.0f : up ) * 57.29578f, height = (float)at[0].p.y / stood;
			count->falls += 1;
			count->caughtFalls += caught;
			count->upright += height > 0.8f && lean < 45.0f;
			count->height += height;
			count->lean += lean;
			count->since += since;
		}
		count->others += fell && since >= FALL_WITHIN;
		count->freeSteps += since >= FALL_WITHIN && state == nb_figureTracked;
		before = state;
	}
	nbDestroyWorld( world );
	b3DestroyWorld( physics );
}

int main( int argc, char** argv )
{
	size_t size = 0;
	void* bytes = argc < 10 ? NULL : ReadFile( argv[1], &size );
	nbTracker* tracker = bytes == NULL ? NULL : nbCreateTracker( bytes, size );
	if ( tracker == NULL || atoi( argv[3] ) < 0 || atoi( argv[3] ) > 3 )
	{
		printf( "hits_net NETWORK IMPULSE KIND SPEED COUNT BURST GAP SEED BANK ...\n" );
		return 1;
	}
	Count count = { 0 };
	for ( int i = 9; i < argc; ++i )
	{
		void* file = ReadFile( argv[i], &size );
		nbMotionBank* bank = file == NULL ? NULL : nbCreateMotionBank( file, size );
		if ( bank == NULL )
		{
			printf( "no bank in %s\n", argv[i] );
			return 1;
		}
		Play( tracker, bank, argv, (uint32_t)atoi( argv[8] ) * 7919u + (uint32_t)( i - 2 ), &count );
		nbDestroyMotionBank( bank );
		free( file );
	}
	const char* name = strrchr( argv[1], '/' );
	printf( "%s %s %s %s %d %d %d %.1f %d %.4f %.3f %.4f %d %d\n", name != NULL ? name + 1 : argv[1], argv[2], argv[3], argv[4],
			count.hits, count.falls, count.others, count.freeSteps / 60.0, count.upright, count.height, count.lean,
			count.since, count.caughtHits, count.caughtFalls );
	nbDestroyTracker( tracker );
	free( bytes );
	return 0;
}

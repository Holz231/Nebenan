// place_net.c: how a figure the network drives holds its place. The animation of a figure that walks after its bank
// goes after the bones over the ground, see NB_TRACK_PULL in src/figure_steer.c; under a clip the game plays it stands
// fixed in the world, see nbFigure_PlayClip, and the network has to bring the bones back to it. Five cases, each RUNS
// times after every bank, which differ in when the network takes the figure and in where it faces:
//   stand      it stands after its bank for 12 s and nothing steers it, measured from 2 s on
//   clip       it stands for 1.5 s, then the game plays the idle clip of the library for 3 s
//   kick       it stands for 1.5 s, then the game plays the kick of the demo (demo/kick.h) at real time
//   walk clip  it walks for 2 s at 1.3 m/s, then the game plays the idle clip for 3 s
//   walk stop  it walks as long, then it is steered to stand, after its bank as before, for 3 s
// Per case: how many figures fell once the clip played or the time began, and of those that stood how far their pelvis
// was from where it began at the end, and how far their farthest bone was from their animation, in the mean over time.
// Build, from the root of the repository with the library built in build-unit (or any build of it):
//   cc -O2 -std=gnu17 -Iinclude -Iextern/box3d/include -Idemo -o place_net tools/measure/place_net.c (on one line with)
//     build-unit/src/libnebenan.a build-unit/extern/box3d/src/libbox3d.a -lm -lpthread
// usage: place_net tracker.bin RUNS bank.nbbank ...
#include "nebenan/nebenan.h"

#include "box3d/box3d.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "kick.h"

#define BONES 19
#define RATE 60
#define MOST_RUNS 4096

enum
{
	caseStand,
	caseClip,
	caseKick,
	caseWalkClip,
	caseWalkStop,
	caseCount,
};

static const char* caseNames[caseCount] = { "stand", "clip", "kick", "walk clip", "walk stop" };

typedef struct Sum
{
	int runs, falls, stood;
	double farthest;
	float ways[MOST_RUNS];
} Sum;

static Sum sums[caseCount];

static void* ReadFile( const char* path, size_t* size )
{
	FILE* f = fopen( path, "rb" );
	if ( f == NULL )
	{
		return NULL;
	}
	fseek( f, 0, SEEK_END );
	*size = (size_t)ftell( f );
	fseek( f, 0, SEEK_SET );
	void* bytes = malloc( *size );
	*size = fread( bytes, 1, *size, f );
	fclose( f );
	return bytes;
}

static int CompareFloats( const void* a, const void* b )
{
	float x = *(const float*)a, y = *(const float*)b;
	return x < y ? -1 : x > y;
}

// Where the pelvis is over the ground
static b3Vec3 Place( nbFigureId figure )
{
	b3Vec3 place = b3ToVec3( b3Body_GetPosition( nbFigure_GetBody( figure, nb_humanoidPelvis ) ) );
	place.y = 0.0f;
	return place;
}

// One figure in a world of its own; false if the network does not take it
static bool RunCase( int c, int run, const nbTracker* tracker, const nbMotionBank* bank, const nbClipDef* idle )
{
	static const nbClipDef kick = { kickKeyframes, KICK_KEYFRAMES, nb_humanoidBoneCount, false, true };
	b3WorldDef worldDef = b3DefaultWorldDef();
	worldDef.enableSleep = false;
	b3WorldId physics = b3CreateWorld( &worldDef );
	b3BodyDef bodyDef = b3DefaultBodyDef();
	bodyDef.position = b3ToPos( ( b3Vec3 ){ 0.0f, -1.0f, 0.0f } );
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	shapeDef.baseMaterial.friction = 1.0f;
	b3BoxHull box = b3MakeBoxHull( 400.0f, 1.0f, 400.0f );
	b3CreateHullShape( b3CreateBody( physics, &bodyDef ), &shapeDef, &box.base );
	nbWorldDef def = nbDefaultWorldDef();
	def.physicsWorld = physics;
	def.workerCount = 1;
	def.asyncStep = false;
	nbWorldId world = nbCreateWorld( &def );
	nbBoneDef bones[BONES];
	float stand = nbMakeHumanoidBones( 1.8f, 74.0f, bones, BONES );
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = BONES;
	nbFigureDef figureDef = nbDefaultFigureDef();
	figureDef.rig = &rig;
	figureDef.standHeight = stand;
	figureDef.steered = true;
	nbFigureId figure = nbCreateFigure( world, &figureDef );
	nbFigure_SetMotionBank( figure, bank );

	bool walks = c == caseWalkClip || c == caseWalkStop;
	int taken = 6 + 11 * run;
	int begin = taken + ( c == caseStand ? 2 * RATE : ( walks ? 2 * RATE : 3 * RATE / 2 ) );
	int end = c == caseStand ? taken + 12 * RATE : begin + 3 * RATE;
	float heading = 0.9f * (float)run;
	nbSteer still = { b3Vec3_zero, heading, false, false };
	nbSteer go = { { 1.3f * sinf( heading ), 0.0f, 1.3f * cosf( heading ) }, heading, true, false };

	bool takes = true, kicks = false;
	int fellAt = -1, updates = 0;
	double farthest = 0.0;
	b3Vec3 from = b3Vec3_zero, to = b3Vec3_zero;
	for ( int step = 0; step < end && takes && fellAt < 0; ++step )
	{
		if ( step == taken )
		{
			takes = nbFigure_TrackAnimation( figure, tracker );
		}
		nbFigure_Steer( figure, walks && step < begin ? &go : &still );
		if ( step == begin && ( c == caseClip || c == caseWalkClip ) )
		{
			nbFigure_PlayClip( figure, idle, 1.0f );
		}
		else if ( step == begin && c == caseKick )
		{
			nbFigure_PlayClip( figure, &kick, 1.0f );
			kicks = true;
		}
		else if ( kicks && nbFigure_GetClipLeft( figure ) <= 0.0f )
		{
			nbFigure_PlayClip( figure, NULL, 1.0f );
			kicks = false;
		}
		nbWorld_Step( world, 1.0f / RATE, nbGetSubStepCount( 60.0f ) );
		if ( step < taken )
		{
			continue;
		}
		if ( nbFigure_GetState( figure ) != nb_figureTracked )
		{
			fellAt = step;
			break;
		}
		to = Place( figure );
		from = step == begin ? to : from;
		if ( step >= begin )
		{
			farthest += nbFigure_GetTrackError( figure );
			updates += 1;
		}
	}
	// A figure that fell before the clip played says nothing about the clip
	Sum* sum = sums + c;
	if ( takes && ( fellAt < 0 || fellAt >= begin ) && sum->runs < MOST_RUNS )
	{
		sum->runs += 1;
		sum->falls += fellAt >= 0 ? 1 : 0;
		if ( fellAt < 0 )
		{
			sum->farthest += farthest / updates;
			sum->ways[sum->stood++] = b3Length( b3Sub( to, from ) );
		}
	}
	nbDestroyWorld( world );
	b3DestroyWorld( physics );
	return takes;
}

int main( int argc, char** argv )
{
	if ( argc < 4 )
	{
		printf( "usage: place_net tracker.bin RUNS bank.nbbank ...\n" );
		return 1;
	}
	size_t size = 0;
	void* bytes = ReadFile( argv[1], &size );
	nbTracker* tracker = bytes != NULL ? nbCreateTracker( bytes, size ) : NULL;
	if ( tracker == NULL )
	{
		printf( "%s is no network of this library\n", argv[1] );
		return 1;
	}
	static nbKeyframe keyframes[NB_HUMANOID_CLIP_KEYFRAMES];
	static b3Quat rotations[NB_HUMANOID_CLIP_KEYFRAMES * BONES];
	nbClipDef idle;
	nbMakeHumanoidClip( nb_clipIdle, 1.8f, keyframes, rotations, NB_HUMANOID_CLIP_KEYFRAMES, &idle );
	idle.loop = true;
	for ( int b = 3; b < argc; ++b )
	{
		void* bankBytes = ReadFile( argv[b], &size );
		nbMotionBank* bank = bankBytes != NULL ? nbCreateMotionBank( bankBytes, size ) : NULL;
		if ( bank == NULL )
		{
			printf( "%s is no bank of this library\n", argv[b] );
			return 1;
		}
		for ( int c = 0; c < caseCount; ++c )
		{
			for ( int run = 0; run < atoi( argv[2] ); ++run )
			{
				if ( RunCase( c, run, tracker, bank, &idle ) == false )
				{
					printf( "the network does not take the figure\n" );
					return 1;
				}
			}
		}
		nbDestroyMotionBank( bank );
		free( bankBytes );
	}
	for ( int c = 0; c < caseCount; ++c )
	{
		Sum* sum = sums + c;
		printf( "%-9s %4d runs, %4d fell", caseNames[c], sum->runs, sum->falls );
		if ( sum->stood > 0 )
		{
			qsort( sum->ways, (size_t)sum->stood, sizeof( float ), CompareFloats );
			printf( "; those that stood went %.2f m (median) and %.2f m (95 of 100), the farthest bone %.2f m off",
					(double)sum->ways[sum->stood / 2], (double)sum->ways[( 95 * ( sum->stood - 1 ) ) / 100],
					sum->farthest / sum->stood );
		}
		printf( "\n" );
	}
	nbDestroyTracker( tracker );
	free( bytes );
	return 0;
}

// hit_give.c: how far a figure the network drives gives way where a hit lands, for comparing networks with other
// springs (F103 C8 in docs/Roadmap.md). A figure stands after its bank, the network drives it, and after 1.5 s a bone
// is hit with nbFigure_ApplyHit, at its center of mass, along the ground. The same figure stands in a second world
// without the hit, and both worlds run the same to the bit until then: what lies between the two is what the hit did.
// Told for each bone, over all banks, runs and two directions, front and side: how far the hit bone gets from where it
// is without the hit in the first half second and when, how far it still is after a second, medians over the figures
// that stay on their feet, and how many fall within 2 s. A figure that falls without a hit too does not count.
// Build, from the root of the repository with the library built in build-unit (or any build of it):
//   cc -O2 -std=gnu17 -Iinclude -Iextern/box3d/include -o hit_give tools/measure/hit_give.c (on one line with)
//     build-unit/src/libnebenan.a build-unit/extern/box3d/src/libbox3d.a -lm -lpthread
// usage: hit_give tracker.bin IMPULSE RUNS bank.nbbank ...      the impulse in newton seconds
#include "nebenan/nebenan.h"

#include "box3d/box3d.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BONES 19
#define RATE 60
#define TAKEN 6
#define HIT ( TAKEN + 3 * RATE / 2 )
#define AFTER ( 2 * RATE )
#define MOST 8192

typedef struct World
{
	b3WorldId physics;
	nbWorldId world;
	nbFigureId figure;
	bool stands;
} World;

typedef struct Sum
{
	int runs, falls, stood;
	float farthest[MOST], when[MOST], left[MOST];
} Sum;

static const struct
{
	int bone;
	const char* name;
} hits[] = {
	{ nb_humanoidHead, "head" },
	{ nb_humanoidChest, "chest" },
	{ nb_humanoidUpperArmLeft, "upper arm" },
	{ nb_humanoidForearmLeft, "forearm" },
	{ nb_humanoidThighLeft, "thigh" },
};
#define HITS (int)( sizeof( hits ) / sizeof( hits[0] ) )

static Sum sums[HITS];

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

static float Median( float* values, int count )
{
	for ( int i = 1; i < count; ++i )
	{
		float v = values[i];
		int j = i;
		for ( ; j > 0 && values[j - 1] > v; --j )
		{
			values[j] = values[j - 1];
		}
		values[j] = v;
	}
	return count > 0 ? values[count / 2] : 0.0f;
}

static World MakeWorld( const nbMotionBank* bank )
{
	World w = { 0 };
	b3WorldDef worldDef = b3DefaultWorldDef();
	worldDef.enableSleep = false;
	w.physics = b3CreateWorld( &worldDef );
	b3BodyDef bodyDef = b3DefaultBodyDef();
	bodyDef.position = b3ToPos( ( b3Vec3 ){ 0.0f, -1.0f, 0.0f } );
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	shapeDef.baseMaterial.friction = 1.0f;
	b3BoxHull box = b3MakeBoxHull( 100.0f, 1.0f, 100.0f );
	b3CreateHullShape( b3CreateBody( w.physics, &bodyDef ), &shapeDef, &box.base );
	nbWorldDef def = nbDefaultWorldDef();
	def.physicsWorld = w.physics;
	def.workerCount = 1;
	def.asyncStep = false;
	w.world = nbCreateWorld( &def );
	nbBoneDef bones[BONES];
	float stand = nbMakeHumanoidBones( 1.8f, 74.0f, bones, BONES );
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = BONES;
	nbFigureDef figureDef = nbDefaultFigureDef();
	figureDef.rig = &rig;
	figureDef.standHeight = stand;
	figureDef.steered = true;
	w.figure = nbCreateFigure( w.world, &figureDef );
	nbFigure_SetMotionBank( w.figure, bank );
	w.stands = true;
	return w;
}

static void Step( World* w, int step, float heading, const nbTracker* tracker )
{
	if ( step == TAKEN && nbFigure_TrackAnimation( w->figure, tracker ) == false )
	{
		printf( "the network does not take the figure\n" );
		exit( 1 );
	}
	nbSteer still = { b3Vec3_zero, heading, false, false };
	nbFigure_Steer( w->figure, &still );
	nbWorld_Step( w->world, 1.0f / RATE, nbGetSubStepCount( 60.0f ) );
	w->stands = w->stands && ( step < TAKEN || nbFigure_GetState( w->figure ) == nb_figureTracked );
}

static void EndWorld( World* w )
{
	nbDestroyWorld( w->world );
	b3DestroyWorld( w->physics );
}

int main( int argc, char** argv )
{
	if ( argc < 5 )
	{
		printf( "usage: hit_give tracker.bin IMPULSE RUNS bank.nbbank ...\n" );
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
	float impulse = (float)atof( argv[2] );
	int runs = atoi( argv[3] ), without = 0, all = 0;
	for ( int b = 4; b < argc; ++b )
	{
		void* bankBytes = ReadFile( argv[b], &size );
		nbMotionBank* bank = bankBytes != NULL ? nbCreateMotionBank( bankBytes, size ) : NULL;
		if ( bank == NULL )
		{
			printf( "%s is no bank of this library\n", argv[b] );
			return 1;
		}
		for ( int run = 0; run < runs; ++run )
		{
			// The figure turns another way in every run and is hit a little later, so the network meets it elsewhere
			float heading = 0.9f * (float)run;
			int hit = HIT + 7 * run;
			static b3Vec3 places[AFTER][BONES];
			World alone = MakeWorld( bank );
			for ( int step = 0; step < hit + AFTER; ++step )
			{
				Step( &alone, step, heading, tracker );
				for ( int i = 0; step >= hit && i < BONES; ++i )
				{
					places[step - hit][i] = b3ToVec3( b3Body_GetWorldCenter( nbFigure_GetBody( alone.figure, i ) ) );
				}
			}
			all += 1;
			bool falls = alone.stands == false;
			EndWorld( &alone );
			if ( falls )
			{
				without += 1;
				continue;
			}
			for ( int h = 0; h < 2 * HITS; ++h )
			{
				int bone = hits[h / 2].bone;
				Sum* sum = sums + h / 2;
				World w = MakeWorld( bank );
				float farthest = 0.0f, left = 0.0f;
				int when = 0;
				for ( int step = 0; step < hit + AFTER; ++step )
				{
					if ( step == hit )
					{
						float angle = heading + ( h % 2 ? 0.5f * B3_PI : B3_PI );
						nbHitDef def = { 0 };
						def.bone = bone;
						def.point = b3Body_GetWorldCenter( nbFigure_GetBody( w.figure, bone ) );
						def.impulse = b3MulSV( impulse, ( b3Vec3 ){ sinf( angle ), 0.0f, cosf( angle ) } );
						def.id = 1;
						nbFigure_ApplyHit( w.figure, &def );
					}
					Step( &w, step, heading, tracker );
					if ( step >= hit )
					{
						b3Vec3 at = b3ToVec3( b3Body_GetWorldCenter( nbFigure_GetBody( w.figure, bone ) ) );
						float off = b3Distance( at, places[step - hit][bone] );
						if ( step - hit < RATE / 2 && off > farthest )
						{
							farthest = off;
							when = step - hit + 1;
						}
						left = step - hit == RATE - 1 ? off : left;
					}
				}
				sum->runs += 1;
				if ( w.stands && sum->stood < MOST )
				{
					sum->farthest[sum->stood] = farthest;
					sum->when[sum->stood] = 1000.0f * (float)when / RATE;
					sum->left[sum->stood++] = left;
				}
				sum->falls += w.stands ? 0 : 1;
				EndWorld( &w );
			}
		}
		nbDestroyMotionBank( bank );
		free( bankBytes );
	}
	printf( "%d of %d figures fall without a hit and do not count\n", without, all );
	for ( int h = 0; h < HITS; ++h )
	{
		Sum* sum = sums + h;
		printf( "%-9s %4d hits, %4d fell; the bone gives way by %.1f cm after %.0f ms, %.1f cm left after 1 s\n", hits[h].name,
				sum->runs, sum->falls, 100.0 * (double)Median( sum->farthest, sum->stood ),
				(double)Median( sum->when, sum->stood ), 100.0 * (double)Median( sum->left, sum->stood ) );
	}
	nbDestroyTracker( tracker );
	free( bytes );
	return 0;
}

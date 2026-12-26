// after_catch.c: how often a figure that a network drives after a bank falls, and how often its animation catches its
// body, F103 E2 in docs/Roadmap.md. It is steered at random, with PUSH 1 also pushed every 1.5 to 4 s, one bone at a
// time with 10 to 60 N s, and given to its network again whenever it stands.
//   after_catch NETWORK SECONDS SEED PUSH BANK ...
// Prints for every bank its name, a hash of where every bone is in every step, the seconds the network drove the
// figure, its falls, its catches and the falls within half a second of a catch. Then, for the ten steps after a catch,
// how fast the animation went that the network was shown there: the catches and the mean speed of the pelvis.
#include "figure.h"

#include "nebenan/nebenan.h"

#include "box3d/box3d.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define STEP ( 1.0f / 60.0f )
#define AFTER 10

static int s_catches[AFTER];
static double s_speeds[AFTER];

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

static void Drive( const nbTracker* tracker, const char* path, float seconds, uint32_t seed, bool push )
{
	size_t size = 0;
	void* bytes = ReadFile( path, &size );
	nbMotionBank* bank = bytes == NULL ? NULL : nbCreateMotionBank( bytes, size );
	if ( bank == NULL )
	{
		printf( "no bank in %s\n", path );
		exit( 1 );
	}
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

	uint64_t hash = 14695981039346656037ull;
	int driven = 0, falls = 0, catches = 0, soon = 0, after = AFTER;
	float sinceCatch = 9.0f, steerFor = 0.0f, pushIn = 2.0f;
	nbSteer steer = { b3Vec3_zero, 0.0f, true, false };
	nbFigureState before = nb_figureAnimated;
	for ( int i = 0; i < (int)( seconds / STEP + 0.5f ); ++i )
	{
		steerFor -= STEP;
		if ( steerFor <= 0.0f )
		{
			steerFor = Draw( &seed, 0.5f, 3.0f );
			float speed = Draw( &seed, 0.0f, 3.5f );
			float way = Draw( &seed, -3.14f, 3.14f );
			speed = speed < 0.6f ? 0.0f : speed;
			bool moves = Draw( &seed, 0.0f, 1.0f ) < 0.7f;
			steer = ( nbSteer ){ { speed * sinf( way ), 0.0f, speed * cosf( way ) }, way, moves, false };
		}
		nbFigure_Steer( figure, &steer );
		nbFigureState state = nbFigure_GetState( figure );
		if ( state == nb_figureAnimated )
		{
			nbFigure_TrackAnimation( figure, tracker );
		}
		else if ( push && state == nb_figureTracked )
		{
			pushIn -= STEP;
			if ( pushIn <= 0.0f )
			{
				pushIn = Draw( &seed, 1.5f, 4.0f );
				float way = Draw( &seed, -3.14f, 3.14f );
				float hard = Draw( &seed, 10.0f, 60.0f );
				int bone = (int)Draw( &seed, 0.0f, (float)nb_humanoidBoneCount - 0.01f );
				b3Pos center = b3Body_GetWorldCenter( nbFigure_GetBody( figure, bone ) );
				nbFigure_PressHit( figure, bone, ( b3Vec3 ){ hard * sinf( way ), 0.0f, hard * cosf( way ) }, center );
			}
		}
		nbWorld_Step( world, STEP, nbGetSubStepCount( 60.0f ) );

		state = nbFigure_GetState( figure );
		driven += state == nb_figureTracked;
		int now = nbFigure_GetInfo( figure ).matchCatches;
		sinceCatch = now != catches ? 0.0f : sinceCatch + STEP;
		after = now != catches ? 0 : after + 1;
		catches = now;
		b3WorldTransform shown;
		b3Vec3 velocity;
		if ( after < AFTER && state == nb_figureTracked && nbTrackShownOf( figure, 0, &shown, &velocity ) )
		{
			s_catches[after] += 1;
			s_speeds[after] += sqrtf( velocity.x * velocity.x + velocity.z * velocity.z );
		}
		bool fell = before == nb_figureTracked && state == nb_figureRagdoll;
		falls += fell;
		soon += fell && sinceCatch < 0.5f;
		before = state;
		b3WorldTransform transforms[nb_humanoidBoneCount];
		nbFigure_GetBoneTransforms( figure, transforms, nb_humanoidBoneCount );
		const unsigned char* byte = (const unsigned char*)transforms;
		for ( size_t k = 0; k < sizeof( transforms ); ++k )
		{
			hash = ( hash ^ byte[k] ) * 1099511628211ull;
		}
	}
	const char* name = strrchr( path, '/' );
	printf( "%s %016llx %.3f %d %d %d\n", name != NULL ? name + 1 : path, (unsigned long long)hash, driven / 60.0, falls,
			catches, soon );
	nbDestroyWorld( world );
	b3DestroyWorld( physics );
	nbDestroyMotionBank( bank );
	free( bytes );
}

int main( int argc, char** argv )
{
	size_t size = 0;
	void* bytes = argc < 6 ? NULL : ReadFile( argv[1], &size );
	nbTracker* tracker = bytes == NULL ? NULL : nbCreateTracker( bytes, size );
	if ( tracker == NULL )
	{
		printf( "after_catch NETWORK SECONDS SEED PUSH BANK ...\n" );
		return 1;
	}
	for ( int i = 5; i < argc; ++i )
	{
		uint32_t seed = (uint32_t)atoi( argv[3] ) * 7919u + (uint32_t)i;
		Drive( tracker, argv[i], (float)atof( argv[2] ), seed, atoi( argv[4] ) != 0 );
	}
	for ( int k = 0; k < AFTER; ++k )
	{
		printf( "after %d %d %.4f\n", k, s_catches[k], s_catches[k] > 0 ? s_speeds[k] / s_catches[k] : 0.0 );
	}
	nbDestroyTracker( tracker );
	free( bytes );
	return 0;
}

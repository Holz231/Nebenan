// Diagnosis: does any part of the old foot system (IK, computed gait) run while the network drives a figure? Built
// against a copy of the library with the counters of ghost_count.py. Four cases, each in a world of its own, 30 s:
//   bank      the figure walks after its bank, steered with changes, as in the demo, match_check and the training
//   clip      the same, and every 4 s the game plays a clip (the idle clip of the library, once) as the demo its kick
//   gait      the figure has no bank: it walks after the gait of the library
//   unbank    as bank, and after 5 s the game takes the bank away while the network drives it
// Measured on 14 December 2026 with the network of training 6 and the neutral bank: before the library kept the old foot
// system out of the network, the cases clip, gait and unbank ran it in every update of the ghost; since, none.
// Build, from the root of a worktree of its own (ghost_count.py changes src/figure.c there):
//   python3 -I tools/measure/ghost_count.py .
//   cmake -S . -B build-diag -DCMAKE_BUILD_TYPE=Release && cmake --build build-diag --target nebenan
//   cc -O2 -std=gnu17 -Iinclude -Iextern/box3d/include -o ghost_ik tools/measure/ghost_ik.c (on one line with)
//     build-diag/src/libnebenan.a build-diag/extern/box3d/src/libbox3d.a -lm -lpthread
// usage: ghost_ik tracker.bin bank.nbbank; the exit code is the number of cases that ran any of it
#include "nebenan/nebenan.h"

#include "box3d/box3d.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define BONES 19
#define RATE 60

extern int nbDiagGhostIK[8];
static const char* NAMES[8] = { "nbPlaceFeet", "nbSteerFeet", "nbReachAnkle", "nbGaitPose", "nbFollowGround",
								"nbStepFeet", "nbComeDownForGait", "nbRollForAnkle" };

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

int main( int argc, char** argv )
{
	if ( argc != 3 )
	{
		printf( "ghost_ik tracker.bin bank.nbbank\n" );
		return 1;
	}
	size_t size = 0;
	void* bytes = ReadFile( argv[1], &size );
	nbTracker* tracker = bytes != NULL ? nbCreateTracker( bytes, size ) : NULL;
	void* bankBytes = ReadFile( argv[2], &size );
	nbMotionBank* bank = bankBytes != NULL ? nbCreateMotionBank( bankBytes, size ) : NULL;
	if ( tracker == NULL || bank == NULL )
	{
		printf( "no tracker or bank\n" );
		return 1;
	}
	nbKeyframe keys[NB_HUMANOID_CLIP_KEYFRAMES];
	static b3Quat poses[NB_HUMANOID_CLIP_KEYFRAMES * BONES];
	nbClipDef clip;
	nbMakeHumanoidClip( nb_clipIdle, 1.8f, keys, poses, NB_HUMANOID_CLIP_KEYFRAMES, &clip );
	clip.loop = false;

	const char* cases[4] = { "bank", "clip", "gait", "unbank" };
	int failed = 0;
	for ( int c = 0; c < 4; ++c )
	{
		b3WorldDef worldDef = b3DefaultWorldDef();
		worldDef.enableSleep = false;
		b3WorldId physics = b3CreateWorld( &worldDef );
		b3BodyDef bodyDef = b3DefaultBodyDef();
		bodyDef.position = b3ToPos( ( b3Vec3 ){ 0.0f, -1.0f, 0.0f } );
		b3ShapeDef shapeDef = b3DefaultShapeDef();
		shapeDef.baseMaterial.friction = 1.0f;
		b3BoxHull box = b3MakeBoxHull( 4000.0f, 1.0f, 4000.0f );
		b3BodyId ground = b3CreateBody( physics, &bodyDef );
		b3CreateHullShape( ground, &shapeDef, &box.base );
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
		nbFigureId f = nbCreateFigure( world, &figureDef );
		if ( c != 2 )
		{
			nbFigure_SetMotionBank( f, bank );
		}
		for ( int k = 0; k < 8; ++k )
		{
			nbDiagGhostIK[k] = 0;
		}
		int tracked = 0, starts = 0, falls = 0, playing = 0;
		bool was = false;
		for ( int step = 0; step < 30 * RATE; ++step )
		{
			float t = (float)step / RATE;
			if ( nbFigure_GetState( f ) == nb_figureAnimated && nbFigure_TrackAnimation( f, tracker ) )
			{
				starts += 1;
			}
			float phase = fmodf( t, 8.0f );
			float speed = phase < 3.0f ? 1.3f : ( phase < 5.0f ? 2.6f : ( phase < 6.0f ? 0.0f : 1.0f ) );
			float heading = 0.7f * floorf( t / 2.5f );
			nbSteer steer = { { speed * sinf( heading ), 0.0f, speed * cosf( heading ) }, heading, true, false };
			nbFigure_Steer( f, &steer );
			if ( c == 1 )
			{
				if ( fmodf( t, 4.0f ) < 0.5f / RATE && t > 1.0f )
				{
					nbFigure_PlayClip( f, &clip, 1.0f );
				}
				else if ( nbFigure_GetClipLeft( f ) <= 0.0f )
				{
					nbFigure_PlayClip( f, NULL, 1.0f );
				}
			}
			if ( c == 3 && step == 5 * RATE )
			{
				nbFigure_SetMotionBank( f, NULL );
			}
			nbWorld_Step( world, 1.0f / RATE, nbGetSubStepCount( 60.0f ) );
			bool is = nbFigure_GetState( f ) == nb_figureTracked;
			tracked += is ? 1 : 0;
			playing += is && nbFigure_GetClipLeft( f ) > 0.0f ? 1 : 0;
			falls += was && is == false ? 1 : 0;
			was = is;
		}
		int total = 0;
		printf( "%-7s tracked %4d of %d steps, %d of them playing a clip, %d starts, %d times it left the network:",
				cases[c], tracked, 30 * RATE, playing, starts, falls );
		for ( int k = 0; k < 8; ++k )
		{
			total += nbDiagGhostIK[k];
			if ( nbDiagGhostIK[k] > 0 )
			{
				printf( " %s %d", NAMES[k], nbDiagGhostIK[k] );
			}
		}
		printf( total == 0 ? " no call of the old foot system\n" : "\n" );
		failed += total > 0 ? 1 : 0;
		nbDestroyWorld( world );
		b3DestroyWorld( physics );
	}
	nbDestroyMotionBank( bank );
	nbDestroyTracker( tracker );
	free( bytes );
	free( bankBytes );
	return failed;
}

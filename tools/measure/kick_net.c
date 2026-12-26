// Diagnosis: the kick of the demo (demo/kick.h, its strike as the demo gives it) with and without the network. A figure
// that walks after a bank stands, a second figure stands 1.0 m before it; after 1 s it kicks. Per case: how high the
// right foot got, how far it came ahead, the most a bone was off its animation, whether the kicker fell, and whether the
// second figure was hit (it fell or its chest moved).
// Measured on 14 December 2026 with the network of training 6 and the neutral bank: without the network the foot came up
// 1.53 m and the other was hit, its chest thrown 0.41 m; with it 0.38 m at the speed 2 of the demo and 0.60 m at 1, a
// bone 0.70 m off, the kicker fell and the other was not hit. The network never learnt a kick.
// Build, from the root of the repository with the library built in build-unit (or any build of it):
//   cc -O2 -std=gnu17 -Iinclude -Iextern/box3d/include -Idemo -o kick_net tools/measure/kick_net.c (on one line with)
//     build-unit/src/libnebenan.a build-unit/extern/box3d/src/libbox3d.a -lm -lpthread
// usage: kick_net tracker.bin bank.nbbank
#include "nebenan/nebenan.h"

#include "box3d/box3d.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#include "kick.h"

#define BONES 19
#define RATE 60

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
		return 1;
	}
	size_t size = 0;
	void* bytes = ReadFile( argv[1], &size );
	nbTracker* tracker = bytes != NULL ? nbCreateTracker( bytes, size ) : NULL;
	void* bankBytes = ReadFile( argv[2], &size );
	nbMotionBank* bank = bankBytes != NULL ? nbCreateMotionBank( bankBytes, size ) : NULL;
	if ( tracker == NULL || bank == NULL )
	{
		return 1;
	}
	static const nbClipDef kick = { kickKeyframes, KICK_KEYFRAMES, nb_humanoidBoneCount, false, true };
	float speeds[2] = { 2.0f, 1.0f };
	for ( int c = 0; c < 4; ++c )
	{
		bool network = c < 2;
		float speed = speeds[c % 2];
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
		nbFigureId f = nbCreateFigure( world, &figureDef );
		nbFigure_SetMotionBank( f, bank );
		nbFigureDef otherDef = figureDef;
		otherDef.steered = false;
		otherDef.heading = B3_PI;
		otherDef.position = b3ToPos( ( b3Vec3 ){ 0.0f, 0.0f, 1.0f } );
		nbFigureId other = nbCreateFigure( world, &otherDef );

		nbSteer stand0 = { b3Vec3_zero, 0.0f, false, false };
		float high = 0.0f, ahead = 0.0f, worst = 0.0f, otherMoved = 0.0f;
		int fell = 0, down = 0, otherState = nb_figureAnimated, trackedSteps = 0;
		bool was = false, kicking = false;
		b3Vec3 otherChest0 = b3Vec3_zero;
		for ( int step = 0; step < 6 * RATE; ++step )
		{
			nbFigure_Steer( f, &stand0 );
			if ( network && nbFigure_GetState( f ) == nb_figureAnimated )
			{
				nbFigure_TrackAnimation( f, tracker );
			}
			if ( step == RATE )
			{
				otherChest0 = b3ToVec3( b3Body_GetPosition( nbFigure_GetBody( other, nb_humanoidChest ) ) );
				nbFigure_PlayClip( f, &kick, speed );
				nbStrikeDef strike = { nb_humanoidFootRight, 1.0f, 2.6f, 60.0f, 0.05f };
				nbFigure_Strike( f, &strike );
				kicking = true;
			}
			else if ( kicking && nbFigure_GetClipLeft( f ) <= 0.0f )
			{
				nbFigure_PlayClip( f, NULL, 1.0f );
				kicking = false;
			}
			nbWorld_Step( world, 1.0f / RATE, nbGetSubStepCount( 60.0f ) );
			int state = nbFigure_GetState( f );
			bool is = state == nb_figureTracked;
			trackedSteps += is && kicking ? 1 : 0;
			fell += was && is == false && state != nb_figureAnimated ? 1 : 0;
			down += state == nb_figureRagdoll ? 1 : 0;
			was = is;
			if ( kicking )
			{
				b3Vec3 foot = b3ToVec3( b3Body_GetPosition( nbFigure_GetBody( f, nb_humanoidFootRight ) ) );
				high = fmaxf( high, foot.y );
				ahead = fmaxf( ahead, foot.z );
				worst = fmaxf( worst, nbFigure_GetTrackError( f ) );
			}
			if ( step > RATE )
			{
				b3Vec3 chest = b3ToVec3( b3Body_GetPosition( nbFigure_GetBody( other, nb_humanoidChest ) ) );
				otherMoved = fmaxf( otherMoved, b3Length( b3Sub( chest, otherChest0 ) ) );
				int s = nbFigure_GetState( other );
				otherState = s != nb_figureAnimated ? s : otherState;
			}
		}
		printf( "%s, speed %.0f: right foot up to %.2f m high and %.2f m ahead, worst bone %.2f m off, %d of the kick's steps "
				"tracked, left the network %d times, %d steps a ragdoll, ends in state %d; the other: chest moved %.2f m, state other than animated: %d\n",
				network ? "network   " : "no network", (double)speed, (double)high, (double)ahead, (double)worst, trackedSteps,
				fell, down, nbFigure_GetState( f ), (double)otherMoved, otherState );
		nbDestroyWorld( world );
		b3DestroyWorld( physics );
	}
	return 0;
}

// kick210.c: the kick of demo/kick.h as a strike, see nbFigure_Strike, against a figure at a grid of places before the
// one that kicks. Round 210.
//
//   cc -O2 -std=gnu17 -o kick210 tools/measure/kick210.c -Iinclude -Iextern/box3d/include -Idemo <libnebenan.a>
//      <libbox3d.a> -lm -lpthread
//   ./kick210 [impulse [radius [speed of the clip]]]
//
// A steered figure with the idle clip of demo/fight_idle.h stands at the origin and looks along +z, the other stands
// at x to its left and z before it and looks back, both with nbFigureDef::engageRadius of radius, 2 m unless given.
// After a second the first plays the kick with a strike of its right foot from 1.0 to 2.6 s of the clip, of the
// impulse given, 60 N s unless given, and a reach of 5 cm. One sign per place: '.' the strike does not land, 's' it
// lands and the other stands, 't' it lands and the other catches itself with steps and stands again, 'F' it lands and
// the other falls, 'b' it does not land but the other is pushed off its clip, and '!' after it where the one that
// kicks leaves its clip. Then the counts, and how long and how far the ones that catch themselves go in the mean.
#include "nebenan/nebenan.h"

#include "fight_idle.h"
#include "kick.h"

#include <stdio.h>
#include <stdlib.h>

#define N nb_humanoidBoneCount

typedef struct Result
{
	int strikes;
	int balancing;
	bool fell;
	bool kickerOff;
	float moved;
} Result;

static Result Kick( float x, float z, float impulse, float radius, float speed )
{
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

	nbBoneDef bones[N];
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = N;
	nbClipDef idle = { fightIdleKeyframes, FIGHTIDLE_KEYFRAMES, N, true, true };
	nbClipDef kick = { kickKeyframes, KICK_KEYFRAMES, N, false, true };
	nbFigureDef figureDef = nbDefaultFigureDef();
	figureDef.rig = &rig;
	figureDef.standHeight = nbMakeHumanoidBones( 1.8f, 74.0f, bones, N );
	figureDef.engageRadius = radius;
	figureDef.steered = true;
	figureDef.clips[nb_clipIdle] = &idle;
	nbFigureId kicker = nbCreateFigure( world, &figureDef );
	figureDef.steered = false;
	figureDef.clips[nb_clipIdle] = NULL;
	figureDef.position = b3ToPos( ( b3Vec3 ){ x, 0.0f, z } );
	figureDef.heading = B3_PI;
	nbFigureId other = nbCreateFigure( world, &figureDef );

	Result result = { 0 };
	int length = (int)( 60.0f * kickKeyframes[KICK_KEYFRAMES - 1].time / speed + 0.5f );
	b3Pos start = b3Body_GetPosition( nbFigure_GetBody( other, nb_humanoidPelvis ) );
	for ( int step = 0; step < 60 + length + 240; ++step )
	{
		nbSteer steer = { b3Vec3_zero, 0.0f, false };
		nbFigure_Steer( kicker, &steer );
		if ( step == 60 )
		{
			nbFigure_PlayClip( kicker, &kick, speed );
			nbStrikeDef strike = { nb_humanoidFootRight, 1.0f, 2.6f, impulse, 0.05f };
			nbFigure_Strike( kicker, &strike );
		}
		if ( step == 60 + length )
		{
			nbFigure_PlayClip( kicker, NULL, 1.0f );
		}
		nbWorld_Step( world, 1.0f / 60.0f, nbGetSubStepCount( 60.0f ) );
		nbFigureState state = nbFigure_GetState( other );
		result.balancing += state == nb_figureBalancing ? 1 : 0;
		result.fell = result.fell || state == nb_figureRagdoll;
		result.kickerOff = result.kickerOff || nbFigure_GetState( kicker ) != nb_figureAnimated;
		b3Vec3 way = b3SubPos( b3Body_GetPosition( nbFigure_GetBody( other, nb_humanoidPelvis ) ), start );
		result.moved = b3MaxFloat( result.moved, b3Length( way ) );
	}
	result.strikes = nbWorld_GetFigureStats( world ).strikeCount;
	nbDestroyWorld( world );
	b3DestroyWorld( physics );
	return result;
}

int main( int argc, char** argv )
{
	float impulse = argc > 1 ? (float)atof( argv[1] ) : 60.0f;
	float radius = argc > 2 ? (float)atof( argv[2] ) : 2.0f;
	float speed = argc > 3 ? (float)atof( argv[3] ) : 1.0f;
	int places = 0, landed = 0, stood = 0, caught = 0, fell = 0, bumped = 0, kickerOff = 0;
	float time = 0.0f, moved = 0.0f;
	printf( "a strike of %.0f N s, engageRadius %.1f m, clip at %.1f; x to the left from -0.6 to 1.0 m\n", impulse, radius,
			speed );
	for ( int row = 0; row < 6; ++row )
	{
		float z = 0.5f + 0.2f * (float)row;
		printf( "  z %.1f m:", z );
		for ( int column = 0; column < 9; ++column )
		{
			Result r = Kick( -0.6f + 0.2f * (float)column, z, impulse, radius, speed );
			bool steps = r.fell == false && r.balancing > 0;
			places += 1;
			landed += r.strikes > 0 ? 1 : 0;
			fell += r.strikes > 0 && r.fell ? 1 : 0;
			caught += r.strikes > 0 && steps ? 1 : 0;
			stood += r.strikes > 0 && r.fell == false && steps == false ? 1 : 0;
			bumped += r.strikes == 0 && ( r.fell || steps ) ? 1 : 0;
			kickerOff += r.kickerOff ? 1 : 0;
			if ( r.strikes > 0 && steps )
			{
				time += (float)r.balancing / 60.0f;
				moved += r.moved;
			}
			char sign = r.strikes > 0 ? ( r.fell ? 'F' : steps ? 't' : 's' ) : ( r.fell || steps ? 'b' : '.' );
			printf( " %c%c", sign, r.kickerOff ? '!' : ' ' );
		}
		printf( "\n" );
	}
	printf( "%d places: lands on %d; the other stands on %d, catches itself on %d (%.1f s, %.2f m in the mean), falls on %d; "
			"pushed without a strike on %d; the one that kicks leaves its clip on %d\n",
			places, landed, stood, caught, caught > 0 ? time / (float)caught : 0.0f, caught > 0 ? moved / (float)caught : 0.0f,
			fell, bumped, kickerOff );
	return 0;
}

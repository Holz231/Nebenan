// play210.c: a steered figure walks, then plays the kick of demo/kick.h, see nbFigure_PlayClip, and walks again.
// Round 210.
//
//   cc -O2 -std=gnu17 -o play210 tools/measure/play210.c -Iinclude -Iextern/box3d/include -Idemo <libnebenan.a>
//      <libbox3d.a> -lm -lpthread
//   ./play210 dev|fresh|side|fresh2 [speed of the clip [let]]
//
// The figure stands a second in the idle clip of demo/fight_idle.h, walks for a time at a velocity, plays the kick with
// the stick held on, or let go with "let", stands half a second after it and walks two seconds again. The jolt of an
// update is the farthest any bone goes other than in the update before, the length of the second difference of its
// place: a body that moves on evenly has none, a bone that jumps has the length of its jump. Per velocity, over the
// times walked: the mean and the largest of the largest jolt while the clip plays and a second after, how far the
// pelvis is from where the kick began half a second into it, in how many runs the figure left its clip, and the
// largest jolt of the walk after it against the same walk of a figure that did not kick. First the same for the kick
// from standing.
// dev: 0.3 to 2.0 s in steps of 0.1 s, forward at 1.4 and 3.5 m/s. fresh: 0.35 to 2.05 s, forward at 1.0, 1.8, 2.5 and
// 4.0 m/s, to the side at 1.2 m/s and backward at 1.0 m/s, facing ahead. side: 0.3 to 2.0 s, to the side at 0.8 and
// -1.5 m/s and ahead to the side at 1.0 and 1.0 m/s. fresh2: 0.375 to 2.075 s, forward at 1.2, 2.0, 3.0 and 4.5 m/s, to
// the side at 1.0 and -1.4 m/s, ahead to the side at 0.9 and 0.9 m/s and backward at 1.3 m/s.
#include "nebenan/nebenan.h"

#include "fight_idle.h"
#include "kick.h"

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define N nb_humanoidBoneCount

typedef struct Result
{
	float jolt;
	float pelvis;
	float joltAfter;
	bool left;
} Result;

static Result Run( float walk, b3Vec3 velocity, float speed, bool kicks, bool holds )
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
	figureDef.steered = true;
	figureDef.engageRadius = 2.0f;
	figureDef.clips[nb_clipIdle] = &idle;
	figureDef.steering.startAcceleration = 4.0f;
	figureDef.steering.stopBraking = 4.0f;
	nbFigureId figure = nbCreateFigure( world, &figureDef );

	int start = 60 + (int)( 60.0f * walk + 0.5f );
	int length = (int)( 60.0f * kickKeyframes[KICK_KEYFRAMES - 1].time / speed + 0.5f );
	int again = start + length + 30;
	b3WorldTransform now[N], was[N], before[N];
	b3Pos began = b3Pos_zero;
	Result result = { 0 };
	for ( int step = 0; step < again + 120; ++step )
	{
		bool walks = ( step >= 60 && step < ( holds ? start + length : start ) ) || step >= again;
		nbSteer steer = { walks ? velocity : b3Vec3_zero, 0.0f, false };
		nbFigure_Steer( figure, &steer );
		if ( step == start && kicks )
		{
			nbFigure_PlayClip( figure, &kick, speed );
		}
		if ( step == start + length && kicks )
		{
			nbFigure_PlayClip( figure, NULL, 1.0f );
		}
		if ( kicks == false && step >= start && step < again )
		{
			// The figure to compare the walk after the kick with stands instead
			steer.velocity = b3Vec3_zero;
			nbFigure_Steer( figure, &steer );
		}
		nbWorld_Step( world, 1.0f / 60.0f, nbGetSubStepCount( 60.0f ) );
		nbFigure_GetBoneTransforms( figure, now, N );
		if ( step == start - 1 )
		{
			began = now[nb_humanoidPelvis].p;
		}
		if ( step == start + 30 )
		{
			result.pelvis = b3Length( b3SubPos( now[nb_humanoidPelvis].p, began ) );
		}
		result.left = result.left || nbFigure_GetState( figure ) != nb_figureAnimated;
		for ( int i = 0; i < N && step >= start; ++i )
		{
			float jolt = b3Length( b3Sub( b3SubPos( now[i].p, was[i].p ), b3SubPos( was[i].p, before[i].p ) ) );
			if ( step < start + length + 60 )
			{
				result.jolt = b3MaxFloat( result.jolt, jolt );
			}
			else if ( step >= again )
			{
				result.joltAfter = b3MaxFloat( result.joltAfter, jolt );
			}
		}
		memcpy( before, was, sizeof( was ) );
		memcpy( was, now, sizeof( now ) );
	}
	nbDestroyWorld( world );
	b3DestroyWorld( physics );
	return result;
}

int main( int argc, char** argv )
{
	const char* group = argc > 1 ? argv[1] : "dev";
	float speed = argc > 2 ? (float)atof( argv[2] ) : 1.0f;
	bool holds = argc <= 3;
	const b3Vec3 dev[2] = { { 0.0f, 0.0f, 1.4f }, { 0.0f, 0.0f, 3.5f } };
	const b3Vec3 other[6] = { { 0.0f, 0.0f, 1.0f }, { 0.0f, 0.0f, 1.8f }, { 0.0f, 0.0f, 2.5f },
							  { 0.0f, 0.0f, 4.0f }, { 1.2f, 0.0f, 0.0f }, { 0.0f, 0.0f, -1.0f } };
	const b3Vec3 side[3] = { { 0.8f, 0.0f, 0.0f }, { -1.5f, 0.0f, 0.0f }, { 1.0f, 0.0f, 1.0f } };
	const b3Vec3 second[8] = { { 0.0f, 0.0f, 1.2f }, { 0.0f, 0.0f, 2.0f },  { 0.0f, 0.0f, 3.0f }, { 0.0f, 0.0f, 4.5f },
							   { 1.0f, 0.0f, 0.0f }, { -1.4f, 0.0f, 0.0f }, { 0.9f, 0.0f, 0.9f }, { 0.0f, 0.0f, -1.3f } };
	const b3Vec3* velocities = dev;
	int count = 2;
	float first = 0.3f;
	if ( strcmp( group, "fresh" ) == 0 )
	{
		velocities = other;
		count = 6;
		first = 0.35f;
	}
	else if ( strcmp( group, "side" ) == 0 )
	{
		velocities = side;
		count = 3;
	}
	else if ( strcmp( group, "fresh2" ) == 0 )
	{
		velocities = second;
		count = 8;
		first = 0.375f;
	}
	Result stand = Run( 0.0f, b3Vec3_zero, speed, true, holds );
	printf( "%s, clip at %.1f, stick %s: from standing jolt %.1f mm, pelvis %.2f m after 0.5 s\n", group, speed,
			holds ? "held" : "let go", 1000.0f * stand.jolt, stand.pelvis );
	for ( int v = 0; v < count; ++v )
	{
		float sum = 0.0f, most = 0.0f, near = 1.0e9f, far = 0.0f, after = 0.0f, plain = 0.0f;
		int left = 0;
		for ( int k = 0; k < 18; ++k )
		{
			float walk = first + 0.1f * (float)k;
			Result r = Run( walk, velocities[v], speed, true, holds );
			Result p = Run( walk, velocities[v], speed, false, holds );
			sum += r.jolt;
			most = b3MaxFloat( most, r.jolt );
			near = b3MinFloat( near, r.pelvis );
			far = b3MaxFloat( far, r.pelvis );
			left += r.left ? 1 : 0;
			after = b3MaxFloat( after, r.joltAfter );
			plain = b3MaxFloat( plain, p.joltAfter );
		}
		printf( "  velocity %4.1f %4.1f: jolt mean %5.1f most %6.1f mm, pelvis %.2f to %.2f m, left its clip %d of 18, "
				"walk after jolt %5.1f mm, without a kick %5.1f mm\n",
				velocities[v].x, velocities[v].z, 1000.0f * sum / 18.0f, 1000.0f * most, near, far, left, 1000.0f * after,
				1000.0f * plain );
	}
	return 0;
}

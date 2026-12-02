// catch222.c clip bone dir impulse keep [name]: a steered humanoid in a stance of its own, the aggressive stance of
// demo/aggro_idle.h (clip 1) or the fighting stance of demo/fight_idle.h (clip 2), hit on a bone from a direction, in
// degrees from behind it toward its left, with an impulse in newton seconds, while it stands; keep 1 steers it with
// nbSteer::keepStance. Beside it in a world of its own the same figure with the idle clip of the library takes the same
// hit. One line of JSON: how it ends (fell, caught, stood), after how many seconds and steps; while it catches itself,
// how far its hands and its head are from where those of the figure of the library are, against the pelvis, in the
// mean and at most (handOff, headOff, in mm); the hardest jolt of a hand, a shin and the pelvis over the run, how much
// its way changes from one update to the next (in mm), and of a hand in the second after it stands animated again
// (settleJolt), and the hardest jolt of a hand of the figure of the library (handJoltRef).
#include "nebenan/nebenan.h"

// the stances of the demo
#include "aggro_idle.h"
#include "fight_idle.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define HZ 60
#define STAND 60
#define RUN 600

typedef struct Run
{
	b3WorldId physics;
	nbWorldId world;
	nbFigureId figure;
} Run;

static Run Create( const nbRigDef* rig, float standHeight, const nbClipDef* idle )
{
	Run run;
	b3WorldDef worldDef = b3DefaultWorldDef();
	run.physics = b3CreateWorld( &worldDef );
	b3BodyDef bodyDef = b3DefaultBodyDef();
	bodyDef.position = ( b3Vec3 ){ 0.0f, -1.0f, 0.0f };
	b3BodyId groundId = b3CreateBody( run.physics, &bodyDef );
	b3BoxHull box = b3MakeBoxHull( 50.0f, 1.0f, 50.0f );
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	b3CreateHullShape( groundId, &shapeDef, &box.base );
	nbWorldDef def = nbDefaultWorldDef();
	def.physicsWorld = run.physics;
	def.workerCount = 1;
	run.world = nbCreateWorld( &def );
	nbFigureDef figureDef = nbDefaultFigureDef();
	figureDef.rig = rig;
	figureDef.standHeight = standHeight;
	figureDef.steered = true;
	figureDef.clips[nb_clipIdle] = idle;
	run.figure = nbCreateFigure( run.world, &figureDef );
	return run;
}

static b3Vec3 Position( nbFigureId figure, int bone )
{
	return b3ToVec3( b3Body_GetPosition( nbFigure_GetBody( figure, bone ) ) );
}

// Where a bone is against the pelvis
static b3Vec3 Local( nbFigureId figure, int bone )
{
	b3WorldTransform pelvis = b3Body_GetTransform( nbFigure_GetBody( figure, nb_humanoidPelvis ) );
	return b3InvRotateVector( pelvis.q, b3Sub( Position( figure, bone ), b3ToVec3( pelvis.p ) ) );
}

static float Jolt( b3Vec3 a, b3Vec3 b, b3Vec3 c )
{
	return 1000.0f * b3Length( b3Sub( b3Add( a, c ), b3MulSV( 2.0f, b ) ) );
}

int main( int argc, char** argv )
{
	if ( argc < 6 )
	{
		fprintf( stderr, "catch222 clip bone dir impulse keep [name]\n" );
		return 1;
	}
	int clip = atoi( argv[1] ), bone = atoi( argv[2] ), keep = atoi( argv[5] );
	float dir = (float)atof( argv[3] ) * 3.14159265f / 180.0f, impulse = (float)atof( argv[4] );
	static nbBoneDef bones[nb_humanoidBoneCount];
	float standHeight = nbMakeHumanoidBones( 1.8f, 74.0f, bones, nb_humanoidBoneCount );
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = nb_humanoidBoneCount;
	static const nbClipDef aggro = { aggroIdleKeyframes, AGGROIDLE_KEYFRAMES, nb_humanoidBoneCount, true, true };
	static const nbClipDef fight = { fightIdleKeyframes, FIGHTIDLE_KEYFRAMES, nb_humanoidBoneCount, true, true };
	Run test = Create( &rig, standHeight, clip == 2 ? &fight : &aggro );
	Run reference = Create( &rig, standHeight, NULL );

	const int tracked[5] = { nb_humanoidHandLeft, nb_humanoidHandRight, nb_humanoidHead, nb_humanoidShinLeft,
							 nb_humanoidShinRight };
	b3Vec3 last[2][6], before[2][6];
	const char* outcome = "stood";
	bool balanced = false, settled = false;
	int seconds = 0, settleFrom = -1, count = 0;
	float handOff = 0.0f, handOffMost = 0.0f, headOff = 0.0f, headOffMost = 0.0f;
	float handJolt = 0.0f, shinJolt = 0.0f, pelvisJolt = 0.0f, settleJolt = 0.0f, handJoltRef = 0.0f;
	b3Vec3 refLast[2], refBefore[2];
	for ( int step = 0; step < STAND + RUN; ++step )
	{
		Run* runs[2] = { &test, &reference };
		for ( int r = 0; r < 2; ++r )
		{
			nbSteer steer = { b3Vec3_zero, 0.0f, true };
#ifndef CATCH_NO_KEEP
			steer.keepStance = r == 0 && keep != 0;
#else
			(void)keep;
#endif
			nbFigure_Steer( runs[r]->figure, &steer );
			if ( step == STAND && nbFigure_GetState( runs[r]->figure ) == nb_figureAnimated )
			{
				b3Vec3 push = { -sinf( dir ), 0.0f, -cosf( dir ) };
				b3Pos point = b3Body_GetPosition( nbFigure_GetBody( runs[r]->figure, bone ) );
				nbHitDef hit = { 1, bone, b3MulSV( impulse, push ), point };
				nbFigure_ApplyHit( runs[r]->figure, &hit );
			}
			nbWorld_Step( runs[r]->world, 1.0f / HZ, nbGetSubStepCount( HZ ) );
		}
		if ( step < STAND - 2 )
		{
			continue;
		}
		// The jolts of the figure with the stance of its own
		b3Vec3 now[6];
		for ( int k = 0; k < 5; ++k )
		{
			now[k] = Position( test.figure, tracked[k] );
		}
		now[5] = Position( test.figure, nb_humanoidPelvis );
		if ( step >= STAND )
		{
			for ( int k = 0; k < 6; ++k )
			{
				float jolt = Jolt( before[0][k], last[0][k], now[k] );
				if ( k < 2 )
				{
					handJolt = fmaxf( handJolt, jolt );
					if ( settleFrom >= 0 && step - settleFrom < HZ )
					{
						settleJolt = fmaxf( settleJolt, jolt );
					}
				}
				else if ( k == 3 || k == 4 )
				{
					shinJolt = fmaxf( shinJolt, jolt );
				}
				else if ( k == 5 )
				{
					pelvisJolt = fmaxf( pelvisJolt, jolt );
				}
			}
		}
		for ( int k = 0; k < 6; ++k )
		{
			before[0][k] = last[0][k];
			last[0][k] = now[k];
		}
		// and of the hands of the figure of the library
		for ( int k = 0; k < 2; ++k )
		{
			b3Vec3 hand = Position( reference.figure, tracked[k] );
			if ( step >= STAND )
			{
				handJoltRef = fmaxf( handJoltRef, Jolt( refBefore[k], refLast[k], hand ) );
			}
			refBefore[k] = refLast[k];
			refLast[k] = hand;
		}
		if ( step < STAND )
		{
			continue;
		}
		nbFigureState state = nbFigure_GetState( test.figure );
		if ( settled == false )
		{
			if ( state == nb_figureRagdoll || state == nb_figureGettingUp )
			{
				outcome = "fell";
				settled = true;
				seconds = step - STAND;
			}
			else if ( state == nb_figureBalancing )
			{
				balanced = true;
				// Hands and head against the pelvis, against those of the figure of the library while that one still
				// catches itself too
				if ( nbFigure_GetState( reference.figure ) == nb_figureBalancing )
				{
					float hands = 0.0f;
					for ( int k = 0; k < 2; ++k )
					{
						float off = 1000.0f *
									b3Length( b3Sub( Local( test.figure, tracked[k] ), Local( reference.figure, tracked[k] ) ) );
						hands += 0.5f * off;
						handOffMost = fmaxf( handOffMost, off );
					}
					float head = 1000.0f * b3Length( b3Sub( Local( test.figure, nb_humanoidHead ),
															Local( reference.figure, nb_humanoidHead ) ) );
					headOffMost = fmaxf( headOffMost, head );
					handOff += hands;
					headOff += head;
					count += 1;
				}
			}
			else if ( state == nb_figureAnimated && balanced )
			{
				outcome = "caught";
				settled = true;
				seconds = step - STAND;
				settleFrom = step;
			}
		}
	}
	if ( settled == false )
	{
		outcome = balanced ? "restless" : "stood";
	}
	nbFigureInfo info = nbFigure_GetInfo( test.figure );
	printf(
		"{\"name\": \"%s\", \"clip\": %d, \"bone\": %d, \"dir\": %s, \"impulse\": %s, \"keep\": %d, \"outcome\": \"%s\", "
		"\"seconds\": %.3f, \"steps\": %d, \"handOff\": %.1f, \"handOffMost\": %.1f, \"headOff\": %.1f, \"headOffMost\": %.1f, "
		"\"handJolt\": %.1f, \"shinJolt\": %.1f, \"pelvisJolt\": %.1f, \"settleJolt\": %.1f, \"handJoltRef\": %.1f}\n",
		argc > 6 ? argv[6] : "", clip, bone, argv[3], argv[4], keep, outcome, (float)seconds / HZ, info.stepCount,
		count > 0 ? handOff / count : 0.0f, handOffMost, count > 0 ? headOff / count : 0.0f, headOffMost, handJolt, shinJolt,
		pelvisJolt, settleJolt, handJoltRef );
	nbDestroyWorld( test.world );
	nbDestroyWorld( reference.world );
	return 0;
}

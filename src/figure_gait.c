// SPDX-License-Identifier: MIT

// The gait of the library recorded as a clip of the gait, see nbMakeHumanoidGaitClip: a steered humanoid walks or runs
// straight ahead on level ground in a world of its own until its gait is steady, and the pose it goes for in every
// update of one cycle becomes a keyframe, at the time its gait has, with the touchdowns and lift-offs where its gait
// times them. Played back as the clip of the gait of a figure, see nbFigureDef::gaitClips, it moves the body as the
// gait of the library does at that speed, so a program can try the clips of its gait against it, or start from it.

#include "figure.h"
#include "world.h"

#include "nebenan/nebenan.h"

#include <math.h>
#include <string.h>

// The recording steps 60 times a second. Its figure is animated and no joint is solved, so 4 substeps are enough
#define NB_RECORD_RATE 60.0f
#define NB_RECORD_SUBSTEPS 4

// The figure walks this long before the recording starts, its gait steady by then, and records for at most this long
#define NB_RECORD_SETTLE 4.0f
#define NB_RECORD_MOST 4.0f

// It starts this far back on ground this long, so it never reaches the end at the speeds a figure can go
#define NB_RECORD_START 240.0f
#define NB_RECORD_GROUND 250.0f

int nbMakeHumanoidGaitClip( float speed, float height, nbKeyframe* keyframes, b3Quat* rotations, int capacity,
							nbGaitClipDef* clip )
{
	return nbRecordHumanoidGait( speed, height, keyframes, rotations, capacity, clip, NULL );
}

// The same, and with swings how far each foot is along its swing in every keyframe, the left then the right, less than
// zero while it stands: the figure sets the legs of its clips against that, see nbGaitLegsAt
int nbRecordHumanoidGait( float speed, float height, nbKeyframe* keyframes, b3Quat* rotations, int capacity, nbGaitClipDef* clip,
						  float* swings )
{
	if ( keyframes == NULL || rotations == NULL || clip == NULL || capacity < 2 || ( speed > 0.0f ) == false ||
		 ( height > 0.0f ) == false )
	{
		return 0;
	}
	memset( clip, 0, sizeof( nbGaitClipDef ) );

	b3WorldDef physicsDef = b3DefaultWorldDef();
	b3WorldId physicsWorld = b3CreateWorld( &physicsDef );
	if ( b3World_IsValid( physicsWorld ) == false )
	{
		return 0;
	}
	b3BodyDef bodyDef = b3DefaultBodyDef();
	bodyDef.position = (b3Vec3){ 0.0f, -1.0f, 0.0f };
	b3BodyId groundId = b3CreateBody( physicsWorld, &bodyDef );
	b3BoxHull box = b3MakeBoxHull( 20.0f, 1.0f, NB_RECORD_GROUND );
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	b3CreateHullShape( groundId, &shapeDef, &box.base );

	nbWorldDef worldDef = nbDefaultWorldDef();
	worldDef.physicsWorld = physicsWorld;
	worldDef.asyncStep = false;
	nbWorldId worldId = nbCreateWorld( &worldDef );
	if ( nbWorld_IsValid( worldId ) == false )
	{
		b3DestroyWorld( physicsWorld );
		return 0;
	}

	nbBoneDef bones[nb_humanoidBoneCount];
	float stand = nbMakeHumanoidBones( height, 74.0f, bones, nb_humanoidBoneCount );
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = nb_humanoidBoneCount;
	nbFigureDef figureDef = nbDefaultFigureDef();
	figureDef.rig = &rig;
	figureDef.standHeight = stand;
	figureDef.position = b3ToPos( (b3Vec3){ 0.0f, 0.0f, -NB_RECORD_START } );
	figureDef.steered = true;
	// It starts as fast as it accelerates: the clip is a cycle of the steady gait, and with the start of the library,
	// see nbFigureSteering::startAcceleration, the recording met another moment of it and the clip began elsewhere in
	// the cycle
	figureDef.steering.startAcceleration = 0.0f;
	nbFigureId figureId = nbCreateFigure( worldId, &figureDef );
	nbSteer steer = { { 0.0f, 0.0f, speed }, 0.0f, true, false };
	nbFigure_Steer( figureId, &steer );

	// The idle clip holds its first pose, so the breath it takes does not run through the cycle and the clip loops
	// without a jump
	nbWorld* world = nbGetWorldFromId( worldId );
	world->figures.data[figureId.index1 - 1].clipSpeed = 0.0f;

	float timeStep = 1.0f / NB_RECORD_RATE;
	int settle = (int)( NB_RECORD_SETTLE * NB_RECORD_RATE );
	for ( int i = 0; i < settle; ++i )
	{
		nbWorld_Step( worldId, timeStep, NB_RECORD_SUBSTEPS );
	}

	// From the update after the cycle comes round, the phase of the gait as it goes on over the cycles, and the time a
	// keyframe has at it
	world = nbGetWorldFromId( worldId );
	const nbFigure* f = world->figures.data + ( figureId.index1 - 1 );
	int count = 0;
	bool recording = false;
	bool complete = false;
	float before = f->gaitPhase;
	float start = 0.0f;
	float phase = f->gaitPhase;
	float cycle = 0.0f;
	float stance = 0.0f;
	int most = (int)( NB_RECORD_MOST * NB_RECORD_RATE );
	b3Quat over[nb_humanoidBoneCount];
	b3Transform overRoot = b3Transform_identity;
	float overPhase = 1.0f;
	float overSwings[2] = { -1.0f, -1.0f };
	for ( int i = 0; i < most && nbFigure_GetState( figureId ) == nb_figureAnimated && f->gaitOn; ++i )
	{
		nbWorld_Step( worldId, timeStep, NB_RECORD_SUBSTEPS );
		world = nbGetWorldFromId( worldId );
		f = world->figures.data + ( figureId.index1 - 1 );
		float step = f->gaitPhase - before;
		phase += step - floorf( step );
		bool round = f->gaitPhase < before;
		before = f->gaitPhase;
		if ( recording == false )
		{
			if ( round == false || f->gaitPhaseRate <= 0.0f )
			{
				continue;
			}
			recording = true;
			start = phase;
			cycle = 1.0f / f->gaitPhaseRate;
			stance = f->gaitStance;
		}
		if ( phase - start >= 1.0f )
		{
			// the pose of the update that passes the end of the cycle, see below
			memcpy( over, f->pose, sizeof( over ) );
			overRoot = f->root;
			overPhase = phase - start;
			overSwings[0] = f->footSwings[0] ? f->swingAlong[0] : -1.0f;
			overSwings[1] = f->footSwings[1] ? f->swingAlong[1] : -1.0f;
			complete = true;
			break;
		}
		if ( count + 1 >= capacity )
		{
			break;
		}
		b3Quat* pose = rotations + count * nb_humanoidBoneCount;
		memcpy( pose, f->pose, sizeof( b3Quat ) * nb_humanoidBoneCount );
		keyframes[count] = (nbKeyframe){ ( phase - start ) * cycle, pose, f->root };
		if ( swings != NULL )
		{
			swings[2 * count] = f->footSwings[0] ? f->swingAlong[0] : -1.0f;
			swings[2 * count + 1] = f->footSwings[1] ? f->swingAlong[1] : -1.0f;
		}
		count += 1;
	}

	if ( complete && count > 1 )
	{
		// A cycle of the gait is no whole number of updates, and a foot lifts in an update: from one cycle to the next its
		// swing is up to an update off its phase, and the pose a cycle after the first keyframe is not that keyframe
		// again. Closed on the first keyframe as it is, the legs of the clip went as far as in a whole update over the
		// last piece of the cycle, a quarter of an update long at 4.8 m/s: the thigh of the swinging leg 7 degrees in 4
		// ms. So what the pose a cycle on differs from the first keyframe is spread over the cycle: every keyframe is
		// turned by the share of it its time has of the cycle, and the clip comes round on its first keyframe evenly.
		{
			float last = keyframes[count - 1].time / cycle;
			float u = overPhase > last ? b3ClampFloat( ( 1.0f - last ) / ( overPhase - last ), 0.0f, 1.0f ) : 1.0f;
			const b3Quat* before = rotations + ( count - 1 ) * nb_humanoidBoneCount;
			b3Quat turn[nb_humanoidBoneCount];
			for ( int b = 0; b < nb_humanoidBoneCount; ++b )
			{
				turn[b] = b3NormalizeQuat( b3MulQuat( rotations[b], b3Conjugate( b3NLerp( before[b], over[b], u ) ) ) );
				if ( turn[b].s < 0.0f )
				{
					turn[b] = (b3Quat){ b3Neg( turn[b].v ), -turn[b].s };
				}
			}
			b3Transform end = { b3Lerp( keyframes[count - 1].root.p, overRoot.p, u ),
								b3NLerp( keyframes[count - 1].root.q, overRoot.q, u ) };
			b3Vec3 move = b3Sub( keyframes[0].root.p, end.p );
			b3Quat rootTurn = b3NormalizeQuat( b3MulQuat( keyframes[0].root.q, b3Conjugate( end.q ) ) );
			if ( rootTurn.s < 0.0f )
			{
				rootTurn = (b3Quat){ b3Neg( rootTurn.v ), -rootTurn.s };
			}
			float along[2] = { 0.0f, 0.0f };
			for ( int k = 0; k < 2 && swings != NULL; ++k )
			{
				float a = swings[2 * ( count - 1 ) + k];
				if ( a >= 0.0f && overSwings[k] >= 0.0f && swings[k] >= 0.0f )
				{
					along[k] = swings[k] - ( a + u * ( overSwings[k] - a ) );
				}
			}
			for ( int i = 1; i < count; ++i )
			{
				float share = keyframes[i].time / cycle;
				b3Quat* pose = rotations + i * nb_humanoidBoneCount;
				for ( int b = 0; b < nb_humanoidBoneCount; ++b )
				{
					pose[b] = b3NormalizeQuat( b3MulQuat( b3NLerp( b3Quat_identity, turn[b], share ), pose[b] ) );
				}
				keyframes[i].root.p = b3MulAdd( keyframes[i].root.p, share, move );
				keyframes[i].root.q =
					b3NormalizeQuat( b3MulQuat( b3NLerp( b3Quat_identity, rootTurn, share ), keyframes[i].root.q ) );
				for ( int k = 0; k < 2 && swings != NULL; ++k )
				{
					if ( swings[2 * i + k] >= 0.0f )
					{
						swings[2 * i + k] = b3ClampFloat( swings[2 * i + k] + share * along[k], 0.0f, 1.0f );
					}
				}
			}
		}
		// The cycle ends on the pose it started with, and the feet touch down and lift off where the gait times them
		b3Quat* pose = rotations + count * nb_humanoidBoneCount;
		memcpy( pose, rotations, sizeof( b3Quat ) * nb_humanoidBoneCount );
		keyframes[count] = (nbKeyframe){ cycle, pose, keyframes[0].root };
		if ( swings != NULL )
		{
			swings[2 * count] = swings[0];
			swings[2 * count + 1] = swings[1];
		}
		count += 1;

		float offset = start - floorf( start );
		for ( int k = 0; k < 2; ++k )
		{
			float down = 0.5f * (float)k - offset;
			float up = down + stance;
			clip->footDown[k] = ( down - floorf( down ) ) * cycle;
			clip->footUp[k] = ( up - floorf( up ) ) * cycle;
		}
		clip->clip.keyframes = keyframes;
		clip->clip.keyframeCount = count;
		clip->clip.boneCount = nb_humanoidBoneCount;
		clip->clip.loop = true;
		clip->clip.moveRoot = true;
		clip->speed = speed;
	}
	else
	{
		count = 0;
	}

	nbDestroyWorld( worldId );
	b3DestroyWorld( physicsWorld );
	return count;
}

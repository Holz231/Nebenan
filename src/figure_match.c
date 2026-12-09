// SPDX-License-Identifier: MIT

// A steered humanoid that walks after a bank of recorded motions instead of its gait, F101 in the roadmap, round 257:
// no IK and no learned network yet. Every NB_MATCH_PERIOD it looks in the bank for the frame whose next second fits
// best where the game steers it and whose pose fits the one it has, and plays on from there: the idea of motion
// matching in games, taken as an idea only. It goes over the ground as the root goes in the recording, its capsule
// meeting walls, ground and other figures as that of a steered figure does, see nbMoveSteered, and its heading turns
// toward the one it wants by at most NB_MATCH_STEER on top of how the recording turns. Going over to another frame its
// pose keeps how far it was from the new one and lets that fade over NB_MATCH_FADE, so it does not jump.
//
// Deterministic as the rest of the library: the search in a fixed order, no threads within it, no function of the libm.

#include "figure.h"
#include "motion_bank.h"
#include "world.h"

#include "nebenan/nebenan.h"

#include <float.h>
#include <stdlib.h>
#include <string.h>

// How often the figure looks for a frame to go on from, in seconds
#define NB_MATCH_PERIOD 0.15f

// How long the offset of the pose fades after it went over to another frame, in seconds
#define NB_MATCH_FADE 0.25f

// How fast the heading turns toward the one the game wants on top of the turn of the recording, in radians a second
#define NB_MATCH_STEER 0.5f

// The way ahead the query lays out: the velocity gets to the one the game wants with this time constant, and the
// heading at this turn rate, in seconds and radians a second
#define NB_MATCH_EASE 0.2f
#define NB_MATCH_TURN 4.0f

// Going over to another frame only where it costs this share of going on or less, and lies more than this many frames
// away from where the figure plays in the same motion
#define NB_MATCH_BETTER 0.6f
#define NB_MATCH_NEAR 6

// The weights of the groups of features, see NB_BANK_GROUPS: way ahead, facing, feet, speed of the feet, speed of the root
static const float nbMatchWeights[NB_BANK_GROUPS] = { 3.0f, 1.5f, 0.5f, 0.5f, 0.5f };

// How many times as large the figure is as the humanoid of 1.8 m the bank is made for
static float nbMatchScale( const nbFigure* f )
{
	return f->def.standHeight / NB_HUMANOID_STAND;
}

// The heading the game wants and the velocity, in the frame of the figure, x to its left and z ahead, in meters a second
// of the humanoid of 1.8 m the bank is made for
static void nbMatchWish( const nbFigure* f, float scale, float* turn, float* vx, float* vz )
{
	b3Vec3 v = f->steer.velocity;
	b3CosSin cs = b3ComputeCosSin( f->heading );
	// x to the left: (cos h, 0, -sin h), z ahead: (sin h, 0, cos h)
	*vx = ( cs.cosine * v.x - cs.sine * v.z ) / scale;
	*vz = ( cs.sine * v.x + cs.cosine * v.z ) / scale;
	float want = f->steer.heading;
	if ( f->steer.faceVelocity )
	{
		bool moving = v.x * v.x + v.z * v.z > 0.01f * scale * scale;
		want = moving ? b3Atan2( v.x, v.z ) : f->heading;
	}
	*turn = nbWrapAngle( want - f->heading );
}

// The query of a search: the way ahead as the figure would go it toward what the game wants, from the velocity of the
// frame it plays, and its pose as that frame has it
static void nbMatchQuery( const nbFigure* f, const float* now, float scale, float* query )
{
	float turn, wantX, wantZ;
	nbMatchWish( f, scale, &turn, &wantX, &wantZ );
	float vx = now[24], vz = now[26];
	float x = 0.0f, z = 0.0f, h = 0.0f;
	const float dt = 1.0f / 30.0f;
	float ease = dt / NB_MATCH_EASE;
	for ( int step = 1; step <= 30; ++step )
	{
		// The velocity the game wants stays where it is in the frame of the heading the figure has now
		vx += ( wantX - vx ) * ease;
		vz += ( wantZ - vz ) * ease;
		x += vx * dt;
		z += vz * dt;
		h += b3ClampFloat( turn - h, -NB_MATCH_TURN * dt, NB_MATCH_TURN * dt );
		if ( step % 10 == 0 )
		{
			int a = step / 10 - 1;
			b3CosSin cs = b3ComputeCosSin( h );
			query[4 * a + 0] = x;
			query[4 * a + 1] = z;
			query[4 * a + 2] = cs.sine;
			query[4 * a + 3] = cs.cosine;
		}
	}
	memcpy( query + 12, now + 12, sizeof( float ) * ( NB_BANK_FEATURES - 12 ) );
}

// Go over to a frame: the offset of the pose from the bank as it is now, which fades from here
static void nbMatchJump( nbFigure* f, const nbMotionBank* bank, float time, bool keep )
{
	b3Quat pose[nb_humanoidBoneCount];
	b3Transform root;
	b3Vec3 ground;
	float heading;
	nbBankSample( bank, time, pose, &root, &ground, &heading );
	for ( int i = 1; i < nb_humanoidBoneCount; ++i )
	{
		f->matchOffset[i] = keep ? b3NormalizeQuat( b3MulQuat( f->pose[i], b3Conjugate( pose[i] ) ) ) : b3Quat_identity;
	}
	f->matchOffset[0] = b3Quat_identity;
	f->matchRootOffset = keep ? b3NormalizeQuat( b3MulQuat( f->root.q, b3Conjugate( root.q ) ) ) : b3Quat_identity;
	f->matchHeightOffset = keep ? f->root.p.y - root.p.y * nbMatchScale( f ) : 0.0f;
	f->matchTime = time;
	f->matchGround = ground;
	f->matchGroundHeading = heading;
	f->matchSince = 0.0f;
}

void nbMatchAdvance( const nbWorld* world, nbFigure* f, float timeStep )
{
	const nbMotionBank* bank = f->bank;
	float scale = nbMatchScale( f );
	nbMotionBankInfo info = nbMotionBank_GetInfo( bank );
	float rate = info.frameRate;
	bool fresh = f->matchUpdate != world->figureUpdates - 1;
	f->matchUpdate = world->figureUpdates;

	// Started, or back after it did not walk after the bank: from the frame that fits best, the pose it has fading
	// into it
	f->matchClock -= timeStep;
	int last = nbBankLastFrame( bank, (int)f->matchTime );
	bool end = f->matchTime + rate * timeStep >= (float)last;
	if ( fresh || f->matchClock <= 0.0f || end )
	{
		float query[NB_BANK_FEATURES];
		nbMatchQuery( f, nbBankFeaturesAt( bank, f->matchTime ), scale, query );
		float cost;
		int best = nbBankSearch( bank, query, nbMatchWeights, &cost );
		int here = (int)f->matchTime;
		bool stay = false;
		if ( fresh == false && end == false )
		{
			bool same = nbBankMotionOf( bank, best ) == nbBankMotionOf( bank, here ) && abs( best - here ) <= NB_MATCH_NEAR;
			stay = same || cost >= NB_MATCH_BETTER * nbBankCost( bank, here, query, nbMatchWeights );
		}
		if ( best >= 0 && stay == false )
		{
			nbMatchJump( f, bank, (float)best, true );
			f->matchSwitches += fresh ? 0 : 1;
		}
		f->matchClock = NB_MATCH_PERIOD;
	}

	// On through the recording
	f->matchTime = b3MinFloat( f->matchTime + rate * timeStep, (float)nbBankLastFrame( bank, (int)f->matchTime ) );
	f->matchSince += timeStep;

	b3Quat pose[nb_humanoidBoneCount];
	b3Transform root;
	b3Vec3 ground;
	float heading;
	nbBankSample( bank, f->matchTime, pose, &root, &ground, &heading );

	// How the root went over the ground of the recording in this update, in the frame it faced before, and how it turned
	b3Vec3 moved = b3Sub( ground, f->matchGround );
	b3CosSin was = b3ComputeCosSin( f->matchGroundHeading );
	float left = was.cosine * moved.x - was.sine * moved.z;
	float ahead = was.sine * moved.x + was.cosine * moved.z;
	float turned = nbWrapAngle( heading - f->matchGroundHeading );
	f->matchGround = ground;
	f->matchGroundHeading = heading;

	// The same over the ground of the world, from the heading of the figure, and its heading turned as the recording
	// turns and a little toward the one the game wants
	b3CosSin now = b3ComputeCosSin( f->heading );
	float inverse = timeStep > 0.0f ? scale / timeStep : 0.0f;
	f->matchVelocity = (b3Vec3){ ( now.cosine * left + now.sine * ahead ) * inverse, 0.0f,
								 ( -now.sine * left + now.cosine * ahead ) * inverse };
	float wish, wishX, wishZ;
	nbMatchWish( f, scale, &wish, &wishX, &wishZ );
	float steer = b3ClampFloat( nbWrapAngle( wish - turned ), -NB_MATCH_STEER * timeStep, NB_MATCH_STEER * timeStep );
	f->matchHeading = nbWrapAngle( f->heading + turned + steer );

	// The pose of the bank with the offset that fades, eased out
	float t = b3ClampFloat( f->matchSince / NB_MATCH_FADE, 0.0f, 1.0f );
	float keep = 1.0f - t * t * ( 3.0f - 2.0f * t );
	f->pose[0] = b3Quat_identity;
	for ( int i = 1; i < nb_humanoidBoneCount; ++i )
	{
		b3Quat offset = keep > 0.0f ? b3NLerp( b3Quat_identity, f->matchOffset[i], keep ) : b3Quat_identity;
		f->pose[i] = b3NormalizeQuat( b3MulQuat( offset, pose[i] ) );
	}
	b3Quat rootOffset = keep > 0.0f ? b3NLerp( b3Quat_identity, f->matchRootOffset, keep ) : b3Quat_identity;
	f->root.q = b3NormalizeQuat( b3MulQuat( rootOffset, root.q ) );
	f->root.p = (b3Vec3){ 0.0f, root.p.y * scale + keep * f->matchHeightOffset, 0.0f };
}

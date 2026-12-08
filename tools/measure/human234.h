// human234.h: whether the poses of a humanoid are ones a person can take, round 234. For stance202.c built with
// -DHUMAN. It reads the bones as the library shows them, update for update, and counts
//   past    how far each joint lies past the limits of its bone, see nbCheckJoint: the twist of a ball joint or the
//           angle of a hinge past its range, the swing of a ball joint past the edge of its cone, a hinge turned about
//           another axis than its own; for the legs (legs) and since round 252 for the trunk (trunk)
//           each kind of limit apart
//   deep    how deep two bones that no joint joins lie in each other, see nbFigure_CheckPose
//   speed   how fast each joint turns, and how hard its turn changes from one update to the next
//   apart   how far the pivot of a joint in the parent lies from the origin of its bone
//   zmp     how far the point where the ground would have to carry the body, for its weight and for how its center of
//           mass speeds up (zero moment point), lies outside the soles on the ground
// Past and deep are the pose check of the library, so this measures libraries from round 234 on. Until the check was
// built into the library, this file measured both itself, the swing by b3GetSwingLimitSeparation, which far past the
// edge of a cone reads less than the angle: the counts of the first measurement of round 234 are from that.
#pragma once

#include "nebenan/nebenan.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define HUMAN_BONES nb_humanoidBoneCount
#define HUMAN_GROUND 0.015f
#define HUMAN_DEEP 0.005f
#define HUMAN_ZMP 0.03f

typedef struct Human
{
	// Per joint, radians: the most it lies past its limits, in how many updates more than a degree, what it is past at
	// its worst (0 swing about +x, 1 about -x, 2 about +y, 3 about -y, 4 twist or hinge above, 5 below, 6 off its hinge,
	// 7 a round cone, see nbJointLimit) and in which update
	float past[HUMAN_BONES];
	int pastCount[HUMAN_BONES], pastKind[HUMAN_BONES], pastAt[HUMAN_BONES];
	// The most it lies past them in the updates before the given one, while the figure still stands as it was made,
	// and the most for each of the kinds over all updates
	float pastStand[HUMAN_BONES], pastOf[HUMAN_BONES][8];
	// How fast it turns, rad/s, and how hard that changes, rad/s^2, at most, and when
	float speed[HUMAN_BONES], accel[HUMAN_BONES];
	int speedAt[HUMAN_BONES], accelAt[HUMAN_BONES];
	// How far a pivot lies from its bone at most, meters
	float apart;
	// The two bones that lie deepest in each other, meters, when, and the updates with a pair deeper than HUMAN_DEEP
	float deep;
	int deepA, deepB, deepAt, deepCount;
	// The zero moment point outside the soles at most, meters, when, in how many updates more than HUMAN_ZMP, and the
	// updates with a sole on the ground and with none
	float zmp;
	int zmpAt, zmpCount, grounded, airborne;
	// Round 236: how far the pelvis is turned about up against the chest from stand on, at most and in the mean, in
	// radians, and how far the pelvis gets over the ground in the second in which it gets farthest, in meters
	float twist, twistMean, goes;
	// Round 253: how deep a hand or a forearm lies in a thigh, the pelvis or the belly, meters, which pair and when, and
	// in how many updates deeper than HUMAN_DEEP; from the capsules of the bones, a box as the capsule along its x axis
	// that holds it, see nbArmGap, not from the pose check, which tells only the deepest pair of an update
	float armDeep;
	int armA, armB, armAt, armCount;
} Human;

static b3Vec3 HumanPoint( b3Transform t, b3Vec3 p )
{
	return b3Add( t.p, b3RotateVector( t.q, p ) );
}

// The middle of the shape of a bone in its frame
static b3Vec3 HumanCenter( const nbBoneDef* bone )
{
	return bone->shape == nb_capsuleBone ? b3Lerp( bone->start, bone->end, 0.5f ) : bone->center;
}

// How deep two bones lie in each other, meters, from their capsules, a box as the capsule along its x axis that holds
// it with the larger of its half extents in y and z as the radius; negative where they are apart
static void HumanCapsule( const nbBoneDef* bone, b3Transform t, b3Vec3* p, b3Vec3* q, float* radius )
{
	b3Vec3 a = bone->start, b = bone->end;
	*radius = bone->radius;
	if ( bone->shape != nb_capsuleBone )
	{
		*radius = fmaxf( bone->halfExtents.y, bone->halfExtents.z );
		float along = fmaxf( bone->halfExtents.x - *radius, 0.0f );
		a = b3MulSub( bone->center, along, b3Vec3_axisX );
		b = b3MulAdd( bone->center, along, b3Vec3_axisX );
	}
	*p = HumanPoint( t, a );
	*q = HumanPoint( t, b );
}

static float HumanDepth( const nbBoneDef* bones, const b3Transform* t, int i, int k )
{
	b3Vec3 p1, q1, p2, q2;
	float r1, r2;
	HumanCapsule( bones + i, t[i], &p1, &q1, &r1 );
	HumanCapsule( bones + k, t[k], &p2, &q2, &r2 );
	b3SegmentDistanceResult r = b3SegmentDistance( p1, q1, p2, q2 );
	return r1 + r2 - b3Length( b3Sub( r.point1, r.point2 ) );
}

// The rotation of a bone against its rest pose, as a keyframe has it, from the bones as they are
static b3Quat HumanRotation( const nbBoneDef* bones, const b3Transform* tf, int i )
{
	b3Quat frame = b3MulQuat( tf[bones[i].parent].q, bones[i].restTransform.q );
	return b3NormalizeQuat( b3InvMulQuat( frame, tf[i].q ) );
}

static float HumanCross( b3Vec3 o, b3Vec3 a, b3Vec3 b )
{
	return ( a.x - o.x ) * ( b.z - o.z ) - ( a.z - o.z ) * ( b.x - o.x );
}

// How far a point lies outside the convex hull of points on the ground, meters, 0 inside
static float HumanOutside( b3Vec3 p, b3Vec3* points, int count )
{
	// Sorted by x, then z, and the hull by the monotone chain
	for ( int i = 1; i < count; ++i )
	{
		for ( int j = i;
			  j > 0 && ( points[j].x < points[j - 1].x || ( points[j].x == points[j - 1].x && points[j].z < points[j - 1].z ) );
			  --j )
		{
			b3Vec3 swap = points[j];
			points[j] = points[j - 1];
			points[j - 1] = swap;
		}
	}
	b3Vec3 hull[2 * 8 + 2];
	int n = 0;
	for ( int i = 0; i < count; ++i )
	{
		while ( n >= 2 && HumanCross( hull[n - 2], hull[n - 1], points[i] ) <= 0.0f )
		{
			--n;
		}
		hull[n++] = points[i];
	}
	for ( int i = count - 2, lower = n + 1; i >= 0; --i )
	{
		while ( n >= lower && HumanCross( hull[n - 2], hull[n - 1], points[i] ) <= 0.0f )
		{
			--n;
		}
		hull[n++] = points[i];
	}
	n = n > 1 ? n - 1 : n;
	bool inside = n >= 3;
	float least = 1.0e9f;
	for ( int i = 0; i < n; ++i )
	{
		b3Vec3 a = hull[i], b = hull[( i + 1 ) % n];
		inside = inside && HumanCross( a, b, p ) >= 0.0f;
		float dx = b.x - a.x, dz = b.z - a.z;
		float length2 = dx * dx + dz * dz;
		float t = length2 > 0.0f ? fmaxf( 0.0f, fminf( 1.0f, ( ( p.x - a.x ) * dx + ( p.z - a.z ) * dz ) / length2 ) ) : 0.0f;
		float ox = p.x - a.x - t * dx, oz = p.z - a.z - t * dz;
		least = fminf( least, sqrtf( ox * ox + oz * oz ) );
	}
	return inside ? 0.0f : least;
}

// Measures the bones of a figure over the updates from to, hz of them a second, on ground at height 0, with the pose
// check of the library for each update; it stands as it was made in the updates before stand
static void Humanly( const nbBoneDef* bones, const b3Transform ( *tf )[HUMAN_BONES], const nbPoseCheck* checks, int from, int to,
					 int stand, float hz, Human* out )
{
	*out = ( Human ){ 0 };
	float mass = 0.0f;
	for ( int i = 0; i < HUMAN_BONES; ++i )
	{
		mass += bones[i].mass;
	}
	b3Quat before[HUMAN_BONES];
	b3Vec3 turn[HUMAN_BONES];
	float twistSum = 0.0f;
	for ( int step = from; step < to; ++step )
	{
		const b3Transform* t = tf[step];
		if ( step >= stand )
		{
			b3Vec3 pelvis = b3RotateVector( t[nb_humanoidPelvis].q, b3Vec3_axisZ );
			b3Vec3 chest = b3RotateVector( t[nb_humanoidChest].q, b3Vec3_axisZ );
			float twist = atan2f( pelvis.x, pelvis.z ) - atan2f( chest.x, chest.z );
			twist = fabsf( twist > B3_PI ? twist - 2.0f * B3_PI : ( twist < -B3_PI ? twist + 2.0f * B3_PI : twist ) );
			out->twist = fmaxf( out->twist, twist );
			twistSum += twist;
			int second = (int)( hz + 0.5f );
			if ( step - second >= from )
			{
				b3Vec3 way = b3Sub( t[nb_humanoidPelvis].p, tf[step - second][nb_humanoidPelvis].p );
				out->goes = fmaxf( out->goes, sqrtf( way.x * way.x + way.z * way.z ) );
			}
		}
		for ( int i = 1; i < HUMAN_BONES; ++i )
		{
			if ( bones[i].joint == nb_fixedJoint )
			{
				continue;
			}
			b3Quat rotation = HumanRotation( bones, t, i );
			nbJointCheck joint = nbCheckJoint( bones + i, rotation );
			float past = fmaxf( joint.twist, joint.swing );
			// JOINTTRACE=1, round 237: every joint in every update of the walk on stderr, its swing about x and about y
			// of its joint frame and its twist, as the limits of nbBoneDef count them, and how far past, in degrees
			if ( step >= stand && getenv( "JOINTTRACE" ) != NULL )
			{
				b3Quat frame = bones[i].jointFrame;
				b3Quat q = b3NormalizeQuat( b3MulQuat( b3MulQuat( b3Conjugate( frame ), rotation ), frame ) );
				q = q.s < 0.0f ? b3NegateQuat( q ) : q;
				float w = fmaxf( sqrtf( q.v.z * q.v.z + q.s * q.s ), 1.0e-6f );
				float tx = ( q.s * q.v.x - q.v.z * q.v.y ) / ( w * ( 1.0f + w ) );
				float ty = ( q.v.z * q.v.x + q.s * q.v.y ) / ( w * ( 1.0f + w ) );
				const float degrees = 180.0f / B3_PI;
				fprintf( stderr, "JT %d %d %.2f %.2f %.2f %.2f\n", step - stand, i, 4.0f * atanf( tx ) * degrees,
						 4.0f * atanf( ty ) * degrees, 2.0f * atan2f( q.v.z, q.s ) * degrees, past * degrees );
			}
			int kind = (int)( joint.twist >= joint.swing ? joint.twistLimit : joint.swingLimit ) - 1;
			if ( joint.twist > 0.0f )
			{
				out->pastOf[i][joint.twistLimit - 1] = fmaxf( out->pastOf[i][joint.twistLimit - 1], joint.twist );
			}
			if ( joint.swing > 0.0f )
			{
				out->pastOf[i][joint.swingLimit - 1] = fmaxf( out->pastOf[i][joint.swingLimit - 1], joint.swing );
			}
			if ( step < stand )
			{
				out->pastStand[i] = fmaxf( out->pastStand[i], past );
			}
			out->pastCount[i] += past > B3_PI / 180.0f ? 1 : 0;
			if ( past > out->past[i] )
			{
				out->past[i] = past;
				out->pastKind[i] = kind;
				out->pastAt[i] = step;
			}
			b3Vec3 pivot = HumanPoint( t[bones[i].parent], bones[i].restTransform.p );
			out->apart = fmaxf( out->apart, b3Length( b3Sub( pivot, t[i].p ) ) );

			// How the joint turned since the update before, as a vector along its axis, rad/s
			b3Quat q =
				b3NormalizeQuat( b3MulQuat( b3MulQuat( b3Conjugate( bones[i].jointFrame ), rotation ), bones[i].jointFrame ) );
			b3Vec3 now = b3Vec3_zero;
			if ( step > from )
			{
				b3Quat d = b3MulQuat( q, b3Conjugate( before[i] ) );
				d = d.s < 0.0f ? b3NegateQuat( d ) : d;
				float sine = b3Length( d.v );
				float angle = 2.0f * atan2f( sine, d.s );
				now = sine > 1.0e-9f ? b3MulSV( angle * hz / sine, d.v ) : b3Vec3_zero;
				if ( angle * hz > out->speed[i] )
				{
					out->speed[i] = angle * hz;
					out->speedAt[i] = step;
				}
			}
			if ( step > from + 1 )
			{
				float accel = b3Length( b3Sub( now, turn[i] ) ) * hz;
				if ( accel > out->accel[i] )
				{
					out->accel[i] = accel;
					out->accelAt[i] = step;
				}
			}
			before[i] = q;
			turn[i] = now;
		}

		out->deepCount += checks[step].depth > HUMAN_DEEP ? 1 : 0;
		{
			static const int arms[4] = { nb_humanoidForearmLeft, nb_humanoidHandLeft, nb_humanoidForearmRight,
										 nb_humanoidHandRight };
			static const int body[4] = { nb_humanoidThighLeft, nb_humanoidThighRight, nb_humanoidPelvis, nb_humanoidBelly };
			float most = -1.0f;
			for ( int a = 0; a < 4; ++a )
			{
				for ( int b = 0; b < 4; ++b )
				{
					float depth = HumanDepth( bones, tf[step], arms[a], body[b] );
					if ( depth > most )
					{
						most = depth;
					}
					if ( depth > out->armDeep )
					{
						out->armDeep = depth;
						out->armA = arms[a];
						out->armB = body[b];
						out->armAt = step;
					}
				}
			}
			out->armCount += most > HUMAN_DEEP ? 1 : 0;
		}
		if ( checks[step].depth > out->deep )
		{
			out->deep = checks[step].depth;
			out->deepA = checks[step].boneA;
			out->deepB = checks[step].boneB;
			out->deepAt = step;
		}
	}

	// The center of mass, how it speeds up over a tenth of a second, and the soles on the ground under it
	enum
	{
		span = 3
	};
	for ( int step = from + span; step + span < to; ++step )
	{
		b3Vec3 com[3] = { b3Vec3_zero, b3Vec3_zero, b3Vec3_zero };
		for ( int c = 0; c < 3; ++c )
		{
			const b3Transform* t = tf[step + ( c - 1 ) * span];
			for ( int i = 0; i < HUMAN_BONES; ++i )
			{
				com[c] = b3MulAdd( com[c], bones[i].mass / mass, HumanPoint( t[i], HumanCenter( bones + i ) ) );
			}
		}
		float rate = hz / span;
		b3Vec3 accel = b3MulSV( rate * rate, b3Add( b3Sub( com[2], com[1] ), b3Sub( com[0], com[1] ) ) );
		b3Vec3 soles[8];
		int count = 0;
		for ( int k = 0; k < 2; ++k )
		{
			int foot = k == 0 ? nb_humanoidFootLeft : nb_humanoidFootRight;
			b3Vec3 h = bones[foot].halfExtents, c = bones[foot].center;
			for ( int corner = 0; corner < 4; ++corner )
			{
				b3Vec3 local = { c.x + ( corner & 1 ? h.x : -h.x ), c.y + ( corner & 2 ? h.y : -h.y ), c.z - h.z };
				b3Vec3 world = HumanPoint( tf[step][foot], local );
				if ( world.y < HUMAN_GROUND )
				{
					soles[count++] = world;
				}
			}
		}
		if ( count == 0 )
		{
			out->airborne += 1;
			continue;
		}
		out->grounded += 1;
		float push = accel.y + 9.81f;
		if ( push < 1.0f )
		{
			// The ground would have to pull: as far out as a point can be
			push = 1.0f;
		}
		b3Vec3 zmp = { com[1].x - com[1].y * accel.x / push, 0.0f, com[1].z - com[1].y * accel.z / push };
		float outside = HumanOutside( zmp, soles, count );
		out->zmpCount += outside > HUMAN_ZMP ? 1 : 0;
		if ( outside > out->zmp )
		{
			out->zmp = outside;
			out->zmpAt = step;
		}
	}
	out->twistMean = to > stand ? twistSum / (float)( to - b3MaxInt( stand, from ) ) : 0.0f;
}

static void HumanPrint( const char* name, const Human* h, int from )
{
	const float deg = 180.0f / B3_PI;
	printf( "\"%s\": {\"past\": [", name );
	for ( int i = 1; i < HUMAN_BONES; ++i )
	{
		printf( "%s%.1f", i > 1 ? ", " : "", deg * h->past[i] );
	}
	printf( "], \"stand\": [" );
	for ( int i = 1; i < HUMAN_BONES; ++i )
	{
		printf( "%s%.1f", i > 1 ? ", " : "", deg * h->pastStand[i] );
	}
	printf( "], \"legs\": [" );
	for ( int i = nb_humanoidThighLeft; i < HUMAN_BONES; ++i )
	{
		for ( int k = 0; k < 7; ++k )
		{
			printf( "%s%.1f", i > nb_humanoidThighLeft || k > 0 ? ", " : "", deg * h->pastOf[i][k] );
		}
	}
	// Round 252: the same for the trunk, belly to head, the twist apart from the swing
	printf( "], \"trunk\": [" );
	for ( int i = nb_humanoidBelly; i <= nb_humanoidHead; ++i )
	{
		for ( int k = 0; k < 8; ++k )
		{
			printf( "%s%.1f", i > nb_humanoidBelly || k > 0 ? ", " : "", deg * h->pastOf[i][k] );
		}
	}
	printf( "], \"pastN\": [" );
	for ( int i = 1; i < HUMAN_BONES; ++i )
	{
		printf( "%s%d", i > 1 ? ", " : "", h->pastCount[i] );
	}
	printf( "], \"kind\": [" );
	for ( int i = 1; i < HUMAN_BONES; ++i )
	{
		printf( "%s%d", i > 1 ? ", " : "", h->pastKind[i] );
	}
	printf( "], \"pastAt\": [" );
	for ( int i = 1; i < HUMAN_BONES; ++i )
	{
		printf( "%s%d", i > 1 ? ", " : "", h->pastAt[i] - from );
	}
	printf( "], \"speed\": [" );
	for ( int i = 1; i < HUMAN_BONES; ++i )
	{
		printf( "%s%.1f", i > 1 ? ", " : "", h->speed[i] );
	}
	printf( "], \"speedAt\": [" );
	for ( int i = 1; i < HUMAN_BONES; ++i )
	{
		printf( "%s%d", i > 1 ? ", " : "", h->speedAt[i] - from );
	}
	printf( "], \"accel\": [" );
	for ( int i = 1; i < HUMAN_BONES; ++i )
	{
		printf( "%s%.0f", i > 1 ? ", " : "", h->accel[i] );
	}
	printf( "], \"accelAt\": [" );
	for ( int i = 1; i < HUMAN_BONES; ++i )
	{
		printf( "%s%d", i > 1 ? ", " : "", h->accelAt[i] - from );
	}
	printf( "], \"armDeep\": %.1f, \"armPair\": [%d, %d], \"armAt\": %d, \"armN\": %d", 1000.0f * h->armDeep, h->armA, h->armB,
			h->armAt - from, h->armCount );
	printf( ", \"apart\": %.2f, \"deep\": %.1f, \"deepPair\": [%d, %d], \"deepAt\": %d, \"deepN\": %d, \"zmp\": %.0f, "
			"\"zmpAt\": %d, \"zmpN\": %d, \"grounded\": %d, \"airborne\": %d, \"twist\": %.1f, \"twistMean\": %.1f, "
			"\"goes\": %.3f}",
			1000.0f * h->apart, 1000.0f * h->deep, h->deepA, h->deepB, h->deepAt - from, h->deepCount, 1000.0f * h->zmp,
			h->zmpAt - from, h->zmpCount, h->grounded, h->airborne, deg * h->twist, deg * h->twistMean, h->goes );
}

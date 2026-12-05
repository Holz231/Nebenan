// human234.h: whether the poses of a humanoid are ones a person can take, round 234. For stance202.c built with -DHUMAN
// and for clips234.c. It reads the bones as the library shows them, update for update, and measures
//   past    how far each joint lies past the limits the skeleton has for the body that falls, see nbMakeHumanoidBones:
//           the swing of a ball joint past the edge of its cone, its twist past its range, the angle of a hinge past
//           its range and how far a hinge turns about another axis than its own, as Box3D measures them
//   speed   how fast each joint turns, and how hard its turn changes from one update to the next
//   deep    how deep two bones that no joint joins lie in each other
//   apart   how far the pivot of a joint in the parent lies from the origin of its bone
//   zmp     how far the point where the ground would have to carry the body, for its weight and for how its center of
//           mass speeds up (zero moment point), lies outside the soles on the ground
// The limits are those of nbBoneDef, nothing here is tuned.
#pragma once

#include "nebenan/nebenan.h"

#include <math.h>
#include <stdio.h>

#define HUMAN_BONES nb_humanoidBoneCount
#define HUMAN_GROUND 0.015f
#define HUMAN_DEEP 0.005f
#define HUMAN_ZMP 0.03f

typedef struct Human
{
	// Per joint, radians: the most it lies past its limits, in how many updates more than a degree, what it is past at
	// its worst (0 swing about +x, 1 about -x, 2 about +y, 3 about -y, 4 twist or hinge above, 5 below, 6 off its hinge)
	// and in which update
	float past[HUMAN_BONES];
	int pastCount[HUMAN_BONES], pastKind[HUMAN_BONES], pastAt[HUMAN_BONES];
	// The most it lies past them in the updates before the given one, while the figure still stands as it was made,
	// and the most for each of the seven kinds over all updates
	float pastStand[HUMAN_BONES], pastOf[HUMAN_BONES][7];
	// The range it used, least and most, radians: 0 its twist or the angle of a hinge, 1 its swing about x, 2 about y
	float low[HUMAN_BONES][3], high[HUMAN_BONES][3];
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
} Human;

// The shape of a bone as points with a radius around them, for the distance of two bones: a capsule as it is, a rounded
// box as its inner box, a box with its edges rounded by 2 cm, so two feet that touch along an edge do not count
typedef struct HumanShape
{
	b3Vec3 points[8];
	int count;
	float radius;
	b3Vec3 center;
} HumanShape;

static HumanShape humanShapes[HUMAN_BONES];
static bool humanSkip[HUMAN_BONES][HUMAN_BONES];

static b3Vec3 HumanPoint( b3Transform t, b3Vec3 p )
{
	return b3Add( t.p, b3RotateVector( t.q, p ) );
}

static float HumanDepth( const b3Transform* tf, int a, int b )
{
	b3DistanceInput input = { 0 };
	input.proxyA = ( b3ShapeProxy ){ humanShapes[a].points, humanShapes[a].count, 0.0f };
	input.proxyB = ( b3ShapeProxy ){ humanShapes[b].points, humanShapes[b].count, 0.0f };
	input.transform = b3InvMulTransforms( tf[a], tf[b] );
	input.useRadii = false;
	b3SimplexCache cache = { 0 };
	b3DistanceOutput output = b3ShapeDistance( &input, &cache, NULL, 0 );
	return humanShapes[a].radius + humanShapes[b].radius - output.distance;
}

// The bones of the rest pose, a limb hanging, in the frame of the pelvis
static void HumanRest( const nbBoneDef* bones, b3Transform* tf )
{
	tf[0] = b3Transform_identity;
	for ( int i = 1; i < HUMAN_BONES; ++i )
	{
		tf[i] = b3MulTransforms( tf[bones[i].parent], bones[i].restTransform );
	}
}

// Once: the shapes, and the pairs that never count, a bone and its parent and what lies in each other at rest
static void HumanSetup( const nbBoneDef* bones )
{
	for ( int i = 0; i < HUMAN_BONES; ++i )
	{
		HumanShape* shape = humanShapes + i;
		const nbBoneDef* bone = bones + i;
		if ( bone->shape == nb_capsuleBone )
		{
			shape->points[0] = bone->start;
			shape->points[1] = bone->end;
			shape->count = 2;
			shape->radius = bone->radius;
			shape->center = b3Lerp( bone->start, bone->end, 0.5f );
			continue;
		}
		b3Vec3 h = bone->halfExtents;
		float least = fminf( h.x, fminf( h.y, h.z ) );
		float r = bone->shape == nb_roundedBoxBone ? fminf( bone->radius, 0.95f * least ) : fminf( 0.02f, 0.5f * least );
		for ( int k = 0; k < 8; ++k )
		{
			shape->points[k] =
				( b3Vec3 ){ bone->center.x + ( k & 1 ? h.x - r : r - h.x ), bone->center.y + ( k & 2 ? h.y - r : r - h.y ),
							bone->center.z + ( k & 4 ? h.z - r : r - h.z ) };
		}
		shape->count = 8;
		shape->radius = r;
		shape->center = bone->center;
	}
	b3Transform rest[HUMAN_BONES];
	HumanRest( bones, rest );
	for ( int a = 0; a < HUMAN_BONES; ++a )
	{
		for ( int b = a + 1; b < HUMAN_BONES; ++b )
		{
			humanSkip[a][b] = bones[b].parent == a || bones[a].parent == b || HumanDepth( rest, a, b ) > 0.0f;
		}
	}
}

// The rotation of a joint as Box3D sees it, joint frame B of the bone against joint frame A in its parent
static b3Quat HumanJoint( const nbBoneDef* bones, const b3Transform* tf, int i )
{
	b3Quat frameA = b3MulQuat( b3MulQuat( tf[bones[i].parent].q, bones[i].restTransform.q ), bones[i].jointFrame );
	b3Quat frameB = b3MulQuat( tf[i].q, bones[i].jointFrame );
	b3Quat q = b3NormalizeQuat( b3InvMulQuat( frameA, frameB ) );
	return q.s < 0.0f ? b3NegateQuat( q ) : q;
}

// How far a joint lies past its limits, radians, what it is past, the angles it has, twist, swing about x and y, and
// how far it lies past each kind of limit, 0 within it
static float HumanPast( const nbBoneDef* bone, b3Quat q, int* kind, float* angles, float* of )
{
	for ( int k = 0; k < 7; ++k )
	{
		of[k] = 0.0f;
	}
	float twist = b3GetTwistAngle( q );
	float w = sqrtf( q.v.z * q.v.z + q.s * q.s );
	float invScalar = 1.0f / ( w * ( 1.0f + w ) + 1.0e-12f );
	float tx = ( q.s * q.v.x - q.v.z * q.v.y ) * invScalar;
	float ty = ( q.v.z * q.v.x + q.s * q.v.y ) * invScalar;
	angles[0] = twist;
	angles[1] = 4.0f * atanf( tx );
	angles[2] = 4.0f * atanf( ty );
	float past = twist - bone->upperAngle;
	*kind = 4;
	if ( bone->lowerAngle - twist > past )
	{
		past = bone->lowerAngle - twist;
		*kind = 5;
	}
	of[*kind] = fmaxf( past, 0.0f );
	if ( bone->joint == nb_hingeJoint )
	{
		float swing = b3GetSwingAngle( q );
		of[6] = swing;
		if ( swing > past )
		{
			past = swing;
			*kind = 6;
		}
		return past;
	}
	float limits[4] = { b3TanQuarter( bone->upperSwingX ), b3TanQuarter( -bone->lowerSwingX ), b3TanQuarter( bone->upperSwingY ),
						b3TanQuarter( -bone->lowerSwingY ) };
	float swing = -b3GetSwingLimitSeparation( q, limits, NULL );
	float ex = fabsf( tx ) / ( tx >= 0.0f ? limits[0] : limits[1] );
	float ey = fabsf( ty ) / ( ty >= 0.0f ? limits[2] : limits[3] );
	int way = ex >= ey ? ( tx >= 0.0f ? 0 : 1 ) : ( ty >= 0.0f ? 2 : 3 );
	of[way] = fmaxf( swing, 0.0f );
	if ( swing > past )
	{
		past = swing;
		*kind = way;
	}
	return past;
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

// Measures the bones of a figure over the updates from to, hz of them a second, on ground at height 0; it stands as it
// was made in the updates before stand
static void Humanly( const nbBoneDef* bones, const b3Transform ( *tf )[HUMAN_BONES], int from, int to, int stand, float hz,
					 Human* out )
{
	*out = ( Human ){ 0 };
	float mass = 0.0f;
	for ( int i = 0; i < HUMAN_BONES; ++i )
	{
		mass += bones[i].mass;
		for ( int c = 0; c < 3; ++c )
		{
			out->low[i][c] = 1.0e9f;
			out->high[i][c] = -1.0e9f;
		}
	}
	b3Quat before[HUMAN_BONES];
	b3Vec3 turn[HUMAN_BONES];
	for ( int step = from; step < to; ++step )
	{
		const b3Transform* t = tf[step];
		for ( int i = 1; i < HUMAN_BONES; ++i )
		{
			if ( bones[i].joint == nb_fixedJoint )
			{
				continue;
			}
			b3Quat q = HumanJoint( bones, t, i );
			int kind;
			float angles[3], of[7];
			float past = HumanPast( bones + i, q, &kind, angles, of );
			for ( int c = 0; c < 3; ++c )
			{
				out->low[i][c] = fminf( out->low[i][c], angles[c] );
				out->high[i][c] = fmaxf( out->high[i][c], angles[c] );
			}
			for ( int k = 0; k < 7; ++k )
			{
				out->pastOf[i][k] = fmaxf( out->pastOf[i][k], of[k] );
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

		bool deep = false;
		for ( int a = 0; a < HUMAN_BONES; ++a )
		{
			for ( int b = a + 1; b < HUMAN_BONES; ++b )
			{
				if ( humanSkip[a][b] )
				{
					continue;
				}
				float depth = HumanDepth( t, a, b );
				deep = deep || depth > HUMAN_DEEP;
				if ( depth > out->deep )
				{
					out->deep = depth;
					out->deepA = a;
					out->deepB = b;
					out->deepAt = step;
				}
			}
		}
		out->deepCount += deep ? 1 : 0;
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
				com[c] = b3MulAdd( com[c], bones[i].mass / mass, HumanPoint( t[i], humanShapes[i].center ) );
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
	for ( int c = 0; c < 3; ++c )
	{
		printf( "], \"low%d\": [", c );
		for ( int i = 1; i < HUMAN_BONES; ++i )
		{
			printf( "%s%.1f", i > 1 ? ", " : "", deg * h->low[i][c] );
		}
		printf( "], \"high%d\": [", c );
		for ( int i = 1; i < HUMAN_BONES; ++i )
		{
			printf( "%s%.1f", i > 1 ? ", " : "", deg * h->high[i][c] );
		}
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
	printf( "], \"apart\": %.2f, \"deep\": %.1f, \"deepPair\": [%d, %d], \"deepAt\": %d, \"deepN\": %d, \"zmp\": %.0f, "
			"\"zmpAt\": %d, \"zmpN\": %d, \"grounded\": %d, \"airborne\": %d}",
			1000.0f * h->apart, 1000.0f * h->deep, h->deepA, h->deepB, h->deepAt - from, h->deepCount, 1000.0f * h->zmp,
			h->zmpAt - from, h->zmpCount, h->grounded, h->airborne );
}

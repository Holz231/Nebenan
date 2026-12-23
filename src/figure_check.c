// SPDX-License-Identifier: MIT

// Whether a pose is one a body can take: no joint past its limits and no bone in another. The joints are measured
// against the limits Box3D holds once the bones are dynamic, the twist about the z axis of the joint frame and the
// swing of that axis, and the bones against each other with the shapes the physics has. A pose that fails here is one
// no person takes, and one a figure is pushed out of by its joints and its contacts the moment it turns into a
// ragdoll. Round 234, after the rule of the user that every movement of a figure must be humanly possible: a steered
// figure that kept its heading and walked to the side had its hips and its ankles turned 60 degrees and more past
// their limits and its thighs all the way in each other, in nearly every run, and no tool had measured an angle, only
// jolts in millimeters. This file only measures, and all but nbFigure_CheckPose needs nothing of a figure: a rig and
// rotations, as a game has them before it makes one.

#include "figure.h"

#include "world.h"

#include "nebenan/nebenan.h"

#include <float.h>
#include <math.h>
#include <string.h>

// The cone with its own limit in each of four directions is an addition to Box3D, see NB_SWING_LIMITS in figure.c
#if defined( B3_HAS_SWING_LIMITS )
#define NB_CHECK_SWING_LIMITS 1
#else
#define NB_CHECK_SWING_LIMITS 0
#endif

// And so are the limits about a center, see NB_LIMIT_CENTER in figure.c
#if defined( B3_HAS_LIMIT_CENTER )
#define NB_CHECK_LIMIT_CENTER 1
#else
#define NB_CHECK_LIMIT_CENTER 0
#endif

// A hinge counts as turning about its own axis while it is turned less than this about any other, in radians, half a
// degree: two bones solved for a target in single precision and a pose mixed from clips leave a hinge tenths of a
// degree off its axis, which no limit of Box3D holds back and nobody sees
#define NB_CHECK_HINGE_FREE 0.0087f

nbJointCheck nbCheckJointRotation( const nbCheckBone* bone, b3Quat relative )
{
	nbJointCheck check = { 0.0f, nb_limitNone, 0.0f, nb_limitNone };
	if ( bone->joint == nb_fixedJoint )
	{
		return check;
	}

	// The limits hold the rotation turned back by their center, see nbBoneDef::limitCenter
	if ( bone->hasLimitCenter )
	{
		relative = b3NormalizeQuat( b3InvMulQuat( bone->limitCenter, relative ) );
	}

	// The twist about z, as the twist limit of a ball joint and the limit of a hinge take it
	b3Quat q = relative.s < 0.0f ? b3NegateQuat( relative ) : relative;
	float twist = b3GetTwistAngle( q );
	float above = twist - bone->upperAngle;
	float below = bone->lowerAngle - twist;
	check.twist = b3MaxFloat( above, below );
	if ( check.twist > 0.0f )
	{
		check.twistLimit = above >= below ? nb_limitUpperAngle : nb_limitLowerAngle;
	}

	if ( bone->joint == nb_hingeJoint )
	{
		check.swing = b3GetSwingAngle( q ) - NB_CHECK_HINGE_FREE;
		check.swingLimit = check.swing > 0.0f ? nb_limitHingeAxis : nb_limitNone;
		return check;
	}

#if NB_CHECK_SWING_LIMITS
	if ( bone->swingLimits )
	{
		// The swing as Box3D takes it for the limit, see b3GetSwingLimitSeparation: t, the tangent of a quarter of its
		// angle along its axis, and the scale of t onto the quarter of the ellipse its axis lies in, past the edge beyond
		// 1. How far past is measured along that axis: from where the edge lies on it, at t over the scale, to the swing,
		// the difference of two arc tangents as one, which is exact in its sign and close near the edge. Box3D pushes back
		// by the scale less 1 over its slope there, which far beyond the edge is less than the angle. The angles come from
		// the arc tangent of Box3D and the edge from its tangents of a quarter of the limits, as its joint keeps it: a
		// swing along one axis reads within half a degree of the angle past the limit as the bone has it.
		float w = sqrtf( q.v.z * q.v.z + q.s * q.s );
		if ( bone->swingAfterTwist && w >= FLT_EPSILON )
		{
			// With the twist first the rotation is t s, and s t = t^-1 (t s) t has the same swing s before its twist, see
			// b3SphericalJointDef::swingAfterTwist. Turning by t keeps the scalar part and the length of (s, z).
			b3Quat t = { { 0.0f, 0.0f, q.v.z / w }, q.s / w };
			q = b3MulQuat( b3MulQuat( b3Conjugate( t ), q ), t );
		}
		float least = b3MinFloat( b3MinFloat( bone->swingTans[0], bone->swingTans[1] ),
								  b3MinFloat( bone->swingTans[2], bone->swingTans[3] ) );
		if ( w < FLT_EPSILON )
		{
			// A swing of half a turn, past every limit, about no axis that could be told
			check.swing = B3_PI - 4.0f * b3Atan2( least, 1.0f );
			check.swingLimit = nb_limitUpperSwingX;
			return check;
		}
		float invScalar = 1.0f / ( w * ( 1.0f + w ) );
		float tx = ( q.s * q.v.x - q.v.z * q.v.y ) * invScalar;
		float ty = ( q.v.z * q.v.x + q.s * q.v.y ) * invScalar;
		float length = sqrtf( tx * tx + ty * ty );
		if ( length < 1.0e-6f )
		{
			// No swing: within the cone by the least of its limits
			check.swing = -4.0f * b3Atan2( least, 1.0f );
			return check;
		}
		float ex = b3AbsFloat( tx ) / ( tx >= 0.0f ? bone->swingTans[0] : bone->swingTans[1] );
		float ey = b3AbsFloat( ty ) / ( ty >= 0.0f ? bone->swingTans[2] : bone->swingTans[3] );
		float scale = sqrtf( ex * ex + ey * ey );
		check.swing = 4.0f * b3Atan2( length * ( scale - 1.0f ), scale + length * length );
		if ( check.swing > 0.0f )
		{
			if ( ex >= ey )
			{
				check.swingLimit = tx >= 0.0f ? nb_limitUpperSwingX : nb_limitLowerSwingX;
			}
			else
			{
				check.swingLimit = ty >= 0.0f ? nb_limitUpperSwingY : nb_limitLowerSwingY;
			}
		}
		return check;
	}
#endif

	check.swing = b3GetSwingAngle( q ) - bone->coneAngle;
	check.swingLimit = check.swing > 0.0f ? nb_limitCone : nb_limitNone;
	return check;
}

// How deep two bones lie in each other, in meters, zero apart: two capsules as far as their axes are nearer than their
// radii, all the way where the axes cross, where Box3D finds no contact at all, and a hull as deep as Box3D finds its
// deepest contact point
static float nbBonesDepth( const nbCheckBone* a, const nbCheckBone* b, b3Transform transformA, b3Transform transformB )
{
	b3Transform bToA = b3InvMulTransforms( transformA, transformB );
	if ( a->hull == NULL && b->hull == NULL )
	{
		b3SegmentDistanceResult nearest =
			b3SegmentDistance( a->capsule.center1, a->capsule.center2, b3TransformPoint( bToA, b->capsule.center1 ),
							   b3TransformPoint( bToA, b->capsule.center2 ) );
		float apart = b3Length( b3Sub( nearest.point2, nearest.point1 ) );
		return b3MaxFloat( a->capsule.radius + b->capsule.radius - apart, 0.0f );
	}

	b3LocalManifoldPoint points[B3_MAX_MANIFOLD_POINTS];
	b3LocalManifold manifold = { 0 };
	manifold.points = points;
	if ( a->hull != NULL && b->hull != NULL )
	{
		b3SATCache cache = { 0 };
		b3CollideHulls( &manifold, B3_MAX_MANIFOLD_POINTS, a->hull, b->hull, bToA, &cache );
	}
	else if ( a->hull != NULL )
	{
		b3SimplexCache cache = { 0 };
		b3CollideHullAndCapsule( &manifold, B3_MAX_MANIFOLD_POINTS, a->hull, &b->capsule, bToA, &cache );
	}
	else
	{
		b3SimplexCache cache = { 0 };
		b3CollideHullAndCapsule( &manifold, B3_MAX_MANIFOLD_POINTS, b->hull, &a->capsule, b3InvertTransform( bToA ), &cache );
	}

	float depth = 0.0f;
	for ( int i = 0; i < manifold.pointCount; ++i )
	{
		depth = b3MaxFloat( depth, -points[i].separation );
	}
	return depth;
}

// The box around a bone in the frame its transform is in
static b3AABB nbBoneBox( const nbCheckBone* bone, b3Transform transform )
{
	if ( bone->hull != NULL )
	{
		return b3ComputeHullAABB( bone->hull, transform );
	}

	b3Vec3 p1 = b3TransformPoint( transform, bone->capsule.center1 );
	b3Vec3 p2 = b3TransformPoint( transform, bone->capsule.center2 );
	b3Vec3 r = { bone->capsule.radius, bone->capsule.radius, bone->capsule.radius };
	return (b3AABB){ b3Sub( b3Min( p1, p2 ), r ), b3Add( b3Max( p1, p2 ), r ) };
}

nbPoseCheck nbCheckBones( const nbCheckBone* bones, int count, const b3Quat* joints, const b3Transform* transforms,
						  const b3Transform* rest, float* past, int capacity )
{
	nbPoseCheck check = { -1, 0.0f, nb_limitNone, -1, -1, 0.0f, 0, 0 };
	for ( int i = 0; i < count; ++i )
	{
		float most = 0.0f;
		nbJointLimit limit = nb_limitNone;
		if ( bones[i].parent >= 0 && bones[i].joint != nb_fixedJoint )
		{
			// Swing limits that follow the hinge of the parent for its angle in the pose
			const nbCheckBone* bone = bones + i;
			nbCheckBone bent;
			if ( bone->followsBend && bones[bone->parent].joint == nb_hingeJoint )
			{
				bent = nbBendCheckBone( bone, nbHingeAngle( joints[bone->parent] ) );
				bone = &bent;
			}
			nbJointCheck joint = nbCheckJointRotation( bone, joints[i] );
			most = b3MaxFloat( joint.twist, joint.swing );
			limit = joint.twist >= joint.swing ? joint.twistLimit : joint.swingLimit;
		}
		if ( past != NULL && i < capacity )
		{
			past[i] = most;
		}
		if ( most > check.past )
		{
			check.bone = i;
			check.past = most;
			check.limit = limit;
		}
	}

	// The bones that no joint joins, each pair whose boxes meet, and what a pair is in each other at rest does not count
	b3AABB* boxes = nbAlloc( sizeof( b3AABB ) * (size_t)( 2 * count ) );
	for ( int i = 0; i < count; ++i )
	{
		boxes[i] = nbBoneBox( bones + i, transforms[i] );
		boxes[count + i] = nbBoneBox( bones + i, rest[i] );
	}
	for ( int a = 0; a < count; ++a )
	{
		for ( int b = a + 1; b < count; ++b )
		{
			if ( bones[b].parent == a || bones[a].parent == b || b3AABB_Overlaps( boxes[a], boxes[b] ) == false )
			{
				continue;
			}
			float depth = nbBonesDepth( bones + a, bones + b, transforms[a], transforms[b] );
			if ( depth > check.depth && b3AABB_Overlaps( boxes[count + a], boxes[count + b] ) )
			{
				depth -= nbBonesDepth( bones + a, bones + b, rest[a], rest[b] );
			}
			if ( depth > check.depth )
			{
				check.boneA = a;
				check.boneB = b;
				check.depth = depth;
			}
		}
	}
	nbFree( boxes, sizeof( b3AABB ) * (size_t)( 2 * count ) );
	return check;
}

// What the check needs of a bone as its definition has it, with the limits as Box3D would keep them, see
// b3CreateRevoluteJoint and b3CreateSphericalJoint and where nbCreateFigure makes the joints. Without a shape.
static nbCheckBone nbCheckBoneOf( const nbBoneDef* def )
{
	nbCheckBone bone = { 0 };
	bone.parent = def->parent;
	bone.joint = def->joint;
	const float widest = 0.99f * B3_PI;
	bone.lowerAngle = b3ClampFloat( b3MinFloat( def->lowerAngle, def->upperAngle ), -widest, widest );
	bone.upperAngle = b3ClampFloat( b3MaxFloat( def->lowerAngle, def->upperAngle ), -widest, widest );
	bool swingLimits =
		def->lowerSwingX != 0.0f || def->upperSwingX != 0.0f || def->lowerSwingY != 0.0f || def->upperSwingY != 0.0f;
	float coneAngle = def->coneAngle;
	bone.limitCenter = b3Quat_identity;
#if NB_CHECK_LIMIT_CENTER
	b3Quat center = def->limitCenter;
	bone.hasLimitCenter = def->joint == nb_ballJoint && ( center.v.x != 0.0f || center.v.y != 0.0f || center.v.z != 0.0f );
	bone.limitCenter = bone.hasLimitCenter ? b3NormalizeQuat( center ) : b3Quat_identity;
#endif
#if NB_CHECK_SWING_LIMITS
	if ( swingLimits )
	{
		const float most = 0.95f * B3_PI;
		const float least = 0.01f;
		bone.swingLimits = true;
		bone.swingTans[0] = b3TanQuarter( b3ClampFloat( b3MaxFloat( def->lowerSwingX, def->upperSwingX ), least, most ) );
		bone.swingTans[1] = b3TanQuarter( -b3ClampFloat( b3MinFloat( def->lowerSwingX, def->upperSwingX ), -most, -least ) );
		bone.swingTans[2] = b3TanQuarter( b3ClampFloat( b3MaxFloat( def->lowerSwingY, def->upperSwingY ), least, most ) );
		bone.swingTans[3] = b3TanQuarter( -b3ClampFloat( b3MinFloat( def->lowerSwingY, def->upperSwingY ), -most, -least ) );
		bone.swingAfterTwist = def->swingAfterTwist;
		bone.followsBend = def->lowerSwingYBent != 0.0f || def->upperSwingYBent != 0.0f;
		bone.swingY[0] = def->lowerSwingY;
		bone.swingY[1] = def->upperSwingY;
		bone.swingYBent[0] = def->lowerSwingYBent;
		bone.swingYBent[1] = def->upperSwingYBent;
		bone.bendFrom = def->bendFrom;
		bone.bendTo = def->bendTo;
	}
#else
	if ( swingLimits )
	{
		coneAngle =
			b3MaxFloat( b3MaxFloat( -def->lowerSwingX, def->upperSwingX ), b3MaxFloat( -def->lowerSwingY, def->upperSwingY ) );
	}
#endif
	bone.coneAngle = b3ClampFloat( coneAngle, 0.0f, 0.5f * B3_PI );
	bone.capsule = (b3Capsule){ def->start, def->end, def->radius };
	return bone;
}

// The rotation of a joint as Box3D sees it for a bone rotated against its rest pose, see nbJointRotation in figure.c
static b3Quat nbCheckJointOf( const nbBoneDef* def, b3Quat rotation )
{
	return b3NormalizeQuat( b3MulQuat( b3MulQuat( b3Conjugate( def->jointFrame ), rotation ), def->jointFrame ) );
}

float nbHingeAngle( b3Quat relative )
{
	return b3GetTwistAngle( relative.s < 0.0f ? b3NegateQuat( relative ) : relative );
}

void nbBendLimits( const float straight[2], const float bent[2], float bendFrom, float bendTo, float angle, float out[2] )
{
	float span = bendTo - bendFrom;
	float share = span != 0.0f ? b3ClampFloat( ( angle - bendFrom ) / span, 0.0f, 1.0f ) : 0.0f;
	out[0] = straight[0] + share * ( bent[0] - straight[0] );
	out[1] = straight[1] + share * ( bent[1] - straight[1] );
}

// The swing limits about y of a bone of the check, lower and upper, clamped as Box3D clamps them, see
// b3SphericalJoint_SetSwingLimits
static void nbSetCheckSwingY( nbCheckBone* bone, float lower, float upper )
{
	const float most = 0.95f * B3_PI;
	const float least = 0.01f;
	bone->swingTans[2] = b3TanQuarter( b3ClampFloat( b3MaxFloat( lower, upper ), least, most ) );
	bone->swingTans[3] = b3TanQuarter( -b3ClampFloat( b3MinFloat( lower, upper ), -most, -least ) );
}

nbCheckBone nbBendCheckBone( const nbCheckBone* bone, float parentAngle )
{
	nbCheckBone bent = *bone;
	if ( bone->followsBend && bone->swingLimits )
	{
		float limits[2];
		nbBendLimits( bone->swingY, bone->swingYBent, bone->bendFrom, bone->bendTo, parentAngle, limits );
		nbSetCheckSwingY( &bent, limits[0], limits[1] );
	}
	return bent;
}

nbJointCheck nbCheckJoint( const nbBoneDef* def, b3Quat rotation )
{
	if ( def == NULL )
	{
		return (nbJointCheck){ 0.0f, nb_limitNone, 0.0f, nb_limitNone };
	}

	// Without the hinge the swing limits about y follow, the widest of them, see nbBoneDef::lowerSwingYBent
	nbCheckBone bone = nbCheckBoneOf( def );
	if ( bone.followsBend && bone.swingLimits )
	{
		nbSetCheckSwingY( &bone, b3MinFloat( bone.swingY[0], bone.swingYBent[0] ),
						  b3MaxFloat( bone.swingY[1], bone.swingYBent[1] ) );
	}
	return nbCheckJointRotation( &bone, nbCheckJointOf( def, rotation ) );
}

nbJointCheck nbCheckPoseJoint( const nbBoneDef* bones, int bone, const b3Quat* rotations )
{
	const nbBoneDef* def = bones + bone;
	nbCheckBone check = nbCheckBoneOf( def );
	int parent = def->parent;
	if ( check.followsBend && parent > 0 && bones[parent].joint == nb_hingeJoint )
	{
		check = nbBendCheckBone( &check, nbHingeAngle( nbCheckJointOf( bones + parent, rotations[parent] ) ) );
	}
	return nbCheckJointRotation( &check, nbCheckJointOf( def, rotations[bone] ) );
}

// The poses of a rig one after the other, see nbCheckPose and nbCheckClip: the worst of them, and in past the worst of
// every bone
static nbPoseCheck nbCheckRigPoses( const nbRigDef* rig, const nbKeyframe* keyframes, const b3Quat* rotations, int poseCount,
									float* past, int capacity )
{
	nbPoseCheck worst = { -1, 0.0f, nb_limitNone, -1, -1, 0.0f, 0, 0 };
	int count = rig->boneCount;
	nbCheckBone* bones = nbAlloc( sizeof( nbCheckBone ) * (size_t)count );
	b3HullData** hulls = nbAlloc( sizeof( b3HullData* ) * (size_t)count );
	b3Quat* joints = nbAlloc( sizeof( b3Quat ) * (size_t)count );
	b3Transform* transforms = nbAlloc( sizeof( b3Transform ) * (size_t)( 2 * count ) );
	float* each = nbAlloc( sizeof( float ) * (size_t)count );
	b3Transform* rest = transforms + count;
	for ( int i = 0; i < count; ++i )
	{
		const nbBoneDef* def = rig->bones + i;
		bones[i] = nbCheckBoneOf( def );
		hulls[i] = def->shape == nb_capsuleBone ? NULL : nbCreateBoneHull( def );
		bones[i].hull = hulls[i];
		rest[i] = i == 0 || def->parent < 0 ? b3Transform_identity : b3MulTransforms( rest[def->parent], def->restTransform );
		if ( past != NULL && i < capacity )
		{
			past[i] = -FLT_MAX;
		}
	}

	for ( int pose = 0; pose < poseCount; ++pose )
	{
		const b3Quat* q = keyframes != NULL ? keyframes[pose].rotations : rotations;
		for ( int i = 0; i < count; ++i )
		{
			const nbBoneDef* def = rig->bones + i;
			if ( i == 0 || def->parent < 0 )
			{
				joints[i] = b3Quat_identity;
				transforms[i] = b3Transform_identity;
				continue;
			}
			b3Quat rotation = b3NormalizeQuat( q[i] );
			joints[i] = nbCheckJointOf( def, rotation );
			b3Transform local = { def->restTransform.p, b3NormalizeQuat( b3MulQuat( def->restTransform.q, rotation ) ) };
			transforms[i] = b3MulTransforms( transforms[def->parent], local );
		}
		nbPoseCheck check = nbCheckBones( bones, count, joints, transforms, rest, each, count );
		for ( int i = 0; past != NULL && i < count && i < capacity; ++i )
		{
			past[i] = b3MaxFloat( past[i], each[i] );
		}
		if ( check.past > worst.past )
		{
			worst.bone = check.bone;
			worst.past = check.past;
			worst.limit = check.limit;
			worst.keyframe = pose;
		}
		if ( check.depth > worst.depth )
		{
			worst.boneA = check.boneA;
			worst.boneB = check.boneB;
			worst.depth = check.depth;
			worst.depthKeyframe = pose;
		}
	}

	for ( int i = 0; i < count; ++i )
	{
		if ( hulls[i] != NULL )
		{
			b3DestroyHull( hulls[i] );
		}
	}
	nbFree( each, sizeof( float ) * (size_t)count );
	nbFree( transforms, sizeof( b3Transform ) * (size_t)( 2 * count ) );
	nbFree( joints, sizeof( b3Quat ) * (size_t)count );
	nbFree( hulls, sizeof( b3HullData* ) * (size_t)count );
	nbFree( bones, sizeof( nbCheckBone ) * (size_t)count );
	return worst;
}

nbPoseCheck nbCheckPose( const nbRigDef* rig, const b3Quat* rotations, float* past, int capacity )
{
	if ( rig == NULL || rig->bones == NULL || rig->boneCount <= 0 || rotations == NULL )
	{
		return (nbPoseCheck){ -1, 0.0f, nb_limitNone, -1, -1, 0.0f, 0, 0 };
	}

	return nbCheckRigPoses( rig, NULL, rotations, 1, past, capacity );
}

nbPoseCheck nbCheckClip( const nbRigDef* rig, const nbClipDef* clip, float* past, int capacity )
{
	if ( rig == NULL || rig->bones == NULL || rig->boneCount <= 0 || clip == NULL || clip->keyframes == NULL ||
		 clip->keyframeCount <= 0 || clip->boneCount != rig->boneCount )
	{
		return (nbPoseCheck){ -1, 0.0f, nb_limitNone, -1, -1, 0.0f, 0, 0 };
	}

	return nbCheckRigPoses( rig, clip->keyframes, NULL, clip->keyframeCount, past, capacity );
}

// The limits of the joint of a bone of a figure as Box3D keeps them, as the check takes them, for a hinge or a ball joint
static void nbCheckLimitsOf( const nbBone* bone, nbCheckBone* check )
{
	if ( bone->joint == nb_hingeJoint )
	{
		check->lowerAngle = b3RevoluteJoint_GetLowerLimit( bone->jointId );
		check->upperAngle = b3RevoluteJoint_GetUpperLimit( bone->jointId );
		return;
	}
	check->lowerAngle = b3SphericalJoint_GetLowerTwistLimit( bone->jointId );
	check->upperAngle = b3SphericalJoint_GetUpperTwistLimit( bone->jointId );
	check->coneAngle = b3SphericalJoint_GetConeLimit( bone->jointId );
#if NB_CHECK_LIMIT_CENTER
	check->limitCenter = b3SphericalJoint_GetLimitCenter( bone->jointId );
	check->hasLimitCenter = check->limitCenter.v.x != 0.0f || check->limitCenter.v.y != 0.0f || check->limitCenter.v.z != 0.0f;
#endif
#if NB_CHECK_SWING_LIMITS
	if ( b3SphericalJoint_IsSwingLimitEnabled( bone->jointId ) )
	{
		float lowerX, upperX, lowerY, upperY;
		b3SphericalJoint_GetSwingLimits( bone->jointId, &lowerX, &upperX, &lowerY, &upperY );
		check->swingLimits = true;
		check->swingTans[0] = b3TanQuarter( upperX );
		check->swingTans[1] = b3TanQuarter( -lowerX );
		check->swingTans[2] = b3TanQuarter( upperY );
		check->swingTans[3] = b3TanQuarter( -lowerY );
		check->swingAfterTwist = b3SphericalJoint_IsSwingAfterTwist( bone->jointId );
		// Box3D has those about y for the hinge of the parent before the last step, the check takes them for it now
		check->followsBend = bone->followsBend;
		check->swingY[0] = bone->swingY[0];
		check->swingY[1] = bone->swingY[1];
		check->swingYBent[0] = bone->swingYBent[0];
		check->swingYBent[1] = bone->swingYBent[1];
		check->bendFrom = bone->bendFrom;
		check->bendTo = bone->bendTo;
	}
#endif
}

// The limits of the joint of a bone of a figure as Box3D keeps them now, those about y before they follow a hinge
static nbCheckBone nbFigureLimitsOf( const nbFigure* f, int i )
{
	const nbBone* bone = f->bones + i;
	nbCheckBone check = { 0 };
	check.parent = bone->parent;
	check.joint = bone->joint;
	check.limitCenter = b3Quat_identity;
	if ( bone->joint != nb_fixedJoint )
	{
		nbCheckLimitsOf( bone, &check );
	}
	return check;
}

// The joints of a figure get their limits in Box3D as nbCreateFigure makes them, and only those about y of a bone that
// follows the hinge of its parent change after that, with the angle of that hinge, see nbFollowBends in figure.c:
// the check takes those from the angle the hinge has in the pose instead. So the limits read once are the limits Box3D
// has, bit for bit, but for a bone that would follow a joint that is no hinge, which is read anew. The figure keeps the
// limits it holds its targets within the same way, see nbBone::coneHalf. Reading them for every ball joint in every
// update, and again for its frame, took 7 % of a step of 32 figures after a bank, see "Durchsicht vom 22. Dezember
// 2026" in docs/Roadmap.md
void nbFigureReadLimits( nbFigure* f )
{
	if ( f->checkLimitsRead )
	{
		return;
	}
	int count = b3MinInt( f->boneCount, nb_humanoidBoneCount );
	for ( int i = 0; i < count; ++i )
	{
		f->checkLimits[i] = nbFigureLimitsOf( f, i );
	}
	f->checkLimitsRead = true;
}

static nbCheckBone nbFigureCheckBoneWith( const nbFigure* f, int i, const b3Quat* pose, bool readNow )
{
	const nbBone* bone = f->bones + i;
	int parent = bone->parent;
	bool bends = parent > 0 && f->bones[parent].joint == nb_hingeJoint;
	bool kept = readNow == false && f->checkLimitsRead && i < nb_humanoidBoneCount && ( bone->followsBend == false || bends );
	nbCheckBone check = kept ? f->checkLimits[i] : nbFigureLimitsOf( f, i );
	if ( check.followsBend && bends )
	{
		b3Quat frame = f->bones[parent].jointFrame;
		b3Quat q = b3NormalizeQuat( b3MulQuat( b3MulQuat( b3Conjugate( frame ), pose[parent] ), frame ) );
		check = nbBendCheckBone( &check, nbHingeAngle( q ) );
	}
	return check;
}

nbCheckBone nbFigureCheckBone( const nbFigure* f, int i, const b3Quat* pose )
{
	return nbFigureCheckBoneWith( f, i, pose, false );
}

nbCheckBone nbFigureReadCheckBone( const nbFigure* f, int i, const b3Quat* pose )
{
	return nbFigureCheckBoneWith( f, i, pose, true );
}

// The bones where the physics has them, in the frame of the root, with the joints and the shapes Box3D keeps for them:
// what is past a limit or in another bone here is what Box3D would push back if the bones were dynamic. It stands
// here and not in figure.c so that file compiles to what it was: a function more in it changed what the compiler
// inlined elsewhere, 0.02 % more instructions in the update of a figure.
nbPoseCheck nbFigure_CheckPose( nbFigureId figureId, float* past, int capacity )
{
	// The lookup of figure.c, which waits for a step on a thread of its own, see nbGetFigureFromId
	const nbFigure* f = NULL;
	if ( figureId.index1 >= 1 && figureId.world0 < NB_MAX_WORLDS )
	{
		nbWorld* world = nbGetWorld( figureId.world0 );
		if ( world->inUse && figureId.index1 <= world->figures.count )
		{
			f = world->figures.data + ( figureId.index1 - 1 );
			f = f->isFree || f->generation != figureId.generation ? NULL : f;
		}
	}
	if ( f == NULL )
	{
		return (nbPoseCheck){ -1, 0.0f, nb_limitNone, -1, -1, 0.0f, 0, 0 };
	}

	int count = f->boneCount;
	nbCheckBone* bones = nbAlloc( sizeof( nbCheckBone ) * (size_t)count );
	b3Quat* joints = nbAlloc( sizeof( b3Quat ) * (size_t)count );
	b3Transform* transforms = nbAlloc( sizeof( b3Transform ) * (size_t)( 2 * count ) );
	b3Transform* rest = transforms + count;
	b3WorldTransform root = b3Body_GetTransform( f->bones[0].bodyId );
	for ( int i = 0; i < count; ++i )
	{
		const nbBone* bone = f->bones + i;
		nbCheckBone* check = bones + i;
		*check = (nbCheckBone){ 0 };
		check->parent = i == 0 ? -1 : bone->parent;
		check->joint = i == 0 ? nb_fixedJoint : bone->joint;
		b3ShapeId shape;
		if ( b3Body_GetShapes( bone->bodyId, &shape, 1 ) == 1 )
		{
			if ( b3Shape_GetType( shape ) == b3_hullShape )
			{
				check->hull = b3Shape_GetHull( shape );
			}
			else
			{
				check->capsule = b3Shape_GetCapsule( shape );
			}
		}
		transforms[i] = b3InvMulWorldTransforms( root, b3Body_GetTransform( bone->bodyId ) );
		rest[i] = i == 0 ? b3Transform_identity : b3MulTransforms( rest[bone->parent], bone->rest );
		joints[i] = b3Quat_identity;
		if ( check->joint == nb_fixedJoint )
		{
			continue;
		}

		b3Quat frameA = b3MulQuat( transforms[bone->parent].q, b3Joint_GetLocalFrameA( bone->jointId ).q );
		b3Quat frameB = b3MulQuat( transforms[i].q, b3Joint_GetLocalFrameB( bone->jointId ).q );
		joints[i] = b3NormalizeQuat( b3InvMulQuat( frameA, frameB ) );
		nbCheckLimitsOf( bone, check );
	}

	nbPoseCheck check = nbCheckBones( bones, count, joints, transforms, rest, past, capacity );
	nbFree( transforms, sizeof( b3Transform ) * (size_t)( 2 * count ) );
	nbFree( joints, sizeof( b3Quat ) * (size_t)count );
	nbFree( bones, sizeof( nbCheckBone ) * (size_t)count );
	return check;
}

// nbHumanoidArmsOut, see nebenan.h. Measured with tools/protomotions/sim/arms_check.c on the 36 banks of 100STYLE and
// the bank to get up, 708 255 frames, 16 December 2026: before, 20.0 % of the frames had two bones 2 cm and more in each
// other, deeper than at rest, and 13.1 % an arm among them, in 95.5 % of those of OnPhoneLeft, where the left forearm lay
// in the chest, 98.9 % of ArmsFolded, in the other arm, 99.1 % of HandsInPockets, in the thighs, and 85.2 % of Akimbo,
// in the pelvis; after, 0.01 % with an arm, the arms turned by 17 degrees in the mean in OnPhoneLeft and 25 in
// ArmsFolded, at most 77, and no joint farther past its limits than before. The arms turn from frame to frame as
// smoothly as recorded, 6.9 degrees in a hundredth of the frames as recorded in OnPhoneLeft, only ArmsFolded more, 3.3
// against 2.1. With the network of training 6, which learned from the banks with the arms in the body, the figure
// followed OnPhoneLeft 4 % closer, in all of 56 runs, with as many falls under pushes, 75 against 79, but ArmsFolded
// 8 % farther, in all of 56, its arms farther and the rest of it closer; see "Arme aus dem Körper" in the roadmap.

// The pairs of an arm and the bones it may not lie in, each with how deep the two lie in each other at rest
typedef struct nbArmsOutPair
{
	int arm;
	int other;
	float rest;
} nbArmsOutPair;

typedef struct nbArmsOutBody
{
	const nbBoneDef* defs;
	nbCheckBone bones[nb_humanoidBoneCount];
	b3HullData* hulls[nb_humanoidBoneCount];
	b3Transform rest[nb_humanoidBoneCount];
	nbArmsOutPair pairs[2][3 * nb_humanoidBoneCount];
	int pairCount[2];
	b3Vec3 hinge[2];
	float tolerance;
} nbArmsOutBody;

// The steps of the search for the turn of an arm: the first from no turn, the second from each start of
// nbArmsOutStarts and around the turns smoothed over the poses
#define NB_ARMS_OUT_FIRST_STEP 0.16f
#define NB_ARMS_OUT_SECOND_STEP 0.04f
#define NB_ARMS_OUT_LAST_STEP 0.002f
#define NB_ARMS_OUT_SECOND_PULL 4.0f

// Besides no turn, the first pass searches the turn of an arm in each pose from each of the three numbers of the turn
// of the upper arm by each of these many radians, either way: twelve starts. A pose may let an arm out of the body in
// more than one way, with the shoulder or with the elbow, the upper arm forward or back, and each search ends in the
// turn of least cost nearest its start. Until 19 December 2026 the first pass searched each pose from the turn of the
// pose before alone, pulled toward it, and kept the way it had taken: from frame 2106 of ArmsFolded_TR1 on, legs turned
// apart a few millimeters otherwise let the left arm take the shoulder instead of the elbow to the end of the
// recording, the hand up to 257 mm apart. Over the 242 windows of the 30 styles of training 8d, turned out after the
// legs of 209253f and of 4ce2821, a hand lay more than 50 mm apart between the two in 1 232 frames, now in 95; starts
// of 0.4 radians along all four numbers left 41 arms in the body, starts of 0.3, 0.6 and 1.0 radians 12, see "Arme
// heraus: zwei Lösungen" in docs/Roadmap.md
static const float nbArmsOutStarts[] = { 0.25f, 0.6f };
#define NB_ARMS_OUT_START_COUNT ( 6 * (int)( sizeof( nbArmsOutStarts ) / sizeof( nbArmsOutStarts[0] ) ) )

// How much a meter of an arm in a bone weighs against a radian of turn
#define NB_ARMS_OUT_DEPTH_WEIGHT 2000.0f

// After the smoothing, each of the four numbers of a turn changes from one pose to the next by this many radians at no
// cost, and beyond it by the square of the rest times NB_ARMS_OUT_RATE_WEIGHT: about 3 degrees a frame at 30 frames a
// second. Without it, in ArmsBehindBack, whose left shoulder the recording holds up to 6 degrees past its limits so
// that it may turn no farther that way, the elbow alone turned 60 degrees whenever the forearm lay a little deeper in
// the belly than the tolerance and back once it did not, from one frame to the next.
#define NB_ARMS_OUT_RATE 0.05f
#define NB_ARMS_OUT_RATE_WEIGHT 1000.0f

// The turns are smoothed with this many passes of 1 2 1 over the poses: a bell 2 poses wide, as the square root of
// passes over 2. Until 19 December 2026 32 passes, a bell 4 poses wide, over turns searched from the pose before; over
// the turns of nbArmsOutWay a hand stepped more than 20 mm farther from one frame to the next than recorded in 1 241
// frames of the 30 styles of training 8d with 32 passes and in 990 with 8
#define NB_ARMS_OUT_SMOOTH_PASSES 8

// A turn whose four numbers come to less than this in sum, in radians, is no turn: a hundredth of a millimeter at the
// hand. Once an arm lay out of the body, the first search until 19 December 2026 pulled it toward the turn of the pose
// before but found a quarter of that turn cheaper than none, and the smoothing spread every turn over 32 poses each
// way, now over 8. Until 16 December 2026 the arms of the Neutral bank, which hardly touch the body, so kept turns down
// to 1e-20 radians: a build with the asserts of Box3D stopped at the first of 5081 axes too short to be made unit, the
// squares of such turns fell below the smallest normal float, so that a processor set to flush those to zero turned 68
// arms of Neutral otherwise, and such arms counted as turned and came out of renormalizing a few bits off where nothing
// had to change: 16.8 % of the arms of Neutral by 0.7 degrees in the mean instead of 10.0 % by 1.2. Dropped, they move
// the arms of Neutral, OnPhoneLeft and ArmsFolded by less than 0.005 degrees, in 17.6, 4.2 and 1.4 % of the frames, and
// no other bone. The shoulder and the elbow drop on their own: dropped together, only where all four were tiny, a
// shoulder turn of 1e-20 stayed beside an elbow that carried the turn, and ArmsBehindBack still stopped a build with
// the asserts 91 times, found by a review on 16 December 2026. And nbArmsOutApply takes a shoulder turn under
// NB_ARMS_OUT_NONE as none, for the turns the search only tries.
#define NB_ARMS_OUT_LEAST 1.0e-5f
#define NB_ARMS_OUT_NONE 1.0e-12f

static int nbArmFirst( int side )
{
	return side == 0 ? nb_humanoidUpperArmLeft : nb_humanoidUpperArmRight;
}

static void nbArmsOutDropTiny( float* turn )
{
	if ( b3AbsFloat( turn[0] ) + b3AbsFloat( turn[1] ) + b3AbsFloat( turn[2] ) < NB_ARMS_OUT_LEAST )
	{
		turn[0] = turn[1] = turn[2] = 0.0f;
	}
	if ( b3AbsFloat( turn[3] ) < NB_ARMS_OUT_LEAST )
	{
		turn[3] = 0.0f;
	}
}

static void nbArmsOutTransforms( const nbArmsOutBody* body, const b3Quat* rotations, b3Transform* transforms )
{
	transforms[0] = b3Transform_identity;
	for ( int i = 1; i < nb_humanoidBoneCount; ++i )
	{
		const nbBoneDef* def = body->defs + i;
		b3Transform local = { def->restTransform.p, b3NormalizeQuat( b3MulQuat( def->restTransform.q, b3NormalizeQuat( rotations[i] ) ) ) };
		transforms[i] = b3MulTransforms( transforms[def->parent], local );
	}
}

// How far the arm of a side lies in the bones it may not, past the tolerance, summed over the pairs, and in deepest
// the deepest pair, both in meters
static float nbArmsOutDepth( const nbArmsOutBody* body, int side, const b3Quat* rotations, float* deepest )
{
	b3Transform transforms[nb_humanoidBoneCount];
	nbArmsOutTransforms( body, rotations, transforms );
	b3AABB boxes[nb_humanoidBoneCount];
	for ( int i = 0; i < nb_humanoidBoneCount; ++i )
	{
		boxes[i] = nbBoneBox( body->bones + i, transforms[i] );
	}
	float sum = 0.0f;
	float most = 0.0f;
	for ( int k = 0; k < body->pairCount[side]; ++k )
	{
		const nbArmsOutPair* pair = body->pairs[side] + k;
		if ( b3AABB_Overlaps( boxes[pair->arm], boxes[pair->other] ) == false )
		{
			continue;
		}
		float depth = nbBonesDepth( body->bones + pair->arm, body->bones + pair->other, transforms[pair->arm],
									transforms[pair->other] ) -
					  pair->rest;
		most = b3MaxFloat( most, depth );
		sum += b3MaxFloat( depth - body->tolerance, 0.0f );
	}
	if ( deepest != NULL )
	{
		*deepest = most;
	}
	return sum;
}

// How far the joint of a bone lies past its limits for a rotation against its rest pose, zero within them
static float nbArmsOutPast( const nbArmsOutBody* body, int bone, b3Quat rotation )
{
	nbJointCheck check = nbCheckJointRotation( body->bones + bone, nbCheckJointOf( body->defs + bone, rotation ) );
	return b3MaxFloat( b3MaxFloat( check.twist, check.swing ), 0.0f );
}

// A pose with the turn of an arm: turn[0] to turn[2] the upper arm turned about an axis in its own frame by its length,
// turn[3] the elbow about its hinge. The hand keeps its rotation against the forearm. No turn leaves the pose as it is.
static void nbArmsOutApply( const nbArmsOutBody* body, int side, const b3Quat* rotations, const float* turn, b3Quat* out )
{
	memcpy( out, rotations, sizeof( b3Quat ) * nb_humanoidBoneCount );
	int arm = nbArmFirst( side );
	b3Vec3 v = { turn[0], turn[1], turn[2] };
	float angle = b3Length( v );
	if ( angle > NB_ARMS_OUT_NONE )
	{
		b3Quat q = b3MakeQuatFromAxisAngle( b3MulSV( 1.0f / angle, v ), angle );
		out[arm] = b3NormalizeQuat( b3MulQuat( rotations[arm], q ) );
	}
	if ( turn[3] != 0.0f )
	{
		b3Quat q = b3MakeQuatFromAxisAngle( body->hinge[side], turn[3] );
		out[arm + 1] = b3NormalizeQuat( b3MulQuat( rotations[arm + 1], q ) );
	}
}

// What a turn of an arm costs: how deep the arm lies in bones past the tolerance, how far it turns, how far from the
// turn it is pulled to, and, unless previous or next is null, how much faster than NB_ARMS_OUT_RATE it changes from the
// turn of the pose before and to that of the pose after. A shoulder or an elbow farther past its limits than in the
// pose, given in limits, is never taken. The search takes a turn only if it costs less than best: where the terms
// besides the depth, added in the same order onto zero instead of onto the depth, come to best already, the cost would
// too, as rounded addition is monotonic, and that is returned without the depth: 70 % of the costs of Neutral,
// OnPhoneLeft and ArmsFolded. The turns found stay the same to the bit, and with the shortcut in nbArmsOutSearch
// tools/protomotions/sim/arms_check.c took 22 s for the three banks instead of 41.
static float nbArmsOutCost( const nbArmsOutBody* body, int side, const b3Quat* rotations, const float* turn,
							const float* pull, float pullWeight, const float* previous, const float* next, const float* limits,
							float best )
{
	float terms[12];
	int termCount = 0;
	for ( int i = 0; i < 4; ++i )
	{
		terms[termCount++] = turn[i] * turn[i] + pullWeight * ( turn[i] - pull[i] ) * ( turn[i] - pull[i] );
		if ( previous != NULL )
		{
			float faster = b3MaxFloat( b3AbsFloat( turn[i] - previous[i] ) - NB_ARMS_OUT_RATE, 0.0f );
			terms[termCount++] = NB_ARMS_OUT_RATE_WEIGHT * faster * faster;
		}
	}
	for ( int i = 0; next != NULL && i < 4; ++i )
	{
		float faster = b3MaxFloat( b3AbsFloat( next[i] - turn[i] ) - NB_ARMS_OUT_RATE, 0.0f );
		terms[termCount++] = NB_ARMS_OUT_RATE_WEIGHT * faster * faster;
	}
	float least = 0.0f;
	for ( int k = 0; k < termCount; ++k )
	{
		least += terms[k];
	}
	if ( least >= best )
	{
		return least;
	}
	b3Quat posed[nb_humanoidBoneCount];
	nbArmsOutApply( body, side, rotations, turn, posed );
	int arm = nbArmFirst( side );
	if ( nbArmsOutPast( body, arm, posed[arm] ) > limits[0] || nbArmsOutPast( body, arm + 1, posed[arm + 1] ) > limits[1] )
	{
		return FLT_MAX;
	}
	float cost = NB_ARMS_OUT_DEPTH_WEIGHT * nbArmsOutDepth( body, side, posed, NULL );
	for ( int k = 0; k < termCount; ++k )
	{
		cost += terms[k];
	}
	return cost;
}

// From a turn of an arm that costs best, the turn that costs least, searched along each of its four numbers with steps
// from first, each halved once none of them helps, as long as it stays above NB_ARMS_OUT_LAST_STEP: down to 0.0025
// from either first step
static void nbArmsOutDescend( const nbArmsOutBody* body, int side, const b3Quat* rotations, const float* pull,
							  float pullWeight, const float* previous, const float* next, const float* limits, float first,
							  float best, float* turn )
{
	for ( float step = first; step > NB_ARMS_OUT_LAST_STEP; step *= 0.5f )
	{
		bool better = true;
		while ( better )
		{
			better = false;
			for ( int i = 0; i < 4; ++i )
			{
				for ( int sign = -1; sign <= 1; sign += 2 )
				{
					float trial[4];
					memcpy( trial, turn, sizeof( trial ) );
					trial[i] += (float)sign * step;
					float cost = nbArmsOutCost( body, side, rotations, trial, pull, pullWeight, previous, next, limits, best );
					if ( cost < best )
					{
						best = cost;
						memcpy( turn, trial, sizeof( trial ) );
						better = true;
					}
				}
			}
		}
	}
}

// The turn of an arm of least cost without any pull, searched as nbArmsOutDescend from start, or from no turn where
// start takes a joint farther past its limits than the pose
static void nbArmsOutSearchFrom( const nbArmsOutBody* body, int side, const b3Quat* rotations, const float* start,
								 const float* limits, float first, float* turn )
{
	const float none[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	float best = nbArmsOutCost( body, side, rotations, start, none, 0.0f, NULL, NULL, limits, FLT_MAX );
	memcpy( turn, start, sizeof( none ) );
	if ( best == FLT_MAX )
	{
		best = nbArmsOutCost( body, side, rotations, none, none, 0.0f, NULL, NULL, limits, FLT_MAX );
		memcpy( turn, none, sizeof( none ) );
	}
	nbArmsOutDescend( body, side, rotations, none, 0.0f, NULL, NULL, limits, first, best, turn );
}

// The turn of an arm that costs least, searched as nbArmsOutDescend from the best of no turn, previous unless it is
// null, found unless it is null, the turn it is pulled to and three, two and one quarter of it. The quarters keep the
// arm near the turn it is pulled to where that turn takes a joint past its limits: from no turn alone, ArmsBehindBack
// turned its arms 55 degrees from one frame to the next in a thousandth of its frames, against 8 as recorded. Found,
// the turn of the first pass, keeps to the limits of the pose, where the smoothed turn may not: without it, where the
// recording of ArmsBehindBack_BW from frame 3059 on held the left shoulder less far past its limits, the arm fell back
// to no turn for three frames, 22 mm in the body, the hand 170 mm farther in a frame than recorded. Measured with
// starts of 0.4 radians along all four numbers and 32 smoothing passes, a hand stepped more than 50 mm farther from one
// frame to the next than recorded in 137 frames of the 30 styles of training 8d without found and in 26 with it
static void nbArmsOutSearch( const nbArmsOutBody* body, int side, const b3Quat* rotations, const float* pull,
							 float pullWeight, const float* previous, const float* found, float first, float* turn )
{
	int arm = nbArmFirst( side );
	float limits[2] = { nbArmsOutPast( body, arm, rotations[arm] ) + 1.0e-6f,
						nbArmsOutPast( body, arm + 1, rotations[arm + 1] ) + 1.0e-6f };
	float none[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	float best = nbArmsOutCost( body, side, rotations, none, pull, pullWeight, previous, NULL, limits, FLT_MAX );
	memcpy( turn, none, sizeof( none ) );
	// No cost is below zero: where no turn costs nothing, no arm in a bone and no turn to be pulled to, no turn is
	// better. So it is in 94 % of the searches of the Neutral bank and 39 % of OnPhoneLeft.
	if ( best == 0.0f )
	{
		return;
	}
	if ( previous != NULL )
	{
		float cost = nbArmsOutCost( body, side, rotations, previous, pull, pullWeight, previous, NULL, limits, best );
		if ( cost < best )
		{
			best = cost;
			memcpy( turn, previous, sizeof( float ) * 4 );
		}
	}
	if ( found != NULL )
	{
		float cost = nbArmsOutCost( body, side, rotations, found, pull, pullWeight, previous, NULL, limits, best );
		if ( cost < best )
		{
			best = cost;
			memcpy( turn, found, sizeof( float ) * 4 );
		}
	}
	for ( int quarters = 4; quarters >= 1; --quarters )
	{
		float scale = 0.25f * (float)quarters;
		float part[4] = { scale * pull[0], scale * pull[1], scale * pull[2], scale * pull[3] };
		float cost = nbArmsOutCost( body, side, rotations, part, pull, pullWeight, previous, NULL, limits, best );
		if ( cost < best )
		{
			best = cost;
			memcpy( turn, part, sizeof( part ) );
		}
	}
	nbArmsOutDescend( body, side, rotations, pull, pullWeight, previous, NULL, limits, first, best, turn );
}

// What it costs that the turn of an arm changes from a in one pose to b in the next faster than NB_ARMS_OUT_RATE, as
// in nbArmsOutCost
static float nbArmsOutChange( const float* a, const float* b )
{
	float change = 0.0f;
	for ( int i = 0; i < 4; ++i )
	{
		float faster = b3MaxFloat( b3AbsFloat( b[i] - a[i] ) - NB_ARMS_OUT_RATE, 0.0f );
		change += NB_ARMS_OUT_RATE_WEIGHT * faster * faster;
	}
	return change;
}

// Of count turns of an arm in each pose, in turns with their costs in costs, count after count, the one per pose for
// which the costs and what the turns change faster than NB_ARMS_OUT_RATE from one pose to the next, see
// nbArmsOutChange, come to the least over all poses, written to chosen 8 floats apart, as the turns of both arms lie;
// totals and from hold count per pose
static void nbArmsOutWay( const float* turns, const float* costs, int count, int poseCount, double* totals, int* from,
						  float* chosen )
{
	for ( int k = 0; k < count; ++k )
	{
		totals[k] = costs[k];
		from[k] = k;
	}
	for ( int j = 1; j < poseCount; ++j )
	{
		for ( int k = 0; k < count; ++k )
		{
			const float* b = turns + 4 * ( (size_t)count * (size_t)j + (size_t)k );
			double best = DBL_MAX;
			int bestFrom = 0;
			for ( int m = 0; m < count; ++m )
			{
				const float* a = turns + 4 * ( (size_t)count * (size_t)( j - 1 ) + (size_t)m );
				float change = nbArmsOutChange( a, b );
				double total = totals[(size_t)count * (size_t)( j - 1 ) + (size_t)m] + (double)change;
				if ( total < best )
				{
					best = total;
					bestFrom = m;
				}
			}
			totals[(size_t)count * (size_t)j + (size_t)k] = best + (double)costs[(size_t)count * (size_t)j + (size_t)k];
			from[(size_t)count * (size_t)j + (size_t)k] = bestFrom;
		}
	}
	size_t last = (size_t)count * (size_t)( poseCount - 1 );
	int k = 0;
	for ( int m = 1; m < count; ++m )
	{
		if ( totals[last + (size_t)m] < totals[last + (size_t)k] )
		{
			k = m;
		}
	}
	for ( int j = poseCount - 1; j >= 0; --j )
	{
		memcpy( chosen + 8 * (size_t)j, turns + 4 * ( (size_t)count * (size_t)j + (size_t)k ), sizeof( float ) * 4 );
		k = from[(size_t)count * (size_t)j + (size_t)k];
	}
}

// The pose of index j as the search of the arm of a side takes it, the right arm against the left one as turned, see
// turns, 8 floats per pose, and in limits how far the shoulder and the elbow of the arm lie past their limits in it,
// which no turn may take them beyond
static void nbArmsOutPose( const nbArmsOutBody* body, int side, const b3Quat* rotations, const float* turns, int j,
						   b3Quat* pose, float* limits )
{
	const b3Quat* recorded = rotations + (size_t)j * nb_humanoidBoneCount;
	if ( side == 0 )
	{
		memcpy( pose, recorded, sizeof( b3Quat ) * nb_humanoidBoneCount );
	}
	else
	{
		nbArmsOutApply( body, 0, recorded, turns + 8 * (size_t)j, pose );
	}
	int arm = nbArmFirst( side );
	limits[0] = nbArmsOutPast( body, arm, pose[arm] ) + 1.0e-6f;
	limits[1] = nbArmsOutPast( body, arm + 1, pose[arm + 1] ) + 1.0e-6f;
}

// A step of the turns of an arm from one pose to the next that costs more than this, see nbArmsOutChange, is a jump,
// and the poses around it are searched together, see nbArmsOutAround: one of the four numbers 0.08 radians farther at
// once, 5 cm at the hand. Each search of nbArmsOutWay ends in the least turn that takes the arm out of the body in its
// pose alone. Where a recorded arm passes through a bone of the figure, that turn holds the arm back before the bone
// until the recording is half through and sets it ahead of the bone from then on, and no choice among such turns is
// without the jump between the two. In 140_04 of CMU, getting up from the ground, the left forearm swings through the
// knee of the figure in the frames 163 to 168, up to 10 cm deep in the thigh, and the hand jumped 22.5 cm against the
// pelvis from frame 166 to 167, where the recording goes 5.2 cm. At 10 the hands of the 36 banks of 100STYLE went more
// than 5 cm farther than recorded from one frame to the next in 15 frames instead of 17, at 2 in 5, at 1 in 3, at 0.5
// in 3 and at 0.25 in 4, see "Arme heraus: um den Knochen herum" in docs/Roadmap.md
#define NB_ARMS_OUT_JUMP 1.0f

// How many poses before a jump and how many from it on are searched together: time for an arm to turn aside before
// the bone and back behind it at NB_ARMS_OUT_RATE. With 6 a hand of the banks went up to 92 mm farther than recorded
// from one frame to the next instead of 72, with 12 more than 5 cm farther in 7 frames instead of 3
#define NB_ARMS_OUT_LEAD 8

// The search of the poses around a jump starts from the turns before and behind them, blended over the poses, and from
// that with the upper arm turned aside in the middle of them, along each of the three numbers of its turn by each of
// these many radians, either way: thirteen starts, see nbArmsOutStarts
static const float nbArmsOutAside[] = { 0.3f, 0.6f };
#define NB_ARMS_OUT_ASIDE_COUNT ( 6 * (int)( sizeof( nbArmsOutAside ) / sizeof( nbArmsOutAside[0] ) ) )

// How often the search goes over the poses around a jump at most, there and back in turn; it stops once a round
// changes no turn
#define NB_ARMS_OUT_SWEEPS 24

// The turn of the pose before and after pose j of the poses first to last searched together, null where the motion
// ends: within them in band, 4 floats per pose from first on, outside as the way stands in turns
static const float* nbArmsOutBeside( const float* turns, int side, int poseCount, const float* band, int first, int last,
									 int j, int step )
{
	int k = j + step;
	if ( k < 0 || k >= poseCount )
	{
		return NULL;
	}
	return k >= first && k <= last ? band + 4 * ( k - first ) : turns + 8 * (size_t)k + 4 * side;
}

// What the turns of an arm in band cost over the poses first to last, as nbArmsOutWay counts: each pose, and what the
// turns change from pose to pose, from the pose before first and to the pose after last too
static double nbArmsOutBandCost( const nbArmsOutBody* body, int side, const b3Quat* rotations, int poseCount,
								 const float* turns, const float* band, int first, int last )
{
	const float none[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	double total = 0.0;
	for ( int j = first; j <= last; ++j )
	{
		b3Quat pose[nb_humanoidBoneCount];
		float limits[2];
		nbArmsOutPose( body, side, rotations, turns, j, pose, limits );
		const float* turn = band + 4 * ( j - first );
		float cost = nbArmsOutCost( body, side, pose, turn, none, 0.0f, NULL, NULL, limits, FLT_MAX );
		if ( cost == FLT_MAX )
		{
			return DBL_MAX;
		}
		total += (double)cost;
		const float* before = nbArmsOutBeside( turns, side, poseCount, band, first, last, j, -1 );
		total += before != NULL ? (double)nbArmsOutChange( before, turn ) : 0.0;
	}
	const float* after = nbArmsOutBeside( turns, side, poseCount, band, first, last, last, 1 );
	total += after != NULL ? (double)nbArmsOutChange( band + 4 * ( last - first ), after ) : 0.0;
	return total;
}

// The poses around every jump of the turns of an arm, see NB_ARMS_OUT_JUMP, searched together: the turns of the poses
// first to last in band, each searched as nbArmsOutDescend for what it costs in its pose and for what it changes from
// the pose before and to the pose after, pose after pose there and back until none changes; from each of the starts
// of nbArmsOutAside, and of those and the turns as they stand the ones that cost the least over the poses, see
// nbArmsOutBandCost, are the turns from then on. So an arm that the recording takes through a bone turns aside before
// it, passes it and turns back, where a way around the bone costs less than the jump: its turns in the poses before
// and behind the bone, where the arm as recorded lies in nothing, are no least turns of those poses alone, and
// nbArmsOutWay cannot choose them. Where no start costs less, the turns stay as they were, to the bit; the turns of a
// motion without a jump are not touched at all.
static void nbArmsOutAround( const nbArmsOutBody* body, int side, const b3Quat* rotations, int poseCount, float* turns )
{
	const float none[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	float band[8 * NB_ARMS_OUT_LEAD], least[8 * NB_ARMS_OUT_LEAD];
	for ( int jump = 1; jump < poseCount; ++jump )
	{
		float* way = turns + 4 * side;
		if ( nbArmsOutChange( way + 8 * (size_t)( jump - 1 ), way + 8 * (size_t)jump ) <= NB_ARMS_OUT_JUMP )
		{
			continue;
		}
		int first = b3MaxInt( jump - NB_ARMS_OUT_LEAD, 0 );
		int last = b3MinInt( jump - 1 + NB_ARMS_OUT_LEAD, poseCount - 1 );
		int count = last - first + 1;
		for ( int k = 0; k < count; ++k )
		{
			memcpy( least + 4 * k, way + 8 * (size_t)( first + k ), sizeof( none ) );
		}
		double leastCost = nbArmsOutBandCost( body, side, rotations, poseCount, turns, least, first, last );
		// from the turn before the poses to the turn behind them; where the motion ends on one side, from the other
		const float* ahead = first > 0 ? way + 8 * (size_t)( first - 1 ) : NULL;
		const float* behind = last + 1 < poseCount ? way + 8 * (size_t)( last + 1 ) : NULL;
		const float* from = ahead != NULL ? ahead : behind != NULL ? behind : none;
		const float* to = behind != NULL ? behind : from;
		for ( int start = 0; start <= NB_ARMS_OUT_ASIDE_COUNT; ++start )
		{
			float aside[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
			if ( start > 0 )
			{
				int s = start - 1;
				aside[( s % 6 ) / 2] = s % 2 == 0 ? nbArmsOutAside[s / 6] : -nbArmsOutAside[s / 6];
			}
			for ( int k = 0; k < count; ++k )
			{
				// from the pose before the first to the pose after the last, and most aside half way
				float along = (float)( k + 1 ) / (float)( count + 1 );
				float share = 1.0f - b3AbsFloat( 2.0f * along - 1.0f );
				for ( int i = 0; i < 4; ++i )
				{
					band[4 * k + i] = ( 1.0f - along ) * from[i] + along * to[i] + share * aside[i];
				}
			}
			for ( int sweep = 0; sweep < NB_ARMS_OUT_SWEEPS; ++sweep )
			{
				bool changed = false;
				for ( int k = 0; k < count; ++k )
				{
					int j = sweep % 2 == 0 ? first + k : last - k;
					b3Quat pose[nb_humanoidBoneCount];
					float limits[2];
					nbArmsOutPose( body, side, rotations, turns, j, pose, limits );
					float* turn = band + 4 * ( j - first );
					const float* before = nbArmsOutBeside( turns, side, poseCount, band, first, last, j, -1 );
					const float* after = nbArmsOutBeside( turns, side, poseCount, band, first, last, j, 1 );
					float was[4];
					memcpy( was, turn, sizeof( was ) );
					float best = nbArmsOutCost( body, side, pose, turn, none, 0.0f, before, after, limits, FLT_MAX );
					if ( best == FLT_MAX )
					{
						// past the limits of the pose: from no turn, which is within them
						memcpy( turn, none, sizeof( none ) );
						best = nbArmsOutCost( body, side, pose, turn, none, 0.0f, before, after, limits, FLT_MAX );
					}
					nbArmsOutDescend( body, side, pose, none, 0.0f, before, after, limits, NB_ARMS_OUT_SECOND_STEP, best, turn );
					nbArmsOutDropTiny( turn );
					changed = changed || memcmp( was, turn, sizeof( was ) ) != 0;
				}
				if ( changed == false )
				{
					break;
				}
			}
			double cost = nbArmsOutBandCost( body, side, rotations, poseCount, turns, band, first, last );
			if ( cost < leastCost )
			{
				leastCost = cost;
				memcpy( least, band, sizeof( float ) * 4 * (size_t)count );
			}
		}
		for ( int k = 0; k < count; ++k )
		{
			memcpy( way + 8 * (size_t)( first + k ), least + 4 * k, sizeof( none ) );
		}
		// on behind the poses searched together
		jump = last;
	}
}

nbArmsOutResult nbHumanoidArmsOut( const nbRigDef* rig, b3Quat* rotations, int poseCount, float tolerance )
{
	nbArmsOutResult result = { 0, 0.0f, 0.0f, 0 };
	if ( rig == NULL || rig->bones == NULL || rig->boneCount != nb_humanoidBoneCount || rotations == NULL || poseCount <= 0 )
	{
		return result;
	}

	nbArmsOutBody* body = nbAlloc( sizeof( nbArmsOutBody ) );
	body->defs = rig->bones;
	body->tolerance = b3MaxFloat( tolerance, 0.0f );
	for ( int i = 0; i < nb_humanoidBoneCount; ++i )
	{
		const nbBoneDef* def = rig->bones + i;
		body->bones[i] = nbCheckBoneOf( def );
		body->hulls[i] = def->shape == nb_capsuleBone ? NULL : nbCreateBoneHull( def );
		body->bones[i].hull = body->hulls[i];
		body->rest[i] = i == 0 || def->parent < 0 ? b3Transform_identity : b3MulTransforms( body->rest[def->parent], def->restTransform );
	}
	for ( int side = 0; side < 2; ++side )
	{
		int first = nbArmFirst( side );
		body->pairCount[side] = 0;
		for ( int arm = first; arm < first + 3; ++arm )
		{
			for ( int other = 0; other < nb_humanoidBoneCount; ++other )
			{
				if ( ( other >= first && other < first + 3 ) || rig->bones[arm].parent == other || rig->bones[other].parent == arm )
				{
					continue;
				}
				float rest = nbBonesDepth( body->bones + arm, body->bones + other, body->rest[arm], body->rest[other] );
				body->pairs[side][body->pairCount[side]++] = (nbArmsOutPair){ arm, other, rest };
			}
		}
		// The hinge of the elbow, z of its joint frame, in the frame of the forearm, see nbCheckJointOf
		body->hinge[side] = b3RotateVector( rig->bones[first + 1].jointFrame, b3Vec3_axisZ );
	}

	// First the turns of each arm over all poses: in each pose the turns of least cost from no turn and from each start
	// of nbArmsOutStarts, and of those the one per pose that makes the least cost over all poses together, see
	// nbArmsOutWay, the right arm against the left one as turned. Where no turn leaves no arm in a bone, no start can
	// cost less. Where that way jumps, the poses around the jump are searched together, see nbArmsOutAround. Then the
	// turns smoothed over the poses, and every pose whose smoothed turns leave an arm in the body, a joint past its
	// limits or change faster than NB_ARMS_OUT_RATE from the turn the pose before ended with searched again around
	// them, from the turn of the first pass too, which keeps to the limits of the pose
	const int count = 1 + NB_ARMS_OUT_START_COUNT;
	const float none[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	float* turns = nbAlloc( sizeof( float ) * 8 * (size_t)poseCount );
	float* smooth = nbAlloc( sizeof( float ) * 8 * (size_t)poseCount );
	float* found = nbAlloc( sizeof( float ) * 8 * (size_t)poseCount );
	float* candidates = nbAlloc( sizeof( float ) * 4 * (size_t)count * (size_t)poseCount );
	float* costs = nbAlloc( sizeof( float ) * (size_t)count * (size_t)poseCount );
	double* totals = nbAlloc( sizeof( double ) * (size_t)count * (size_t)poseCount );
	int* from = nbAlloc( sizeof( int ) * (size_t)count * (size_t)poseCount );
	for ( int side = 0; side < 2; ++side )
	{
		for ( int j = 0; j < poseCount; ++j )
		{
			b3Quat pose[nb_humanoidBoneCount];
			float limits[2];
			nbArmsOutPose( body, side, rotations, turns, j, pose, limits );
			float* turn = candidates + 4 * (size_t)count * (size_t)j;
			float* cost = costs + (size_t)count * (size_t)j;
			for ( int k = 0; k < count; ++k )
			{
				if ( k > 0 && cost[0] == 0.0f )
				{
					memcpy( turn + 4 * k, turn, sizeof( none ) );
					cost[k] = 0.0f;
					continue;
				}
				float start[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
				if ( k > 0 )
				{
					int s = k - 1;
					start[( s % 6 ) / 2] = s % 2 == 0 ? nbArmsOutStarts[s / 6] : -nbArmsOutStarts[s / 6];
				}
				nbArmsOutSearchFrom( body, side, pose, start, limits, k == 0 ? NB_ARMS_OUT_FIRST_STEP : NB_ARMS_OUT_SECOND_STEP,
									 turn + 4 * k );
				nbArmsOutDropTiny( turn + 4 * k );
				cost[k] = nbArmsOutCost( body, side, pose, turn + 4 * k, none, 0.0f, NULL, NULL, limits, FLT_MAX );
			}
		}
		nbArmsOutWay( candidates, costs, count, poseCount, totals, from, turns + 4 * side );
		nbArmsOutAround( body, side, rotations, poseCount, turns );
	}
	memcpy( found, turns, sizeof( float ) * 8 * (size_t)poseCount );
	for ( int pass = 0; pass < NB_ARMS_OUT_SMOOTH_PASSES; ++pass )
	{
		for ( int j = 0; j < poseCount; ++j )
		{
			const float* a = turns + 8 * ( j > 0 ? j - 1 : 0 );
			const float* b = turns + 8 * j;
			const float* c = turns + 8 * ( j + 1 < poseCount ? j + 1 : poseCount - 1 );
			for ( int i = 0; i < 8; ++i )
			{
				smooth[8 * j + i] = 0.25f * ( a[i] + 2.0f * b[i] + c[i] );
			}
		}
		float* swap = turns;
		turns = smooth;
		smooth = swap;
	}
	for ( int k = 0; k < 2 * poseCount; ++k )
	{
		nbArmsOutDropTiny( turns + 4 * k );
	}
	// The turns each arm ends with, the left arm over all poses first and the right arm against the left one as it
	// ends. Each pose is searched after the pose before it and holds on to the turn that one ended with, so an arm can
	// end in turns next to its way and jump back to it where those end: such jumps are searched around like those of
	// the way, see nbArmsOutAround
	for ( int side = 0; side < 2; ++side )
	{
		int arm = nbArmFirst( side );
		for ( int j = 0; j < poseCount; ++j )
		{
			b3Quat pose[nb_humanoidBoneCount], posed[nb_humanoidBoneCount];
			float limits[2];
			nbArmsOutPose( body, side, rotations, turns, j, pose, limits );
			float* turn = turns + 8 * j + 4 * side;
			nbArmsOutApply( body, side, pose, turn, posed );
			float depth = nbArmsOutDepth( body, side, posed, NULL );
			bool past = nbArmsOutPast( body, arm, posed[arm] ) > limits[0] ||
						nbArmsOutPast( body, arm + 1, posed[arm + 1] ) > limits[1];
			const float* previous = j > 0 ? turns + 8 * ( j - 1 ) + 4 * side : NULL;
			bool faster = false;
			for ( int i = 0; previous != NULL && i < 4; ++i )
			{
				faster = faster || b3AbsFloat( turn[i] - previous[i] ) > NB_ARMS_OUT_RATE;
			}
			if ( depth > 0.0f || past || faster )
			{
				float around[4];
				memcpy( around, turn, sizeof( around ) );
				nbArmsOutSearch( body, side, pose, around, NB_ARMS_OUT_SECOND_PULL, previous, found + 8 * j + 4 * side,
								 NB_ARMS_OUT_SECOND_STEP, turn );
				nbArmsOutDropTiny( turn );
			}
		}
		nbArmsOutAround( body, side, rotations, poseCount, turns );
	}
	for ( int j = 0; j < poseCount; ++j )
	{
		b3Quat* pose = rotations + (size_t)j * nb_humanoidBoneCount;
		for ( int side = 0; side < 2; ++side )
		{
			int arm = nbArmFirst( side );
			const float* turn = turns + 8 * j + 4 * side;
			float length = sqrtf( turn[0] * turn[0] + turn[1] * turn[1] + turn[2] * turn[2] + turn[3] * turn[3] );
			if ( length > 0.0f )
			{
				b3Quat posed[nb_humanoidBoneCount];
				nbArmsOutApply( body, side, pose, turn, posed );
				pose[arm] = posed[arm];
				pose[arm + 1] = posed[arm + 1];
				result.armsTurned += 1;
				result.mostTurn = b3MaxFloat( result.mostTurn, length );
				result.sumTurn += length;
			}
		}
		// Once both arms of the pose are turned, as an arm may lie in the other
		for ( int side = 0; side < 2; ++side )
		{
			float deepest = 0.0f;
			nbArmsOutDepth( body, side, pose, &deepest );
			result.armsStillIn += deepest > body->tolerance + 0.001f ? 1 : 0;
		}
	}

	for ( int i = 0; i < nb_humanoidBoneCount; ++i )
	{
		if ( body->hulls[i] != NULL )
		{
			b3DestroyHull( body->hulls[i] );
		}
	}
	nbFree( from, sizeof( int ) * (size_t)count * (size_t)poseCount );
	nbFree( totals, sizeof( double ) * (size_t)count * (size_t)poseCount );
	nbFree( costs, sizeof( float ) * (size_t)count * (size_t)poseCount );
	nbFree( candidates, sizeof( float ) * 4 * (size_t)count * (size_t)poseCount );
	nbFree( found, sizeof( float ) * 8 * (size_t)poseCount );
	nbFree( smooth, sizeof( float ) * 8 * (size_t)poseCount );
	nbFree( turns, sizeof( float ) * 8 * (size_t)poseCount );
	nbFree( body, sizeof( nbArmsOutBody ) );
	return result;
}

// nbHumanoidLegsOut, see nebenan.h.

// How far the search turns a leg outward at most, in radians, in steps of NB_LEGS_OUT_SCAN, and how often it halves the
// last step once the legs lie out of each other: to 0.02 / 2^16 radians. The most a frame of the 36 banks of 100STYLE
// needed was 11 degrees.
#define NB_LEGS_OUT_MOST_STEPS 40
#define NB_LEGS_OUT_SCAN 0.02f
#define NB_LEGS_OUT_HALVINGS 16

// How many poses before and after a pose that needs a turn a swinging leg keeps it, and how near a stance a pose of the
// swing next to it lies for the stance to take its turn: room for the legs, which touch at rest and collide in a world.
// Without it the legs of six banks lay closer than at rest in 9.4 instead of 5.0 % of the frames, and the network of
// training 6 followed them 1.2 mm worse, see "Sprünge im Winkel der Beine" in docs/Roadmap.md
#define NB_LEGS_OUT_REACH 6

// How much the turn of a swinging leg changes from one pose to the next at most, in radians: 0.2 degrees, 6 a second
// at 30 poses a second; more only where a stance next to it turns less than a pose near it needs. Measured against 0.3
// and 0.5 degrees on 18 December 2026, see "Sprünge im Winkel der Beine" in docs/Roadmap.md
#define NB_LEGS_OUT_SLOPE 0.0034907f

// A turn smaller than this, in radians, is none: a hundredth of a millimeter at the foot, see NB_ARMS_OUT_LEAST
#define NB_LEGS_OUT_LEAST 1.0e-5f

typedef struct nbLegsOutBody
{
	const nbBoneDef* defs;
	nbCheckBone bones[nb_humanoidBoneCount];
	b3HullData* hulls[nb_humanoidBoneCount];
	b3Transform rest[nb_humanoidBoneCount];
	float pairRest[9];
	b3Vec3 axis;
	float tolerance;
} nbLegsOutBody;

static int nbLegFirst( int side )
{
	return side == 0 ? nb_humanoidThighLeft : nb_humanoidThighRight;
}

// How far the joint of a bone lies past its limits for a rotation against its rest pose, zero within them, those that
// follow the hinge of the parent for its rotation in the pose, see nbBoneDef::lowerSwingYBent
static float nbLegsOutPast( const nbLegsOutBody* body, int bone, b3Quat rotation, const b3Quat* pose )
{
	const nbCheckBone* check = body->bones + bone;
	nbCheckBone bent;
	int parent = check->parent;
	if ( check->followsBend && parent > 0 && body->bones[parent].joint == nb_hingeJoint )
	{
		bent = nbBendCheckBone( check, nbHingeAngle( nbCheckJointOf( body->defs + parent, pose[parent] ) ) );
		check = &bent;
	}
	nbJointCheck joint = nbCheckJointRotation( check, nbCheckJointOf( body->defs + bone, rotation ) );
	return b3MaxFloat( b3MaxFloat( joint.twist, joint.swing ), 0.0f );
}

// A pose with the left leg turned outward by angles[0] about axes[0] and the right one by angles[1] about axes[1] at
// the hip, axes in the frame of the pelvis, see nbLegsOutAxes: the thigh turns in the frame of the pelvis and the shin
// keeps its rotation against the thigh. The
// foot keeps its rotation in the frame of the pelvis as far as its ankle can without going farther past its limits
// than in the pose, and turns with the leg by the rest: where the recording holds the ankle at its limits, the sole
// tilts by up to the turn of the leg.
static void nbLegsOutApply( const nbLegsOutBody* body, const b3Quat* rotations, const float* angles, const b3Vec3* axes,
							b3Quat* out )
{
	memcpy( out, rotations, sizeof( b3Quat ) * nb_humanoidBoneCount );
	for ( int side = 0; side < 2; ++side )
	{
		if ( angles[side] == 0.0f )
		{
			continue;
		}
		int thigh = nbLegFirst( side ), shin = thigh + 1, foot = thigh + 2;
		const nbBoneDef* defs = body->defs;
		b3Quat turn = b3MakeQuatFromAxisAngle( axes[side], side == 0 ? angles[side] : -angles[side] );
		b3Quat thighLocal = b3MulQuat( defs[thigh].restTransform.q, b3NormalizeQuat( rotations[thigh] ) );
		b3Quat shinLocal = b3MulQuat( defs[shin].restTransform.q, b3NormalizeQuat( rotations[shin] ) );
		b3Quat footLocal = b3MulQuat( defs[foot].restTransform.q, b3NormalizeQuat( rotations[foot] ) );
		b3Quat thighTurned = b3MulQuat( turn, thighLocal );
		b3Quat footInPelvis = b3MulQuat( b3MulQuat( thighLocal, shinLocal ), footLocal );
		b3Quat footKept = b3InvMulQuat( b3MulQuat( thighTurned, shinLocal ), footInPelvis );
		out[thigh] = b3NormalizeQuat( b3InvMulQuat( defs[thigh].restTransform.q, thighTurned ) );
		b3Quat recorded = b3NormalizeQuat( rotations[foot] );
		b3Quat kept = b3NormalizeQuat( b3InvMulQuat( defs[foot].restTransform.q, footKept ) );
		float was = nbLegsOutPast( body, foot, recorded, rotations ) + 1.0e-6f;
		if ( nbLegsOutPast( body, foot, kept, rotations ) <= was )
		{
			out[foot] = kept;
			continue;
		}
		// The share of the turn from the recorded rotation to the kept one that the ankle can take, halved down from
		// all of it; none of it leaves the ankle as recorded
		b3Quat between = b3InvMulQuat( recorded, kept );
		if ( between.s < 0.0f )
		{
			between = (b3Quat){ b3Neg( between.v ), -between.s };
		}
		float sine = b3Length( between.v );
		float angle = 2.0f * b3Atan2( sine, between.s );
		b3Vec3 axis = sine > 0.0f ? b3MulSV( 1.0f / sine, between.v ) : b3Vec3_axisX;
		float low = 0.0f, high = 1.0f;
		for ( int halving = 0; halving < NB_LEGS_OUT_HALVINGS; ++halving )
		{
			float middle = 0.5f * ( low + high );
			b3Quat share = b3NormalizeQuat( b3MulQuat( recorded, b3MakeQuatFromAxisAngle( axis, middle * angle ) ) );
			if ( nbLegsOutPast( body, foot, share, rotations ) <= was )
			{
				low = middle;
			}
			else
			{
				high = middle;
			}
		}
		out[foot] = low > 0.0f ? b3NormalizeQuat( b3MulQuat( recorded, b3MakeQuatFromAxisAngle( axis, low * angle ) ) ) : recorded;
	}
}

// How much deeper than at rest the deepest bone of one leg lies in a bone of the other, in meters
static float nbLegsOutDepth( const nbLegsOutBody* body, const b3Quat* rotations )
{
	b3Transform transforms[nb_humanoidBoneCount];
	transforms[0] = b3Transform_identity;
	for ( int i = 1; i < nb_humanoidBoneCount; ++i )
	{
		const nbBoneDef* def = body->defs + i;
		b3Transform local = { def->restTransform.p, b3NormalizeQuat( b3MulQuat( def->restTransform.q, b3NormalizeQuat( rotations[i] ) ) ) };
		transforms[i] = b3MulTransforms( transforms[def->parent], local );
	}
	float most = -FLT_MAX;
	int k = 0;
	for ( int a = nb_humanoidThighLeft; a <= nb_humanoidFootLeft; ++a )
	{
		b3AABB boxA = nbBoneBox( body->bones + a, transforms[a] );
		for ( int b = nb_humanoidThighRight; b <= nb_humanoidFootRight; ++b, ++k )
		{
			if ( b3AABB_Overlaps( boxA, nbBoneBox( body->bones + b, transforms[b] ) ) == false )
			{
				continue;
			}
			float depth = nbBonesDepth( body->bones + a, body->bones + b, transforms[a], transforms[b] ) - body->pairRest[k];
			most = b3MaxFloat( most, depth );
		}
	}
	return most;
}

// Whether no hip of the sides given, 1 the left, 2 the right, lies farther past its limits in a turned pose than in
// the pose; the ankles keep within theirs, see nbLegsOutApply
static bool nbLegsOutWithin( const nbLegsOutBody* body, const b3Quat* rotations, const b3Quat* turned, int sides )
{
	for ( int side = 0; side < 2; ++side )
	{
		int thigh = nbLegFirst( side );
		if ( ( sides & ( 1 << side ) ) != 0 &&
			 nbLegsOutPast( body, thigh, turned[thigh], turned ) >
				 nbLegsOutPast( body, thigh, rotations[thigh], rotations ) + 1.0e-6f )
		{
			return false;
		}
	}
	return true;
}

// The least angle by which the legs of moves, 1 the left, 2 the right, 3 both alike, turn outward from base about
// their axes for the legs to lie no deeper in each other than the tolerance: stepped up from base and halved down where
// they first do.
// Where a hip would go farther past its limits first, or the legs lie in each other still at the most, the
// last angle within the limits.
static float nbLegsOutLeast( const nbLegsOutBody* body, const b3Quat* rotations, const float* base, int moves,
							 const b3Vec3* axes )
{
	b3Quat turned[nb_humanoidBoneCount];
	float angles[2];
	float last = 0.0f;
	for ( int step = 1; step <= NB_LEGS_OUT_MOST_STEPS; ++step )
	{
		float angle = NB_LEGS_OUT_SCAN * (float)step;
		angles[0] = base[0] + ( ( moves & 1 ) != 0 ? angle : 0.0f );
		angles[1] = base[1] + ( ( moves & 2 ) != 0 ? angle : 0.0f );
		nbLegsOutApply( body, rotations, angles, axes, turned );
		if ( nbLegsOutWithin( body, rotations, turned, moves ) == false )
		{
			return last;
		}
		if ( nbLegsOutDepth( body, turned ) <= body->tolerance )
		{
			float low = last, high = angle;
			for ( int halving = 0; halving < NB_LEGS_OUT_HALVINGS; ++halving )
			{
				float middle = 0.5f * ( low + high );
				angles[0] = base[0] + ( ( moves & 1 ) != 0 ? middle : 0.0f );
				angles[1] = base[1] + ( ( moves & 2 ) != 0 ? middle : 0.0f );
				nbLegsOutApply( body, rotations, angles, axes, turned );
				if ( nbLegsOutWithin( body, rotations, turned, moves ) && nbLegsOutDepth( body, turned ) <= body->tolerance )
				{
					high = middle;
				}
				else
				{
					low = middle;
				}
			}
			return high;
		}
		last = angle;
	}
	return last;
}

// The most a leg can turn outward about its axis up to angle without its hip going farther past its limits than in
// the pose: angle where it can, else halved down
static float nbLegsOutHipMost( const nbLegsOutBody* body, const b3Quat* rotations, int side, float angle, const b3Vec3* axes )
{
	b3Quat turned[nb_humanoidBoneCount];
	float angles[2] = { 0.0f, 0.0f };
	angles[side] = angle;
	nbLegsOutApply( body, rotations, angles, axes, turned );
	if ( nbLegsOutWithin( body, rotations, turned, 1 << side ) )
	{
		return angle;
	}
	float low = 0.0f, high = angle;
	for ( int halving = 0; halving < NB_LEGS_OUT_HALVINGS; ++halving )
	{
		angles[side] = 0.5f * ( low + high );
		nbLegsOutApply( body, rotations, angles, axes, turned );
		if ( nbLegsOutWithin( body, rotations, turned, 1 << side ) )
		{
			low = angles[side];
		}
		else
		{
			high = angles[side];
		}
	}
	return low < NB_LEGS_OUT_LEAST ? 0.0f : low;
}

static bool nbLegsOutStands( const bool* feet, int pose, int side )
{
	return feet != NULL && feet[2 * pose + side];
}

// The direction a share t of the way from u to v, both of length one, through the direction halfway between them, so
// that it goes on evenly enough where they lie far apart; where they lie opposite, halfway is across up
static b3Vec3 nbLegsOutBetween( b3Vec3 u, b3Vec3 v, float t )
{
	if ( u.x == v.x && u.y == v.y && u.z == v.z )
	{
		return u;
	}
	b3Vec3 sum = b3Add( u, v );
	b3Vec3 across = b3Cross( b3Vec3_axisY, u );
	across = b3LengthSquared( across ) > 1.0e-6f ? across : b3Cross( b3Vec3_axisX, u );
	b3Vec3 half = b3Normalize( b3LengthSquared( sum ) > 1.0e-6f ? sum : across );
	if ( t < 0.5f )
	{
		return b3Normalize( b3Add( b3MulSV( 1.0f - 2.0f * t, u ), b3MulSV( 2.0f * t, half ) ) );
	}
	return b3Normalize( b3Add( b3MulSV( 2.0f - 2.0f * t, half ), b3MulSV( 2.0f * t - 1.0f, v ) ) );
}

// The axis one leg turns about in each pose, in the frame of the pelvis, axes[2 * pose + side]. A leg whose foot stands
// turns about the axis ahead of the pelvis in the middle pose of its stance, held fixed in the world: the turn then
// moves the foot by the same in the world in every pose of the stance, also where the pelvis turns over the foot. A
// swinging leg goes over from the axis of the stance before to the axis ahead of the pelvis in the first half of its
// swing and on to that of the stance after in the second, at the pace its turn goes, see the swings in
// nbHumanoidLegsOut; where a motion begins or ends in a swing, from or to the axis ahead. The foot of a swing is free,
// and only about the axis ahead does a turn lead the leg away from the other one; the axis of a stance after the body
// turned far lies beside it, up to across. Roots holds the rotation of the root in the world of every pose, world room
// for one axis a pose. Until 19 December 2026 every leg turned about the axis ahead of the pelvis: the foot
// of a stance went with the pelvis where that turned over it, more than 20 mm in 2 170 of 45 211 stances of the banks
// of 100STYLE, up to 147 mm, see "Durchsicht vom 19. Dezember 2026" in docs/Roadmap.md.
static void nbLegsOutAxes( b3Vec3 ahead, const b3Quat* roots, const bool* feet, int poseCount, int side, b3Vec3* world,
						   b3Vec3* axes )
{
	for ( int j = 0; j < poseCount; )
	{
		if ( nbLegsOutStands( feet, j, side ) == false )
		{
			++j;
			continue;
		}
		int end = j;
		while ( end < poseCount && nbLegsOutStands( feet, end, side ) )
		{
			++end;
		}
		b3Vec3 axis = b3RotateVector( roots[( j + end - 1 ) / 2], ahead );
		for ( int i = j; i < end; ++i )
		{
			world[i] = axis;
			axes[2 * i + side] = b3InvRotateVector( roots[i], axis );
		}
		j = end;
	}
	for ( int j = 0; j < poseCount; )
	{
		if ( nbLegsOutStands( feet, j, side ) )
		{
			++j;
			continue;
		}
		int end = j;
		while ( end < poseCount && nbLegsOutStands( feet, end, side ) == false )
		{
			++end;
		}
		int count = end - j;
		bool pinnedBefore = j > 0, pinnedAfter = end < poseCount;
		for ( int i = 0; i < count; ++i )
		{
			float t = (float)( i + 1 ) / (float)( count + 1 );
			b3Quat root = roots[j + i];
			b3Vec3 u = pinnedBefore ? b3InvRotateVector( root, world[j - 1] ) : ahead;
			b3Vec3 v = pinnedAfter ? b3InvRotateVector( root, world[end] ) : ahead;
			axes[2 * ( j + i ) + side] =
				t < 0.5f ? nbLegsOutBetween( u, ahead, 2.0f * t ) : nbLegsOutBetween( ahead, v, 2.0f * t - 1.0f );
		}
		j = end;
	}
}

// On one foot, what the swinging leg needs to pass the standing one as that stands turned by turns, the more of that
// and what need holds already. With before, only where the stance turns otherwise than before.
static void nbLegsOutSwingNeed( const nbLegsOutBody* body, const b3Quat* rotations, const bool* feet, int poseCount,
								const float* turns, const float* before, const b3Vec3* axes, float* need )
{
	for ( int j = 0; j < poseCount; ++j )
	{
		bool left = nbLegsOutStands( feet, j, 0 ), right = nbLegsOutStands( feet, j, 1 );
		if ( left == right )
		{
			continue;
		}
		int swing = left ? 1 : 0;
		if ( before != NULL && turns[2 * j + 1 - swing] == before[2 * j + 1 - swing] )
		{
			continue;
		}
		const b3Quat* pose = rotations + (size_t)j * nb_humanoidBoneCount;
		float base[2];
		base[swing] = 0.0f;
		base[1 - swing] = turns[2 * j + 1 - swing];
		b3Quat turned[nb_humanoidBoneCount];
		nbLegsOutApply( body, pose, base, axes + 2 * j, turned );
		if ( nbLegsOutDepth( body, turned ) > body->tolerance )
		{
			float least = nbLegsOutLeast( body, pose, base, swing == 0 ? 1 : 2, axes + 2 * j );
			need[2 * j + swing] = b3MaxFloat( need[2 * j + swing], least );
		}
	}
}

// What a swinging leg needs, widened by NB_LEGS_OUT_REACH poses within its swing, into reach at the poses of its swings
static void nbLegsOutWiden( const bool* feet, int poseCount, int side, const float* need, float* reach )
{
	for ( int j = 0; j < poseCount; ++j )
	{
		if ( nbLegsOutStands( feet, j, side ) )
		{
			continue;
		}
		int first = j, last = j;
		while ( first > 0 && first > j - NB_LEGS_OUT_REACH && nbLegsOutStands( feet, first - 1, side ) == false )
		{
			--first;
		}
		while ( last + 1 < poseCount && last < j + NB_LEGS_OUT_REACH && nbLegsOutStands( feet, last + 1, side ) == false )
		{
			++last;
		}
		float most = 0.0f;
		for ( int i = first; i <= last; ++i )
		{
			most = b3MaxFloat( most, need[2 * i + side] );
		}
		reach[2 * j + side] = most;
	}
}

nbLegsOutResult nbHumanoidLegsOut( const nbRigDef* rig, b3Quat* rotations, const bool* feet, int poseCount, float tolerance )
{
	nbLegsOutResult result = { 0, 0.0f, 0.0f, 0, 0 };
	if ( rig == NULL || rig->bones == NULL || rig->boneCount != nb_humanoidBoneCount || rotations == NULL || poseCount <= 0 )
	{
		return result;
	}

	nbLegsOutBody* body = nbAlloc( sizeof( nbLegsOutBody ) );
	body->defs = rig->bones;
	body->tolerance = b3MaxFloat( tolerance, 0.0f );
	for ( int i = 0; i < nb_humanoidBoneCount; ++i )
	{
		const nbBoneDef* def = rig->bones + i;
		body->bones[i] = nbCheckBoneOf( def );
		body->hulls[i] = def->shape == nb_capsuleBone ? NULL : nbCreateBoneHull( def );
		body->bones[i].hull = body->hulls[i];
		body->rest[i] = i == 0 || def->parent < 0 ? b3Transform_identity : b3MulTransforms( body->rest[def->parent], def->restTransform );
	}
	int k = 0;
	for ( int a = nb_humanoidThighLeft; a <= nb_humanoidFootLeft; ++a )
	{
		for ( int b = nb_humanoidThighRight; b <= nb_humanoidFootRight; ++b, ++k )
		{
			body->pairRest[k] = nbBonesDepth( body->bones + a, body->bones + b, body->rest[a], body->rest[b] );
		}
	}
	// Ahead of the pelvis: across the hips from the right to the left, crossed with up; about it the left leg turns out
	// to the left by a positive angle
	b3Vec3 across = b3Normalize( b3Sub( body->rest[nb_humanoidThighLeft].p, body->rest[nb_humanoidThighRight].p ) );
	body->axis = b3Normalize( b3Cross( across, b3Vec3_axisY ) );

	// The axis each leg turns about in each pose, from the rotation of the root in the world, see nbLegsOutAxes
	b3Quat* roots = nbAlloc( sizeof( b3Quat ) * (size_t)poseCount );
	b3Vec3* world = nbAlloc( sizeof( b3Vec3 ) * (size_t)poseCount );
	b3Vec3* axes = nbAlloc( sizeof( b3Vec3 ) * 2 * (size_t)poseCount );
	for ( int j = 0; j < poseCount; ++j )
	{
		roots[j] = b3NormalizeQuat( rotations[(size_t)j * nb_humanoidBoneCount] );
	}
	for ( int side = 0; side < 2; ++side )
	{
		nbLegsOutAxes( body->axis, roots, feet, poseCount, side, world, axes );
	}

	// need: what each leg needs in each pose; turns: the turn it gets; reach: the need of a swinging leg widened; curve
	// and shelf: the turns of one swing; seen: the turns of the stances as the swinging legs first passed them
	size_t floats = sizeof( float ) * 2 * (size_t)poseCount;
	float* need = nbAlloc( floats );
	float* turns = nbAlloc( floats );
	float* reach = nbAlloc( floats );
	float* curve = nbAlloc( sizeof( float ) * (size_t)poseCount );
	float* shelf = nbAlloc( sizeof( float ) * (size_t)poseCount );
	float* seen = nbAlloc( floats );
	memset( need, 0, floats );
	memset( turns, 0, floats );
	memset( reach, 0, floats );
	const float none[2] = { 0.0f, 0.0f };

	// Where both feet stand or neither, both legs alike
	for ( int j = 0; j < poseCount; ++j )
	{
		const b3Quat* pose = rotations + (size_t)j * nb_humanoidBoneCount;
		if ( nbLegsOutStands( feet, j, 0 ) != nbLegsOutStands( feet, j, 1 ) || nbLegsOutDepth( body, pose ) <= body->tolerance )
		{
			continue;
		}
		float angle = nbLegsOutLeast( body, pose, none, 3, axes + 2 * j );
		need[2 * j] = angle;
		need[2 * j + 1] = angle;
	}

	// A standing leg keeps the most any pose of its stance needs
	for ( int side = 0; side < 2; ++side )
	{
		for ( int j = 0; j < poseCount; )
		{
			if ( nbLegsOutStands( feet, j, side ) == false )
			{
				++j;
				continue;
			}
			int end = j;
			float most = 0.0f;
			while ( end < poseCount && nbLegsOutStands( feet, end, side ) )
			{
				most = b3MaxFloat( most, need[2 * end + side] );
				++end;
			}
			for ( int i = j; i < end; ++i )
			{
				turns[2 * i + side] = most;
			}
			j = end;
		}
	}

	// On one foot, the swinging leg passes the standing one as it stands turned
	memcpy( seen, turns, floats );
	nbLegsOutSwingNeed( body, rotations, feet, poseCount, turns, NULL, axes, need );

	// What a swinging leg needs, widened by NB_LEGS_OUT_REACH poses within its swing; a stance keeps at least what the
	// swings next to it need where they meet it, so that the swinging leg comes down where it stands and lifts off where
	// it stood
	for ( int side = 0; side < 2; ++side )
	{
		nbLegsOutWiden( feet, poseCount, side, need, reach );
		for ( int j = 0; j < poseCount; )
		{
			if ( nbLegsOutStands( feet, j, side ) == false )
			{
				++j;
				continue;
			}
			int end = j;
			while ( end < poseCount && nbLegsOutStands( feet, end, side ) )
			{
				++end;
			}
			float most = turns[2 * j + side];
			if ( j > 0 )
			{
				most = b3MaxFloat( most, reach[2 * ( j - 1 ) + side] );
			}
			if ( end < poseCount )
			{
				most = b3MaxFloat( most, reach[2 * end + side] );
			}
			for ( int i = j; i < end; ++i )
			{
				turns[2 * i + side] = most;
			}
			j = end;
		}
	}

	// Where a hip lies at its limits in a pose of a stance, the stance turns no farther than that pose lets it, so that
	// the foot stays where it stands: the least over the stance of the most each pose can take
	for ( int side = 0; side < 2; ++side )
	{
		for ( int j = 0; j < poseCount; )
		{
			if ( nbLegsOutStands( feet, j, side ) == false )
			{
				++j;
				continue;
			}
			int end = j;
			float turn = turns[2 * j + side];
			while ( end < poseCount && nbLegsOutStands( feet, end, side ) )
			{
				++end;
			}
			for ( int i = j; i < end && turn > 0.0f; ++i )
			{
				const b3Quat* stood = rotations + (size_t)i * nb_humanoidBoneCount;
				turn = b3MinFloat( turn, nbLegsOutHipMost( body, stood, side, turn, axes + 2 * i ) );
			}
			if ( turn < turns[2 * j + side] )
			{
				for ( int i = j; i < end; ++i )
				{
					turns[2 * i + side] = turn;
				}
				result.legsHeld += end - j;
			}
			j = end;
		}
	}

	// A swinging leg on one foot passes the standing one as that stands after the hold: what it needs again where the
	// stance turns otherwise than it first passed it, raised to the swings next to it or lowered by the hold, the more
	// of before and now, and widened again. Until 19 December 2026 only the need with the stance before the hold
	// counted, and the swinging leg stayed in the standing one in 53 poses of the banks of 100STYLE where it could get
	// out within its limits, see "Durchsicht vom 19. Dezember 2026" in docs/Roadmap.md; until 22 December 2026 not where
	// the stance was raised, and the legs lay 9.4 mm deep in pose 36 of Neutral_ID, see "Durchsicht vom 22. Dezember
	// 2026" there
	nbLegsOutSwingNeed( body, rotations, feet, poseCount, turns, seen, axes, need );
	for ( int side = 0; side < 2; ++side )
	{
		nbLegsOutWiden( feet, poseCount, side, need, reach );
	}

	// A swing goes from the turn of the stance before to that of the stance after evenly over all its poses, and turns
	// farther where a pose needs more: no pose less than it needs, and from each pose that needs a turn down by
	// NB_LEGS_OUT_SLOPE a pose, faster only where it must reach the turn of the stance next to it. Where it can, it keeps
	// its widened need, coming down from it by NB_LEGS_OUT_SLOPE a pose too, and rises from a stance no faster. At the
	// ends of a motion a swing keeps the turn of its one stance. Until 18 December 2026 the widened need was smoothed
	// with 6 passes of 1 2 1 instead: that took the full turn up to the stance, and where a hip held the stance lower,
	// the turn changed by up to 4.6 degrees from one pose to the next
	for ( int side = 0; side < 2; ++side )
	{
		for ( int j = 0; j < poseCount; )
		{
			if ( nbLegsOutStands( feet, j, side ) )
			{
				++j;
				continue;
			}
			int end = j;
			while ( end < poseCount && nbLegsOutStands( feet, end, side ) == false )
			{
				++end;
			}
			int count = end - j;
			bool pinnedBefore = j > 0, pinnedAfter = end < poseCount;
			float before = pinnedBefore ? turns[2 * ( j - 1 ) + side] : pinnedAfter ? turns[2 * end + side] : 0.0f;
			float after = pinnedAfter ? turns[2 * end + side] : before;
			for ( int i = 0; i < count; ++i )
			{
				curve[i] = before + ( after - before ) * (float)( i + 1 ) / (float)( count + 1 );
			}
			for ( int q = 0; q < count; ++q )
			{
				float n = need[2 * ( j + q ) + side];
				if ( n <= 0.0f )
				{
					continue;
				}
				float down0 = pinnedBefore ? b3MaxFloat( NB_LEGS_OUT_SLOPE, ( n - before ) / (float)( q + 1 ) ) : NB_LEGS_OUT_SLOPE;
				float down1 = pinnedAfter ? b3MaxFloat( NB_LEGS_OUT_SLOPE, ( n - after ) / (float)( count - q ) ) : NB_LEGS_OUT_SLOPE;
				for ( int i = q; i >= 0 && n - down0 * (float)( q - i ) > 0.0f; --i )
				{
					curve[i] = b3MaxFloat( curve[i], n - down0 * (float)( q - i ) );
				}
				for ( int i = q + 1; i < count && n - down1 * (float)( i - q ) > 0.0f; ++i )
				{
					curve[i] = b3MaxFloat( curve[i], n - down1 * (float)( i - q ) );
				}
			}
			for ( int i = 0; i < count; ++i )
			{
				shelf[i] = reach[2 * ( j + i ) + side];
			}
			for ( int i = 1; i < count; ++i )
			{
				shelf[i] = b3MaxFloat( shelf[i], shelf[i - 1] - NB_LEGS_OUT_SLOPE );
			}
			for ( int i = count - 2; i >= 0; --i )
			{
				shelf[i] = b3MaxFloat( shelf[i], shelf[i + 1] - NB_LEGS_OUT_SLOPE );
			}
			for ( int i = 0; i < count; ++i )
			{
				float kept = shelf[i];
				kept = pinnedBefore ? b3MinFloat( kept, before + NB_LEGS_OUT_SLOPE * (float)( i + 1 ) ) : kept;
				kept = pinnedAfter ? b3MinFloat( kept, after + NB_LEGS_OUT_SLOPE * (float)( count - i ) ) : kept;
				curve[i] = b3MaxFloat( curve[i], kept );
			}
			for ( int i = 0; i < count; ++i )
			{
				turns[2 * ( j + i ) + side] = curve[i];
			}
			j = end;
		}
	}

	for ( int j = 0; j < poseCount; ++j )
	{
		b3Quat* pose = rotations + (size_t)j * nb_humanoidBoneCount;
		float angles[2];
		for ( int side = 0; side < 2; ++side )
		{
			angles[side] = turns[2 * j + side] < NB_LEGS_OUT_LEAST ? 0.0f : turns[2 * j + side];
		}
		if ( angles[0] == 0.0f && angles[1] == 0.0f )
		{
			result.legsStillIn += nbLegsOutDepth( body, pose ) > body->tolerance + 0.001f ? 1 : 0;
			continue;
		}
		b3Quat turned[nb_humanoidBoneCount];
		nbLegsOutApply( body, pose, angles, axes + 2 * j, turned );
		// Where the turn of a swing takes a hip farther past its limits than the pose, the most of it the leg can take
		// within them
		for ( int side = 0; side < 2; ++side )
		{
			if ( angles[side] == 0.0f || nbLegsOutWithin( body, pose, turned, 1 << side ) )
			{
				continue;
			}
			angles[side] = nbLegsOutHipMost( body, pose, side, angles[side], axes + 2 * j );
			result.legsHeld += 1;
			nbLegsOutApply( body, pose, angles, axes + 2 * j, turned );
		}
		for ( int side = 0; side < 2; ++side )
		{
			if ( angles[side] > 0.0f )
			{
				int thigh = nbLegFirst( side );
				pose[thigh] = turned[thigh];
				pose[thigh + 2] = turned[thigh + 2];
				result.legsTurned += 1;
				result.mostTurn = b3MaxFloat( result.mostTurn, angles[side] );
				result.sumTurn += angles[side];
			}
		}
		result.legsStillIn += nbLegsOutDepth( body, pose ) > body->tolerance + 0.001f ? 1 : 0;
	}

	for ( int i = 0; i < nb_humanoidBoneCount; ++i )
	{
		if ( body->hulls[i] != NULL )
		{
			b3DestroyHull( body->hulls[i] );
		}
	}
	nbFree( seen, floats );
	nbFree( shelf, sizeof( float ) * (size_t)poseCount );
	nbFree( curve, sizeof( float ) * (size_t)poseCount );
	nbFree( axes, sizeof( b3Vec3 ) * 2 * (size_t)poseCount );
	nbFree( world, sizeof( b3Vec3 ) * (size_t)poseCount );
	nbFree( roots, sizeof( b3Quat ) * (size_t)poseCount );
	nbFree( reach, floats );
	nbFree( turns, floats );
	nbFree( need, floats );
	nbFree( body, sizeof( nbLegsOutBody ) );
	return result;
}

// A leg bent by this sine of the angle of its knee or less turns back by up to NB_UNTWIST_MOST, see nbHumanoidLegsUntwist
#define NB_UNTWIST_STRAIGHT 0.09f
// and bent by this sine or more, 45 degrees, not at all: as tools/mannequin/make_clip.py takes the plane of a knee from
// its foot, STRAIGHT[0] and FOOT_BENT there
#define NB_UNTWIST_BENT 0.707f
// The most a leg turns back, 60 degrees
#define NB_UNTWIST_MOST ( B3_PI / 3.0f )
// How much farther past their limits than in the pose a turn may leave the foot and the swing of the thigh, in radians:
// what rounding adds
#define NB_UNTWIST_SLACK 1.0e-5f

// A leg of a pose: its thigh, shin and foot in the frame of the pelvis, the line from the hip to the ankle, and how far
// the swing of the thigh and the foot lie past their limits
typedef struct nbUntwistLeg
{
	b3Quat thigh;
	b3Quat shin;
	b3Quat foot;
	b3Vec3 axis;
	float swing;
	float footPast;
} nbUntwistLeg;

// The leg of the pose turned about the line from its hip to its ankle by angle into pose, the foot kept where it is in
// the frame of the pelvis
static void nbUntwistApply( const nbBoneDef* defs, const nbUntwistLeg* leg, int thigh, float angle, b3Quat* pose )
{
	b3Quat q = b3MakeQuatFromAxisAngle( leg->axis, angle );
	b3Quat shin = b3MulQuat( q, leg->shin );
	pose[thigh] = b3NormalizeQuat( b3InvMulQuat( defs[thigh].restTransform.q, b3MulQuat( q, leg->thigh ) ) );
	pose[thigh + 2] = b3NormalizeQuat( b3InvMulQuat( defs[thigh + 2].restTransform.q, b3InvMulQuat( shin, leg->foot ) ) );
}

// How far the thigh twists past its limits with the leg turned by angle, and whether the turn leaves the foot and the
// swing of the thigh no farther past their limits than in the pose
static float nbUntwistTwist( const nbBoneDef* defs, const nbUntwistLeg* leg, int thigh, float angle, const b3Quat* pose,
							 bool* keeps )
{
	b3Quat turned[nb_humanoidBoneCount];
	memcpy( turned, pose, sizeof( turned ) );
	nbUntwistApply( defs, leg, thigh, angle, turned );
	nbJointCheck hip = nbCheckPoseJoint( defs, thigh, turned );
	nbJointCheck ankle = nbCheckPoseJoint( defs, thigh + 2, turned );
	float footPast = b3MaxFloat( b3MaxFloat( ankle.twist, ankle.swing ), 0.0f );
	*keeps = footPast <= leg->footPast + NB_UNTWIST_SLACK && b3MaxFloat( hip.swing, 0.0f ) <= leg->swing + NB_UNTWIST_SLACK;
	return hip.twist;
}

nbLegsUntwistResult nbHumanoidLegsUntwist( const nbRigDef* rig, b3Quat* rotations, int poseCount )
{
	nbLegsUntwistResult result = { 0, 0.0f, 0.0f, 0 };
	if ( rig == NULL || rig->bones == NULL || rig->boneCount != nb_humanoidBoneCount || rotations == NULL || poseCount <= 0 )
	{
		return result;
	}
	const nbBoneDef* defs = rig->bones;
	const float step = B3_PI / 180.0f;
	for ( int j = 0; j < poseCount; ++j )
	{
		b3Quat* pose = rotations + (size_t)j * nb_humanoidBoneCount;
		for ( int side = 0; side < 2; ++side )
		{
			int thigh = nbLegFirst( side );
			int shin = thigh + 1;
			int foot = thigh + 2;
			nbJointCheck hip = nbCheckPoseJoint( defs, thigh, pose );
			if ( hip.twist <= 0.0f )
			{
				continue;
			}

			// As far as the plane of the knee came from the foot, by the sine of its bend; bent 45 degrees or more not at all
			float bend = -nbHingeAngle( nbCheckJointOf( defs + shin, pose[shin] ) );
			float sine = bend >= 0.25f * B3_PI ? 1.0f : b3ComputeCosSin( b3MaxFloat( bend, 0.0f ) ).sine;
			float share = b3ClampFloat( ( sine - NB_UNTWIST_STRAIGHT ) / ( NB_UNTWIST_BENT - NB_UNTWIST_STRAIGHT ), 0.0f, 1.0f );
			float most = NB_UNTWIST_MOST * ( 1.0f - share * share * ( 3.0f - 2.0f * share ) );
			if ( most <= 0.0f )
			{
				result.legsHeld += 1;
				continue;
			}

			nbUntwistLeg leg;
			leg.thigh = b3MulQuat( defs[thigh].restTransform.q, pose[thigh] );
			leg.shin = b3MulQuat( leg.thigh, b3MulQuat( defs[shin].restTransform.q, pose[shin] ) );
			leg.foot = b3MulQuat( leg.shin, b3MulQuat( defs[foot].restTransform.q, pose[foot] ) );
			b3Vec3 knee = b3Add( defs[thigh].restTransform.p, b3RotateVector( leg.thigh, defs[shin].restTransform.p ) );
			b3Vec3 ankle = b3Add( knee, b3RotateVector( leg.shin, defs[foot].restTransform.p ) );
			leg.axis = b3Normalize( b3Sub( ankle, defs[thigh].restTransform.p ) );
			leg.swing = b3MaxFloat( hip.swing, 0.0f );
			nbJointCheck ankleCheck = nbCheckPoseJoint( defs, foot, pose );
			leg.footPast = b3MaxFloat( b3MaxFloat( ankleCheck.twist, ankleCheck.swing ), 0.0f );

			// The way that lowers the twist, by a hundredth of a degree, then in steps of a degree up to where the thigh
			// comes within, the foot or the swing of the thigh would go farther past, the twist no longer goes down, or
			// the most for the bend; then between the last two steps the smallest turn that brings the thigh within or the
			// largest that keeps the rest, so the turn changes smoothly from pose to pose
			bool keeps;
			float way = nbUntwistTwist( defs, &leg, thigh, 0.01f * step, pose, &keeps ) < hip.twist ? 1.0f : -1.0f;
			float low = 0.0f, high = 0.0f, lowTwist = hip.twist;
			int ends = 0;
			for ( int a = 1; ends == 0; ++a )
			{
				float angle = way * b3MinFloat( (float)a * step, most );
				float twist = nbUntwistTwist( defs, &leg, thigh, angle, pose, &keeps );
				if ( keeps == false )
				{
					ends = 2;
					high = angle;
				}
				else if ( twist <= 0.0f )
				{
					ends = 1;
					high = angle;
				}
				else if ( twist >= lowTwist )
				{
					ends = 3;
				}
				else
				{
					low = angle;
					lowTwist = twist;
					ends = (float)a * step >= most ? 3 : 0;
				}
			}
			float turn = low;
			if ( ends != 3 )
			{
				for ( int i = 0; i < 24; ++i )
				{
					float middle = 0.5f * ( low + high );
					float twist = nbUntwistTwist( defs, &leg, thigh, middle, pose, &keeps );
					if ( ends == 1 ? twist <= 0.0f : keeps == false )
					{
						high = middle;
					}
					else
					{
						low = middle;
					}
				}
				turn = ends == 1 ? high : low;
			}
			result.legsHeld += ends != 1 ? 1 : 0;
			// Near half a turn the twist goes over from one limit to the other and may grow within a step, also where
			// the whole step lowers it: no turn that leaves the thigh farther past than the pose. Until 22 December
			// 2026 the way came from a whole degree, and a thigh twisted 139 degrees past its limit, whose twist went
			// over at 0.75 degrees, ended 0.06 degrees farther past instead of turning the other way, see "Durchsicht
			// vom 22. Dezember 2026" in docs/Roadmap.md
			if ( turn == 0.0f || nbUntwistTwist( defs, &leg, thigh, turn, pose, &keeps ) > hip.twist )
			{
				continue;
			}
			nbUntwistApply( defs, &leg, thigh, turn, pose );
			result.legsTurned += 1;
			result.mostTurn = b3MaxFloat( result.mostTurn, b3AbsFloat( turn ) );
			result.sumTurn += b3AbsFloat( turn );
		}
	}
	return result;
}

// A foot that the search of nbHumanoidFeetWithin left a rounding past a limit comes within in this many steps of a
// thousandth of its share at most
#define NB_WITHIN_TRIES 8

// A rotation about the axis of q by a share of it, none of it at 0 and all of it at 1: the unit quaternion on the line
// between the two, which needs no sine. Its angle grows with the share, and a search needs no more.
b3Quat nbWithinShare( b3Quat q, float share )
{
	return b3NormalizeQuat( ( b3Quat ){ { share * q.v.x, share * q.v.y, share * q.v.z }, 1.0f - share + share * q.s } );
}

// The rotation of a bone against its rest pose whose joint has a share of a twist and a share of a swing about its
// limit center, shares[0] and shares[1], as nbCheckJointOf and nbCheckJointRotation take the two apart
static b3Quat nbWithinRotation( const nbBoneDef* def, const nbCheckBone* bone, b3Quat swing, b3Quat twist, const float* shares )
{
	swing = nbWithinShare( swing, shares[1] );
	twist = nbWithinShare( twist, shares[0] );
	b3Quat q = bone->swingAfterTwist ? b3MulQuat( twist, swing ) : b3MulQuat( swing, twist );
	if ( bone->hasLimitCenter )
	{
		q = b3MulQuat( bone->limitCenter, q );
	}
	return b3NormalizeQuat( b3MulQuat( b3MulQuat( def->jointFrame, q ), b3Conjugate( def->jointFrame ) ) );
}

// The rotation of a bone turned back to the limits of its ball joint as they stand in bone: the twist to its range and
// the swing about its limit center to the edge of its limits, each about its own axis, so that the check finds both
// within afterwards. False, and turned the rotation as it is, where it lies within them already and where the swing is
// half a turn, whose axis cannot be told.
static bool nbWithinJoint( const nbBoneDef* def, const nbCheckBone* bone, b3Quat rotation, b3Quat* turned )
{
	*turned = rotation;
	b3Quat q = nbCheckJointOf( def, rotation );
	nbJointCheck check = nbCheckJointRotation( bone, q );
	if ( check.swing <= 0.0f && check.twist <= 0.0f )
	{
		return false;
	}

	// The twist about z and the swing of the joint about its limit center, as the check takes them apart
	if ( bone->hasLimitCenter )
	{
		q = b3NormalizeQuat( b3InvMulQuat( bone->limitCenter, q ) );
	}
	q = q.s < 0.0f ? b3NegateQuat( q ) : q;
	float w = sqrtf( q.v.z * q.v.z + q.s * q.s );
	if ( w < FLT_EPSILON )
	{
		return false;
	}
	b3Quat twist = { { 0.0f, 0.0f, q.v.z / w }, q.s / w };
	b3Quat swing = bone->swingAfterTwist ? b3MulQuat( b3Conjugate( twist ), q ) : b3MulQuat( q, b3Conjugate( twist ) );

	// Of the twist and then of the swing the largest share that the check finds within, each between none of it and
	// all: the check measures them apart, so one does not move the other past its limits, but for rounding
	float shares[2] = { 1.0f, 1.0f };
	for ( int part = 0; part < 2; ++part )
	{
		if ( ( part == 0 ? check.twist : check.swing ) <= 0.0f )
		{
			continue;
		}
		float low = 0.0f, high = 1.0f;
		for ( int i = 0; i < 24; ++i )
		{
			shares[part] = 0.5f * ( low + high );
			nbJointCheck there =
				nbCheckJointRotation( bone, nbCheckJointOf( def, nbWithinRotation( def, bone, swing, twist, shares ) ) );
			if ( ( part == 0 ? there.twist : there.swing ) > 0.0f )
			{
				high = shares[part];
			}
			else
			{
				low = shares[part];
			}
		}
		shares[part] = low;
	}
	for ( int i = 0; i < NB_WITHIN_TRIES; ++i )
	{
		*turned = nbWithinRotation( def, bone, swing, twist, shares );
		nbJointCheck there = nbCheckJointRotation( bone, nbCheckJointOf( def, *turned ) );
		if ( there.twist <= 0.0f && there.swing <= 0.0f )
		{
			break;
		}
		shares[0] *= there.twist > 0.0f ? 0.999f : 1.0f;
		shares[1] *= there.swing > 0.0f ? 0.999f : 1.0f;
	}
	return true;
}

// How far a rotation is turned from another, in radians
static float nbWithinTurn( b3Quat from, b3Quat to )
{
	b3Quat by = b3MulQuat( b3Conjugate( from ), to );
	return 2.0f * b3Atan2( b3Length( by.v ), b3AbsFloat( by.s ) );
}

nbFeetWithinResult nbHumanoidFeetWithin( const nbRigDef* rig, b3Quat* rotations, int poseCount )
{
	nbFeetWithinResult result = { 0, 0.0f, 0.0f };
	if ( rig == NULL || rig->bones == NULL || rig->boneCount != nb_humanoidBoneCount || rotations == NULL || poseCount <= 0 )
	{
		return result;
	}
	const nbBoneDef* defs = rig->bones;
	for ( int j = 0; j < poseCount; ++j )
	{
		b3Quat* pose = rotations + (size_t)j * nb_humanoidBoneCount;
		for ( int side = 0; side < 2; ++side )
		{
			int foot = nbLegFirst( side ) + 2;
			const nbBoneDef* def = defs + foot;
			if ( def->joint != nb_ballJoint )
			{
				continue;
			}

			// The limits as they stand for the bend of the knee, see nbCheckPoseJoint
			nbCheckBone bone = nbCheckBoneOf( def );
			int shin = def->parent;
			if ( bone.followsBend && shin > 0 && defs[shin].joint == nb_hingeJoint )
			{
				bone = nbBendCheckBone( &bone, nbHingeAngle( nbCheckJointOf( defs + shin, pose[shin] ) ) );
			}
			b3Quat turned;
			if ( nbWithinJoint( def, &bone, pose[foot], &turned ) == false )
			{
				continue;
			}
			float turn = nbWithinTurn( pose[foot], turned );
			pose[foot] = turned;
			result.feetTurned += 1;
			result.mostTurn = b3MaxFloat( result.mostTurn, turn );
			result.sumTurn += turn;
		}
	}
	return result;
}

nbHandsWithinResult nbHumanoidHandsWithin( const nbRigDef* rig, b3Quat* rotations, int poseCount )
{
	nbHandsWithinResult result = { 0, 0.0f, 0.0f };
	if ( rig == NULL || rig->bones == NULL || rig->boneCount != nb_humanoidBoneCount || rotations == NULL || poseCount <= 0 )
	{
		return result;
	}
	for ( int side = 0; side < 2; ++side )
	{
		int hand = nbArmFirst( side ) + 2;
		const nbBoneDef* def = rig->bones + hand;
		if ( def->joint != nb_ballJoint )
		{
			continue;
		}
		nbCheckBone bone = nbCheckBoneOf( def );
		for ( int j = 0; j < poseCount; ++j )
		{
			b3Quat* rotation = rotations + (size_t)j * nb_humanoidBoneCount + hand;
			b3Quat turned;
			if ( nbWithinJoint( def, &bone, *rotation, &turned ) )
			{
				float turn = nbWithinTurn( *rotation, turned );
				*rotation = turned;
				result.handsTurned += 1;
				result.mostTurn = b3MaxFloat( result.mostTurn, turn );
				result.sumTurn += turn;
			}
		}
	}
	return result;
}

// The chains of nbHumanoidTrunkWithin, from the pelvis up, the last bone of each keeps its turn in the world
#define NB_TRUNK_CHAINS 2
#define NB_TRUNK_MOST 4
static const int nb_trunkChains[NB_TRUNK_CHAINS][NB_TRUNK_MOST] = {
	{ nb_humanoidBelly, nb_humanoidRibs, nb_humanoidLowerChest, nb_humanoidChest },
	{ nb_humanoidNeck, nb_humanoidHead, 0, 0 },
};
static const int nb_trunkLengths[NB_TRUNK_CHAINS] = { 4, 2 };
// Up the chain and down again this often: what a bone hands on comes to the next about another axis than its own limits
// have, so a bone within them may lie past them after it
#define NB_TRUNK_ROUNDS 4
// A chain counts as still past its limits from this on, in radians: more than rounding leaves
#define NB_TRUNK_SLACK 1.0e-3f

// How far a bone of the trunk or the neck lies past its limits, in radians, none within them
static float nbTrunkPast( const nbBoneDef* defs, const b3Quat* pose, int bone )
{
	nbJointCheck check = nbCheckPoseJoint( defs, bone, pose );
	return b3MaxFloat( b3MaxFloat( check.twist, check.swing ), 0.0f );
}

// Hand a turn a bone gives up, about its own axes, on to the next bone up its chain
static void nbTrunkHandUp( const nbBoneDef* defs, b3Quat* pose, int to, b3Quat turn )
{
	b3Quat rest = defs[to].restTransform.q;
	pose[to] = b3NormalizeQuat( b3MulQuat( b3InvMulQuat( rest, b3MulQuat( turn, rest ) ), pose[to] ) );
}

nbTrunkWithinResult nbHumanoidTrunkWithin( const nbRigDef* rig, b3Quat* rotations, int poseCount )
{
	nbTrunkWithinResult result = { 0, 0.0f, 0.0f, 0 };
	if ( rig == NULL || rig->bones == NULL || rig->boneCount != nb_humanoidBoneCount || rotations == NULL || poseCount <= 0 )
	{
		return result;
	}
	const nbBoneDef* defs = rig->bones;
	for ( int c = 0; c < NB_TRUNK_CHAINS; ++c )
	{
		const int* chain = nb_trunkChains[c];
		const int length = nb_trunkLengths[c];
		nbCheckBone bones[NB_TRUNK_MOST];
		bool balls = true;
		for ( int n = 0; n < length; ++n )
		{
			bones[n] = nbCheckBoneOf( defs + chain[n] );
			balls = balls && defs[chain[n]].joint == nb_ballJoint && ( n == 0 || defs[chain[n]].parent == chain[n - 1] );
		}
		if ( balls == false )
		{
			continue;
		}
		for ( int j = 0; j < poseCount; ++j )
		{
			b3Quat* pose = rotations + (size_t)j * nb_humanoidBoneCount;
			float past = 0.0f;
			for ( int n = 0; n < length; ++n )
			{
				past = b3MaxFloat( past, nbTrunkPast( defs, pose, chain[n] ) );
			}
			if ( past <= 0.0f )
			{
				continue;
			}
			b3Quat was[NB_TRUNK_MOST];
			for ( int n = 0; n < length; ++n )
			{
				was[n] = pose[chain[n]];
			}
			b3Quat kept;
			for ( int round = 0; round < NB_TRUNK_ROUNDS; ++round )
			{
				bool any = false;
				for ( int n = 0; n + 1 < length; ++n )
				{
					int i = chain[n];
					if ( nbWithinJoint( defs + i, bones + n, pose[i], &kept ) )
					{
						nbTrunkHandUp( defs, pose, chain[n + 1], b3InvMulQuat( kept, pose[i] ) );
						pose[i] = kept;
						any = true;
					}
				}
				for ( int n = length - 1; n > 0; --n )
				{
					int i = chain[n];
					if ( nbWithinJoint( defs + i, bones + n, pose[i], &kept ) )
					{
						// and down to the bone before it, which turns with what this one gives up
						b3Quat rest = defs[i].restTransform.q;
						b3Quat turn = b3MulQuat( pose[i], b3Conjugate( kept ) );
						b3Quat by = b3MulQuat( b3MulQuat( rest, turn ), b3Conjugate( rest ) );
						pose[chain[n - 1]] = b3NormalizeQuat( b3MulQuat( pose[chain[n - 1]], by ) );
						pose[i] = kept;
						any = true;
					}
				}
				if ( any == false )
				{
					break;
				}
			}

			// What the bones do not have room for together lies with the first now: every bone takes the same of it
			for ( int n = 0; n + 1 < length; ++n )
			{
				int i = chain[n];
				if ( nbWithinJoint( defs + i, bones + n, pose[i], &kept ) == false )
				{
					break;
				}
				b3Quat over = b3InvMulQuat( kept, pose[i] );
				over = over.s < 0.0f ? b3NegateQuat( over ) : over;
				b3Quat part = nbWithinShare( over, 1.0f / (float)( length - n ) );
				pose[i] = b3NormalizeQuat( b3MulQuat( kept, part ) );
				nbTrunkHandUp( defs, pose, chain[n + 1], b3InvMulQuat( part, over ) );
			}
			float turn = 0.0f, left = 0.0f;
			for ( int n = 0; n < length; ++n )
			{
				turn = b3MaxFloat( turn, nbWithinTurn( was[n], pose[chain[n]] ) );
				left = b3MaxFloat( left, nbTrunkPast( defs, pose, chain[n] ) );
			}
			result.chainsShared += 1;
			result.mostTurn = b3MaxFloat( result.mostTurn, turn );
			result.sumTurn += turn;
			result.chainsPast += left > NB_TRUNK_SLACK ? 1 : 0;
		}
	}
	return result;
}

// nbHumanoidHipsWithin tilts the pelvis all the way where that takes up to so many times what the thigh lies past its
// limit, not at all from the second number on, and by a share between them. A thigh stretched back comes within by 1.0
// to 1.12 times that in 999 of the 1000 poses it tilts of the 36 styles of 100STYLE and by 1.34 at most, but a thigh
// that lies past to its side, as in kneeling up in 77_17 and 140_04 of CMU, by more than three times that or not at
// all: there the pelvis tilted by 26 to 40 degrees for two to four frames, and in 140_04 the thigh still lay past
#define NB_HIPS_WORTH 1.2f
#define NB_HIPS_WASTE 1.5f

// A pose with its pelvis tilted forward by an angle about its x axis and every bone that hangs on it turned back by as
// much, so that all of them stay turned in the world as they were; returns how far the thighs marked swing past the
// limits of their hips then, the farther of them, in radians
static float nbHipsPast( const nbBoneDef* defs, const b3Quat* pose, const bool* marked, float angle, b3Quat* tilted )
{
	memcpy( tilted, pose, nb_humanoidBoneCount * sizeof( b3Quat ) );
	b3Quat back = b3MakeQuatFromAxisAngle( b3Vec3_axisX, -angle );
	for ( int i = 1; i < nb_humanoidBoneCount; ++i )
	{
		if ( defs[i].parent == nb_humanoidPelvis )
		{
			b3Quat rest = defs[i].restTransform.q;
			tilted[i] = b3NormalizeQuat( b3MulQuat( b3InvMulQuat( rest, b3MulQuat( back, rest ) ), pose[i] ) );
		}
	}
	float past = -B3_PI;
	for ( int side = 0; side < 2; ++side )
	{
		if ( marked[side] )
		{
			past = b3MaxFloat( past, nbCheckPoseJoint( defs, nbLegFirst( side ), tilted ).swing );
		}
	}
	return past;
}

nbHipsWithinResult nbHumanoidHipsWithin( const nbRigDef* rig, b3Quat* rotations, b3Transform* roots, int poseCount )
{
	nbHipsWithinResult result = { 0, 0.0f, 0.0f, 0 };
	if ( rig == NULL || rig->bones == NULL || rig->boneCount != nb_humanoidBoneCount || rotations == NULL || roots == NULL ||
		 poseCount <= 0 )
	{
		return result;
	}
	const nbBoneDef* defs = rig->bones;
	b3Vec3 hips = b3Lerp( defs[nbLegFirst( 0 )].restTransform.p, defs[nbLegFirst( 1 )].restTransform.p, 0.5f );
	for ( int j = 0; j < poseCount; ++j )
	{
		b3Quat* pose = rotations + (size_t)j * nb_humanoidBoneCount;

		// The thighs past the swing of their hips that point behind the pelvis
		bool marked[2] = { false, false };
		for ( int side = 0; side < 2; ++side )
		{
			int thigh = nbLegFirst( side );
			b3Quat q = b3MulQuat( defs[thigh].restTransform.q, pose[thigh] );
			marked[side] = defs[thigh].joint == nb_ballJoint && nbCheckPoseJoint( defs, thigh, pose ).swing > 0.0f &&
						   b3RotateVector( q, defs[thigh + 1].restTransform.p ).z < 0.0f;
		}
		if ( marked[0] == false && marked[1] == false )
		{
			continue;
		}

		// The smallest tilt that brings them within, no farther than one that is worth it
		b3Quat tilted[nb_humanoidBoneCount];
		float past = nbHipsPast( defs, pose, marked, 0.0f, tilted );
		float low = 0.0f, tilt = NB_HIPS_WASTE * past;
		if ( nbHipsPast( defs, pose, marked, tilt, tilted ) > 0.0f )
		{
			result.posesHeld += 1;
			continue;
		}
		for ( int i = 0; i < 24; ++i )
		{
			float middle = 0.5f * ( low + tilt );
			if ( nbHipsPast( defs, pose, marked, middle, tilted ) > 0.0f )
			{
				low = middle;
			}
			else
			{
				tilt = middle;
			}
		}
		if ( tilt > NB_HIPS_WORTH * past )
		{
			tilt *= ( NB_HIPS_WASTE - tilt / past ) / ( NB_HIPS_WASTE - NB_HIPS_WORTH );
			result.posesHeld += 1;
		}
		nbHipsPast( defs, pose, marked, tilt, tilted );
		memcpy( pose + 1, tilted + 1, ( nb_humanoidBoneCount - 1 ) * sizeof( b3Quat ) );
		b3Quat q = roots[j].q;
		roots[j].q = b3NormalizeQuat( b3MulQuat( q, b3MakeQuatFromAxisAngle( b3Vec3_axisX, tilt ) ) );
		roots[j].p = b3Add( roots[j].p, b3Sub( b3RotateVector( q, hips ), b3RotateVector( roots[j].q, hips ) ) );

		// As far as it turned: the sine and cosine of Box3D are close, not exact, 24.9 degrees for 24.7
		tilt = nbWithinTurn( q, roots[j].q );
		result.posesTilted += 1;
		result.mostTilt = b3MaxFloat( result.mostTilt, tilt );
		result.sumTilt += tilt;
	}
	return result;
}

// How much farther past its limits than in the pose nbHumanoidElbowsWithin may leave a shoulder, in radians: what
// rounding adds
#define NB_ELBOW_SLACK 1.0e-5f
// An elbow that the turn to its limit left past it is turned this much farther, in radians, at most this many times:
// the sine and cosine of Box3D are close, not exact, and the check is what counts
#define NB_ELBOW_STEP 0.005f
#define NB_ELBOW_TRIES 8
// A wrist counts as off the line it lay on where its direction from the shoulder differs by more than this, the sine
// of the angle between them, 0.06 degrees
#define NB_ELBOW_OFF 1.0e-3f

// How far a forearm turned back by angle about its hinge lies past its limit to stretch, back 1, or to bend, back -1, in
// radians, and the rotation in turned
static float nbElbowPast( const nbBoneDef* def, const nbCheckBone* bone, b3Quat rotation, float back, float angle,
						  b3Quat* turned )
{
	b3Quat by = b3MulQuat( b3MulQuat( def->jointFrame, b3MakeQuatFromAxisAngle( b3Vec3_axisZ, back * angle ) ),
						   b3Conjugate( def->jointFrame ) );
	*turned = b3NormalizeQuat( b3MulQuat( rotation, by ) );
	float bend = nbHingeAngle( nbCheckJointOf( def, *turned ) );
	return back > 0.0f ? bone->lowerAngle - bend : bend - bone->upperAngle;
}

// Where the wrist lies from the shoulder in the frame of the upper arm, for a rotation of the forearm
static b3Vec3 nbElbowWrist( const nbBoneDef* defs, int forearm, b3Quat rotation )
{
	b3Quat q = b3MulQuat( defs[forearm].restTransform.q, rotation );
	return b3Add( defs[forearm].restTransform.p, b3RotateVector( q, defs[forearm + 1].restTransform.p ) );
}

// How far the shoulder of a pose lies past its limits with its upper arm turned by a share of arc in its own frame, and
// the rotation of the upper arm in turned
static float nbElbowShoulder( const nbBoneDef* defs, int upper, const b3Quat* pose, b3Quat arc, float share, b3Quat* turned )
{
	b3Quat rotations[nb_humanoidBoneCount];
	memcpy( rotations, pose, sizeof( rotations ) );
	rotations[upper] = b3NormalizeQuat( b3MulQuat( pose[upper], nbWithinShare( arc, share ) ) );
	*turned = rotations[upper];
	nbJointCheck check = nbCheckPoseJoint( defs, upper, rotations );
	return b3MaxFloat( check.twist, check.swing );
}

nbElbowsWithinResult nbHumanoidElbowsWithin( const nbRigDef* rig, b3Quat* rotations, int poseCount )
{
	nbElbowsWithinResult result = { 0, 0.0f, 0.0f, 0 };
	if ( rig == NULL || rig->bones == NULL || rig->boneCount != nb_humanoidBoneCount || rotations == NULL || poseCount <= 0 )
	{
		return result;
	}
	const nbBoneDef* defs = rig->bones;
	for ( int j = 0; j < poseCount; ++j )
	{
		b3Quat* pose = rotations + (size_t)j * nb_humanoidBoneCount;
		for ( int side = 0; side < 2; ++side )
		{
			int upper = nbArmFirst( side );
			int forearm = upper + 1;
			const nbBoneDef* def = defs + forearm;
			if ( def->joint != nb_hingeJoint )
			{
				continue;
			}
			nbCheckBone bone = nbCheckBoneOf( def );
			b3Quat elbow = pose[forearm];
			float back = 1.0f;
			float past = nbElbowPast( def, &bone, pose[forearm], back, 0.0f, &elbow );
			if ( past <= 0.0f )
			{
				back = -1.0f;
				past = nbElbowPast( def, &bone, pose[forearm], back, 0.0f, &elbow );
			}
			if ( past <= 0.0f )
			{
				continue;
			}

			// The smallest turn about the hinge that the check finds within: by what the elbow lies past, a little farther
			// where that left it past, and then between a turn that leaves it past and one that does not
			float low = 0.0f, high = past;
			for ( int i = 0; i < NB_ELBOW_TRIES && nbElbowPast( def, &bone, pose[forearm], back, high, &elbow ) > 0.0f; ++i )
			{
				low = high;
				high += NB_ELBOW_STEP;
			}
			for ( int i = 0; i < 24; ++i )
			{
				float middle = 0.5f * ( low + high );
				if ( nbElbowPast( def, &bone, pose[forearm], back, middle, &elbow ) > 0.0f )
				{
					low = middle;
				}
				else
				{
					high = middle;
				}
			}
			nbElbowPast( def, &bone, pose[forearm], back, high, &elbow );

			// The shortest turn of the upper arm that puts the wrist back on its line from the shoulder, in the frame of
			// the upper arm, and of it the largest share that leaves the shoulder no farther past its limits
			b3Vec3 was = nbElbowWrist( defs, forearm, pose[forearm] );
			b3Vec3 now = nbElbowWrist( defs, forearm, elbow );
			b3Quat shoulder = pose[upper];
			bool held = false;
			if ( b3LengthSquared( was ) > 1.0e-8f && b3LengthSquared( now ) > 1.0e-8f )
			{
				b3Quat arc = b3ComputeQuatBetweenUnitVectors( b3Normalize( now ), b3Normalize( was ) );
				nbJointCheck before = nbCheckPoseJoint( defs, upper, pose );
				float most = b3MaxFloat( b3MaxFloat( before.twist, before.swing ), 0.0f ) + NB_ELBOW_SLACK;
				if ( nbElbowShoulder( defs, upper, pose, arc, 1.0f, &shoulder ) > most )
				{
					float least = 0.0f, all = 1.0f;
					for ( int i = 0; i < 24; ++i )
					{
						float middle = 0.5f * ( least + all );
						if ( nbElbowShoulder( defs, upper, pose, arc, middle, &shoulder ) > most )
						{
							all = middle;
						}
						else
						{
							least = middle;
						}
					}
					shoulder = pose[upper];
					if ( least > 0.0f )
					{
						nbElbowShoulder( defs, upper, pose, arc, least, &shoulder );
					}
					b3Quat part = b3MulQuat( b3Conjugate( pose[upper] ), shoulder );
					b3Vec3 off = b3Cross( b3RotateVector( part, b3Normalize( now ) ), b3Normalize( was ) );
					held = b3LengthSquared( off ) > NB_ELBOW_OFF * NB_ELBOW_OFF;
				}
			}
			b3Quat by = b3MulQuat( b3Conjugate( pose[forearm] ), elbow );
			float turn = 2.0f * b3Atan2( b3Length( by.v ), b3AbsFloat( by.s ) );
			pose[upper] = shoulder;
			pose[forearm] = elbow;
			result.elbowsTurned += 1;
			result.mostTurn = b3MaxFloat( result.mostTurn, turn );
			result.sumTurn += turn;
			result.armsHeld += held ? 1 : 0;
		}
	}
	return result;
}

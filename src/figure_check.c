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
			nbJointCheck joint = nbCheckJointRotation( bones + i, joints[i] );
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

nbJointCheck nbCheckJoint( const nbBoneDef* def, b3Quat rotation )
{
	if ( def == NULL )
	{
		return (nbJointCheck){ 0.0f, nb_limitNone, 0.0f, nb_limitNone };
	}

	nbCheckBone bone = nbCheckBoneOf( def );
	return nbCheckJointRotation( &bone, nbCheckJointOf( def, rotation ) );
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
		if ( bone->joint == nb_hingeJoint )
		{
			check->lowerAngle = b3RevoluteJoint_GetLowerLimit( bone->jointId );
			check->upperAngle = b3RevoluteJoint_GetUpperLimit( bone->jointId );
			continue;
		}
		check->lowerAngle = b3SphericalJoint_GetLowerTwistLimit( bone->jointId );
		check->upperAngle = b3SphericalJoint_GetUpperTwistLimit( bone->jointId );
		check->coneAngle = b3SphericalJoint_GetConeLimit( bone->jointId );
#if NB_CHECK_LIMIT_CENTER
		check->limitCenter = b3SphericalJoint_GetLimitCenter( bone->jointId );
		check->hasLimitCenter =
			check->limitCenter.v.x != 0.0f || check->limitCenter.v.y != 0.0f || check->limitCenter.v.z != 0.0f;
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
		}
#endif
	}

	nbPoseCheck check = nbCheckBones( bones, count, joints, transforms, rest, past, capacity );
	nbFree( transforms, sizeof( b3Transform ) * (size_t)( 2 * count ) );
	nbFree( joints, sizeof( b3Quat ) * (size_t)count );
	nbFree( bones, sizeof( nbCheckBone ) * (size_t)count );
	return check;
}

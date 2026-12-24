// SPDX-FileCopyrightText: 2025 Erin Catto
// SPDX-License-Identifier: MIT

#include "body.h"
#include "core.h"
#include "joint.h"
#include "math_internal.h"
#include "physics_world.h"
#include "solver.h"
#include "solver_set.h"
#include "recording.h"

// needed for dll export
#include "box3d/box3d.h"

void b3SphericalJoint_EnableConeLimit( b3JointId jointId, bool enableLimit )
{
	b3World* world = b3GetWorld( jointId.world0 );
	B3_REC( world, SphericalJointEnableConeLimit, jointId, enableLimit );
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	if ( enableLimit != base->sphericalJoint.enableConeLimit )
	{
		base->sphericalJoint.swingImpulse = 0.0f;
	}
	base->sphericalJoint.enableConeLimit = enableLimit;
}

bool b3SphericalJoint_IsConeLimitEnabled( b3JointId jointId )
{
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	return base->sphericalJoint.enableConeLimit;
}

float b3SphericalJoint_GetConeLimit( b3JointId jointId )
{
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	return base->sphericalJoint.coneAngle;
}

void b3SphericalJoint_SetConeLimit( b3JointId jointId, float angleRadians )
{
	B3_ASSERT( b3IsValidFloat( angleRadians ) && 0 <= angleRadians && angleRadians <= 0.5f * B3_PI );
	b3World* world = b3GetWorld( jointId.world0 );
	B3_REC( world, SphericalJointSetConeLimit, jointId, angleRadians );
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	base->sphericalJoint.coneAngle = angleRadians;
}

float b3SphericalJoint_GetConeAngle( b3JointId jointId )
{
	b3World* world = b3GetWorld( jointId.world0 );
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	b3WorldTransform transformA = b3GetBodyTransform( world, base->bodyIdA );
	b3WorldTransform transformB = b3GetBodyTransform( world, base->bodyIdB );

	b3Quat quatA = b3MulQuat( transformA.q, base->localFrameA.q );
	b3Quat quatB = b3MulQuat( transformB.q, base->localFrameB.q );

	// Added for Nebenan: from the center of the limits, see b3SphericalJointDef::limitCenter, as the twist
	b3Quat relQ = b3GetSphericalLimitRotation( &base->sphericalJoint, b3InvMulQuat( quatA, quatB ) );

	if ( relQ.s < 0.0f )
	{
		// this keeps the swing angle in the range [0, pi]
		relQ = b3NegateQuat( relQ );
	}

	return b3GetSwingAngle( relQ );
}

// Added for Nebenan: the cone limit with its own angle in each direction, see b3SphericalJointDef::enableSwingLimit

bool b3SphericalJoint_IsSwingLimitEnabled( b3JointId jointId )
{
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	return base->sphericalJoint.enableSwingLimit;
}

void b3SphericalJoint_GetSwingLimits( b3JointId jointId, float* lowerX, float* upperX, float* lowerY, float* upperY )
{
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	const float* angles = base->sphericalJoint.swingAngles;
	*lowerX = angles[0];
	*upperX = angles[1];
	*lowerY = angles[2];
	*upperY = angles[3];
}

void b3SetSphericalSwingLimits( b3SphericalJoint* joint, float lowerX, float upperX, float lowerY, float upperY )
{
	const float most = 0.95f * B3_PI;
	const float least = 0.01f;
	float* angles = joint->swingAngles;
	float* tans = joint->swingTans;
	angles[0] = b3ClampFloat( b3MinFloat( lowerX, upperX ), -most, -least );
	angles[1] = b3ClampFloat( b3MaxFloat( lowerX, upperX ), least, most );
	angles[2] = b3ClampFloat( b3MinFloat( lowerY, upperY ), -most, -least );
	angles[3] = b3ClampFloat( b3MaxFloat( lowerY, upperY ), least, most );
	tans[0] = b3TanQuarter( angles[1] );
	tans[1] = b3TanQuarter( -angles[0] );
	tans[2] = b3TanQuarter( angles[3] );
	tans[3] = b3TanQuarter( -angles[2] );
}

void b3SphericalJoint_SetSwingLimits( b3JointId jointId, float lowerX, float upperX, float lowerY, float upperY )
{
	B3_ASSERT( b3IsValidFloat( lowerX ) && b3IsValidFloat( upperX ) && b3IsValidFloat( lowerY ) && b3IsValidFloat( upperY ) );
	b3World* world = b3GetWorld( jointId.world0 );
	B3_REC( world, SphericalJointSetSwingLimits, jointId, lowerX, upperX, lowerY, upperY );
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	b3SetSphericalSwingLimits( &base->sphericalJoint, lowerX, upperX, lowerY, upperY );
}

float b3TanQuarter( float radians )
{
	b3CosSin cs = b3ComputeCosSin( 0.25f * radians );
	return cs.sine / cs.cosine;
}

// The swing of a relative rotation, which is a swing times a twist about z, keeps the length of (z, s) of it as its
// scalar part and its x and y parts turned back by the twist. Divided by one plus that scalar they are t, the tangent of
// a quarter of the swing angle along the swing axis a, which grows smoothly up to a swing of pi. In each quadrant of t
// the cone is a quarter of an ellipse through the limits on the axes, and the swing lies on the edge when the scale
// (tx / limitX, ty / limitY) has length 1.
//
// The limit pushes about the axis along which the scale grows the fastest. A turn of frame B about a in frame A swings
// it farther, t grows by (1 + |t|^2) / 4 along a. A turn about p = z x a or about z moves the bone around the cone axis,
// t turns toward p by |t| cot(swing) for p and by |t| for z: past a swing of pi / 2 a turn about p moves it the other
// way round. The gradient of the scale in t, taken back through these, is that axis, and the scale less 1 over its
// length is how far the swing lies from the edge, in radians. The sign of the rotation does not matter.
float b3GetSwingLimitSeparation( b3Quat relQ, const float limits[4], b3Vec3* normal )
{
	if ( normal != NULL )
	{
		*normal = b3Vec3_zero;
	}

	float w = sqrtf( relQ.v.z * relQ.v.z + relQ.s * relQ.s );
	if ( w < FLT_EPSILON )
	{
		// a swing of pi, past every limit, about no axis
		return -0.05f * B3_PI;
	}

	float invScalar = 1.0f / ( w * ( 1.0f + w ) );
	float tx = ( relQ.s * relQ.v.x - relQ.v.z * relQ.v.y ) * invScalar;
	float ty = ( relQ.v.z * relQ.v.x + relQ.s * relQ.v.y ) * invScalar;
	float u2 = tx * tx + ty * ty;
	if ( u2 < 1.0e-12f )
	{
		// no swing, inside by the least of the limits
		float least = b3MinFloat( b3MinFloat( limits[0], limits[1] ), b3MinFloat( limits[2], limits[3] ) );
		return 4.0f * b3Atan2( least, 1.0f );
	}

	float invX = 1.0f / ( tx >= 0.0f ? limits[0] : limits[1] );
	float invY = 1.0f / ( ty >= 0.0f ? limits[2] : limits[3] );
	float ex = tx * invX;
	float ey = ty * invY;
	float scale = sqrtf( ex * ex + ey * ey );

	// The gradient of the scale in t times the scale, split along t and across it, each times |t|
	float gx = ex * invX;
	float gy = ey * invY;
	float alongA = gx * tx + gy * ty;
	float alongP = gy * tx - gx * ty;

	// How fast the scale grows with a turn about a, p and z, here times the scale and |t|^2. With w the cosine of half
	// the swing, |t| cot(swing) is (2 w^2 - 1) / (2 w (1 + w)), finite up to the guard above.
	float radial = 0.25f * ( 1.0f + u2 );
	float aside = ( w * w - 0.5f ) * invScalar;
	b3Vec3 axis = { alongA * radial * tx - alongP * aside * ty, alongA * radial * ty + alongP * aside * tx, alongP * u2 };
	float invLength = 1.0f / b3Length( axis );
	if ( normal != NULL )
	{
		*normal = b3MulSV( invLength, axis );
	}
	return ( 1.0f - scale ) * scale * u2 * invLength;
}

// With the twist first the rotation is t s, a twist t about the z-axis of frame A times a swing s. Its inverse is
// s^-1 t^-1, a swing times a twist about the z-axis of frame B, as b3GetSwingLimitSeparation takes it with frame B
// in place of frame A. The swing s^-1 turns about the axis of s the other way round, and an axis keeps its coordinates
// under its own turn, so the limits trade places: s reaches upperSwingX about +x where s^-1 reaches it about -x. The
// axis comes out in frame B, turned into frame A by the rotation, and points the other way, since pushing frame A away
// from frame B pushes frame B toward it.
float b3GetOrderedSwingLimitSeparation( b3Quat relQ, const float limits[4], bool afterTwist, b3Vec3* normal )
{
	if ( afterTwist == false )
	{
		return b3GetSwingLimitSeparation( relQ, limits, normal );
	}

	const float traded[4] = { limits[1], limits[0], limits[3], limits[2] };
	b3Vec3 normalB;
	float separation = b3GetSwingLimitSeparation( b3Conjugate( relQ ), traded, normal != NULL ? &normalB : NULL );
	if ( normal != NULL )
	{
		*normal = b3Neg( b3RotateVector( relQ, normalB ) );
	}
	return separation;
}

// Added for Nebenan: the rotation the limits hold and frame A turned to their center, see b3SphericalJointDef::limitCenter
b3Quat b3GetSphericalLimitRotation( const b3SphericalJoint* joint, b3Quat relQ )
{
	return joint->hasLimitCenter ? b3InvMulQuat( joint->limitCenter, relQ ) : relQ;
}

static b3Quat b3SphericalLimitFrame( const b3SphericalJoint* joint, b3Quat quatA )
{
	return joint->hasLimitCenter ? b3MulQuat( quatA, joint->limitCenter ) : quatA;
}

b3Quat b3SphericalJoint_GetLimitCenter( b3JointId jointId )
{
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	return base->sphericalJoint.limitCenter;
}

bool b3SphericalJoint_IsSwingAfterTwist( b3JointId jointId )
{
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	return base->sphericalJoint.swingAfterTwist;
}

void b3SphericalJoint_EnableTwistLimit( b3JointId jointId, bool enableLimit )
{
	b3World* world = b3GetWorld( jointId.world0 );
	B3_REC( world, SphericalJointEnableTwistLimit, jointId, enableLimit );
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	if ( enableLimit != base->sphericalJoint.enableTwistLimit )
	{
		base->sphericalJoint.lowerTwistImpulse = 0.0f;
		base->sphericalJoint.upperTwistImpulse = 0.0f;
	}
	base->sphericalJoint.enableTwistLimit = enableLimit;
}

bool b3SphericalJoint_IsTwistLimitEnabled( b3JointId jointId )
{
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	return base->sphericalJoint.enableTwistLimit;
}

float b3SphericalJoint_GetLowerTwistLimit( b3JointId jointId )
{
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	return base->sphericalJoint.lowerTwistAngle;
}

float b3SphericalJoint_GetUpperTwistLimit( b3JointId jointId )
{
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	return base->sphericalJoint.upperTwistAngle;
}

void b3SphericalJoint_SetTwistLimits( b3JointId jointId, float lowerLimitRadians, float upperLimitRadians )
{
	B3_ASSERT( b3IsValidFloat( lowerLimitRadians ) && b3IsValidFloat( upperLimitRadians ) );
	b3World* world = b3GetWorld( jointId.world0 );
	B3_REC( world, SphericalJointSetTwistLimits, jointId, lowerLimitRadians, upperLimitRadians );

	float lowerAngle = b3MinFloat( lowerLimitRadians, upperLimitRadians );
	float upperAngle = b3MaxFloat( lowerLimitRadians, upperLimitRadians );

	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	base->sphericalJoint.lowerTwistAngle = b3ClampFloat( lowerAngle, -0.99f * B3_PI, 0.99f * B3_PI );
	base->sphericalJoint.upperTwistAngle = b3ClampFloat( upperAngle, -0.99f * B3_PI, 0.99f * B3_PI );
}

float b3SphericalJoint_GetTwistAngle( b3JointId jointId )
{
	b3World* world = b3GetWorld( jointId.world0 );
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	b3WorldTransform transformA = b3GetBodyTransform( world, base->bodyIdA );
	b3WorldTransform transformB = b3GetBodyTransform( world, base->bodyIdB );

	// Added for Nebenan: from the center of the limits, see b3SphericalJointDef::limitCenter
	b3Quat quatA = b3SphericalLimitFrame( &base->sphericalJoint, b3MulQuat( transformA.q, base->localFrameA.q ) );
	b3Quat quatB = b3MulQuat( transformB.q, base->localFrameB.q );

	if ( b3DotQuat( quatA, quatB ) < 0.0f )
	{
		// this keeps the twist angle in the range [-pi, pi]
		quatB = b3NegateQuat( quatB );
	}

	b3Quat relQ = b3InvMulQuat( quatA, quatB );

	return b3GetTwistAngle( relQ );
}

void b3SphericalJoint_EnableSpring( b3JointId jointId, bool enableSpring )
{
	b3World* world = b3GetWorld( jointId.world0 );
	B3_REC( world, SphericalJointEnableSpring, jointId, enableSpring );
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	if ( enableSpring != base->sphericalJoint.enableSpring )
	{
		base->sphericalJoint.springImpulse = b3Vec3_zero;
	}
	base->sphericalJoint.enableSpring = enableSpring;
}

bool b3SphericalJoint_IsSpringEnabled( b3JointId jointId )
{
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	return base->sphericalJoint.enableSpring;
}

void b3SphericalJoint_SetTargetRotation( b3JointId jointId, b3Quat targetRotation )
{
	B3_ASSERT( b3IsValidQuat( targetRotation ) );
	b3World* world = b3GetWorld( jointId.world0 );
	B3_REC( world, SphericalJointSetTargetRotation, jointId, targetRotation );
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	base->sphericalJoint.targetRotation = targetRotation;
}

b3Quat b3SphericalJoint_GetTargetRotation( b3JointId jointId )
{
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	return base->sphericalJoint.targetRotation;
}

// Added for Nebenan
void b3SphericalJoint_SetTargetVelocity( b3JointId jointId, b3Vec3 velocity )
{
	B3_ASSERT( b3IsValidVec3( velocity ) );
	b3World* world = b3GetWorld( jointId.world0 );
	B3_REC( world, SphericalJointSetTargetVelocity, jointId, velocity );
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	base->sphericalJoint.targetVelocity = velocity;
	base->sphericalJoint.hasTargetVelocity = velocity.x != 0.0f || velocity.y != 0.0f || velocity.z != 0.0f;
}

// Added for Nebenan
b3Vec3 b3SphericalJoint_GetTargetVelocity( b3JointId jointId )
{
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	return base->sphericalJoint.targetVelocity;
}

void b3SphericalJoint_SetSpringHertz( b3JointId jointId, float hertz )
{
	B3_ASSERT( b3IsValidFloat( hertz ) && hertz >= 0.0f );
	b3World* world = b3GetWorld( jointId.world0 );
	B3_REC( world, SphericalJointSetSpringHertz, jointId, hertz );
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	base->sphericalJoint.hertz = hertz;
}

float b3SphericalJoint_GetSpringHertz( b3JointId jointId )
{
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	return base->sphericalJoint.hertz;
}

void b3SphericalJoint_SetSpringDampingRatio( b3JointId jointId, float dampingRatio )
{
	B3_ASSERT( b3IsValidFloat( dampingRatio ) && dampingRatio >= 0.0f );
	b3World* world = b3GetWorld( jointId.world0 );
	B3_REC( world, SphericalJointSetSpringDampingRatio, jointId, dampingRatio );
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	base->sphericalJoint.dampingRatio = dampingRatio;
}

float b3SphericalJoint_GetSpringDampingRatio( b3JointId jointId )
{
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	return base->sphericalJoint.dampingRatio;
}

// Added for Nebenan
void b3SphericalJoint_SetMaxSpringTorque( b3JointId jointId, float torque )
{
	B3_ASSERT( b3IsValidFloat( torque ) && torque >= 0.0f );
	b3World* world = b3GetWorld( jointId.world0 );
	B3_REC( world, SphericalJointSetMaxSpringTorque, jointId, torque );
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	base->sphericalJoint.maxSpringTorque = torque;
}

// Added for Nebenan
float b3SphericalJoint_GetMaxSpringTorque( b3JointId jointId )
{
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	return base->sphericalJoint.maxSpringTorque;
}

// Added for Nebenan
void b3SphericalJoint_SetArmature( b3JointId jointId, float armature )
{
	B3_ASSERT( b3IsValidFloat( armature ) && armature >= 0.0f );
	b3World* world = b3GetWorld( jointId.world0 );
	B3_REC( world, SphericalJointSetArmature, jointId, armature );
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	base->sphericalJoint.armature = b3MaxFloat( 0.0f, armature );
}

// Added for Nebenan
float b3SphericalJoint_GetArmature( b3JointId jointId )
{
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	return base->sphericalJoint.armature;
}

// Added for Nebenan: the flywheel of the armature and the turn of body B against body A take the same rate, sharing the
// difference by their masses, so whatever turned the bodies against each other since turns the flywheel too
static void b3SyncSphericalArmature( b3SphericalJoint* joint, b3Matrix3 iA, b3Matrix3 iB, b3Vec3* wA, b3Vec3* wB )
{
	b3Vec3 cdot = b3Sub( b3Sub( *wB, *wA ), joint->armatureRate );
	b3Vec3 impulse = b3Neg( b3MulMV( joint->armatureMass, cdot ) );
	*wA = b3Sub( *wA, b3MulMV( iA, impulse ) );
	*wB = b3Add( *wB, b3MulMV( iB, impulse ) );
	joint->armatureRate = b3MulSub( joint->armatureRate, 1.0f / joint->armature, impulse );
}

// Added for Nebenan
b3Vec3 b3SphericalJoint_GetSpringTorque( b3JointId jointId )
{
	b3World* world = b3GetWorld( jointId.world0 );
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	return b3MulSV( world->inv_h, base->sphericalJoint.springImpulse );
}

void b3SphericalJoint_EnableMotor( b3JointId jointId, bool enableMotor )
{
	b3World* world = b3GetWorld( jointId.world0 );
	B3_REC( world, SphericalJointEnableMotor, jointId, enableMotor );
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	if ( enableMotor != base->sphericalJoint.enableMotor )
	{
		base->sphericalJoint.motorImpulse = b3Vec3_zero;
	}
	base->sphericalJoint.enableMotor = enableMotor;
}

bool b3SphericalJoint_IsMotorEnabled( b3JointId jointId )
{
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	return base->sphericalJoint.enableMotor;
}

void b3SphericalJoint_SetMotorVelocity( b3JointId jointId, b3Vec3 motorVelocity )
{
	B3_ASSERT( b3IsValidVec3( motorVelocity ) );
	b3World* world = b3GetWorld( jointId.world0 );
	B3_REC( world, SphericalJointSetMotorVelocity, jointId, motorVelocity );
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	base->sphericalJoint.motorVelocity = motorVelocity;
}

b3Vec3 b3SphericalJoint_GetMotorVelocity( b3JointId jointId )
{
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	return base->sphericalJoint.motorVelocity;
}

void b3SphericalJoint_SetMaxMotorTorque( b3JointId jointId, float maxForce )
{
	B3_ASSERT( b3IsValidFloat( maxForce ) && maxForce >= 0.0f );
	b3World* world = b3GetWorld( jointId.world0 );
	B3_REC( world, SphericalJointSetMaxMotorTorque, jointId, maxForce );
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	base->sphericalJoint.maxMotorTorque = maxForce;
}

float b3SphericalJoint_GetMaxMotorTorque( b3JointId jointId )
{
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	return base->sphericalJoint.maxMotorTorque;
}

b3Vec3 b3SphericalJoint_GetMotorTorque( b3JointId jointId )
{
	b3World* world = b3GetWorld( jointId.world0 );
	b3JointSim* base = b3GetJointSimCheckType( jointId, b3_sphericalJoint );
	return b3MulSV( world->inv_h, base->sphericalJoint.motorImpulse );
}

b3Vec3 b3GetSphericalJointForce( b3World* world, b3JointSim* base )
{
	b3Vec3 force = b3MulSV( world->inv_h, base->sphericalJoint.linearImpulse );
	return force;
}

b3Vec3 b3GetSphericalJointTorque( b3World* world, b3JointSim* base )
{
	b3WorldTransform xfA = b3GetBodyTransform( world, base->bodyIdA );
	b3WorldTransform xfB = b3GetBodyTransform( world, base->bodyIdB );
	b3SphericalJoint* joint = &base->sphericalJoint;
	// Added for Nebenan: frame A turned to the center of the limits, see b3SphericalJointDef::limitCenter
	b3Quat qA = b3SphericalLimitFrame( joint, b3MulQuat( xfA.q, base->localFrameA.q ) );
	b3Quat qB = b3MulQuat( xfB.q, base->localFrameB.q );

	// Cone axis is the z-axis of body A.
	b3Vec3 coneAxis = b3RotateVector( qA, b3Vec3_axisZ );
	b3Vec3 twistAxis = b3RotateVector( qB, b3Vec3_axisZ );
	b3Vec3 swingAxis = b3Normalize( b3Cross( coneAxis, twistAxis ) );

	if ( joint->enableSwingLimit )
	{
		// Added for Nebenan: the cone with its own angle in each direction pushes about its normal
		b3Vec3 normal;
		b3GetOrderedSwingLimitSeparation( b3InvMulQuat( qA, qB ), joint->swingTans, joint->swingAfterTwist, &normal );
		swingAxis = b3RotateVector( qA, normal );
	}
	b3Vec3 impulse = b3Add( joint->springImpulse, joint->motorImpulse );
	impulse = b3MulAdd( impulse, joint->lowerTwistImpulse - joint->upperTwistImpulse, twistAxis );
	impulse = b3MulAdd( impulse, joint->swingImpulse, swingAxis );
	b3Vec3 torque = b3MulSV( world->inv_h, impulse );
	return torque;
}

// Point-to-point constraint
// C = p2 - p1
// Cdot = v2 - v1
//      = v2 + cross(w2, r2) - v1 - cross(w1, r1)
// J = [-I r1_skew I -r2_skew ]
// K = J * invM * transpose(J)
// transpose(skew(r)) = -skew(r)
// K = diag(1/m1 + 1/m2) - r1_skew * invI1 * r1_skew - r2_skew * invI2 * r2_skew

// r_skew = R * skew(r_local) * RT
// invI = R * invI_local * RT
// r_skew * invI * r_skew = R * skew(r_local) * RT * R * invI_local * RT * R * r_skew * RT
//                        = R * ( skew(r_local) * invI_local * skew(r_local) ) * RT

void b3PrepareSphericalJoint( b3JointSim* base, b3StepContext* context, int domain )
{
	B3_ASSERT( base->type == b3_sphericalJoint );

	b3World* world = context->world;

	b3Body* bodyA = b3Array_Get( world->bodies, base->bodyIdA  );
	b3Body* bodyB = b3Array_Get( world->bodies, base->bodyIdB  );

	B3_ASSERT( bodyA->setIndex == b3_awakeSet || bodyB->setIndex == b3_awakeSet );
	b3SolverSet* setA = b3Array_Get( world->solverSets, bodyA->setIndex  );
	b3SolverSet* setB = b3Array_Get( world->solverSets, bodyB->setIndex  );

	int localIndexA = bodyA->localIndex;
	int localIndexB = bodyB->localIndex;

	b3BodySim* bodySimA = b3Array_Get( setA->bodySims, localIndexA  );
	b3BodySim* bodySimB = b3Array_Get( setB->bodySims, localIndexB  );

	// Added for Nebenan: in a domain the joint may solve on copies of its bodies with their share of the mass
	b3SphericalJoint* joint = &base->sphericalJoint;
	b3PrepareJointBodies( base, context, domain, bodyA, bodyB, bodySimA, bodySimB, &joint->indexA, &joint->indexB );

	b3Matrix3 invInertiaSum = b3AddMM( base->invIA, base->invIB );
	base->fixedRotation = b3Det( invInertiaSum ) < 1000.0f * FLT_MIN;

	// Compute joint anchor frames with world space rotation, relative to center of mass
	joint->frameA.q = b3MulQuat( bodySimA->transform.q, base->localFrameA.q );
	joint->frameA.p = b3RotateVector( bodySimA->transform.q, b3Sub( base->localFrameA.p, bodySimA->localCenter ) );
	joint->frameB.q = b3MulQuat( bodySimB->transform.q, base->localFrameB.q );
	joint->frameB.p = b3RotateVector( bodySimB->transform.q, b3Sub( base->localFrameB.p, bodySimB->localCenter ) );

	joint->deltaCenter = b3SubPos( bodySimB->center, bodySimA->center );

	// Added for Nebenan: the limits take frame A turned to their center, see b3SphericalJointDef::limitCenter
	b3Quat limitA = b3SphericalLimitFrame( joint, joint->frameA.q );

	// Cone axis is the z-axis of body A.
	b3Vec3 coneAxis = b3RotateVector( limitA, b3Vec3_axisZ );

	// Twist axis is the z-axis of body B.
	b3Vec3 twistAxis = b3RotateVector( joint->frameB.q, b3Vec3_axisZ );

	// Added for Nebenan: the cone with its own angle in each direction takes its axis where it pushes, see b3TurnSwingLimit
	if ( joint->enableConeLimit && joint->enableSwingLimit == false )
	{
		// Swing axis may be zero
		b3Vec3 swingAxis = b3Normalize( b3Cross( coneAxis, twistAxis ) );
		float k = b3Dot( swingAxis, b3MulMV( invInertiaSum, swingAxis ) );
		joint->swingMass = k > 0.0f ? 1.0f / k : 0.0f;
		joint->swingAxis = swingAxis;
	}

	if ( joint->enableTwistLimit )
	{
		b3Quat relQ = b3InvMulQuat( limitA, joint->frameB.q );
		float tanThetaOver2 = sqrtf( ( relQ.v.x * relQ.v.x + relQ.v.y * relQ.v.y ) / ( relQ.v.z * relQ.v.z + relQ.s * relQ.s ) );

		// todo verify this Jacobian using a finite difference, unit test?
		b3Vec3 swingAxis = b3Normalize( b3Cross( coneAxis, twistAxis ) );
		b3Vec3 perpAxis = b3Cross( swingAxis, coneAxis );
		b3Vec3 twistJacobian = b3MulAdd( coneAxis, tanThetaOver2, perpAxis );
		float k = b3Dot( twistJacobian, b3MulMV( invInertiaSum, twistJacobian ) );
		joint->twistMass = k > 0.0f ? 1.0f / k : 0.0f;
		joint->twistJacobian = twistJacobian;
	}

	if ( base->fixedRotation == false )
	{
		joint->rotationMass = b3InvertMatrix( invInertiaSum );
	}
	else
	{
		joint->rotationMass = b3Mat3_zero;
	}

	// Added for Nebenan: with the armature the turn of body B against body A is as heavy as the bodies make it plus the
	// armature about every axis. The spring, the motor and the limits push against that, and the flywheel takes its share
	// of what they push, see b3SyncSphericalArmature.
	if ( joint->armature > 0.0f && base->fixedRotation == false )
	{
		b3Matrix3 heavier = joint->rotationMass;
		heavier.cx.x += joint->armature;
		heavier.cy.y += joint->armature;
		heavier.cz.z += joint->armature;
		b3Matrix3 invHeavier = b3InvertMatrix( heavier );
		joint->rotationMass = heavier;

		if ( joint->enableConeLimit && joint->enableSwingLimit == false )
		{
			float k = b3Dot( joint->swingAxis, b3MulMV( invHeavier, joint->swingAxis ) );
			joint->swingMass = k > 0.0f ? 1.0f / k : 0.0f;
		}
		if ( joint->enableTwistLimit )
		{
			float k = b3Dot( joint->twistJacobian, b3MulMV( invHeavier, joint->twistJacobian ) );
			joint->twistMass = k > 0.0f ? 1.0f / k : 0.0f;
		}

		b3Matrix3 sync = invInertiaSum;
		sync.cx.x += 1.0f / joint->armature;
		sync.cy.y += 1.0f / joint->armature;
		sync.cz.z += 1.0f / joint->armature;
		joint->armatureMass = b3InvertMatrix( sync );

		// The flywheel keeps turning from the step before. A joint that did not solve then, new, asleep or between two
		// bodies that did not move freely, starts it at the rate of its bodies.
		joint->armatureReset = joint->armatureLive == false || joint->armatureStep + 1 != world->stepIndex;
		joint->armatureLive = true;
		joint->armatureStep = world->stepIndex;
	}

	joint->springSoftness = b3MakeSoft( joint->hertz, joint->dampingRatio, context->h );

	if ( context->enableWarmStarting == false )
	{
		joint->linearImpulse = b3Vec3_zero;
		joint->motorImpulse = b3Vec3_zero;
		joint->springImpulse = b3Vec3_zero;
		joint->swingImpulse = 0.0f;
		joint->lowerTwistImpulse = 0.0f;
		joint->upperTwistImpulse = 0.0f;
	}
}

// Added for Nebenan: how many radians the axis of the swing limit turns while the swing goes a radian along the edge of
// the cone, the inverse of the radius of the ellipse there, see b3GetSwingLimitSeparation. For a cone of 50 degrees about
// one axis and 10 about the other it is 29 at the end of the long axis: the axis turns by 45 degrees within 2.
static float b3GetSwingLimitTurn( b3Quat relQ, const float limits[4], bool afterTwist )
{
	// With the twist first the limits trade places, see b3GetOrderedSwingLimitSeparation
	b3Quat q = afterTwist ? b3Conjugate( relQ ) : relQ;
	int trade = afterTwist ? 1 : 0;

	float w = sqrtf( q.v.z * q.v.z + q.s * q.s );
	if ( w < FLT_EPSILON )
	{
		return 0.0f;
	}
	float invScalar = 1.0f / ( w * ( 1.0f + w ) );
	float tx = ( q.s * q.v.x - q.v.z * q.v.y ) * invScalar;
	float ty = ( q.v.z * q.v.x + q.s * q.v.y ) * invScalar;
	float invX = 1.0f / limits[( tx >= 0.0f ? 0 : 1 ) ^ trade];
	float invY = 1.0f / limits[2 + ( ( ty >= 0.0f ? 0 : 1 ) ^ trade )];
	float ex = tx * invX;
	float ey = ty * invY;
	float gx = ex * invX;
	float gy = ey * invY;
	float g2 = gx * gx + gy * gy;
	if ( g2 < 1.0e-12f )
	{
		return 0.0f;
	}
	// The curvature of the ellipse through t, from t to radians as the swing grows
	float curvature = ( ex * ex + ey * ey ) * ( invX * invX * invY * invY ) / ( g2 * sqrtf( g2 ) );
	return 0.25f * ( 1.0f + tx * tx + ty * ty ) * curvature;
}

// Added for Nebenan: the inverse of the mass of the turn of body B against body A about an axis. With an armature the turn
// is as heavy as rotationMass has it, see b3PrepareSphericalJoint.
static float b3GetSwingInverseMass( const b3JointSim* base, b3Vec3 axis )
{
	const b3SphericalJoint* joint = &base->sphericalJoint;
	return b3Dot( axis, joint->armature > 0.0f ? b3Solve3( joint->rotationMass, axis )
											   : b3MulMV( b3AddMM( base->invIA, base->invIB ), axis ) );
}

// Added for Nebenan: the cone with its own angle in each direction pushes about its outward normal at the swing, taken
// in every substep it may push in, where the bodies are then. The ends of a thin cone are sharp, see b3GetSwingLimitTurn: the
// normal turns fast there as the swing goes a little to the side. Taken once a step, as until 24 December 2026, it pushed
// what was pressed into such an end from side to side: a foot of the humanoid of Nebenan with the knee straight, held to
// 23 and 10 degrees to the sides, swayed by up to 10 degrees and went up to 21 past its limit under 120 newton meters.
//
// A limit that pushes about an axis that turns with the swing is a spring along the edge, as stiff as its torque times
// that turn, and too stiff for a substep where the torque is large and the end sharp. So the limit also holds back the
// turn along the edge as the step of that spring taken at its end would, see b3SolveSphericalJoint: a damping of that
// stiffness times the substep, nothing at rest. With both the foot lies still, 2 degrees past.
static void b3TurnSwingLimit( b3JointSim* base, b3Quat frameA, b3Quat frameB )
{
	b3SphericalJoint* joint = &base->sphericalJoint;
	b3Quat limitA = b3SphericalLimitFrame( joint, frameA );
	b3Quat relQ = b3InvMulQuat( limitA, frameB );
	b3Vec3 normal;
	b3GetOrderedSwingLimitSeparation( relQ, joint->swingTans, joint->swingAfterTwist, &normal );
	b3Vec3 axis = b3RotateVector( limitA, normal );
	float k = b3GetSwingInverseMass( base, axis );
	joint->swingMass = k > 0.0f ? 1.0f / k : 0.0f;
	joint->swingAxis = axis;
	joint->swingAxisReady = true;

	if ( joint->swingImpulse > 0.0f )
	{
		// A turn along the edge goes about the axis square to the normal and to the axis of the twist, which the normal is
		// square to: that of frame B, or that of frame A with the twist first
		b3Vec3 side = b3Cross( b3RotateVector( joint->swingAfterTwist ? limitA : frameB, b3Vec3_axisZ ), axis );
		k = b3GetSwingInverseMass( base, side );
		joint->swingSideAxis = side;
		joint->swingSideMass = k > 0.0f ? 1.0f / k : 0.0f;
		joint->swingSideTurn = b3GetSwingLimitTurn( relQ, joint->swingTans, joint->swingAfterTwist );
	}
}

void b3WarmStartSphericalJoint( b3JointSim* base, b3StepContext* context )
{
	B3_ASSERT( base->type == b3_sphericalJoint );

	float mA = base->invMassA;
	float mB = base->invMassB;
	b3Matrix3 iA = base->invIA;
	b3Matrix3 iB = base->invIB;

	// dummy state for static bodies
	b3BodyState dummyState = b3_identityBodyState;

	b3SphericalJoint* joint = &base->sphericalJoint;

	b3BodyState* stateA = joint->indexA == B3_NULL_INDEX ? &dummyState : context->states + joint->indexA;
	b3BodyState* stateB = joint->indexB == B3_NULL_INDEX ? &dummyState : context->states + joint->indexB;

	b3Vec3 vA = stateA->linearVelocity;
	b3Vec3 wA = stateA->angularVelocity;
	b3Vec3 vB = stateB->linearVelocity;
	b3Vec3 wB = stateB->angularVelocity;

	b3Vec3 rA = b3RotateVector( stateA->deltaRotation, joint->frameA.p );
	b3Vec3 rB = b3RotateVector( stateB->deltaRotation, joint->frameB.p );

	// Added for Nebenan: the flywheel of the armature starts at the rate of the bodies when it did not turn the step before
	bool armature = joint->armature > 0.0f && base->fixedRotation == false;
	if ( armature && joint->armatureReset )
	{
		joint->armatureRate = b3Sub( wB, wA );
		joint->armatureReset = false;
	}

	if ( joint->enableSwingLimit && base->fixedRotation == false )
	{
		// A limit that does not push yet takes its axis when it has to, see b3SolveSphericalJoint
		joint->swingAxisReady = false;
		joint->swingSideTurn = 0.0f;
		joint->swingSideImpulse = 0.0f;
		if ( joint->swingImpulse > 0.0f )
		{
			b3TurnSwingLimit( base, b3MulQuat( stateA->deltaRotation, joint->frameA.q ),
							  b3MulQuat( stateB->deltaRotation, joint->frameB.q ) );
		}
	}

	b3Vec3 angularImpulse = b3Add( joint->springImpulse, joint->motorImpulse );
	angularImpulse = b3MulSub( angularImpulse, joint->swingImpulse, joint->swingAxis );
	angularImpulse = b3MulAdd( angularImpulse, joint->lowerTwistImpulse - joint->upperTwistImpulse, joint->twistJacobian );

	vA = b3MulSub( vA, mA, joint->linearImpulse );
	wA = b3Sub( wA, b3MulMV( iA, b3Add( b3Cross( rA, joint->linearImpulse ), angularImpulse ) ) );

	vB = b3MulAdd( vB, mB, joint->linearImpulse );
	wB = b3Add( wB, b3MulMV( iB, b3Add( b3Cross( rB, joint->linearImpulse ), angularImpulse ) ) );

	if ( armature )
	{
		b3SyncSphericalArmature( joint, iA, iB, &wA, &wB );
	}

	if ( stateA->flags & b3_dynamicFlag )
	{
		stateA->linearVelocity = vA;
		stateA->angularVelocity = wA;
	}

	if ( stateB->flags & b3_dynamicFlag )
	{
		stateB->linearVelocity = vB;
		stateB->angularVelocity = wB;
	}
}

void b3SolveSphericalJoint( b3JointSim* base, b3StepContext* context, bool useBias )
{
	float mA = base->invMassA;
	float mB = base->invMassB;
	b3Matrix3 iA = base->invIA;
	b3Matrix3 iB = base->invIB;

	// dummy state for static bodies
	b3BodyState dummyState = b3_identityBodyState;

	b3SphericalJoint* joint = &base->sphericalJoint;
	b3BodyState* stateA = joint->indexA == B3_NULL_INDEX ? &dummyState : context->states + joint->indexA;
	b3BodyState* stateB = joint->indexB == B3_NULL_INDEX ? &dummyState : context->states + joint->indexB;

	b3Vec3 vA = stateA->linearVelocity;
	b3Vec3 wA = stateA->angularVelocity;
	b3Vec3 vB = stateB->linearVelocity;
	b3Vec3 wB = stateB->angularVelocity;

	bool fixedRotation = base->fixedRotation;
	b3Quat quatA = b3MulQuat( stateA->deltaRotation, joint->frameA.q );
	b3Quat quatB = b3MulQuat( stateB->deltaRotation, joint->frameB.q );

	b3Quat relQ = b3InvMulQuat( quatA, quatB );

	// Added for Nebenan: the flywheel of the armature takes its share of what turned the bodies against each other since
	// the joint last solved, and of every push of the spring, the motor and the limits below
	bool armature = joint->armature > 0.0f && fixedRotation == false;
	if ( armature )
	{
		b3SyncSphericalArmature( joint, iA, iB, &wA, &wB );
	}

	// Solve spring
	if ( joint->enableSpring && fixedRotation == false )
	{
		// Rotation constraint error
		b3Vec3 deltaRotation = b3DeltaQuatToRotation( relQ, joint->targetRotation );
		b3Vec3 c = b3Neg( b3RotateVector( quatA, deltaRotation ) );

		b3Vec3 bias = b3MulSV( joint->springSoftness.biasRate, c );
		float massScale = joint->springSoftness.massScale;
		float impulseScale = joint->springSoftness.impulseScale;
		b3Vec3 cdot = b3Sub( wB, wA );

		// A target that turns: the spring damps the turn against its velocity instead of against rest, so it follows
		// without lagging behind. Added for Nebenan.
		if ( joint->hasTargetVelocity )
		{
			cdot = b3Sub( cdot, b3RotateVector( quatA, joint->targetVelocity ) );
		}

		b3Vec3 impulse = b3MulSub( b3MulSV( -massScale, b3MulMV( joint->rotationMass, b3Add( cdot, bias ) ) ),
								   impulseScale, joint->springImpulse );

		// Bounded like the motor, so a joint that drives a pose cannot hold it against anything. Without a limit the
		// impulses add up as before, to the bit. Added for Nebenan.
		b3Vec3 newImpulse = b3Add( joint->springImpulse, impulse );
		if ( joint->maxSpringTorque < FLT_MAX )
		{
			float maxImpulse = joint->maxSpringTorque * context->h;
			float length = b3Length( newImpulse );
			if ( length > maxImpulse )
			{
				newImpulse = b3MulSV( maxImpulse / length, newImpulse );
			}
			impulse = b3Sub( newImpulse, joint->springImpulse );
		}
		joint->springImpulse = newImpulse;

		wA = b3Sub( wA, b3MulMV( iA, impulse ) );
		wB = b3Add( wB, b3MulMV( iB, impulse ) );
		if ( armature )
		{
			b3SyncSphericalArmature( joint, iA, iB, &wA, &wB );
		}
	}

	if ( joint->enableMotor && fixedRotation == false )
	{
		b3Vec3 cdot = b3Sub( wB, wA );

		// todo it might be more accurate to have the motor velocity in frameA due to sub-stepping.
		b3Vec3 lambda = b3Neg( b3MulMV( joint->rotationMass, b3Sub( cdot, joint->motorVelocity ) ) );
		b3Vec3 newImpulse = b3Add( joint->motorImpulse, lambda );
		float length = b3Length( newImpulse );
		float maxImpulse = joint->maxMotorTorque * context->h;
		if ( length > maxImpulse )
		{
			newImpulse = b3MulSV( maxImpulse / length, newImpulse );
		}

		lambda = b3Sub( newImpulse, joint->motorImpulse );
		joint->motorImpulse = newImpulse;

		wA = b3Sub( wA, b3MulMV( iA, lambda ) );
		wB = b3Add( wB, b3MulMV( iB, lambda ) );
		if ( armature )
		{
			b3SyncSphericalArmature( joint, iA, iB, &wA, &wB );
		}
	}

	// Added for Nebenan: the limits hold the rotation turned back by their center, see b3SphericalJointDef::limitCenter
	b3Quat limitQ = b3GetSphericalLimitRotation( joint, relQ );

	if ( joint->enableTwistLimit && fixedRotation == false )
	{
		float twistAngle = b3GetTwistAngle( limitQ );

		// todo does an updated twist axis help?

		b3Vec3 twistJacobian = joint->twistJacobian;

		// Lower limit
		{
			float c = twistAngle - joint->lowerTwistAngle;
			float bias = 0.0f;
			float massScale = 1.0f;
			float impulseScale = 0.0f;
			if ( c > 0.0f )
			{
				// speculation
				bias = c * context->inv_h;
			}
			else if ( useBias )
			{
				bias = base->constraintSoftness.biasRate * c;
				massScale = base->constraintSoftness.massScale;
				impulseScale = base->constraintSoftness.impulseScale;
			}

			float cdot = b3Dot( b3Sub( wB, wA ), twistJacobian );
			float oldImpulse = joint->lowerTwistImpulse;
			float deltaImpulse = -massScale * joint->twistMass * ( cdot + bias ) - impulseScale * oldImpulse;
			joint->lowerTwistImpulse = b3MaxFloat( oldImpulse + deltaImpulse, 0.0f );
			deltaImpulse = joint->lowerTwistImpulse - oldImpulse;

			wA = b3MulSub( wA, deltaImpulse, b3MulMV( iA, twistJacobian ) );
			wB = b3MulAdd( wB, deltaImpulse, b3MulMV( iB, twistJacobian ) );
			if ( armature )
			{
				b3SyncSphericalArmature( joint, iA, iB, &wA, &wB );
			}
		}

		// Upper limit
		{
			float c = joint->upperTwistAngle - twistAngle;
			float bias = 0.0f;
			float massScale = 1.0f;
			float impulseScale = 0.0f;
			if ( c > 0.0f )
			{
				// speculation
				bias = c * context->inv_h;
			}
			else if ( useBias )
			{
				bias = base->constraintSoftness.biasRate * c;
				massScale = base->constraintSoftness.massScale;
				impulseScale = base->constraintSoftness.impulseScale;
			}

			// sign flipped on Cdot
			float cdot = b3Dot( b3Sub( wA, wB ), twistJacobian );
			float oldImpulse = joint->upperTwistImpulse;
			float deltaImpulse = -massScale * joint->twistMass * ( cdot + bias ) - impulseScale * oldImpulse;
			joint->upperTwistImpulse = b3MaxFloat( oldImpulse + deltaImpulse, 0.0f );
			deltaImpulse = joint->upperTwistImpulse - oldImpulse;

			// sign flipped on applied impulse
			wA = b3MulAdd( wA, deltaImpulse, b3MulMV( iA, twistJacobian ) );
			wB = b3MulSub( wB, deltaImpulse, b3MulMV( iB, twistJacobian ) );
			if ( armature )
			{
				b3SyncSphericalArmature( joint, iA, iB, &wA, &wB );
			}
		}
	}

	// Added for Nebenan: a cone with its own angle in each direction whose edge the joint cannot reach in this substep,
	// however it turns, has nothing to push
	bool pushSwing = fixedRotation == false && ( joint->enableConeLimit || joint->enableSwingLimit );
	float swingRoom = 0.0f;
	if ( pushSwing && joint->enableSwingLimit )
	{
		swingRoom = b3GetOrderedSwingLimitSeparation( limitQ, joint->swingTans, joint->swingAfterTwist, NULL );
		float most = swingRoom * context->inv_h;
		if ( swingRoom > 0.0f && joint->swingImpulse == 0.0f && most * most > b3LengthSquared( b3Sub( wB, wA ) ) )
		{
			pushSwing = false;
		}
		else if ( joint->swingAxisReady == false )
		{
			b3TurnSwingLimit( base, quatA, quatB );
		}
	}

	if ( pushSwing )
	{
		// Added for Nebenan: the cone with its own angle in each direction measures how far inside the swing lies
		float swingAngle = joint->enableSwingLimit ? -swingRoom : b3GetSwingAngle( limitQ );
		float coneAngle = joint->enableSwingLimit ? 0.0f : joint->coneAngle;

		// todo does an updated swing axis help?
		// b3Vec3 axisA = b3RotateVector( quatA, b3Vec3_axisZ );
		// b3Vec3 axisB = b3RotateVector( quatB, b3Vec3_axisZ );
		// b3Vec3 swingAxis = b3Normalize( b3Cross( axisA, axisB ) );
		// joint->swingAxis = swingAxis;

		b3Vec3 swingAxis = joint->swingAxis;

		float c = coneAngle - swingAngle;
		float bias = 0.0f;
		float massScale = 1.0f;
		float impulseScale = 0.0f;
		if ( c > 0.0f )
		{
			// speculation
			bias = c * context->inv_h;
		}
		else if ( useBias )
		{
			bias = base->constraintSoftness.biasRate * c;
			massScale = base->constraintSoftness.massScale;
			impulseScale = base->constraintSoftness.impulseScale;
		}

		// sign flipped on Cdot
		float cdot = b3Dot( b3Sub( wA, wB ), swingAxis );
		float oldImpulse = joint->swingImpulse;
		float deltaImpulse = -massScale * joint->swingMass * ( cdot + bias ) - impulseScale * oldImpulse;
		joint->swingImpulse = b3MaxFloat( oldImpulse + deltaImpulse, 0.0f );
		deltaImpulse = joint->swingImpulse - oldImpulse;

		// sign flipped on applied impulse
		wA = b3MulAdd( wA, deltaImpulse, b3MulMV( iA, swingAxis ) );
		wB = b3MulSub( wB, deltaImpulse, b3MulMV( iB, swingAxis ) );
		if ( armature )
		{
			b3SyncSphericalArmature( joint, iA, iB, &wA, &wB );
		}

		// Added for Nebenan: along the edge of the cone with its own angle in each direction, see b3TurnSwingLimit
		float damping = joint->enableSwingLimit ? context->h * joint->swingSideTurn * joint->swingImpulse : 0.0f;
		if ( damping > 0.0f )
		{
			b3Vec3 side = joint->swingSideAxis;
			float share = damping / ( damping + joint->swingSideMass );
			float rate = b3Dot( b3Sub( wB, wA ), side );
			deltaImpulse = -share * joint->swingSideMass * rate - ( 1.0f - share ) * joint->swingSideImpulse;
			joint->swingSideImpulse += deltaImpulse;
			wA = b3MulSub( wA, deltaImpulse, b3MulMV( iA, side ) );
			wB = b3MulAdd( wB, deltaImpulse, b3MulMV( iB, side ) );
			if ( armature )
			{
				b3SyncSphericalArmature( joint, iA, iB, &wA, &wB );
			}
		}
	}

	// Solve point-to-point constraint
	{
		b3Vec3 rA = b3RotateVector( stateA->deltaRotation, joint->frameA.p );
		b3Vec3 rB = b3RotateVector( stateB->deltaRotation, joint->frameB.p );

		b3Vec3 cdot = b3Sub( b3Sub( b3Add( vB, b3Cross( wB, rB ) ), vA ), b3Cross( wA, rA ) );

		b3Vec3 bias = b3Vec3_zero;
		float massScale = 1.0f;
		float impulseScale = 0.0f;
		if ( useBias )
		{
			b3Vec3 dcA = stateA->deltaPosition;
			b3Vec3 dcB = stateB->deltaPosition;

			b3Vec3 separation = b3Add( b3Sub( dcB, dcA ), b3Sub( rB, rA ) );
			separation = b3Add( separation, joint->deltaCenter );

			bias = b3MulSV( base->constraintSoftness.biasRate, separation );
			massScale = base->constraintSoftness.massScale;
			impulseScale = base->constraintSoftness.impulseScale;
		}

		//// K = [(1/m1 + 1/m2) * eye(2) - skew(r1) * invI1 * skew(r1) - skew(r2) * invI2 * skew(r2)]
		b3Matrix3 sA = b3Skew( rA );
		b3Matrix3 sB = b3Skew( rB );
		b3Matrix3 kA = b3MulMM( sA, b3MulMM( base->invIA, sA ) );
		b3Matrix3 kB = b3MulMM( sB, b3MulMM( base->invIB, sB ) );
		b3Matrix3 k = b3NegateMat3( b3AddMM( kA, kB ) );
		k.cx.x += mA + mB;
		k.cy.y += mA + mB;
		k.cz.z += mA + mB;

		b3Vec3 b = b3Solve3( k, b3Add( cdot, bias ) );

		b3Vec3 impulse = b3MulSub( b3MulSV( -massScale, b ), impulseScale, joint->linearImpulse );
		joint->linearImpulse = b3Add( joint->linearImpulse, impulse );

		vA = b3MulSub( vA, mA, impulse );
		wA = b3Sub( wA, b3MulMV( iA, b3Cross( rA, impulse ) ) );
		vB = b3MulAdd( vB, mB, impulse );
		wB = b3Add( wB, b3MulMV( iB, b3Cross( rB, impulse ) ) );
	}

	if ( stateA->flags & b3_dynamicFlag )
	{
		stateA->linearVelocity = vA;
		stateA->angularVelocity = wA;
	}

	if ( stateB->flags & b3_dynamicFlag )
	{
		stateB->linearVelocity = vB;
		stateB->angularVelocity = wB;
	}
}

void b3DrawSphericalJoint( b3DebugDraw* draw, b3JointSim* base, b3WorldTransform transformA, b3WorldTransform transformB, float scale )
{
	b3WorldTransform frameA = b3MulWorldTransforms( transformA, base->localFrameA );

	float length1 = 0.1f * scale;
	draw->DrawSegmentFcn( frameA.p, b3OffsetPos( frameA.p, b3MulSV( length1, b3RotateVector( frameA.q, b3Vec3_axisX ) ) ), b3_colorRed,
						  draw->context );
	draw->DrawSegmentFcn( frameA.p, b3OffsetPos( frameA.p, b3MulSV( length1, b3RotateVector( frameA.q, b3Vec3_axisY ) ) ), b3_colorGreen,
						  draw->context );
	draw->DrawSegmentFcn( frameA.p, b3OffsetPos( frameA.p, b3MulSV( length1, b3RotateVector( frameA.q, b3Vec3_axisZ ) ) ), b3_colorBlue,
						  draw->context );

	b3WorldTransform frameB = b3MulWorldTransforms( transformB, base->localFrameB );

	float length2 = 0.2f * scale;
	draw->DrawSegmentFcn( frameB.p, b3OffsetPos( frameB.p, b3MulSV( length2, b3RotateVector( frameB.q, b3Vec3_axisZ ) ) ), b3_colorOrange,
						  draw->context );

	b3SphericalJoint* joint = &base->sphericalJoint;
	enum { kSliceCount = 16 };

	// Added for Nebenan: the limits are drawn about their center, see b3SphericalJointDef::limitCenter
	frameA.q = b3SphericalLimitFrame( joint, frameA.q );

	// Twist limit
	if ( joint->enableTwistLimit )
	{
		b3Quat quatA = frameA.q;
		b3Quat quatB = frameB.q;

		if ( b3DotQuat( quatA, quatB ) < 0.0f )
		{
			// this keeps the twist angle in the range [-pi, pi]
			quatB = b3NegateQuat( quatB );
		}

		b3Quat relQ = b3InvMulQuat( quatA, quatB );

		const float wedgeRadius = 0.1f * scale;
		for ( int index = 0; index < kSliceCount; ++index )
		{
			float t1 = (float)( index + 0 ) / kSliceCount;
			float alpha1 = ( 1.0f - t1 ) * joint->lowerTwistAngle + t1 * joint->upperTwistAngle;
			float t2 = (float)( index + 1 ) / kSliceCount;
			float alpha2 = ( 1.0f - t2 ) * joint->lowerTwistAngle + t2 * joint->upperTwistAngle;

			b3Vec3 vertex1 = { wedgeRadius * b3Cos( alpha1 ), wedgeRadius * b3Sin( alpha1 ), 0.0f };
			b3Vec3 vertex2 = { wedgeRadius * b3Cos( alpha2 ), wedgeRadius * b3Sin( alpha2 ), 0.0f };

			if ( index == 0 )
			{
				draw->DrawSegmentFcn( frameA.p, b3TransformWorldPoint( frameA, vertex1 ), b3_colorCyan, draw->context );
			}

			if ( index == kSliceCount - 1 )
			{
				draw->DrawSegmentFcn( b3TransformWorldPoint( frameA, vertex2 ), frameA.p, b3_colorCyan, draw->context );
			}
			draw->DrawSegmentFcn( b3TransformWorldPoint( frameA, vertex1 ), b3TransformWorldPoint( frameA, vertex2 ), b3_colorCyan,
								  draw->context );
		}

		float twistAngle = b3GetTwistAngle( relQ );
		b3Vec3 p2 = { wedgeRadius * b3Cos( twistAngle ), wedgeRadius * b3Sin( twistAngle ), 0.0f };
		draw->DrawSegmentFcn( frameA.p, b3TransformWorldPoint( frameA, p2 ), b3_colorYellow, draw->context );
	}

	// Swing limit with its own angle in each direction, added for Nebenan: the z-axis turned to the edge of the cone about
	// every axis in the xy plane, (ay sin, -ax sin, cos) for the axis (ax, ay). With the twist first the cone turns with it.
	if ( joint->enableSwingLimit )
	{
		const float radius = 0.1f * scale;
		if ( joint->swingAfterTwist )
		{
			b3CosSin half = b3ComputeCosSin( 0.5f * b3GetTwistAngle( b3InvMulQuat( frameA.q, frameB.q ) ) );
			frameA.q = b3MulQuat( frameA.q, (b3Quat){ { 0.0f, 0.0f, half.sine }, half.cosine } );
		}
		b3Vec3 previous = b3Vec3_zero;
		for ( int index = 0; index <= 4 * kSliceCount; ++index )
		{
			float phi = 0.5f * index / kSliceCount * B3_PI;
			float ax = b3Cos( phi );
			float ay = b3Sin( phi );
			float ex = ax / ( ax >= 0.0f ? joint->swingTans[0] : joint->swingTans[1] );
			float ey = ay / ( ay >= 0.0f ? joint->swingTans[2] : joint->swingTans[3] );
			float angle = 4.0f * b3Atan2( 1.0f, sqrtf( ex * ex + ey * ey ) );
			float sine = b3Sin( angle );
			b3Vec3 vertex = { radius * ay * sine, -radius * ax * sine, radius * b3Cos( angle ) };
			if ( index > 0 )
			{
				draw->DrawSegmentFcn( b3TransformWorldPoint( frameA, previous ), b3TransformWorldPoint( frameA, vertex ),
									  b3_colorCyan, draw->context );
			}
			if ( index % kSliceCount == 0 )
			{
				draw->DrawSegmentFcn( frameA.p, b3TransformWorldPoint( frameA, vertex ), b3_colorCyan, draw->context );
			}
			previous = vertex;
		}
	}
	else if ( joint->enableConeLimit )
	{
		const float radius = 0.1f * scale;
		float coneRadius = radius * b3Sin( joint->coneAngle );
		float coneHeight = radius * b3Cos( joint->coneAngle );

		for ( int index = 0; index < kSliceCount; ++index )
		{
			float phi1 = 2.0f * ( index + 0 ) / kSliceCount * B3_PI;
			float phi2 = 2.0f * ( index + 1 ) / kSliceCount * B3_PI;

			b3Vec3 vertex1 = { coneRadius * b3Cos( phi1 ), coneRadius * b3Sin( phi1 ), coneHeight };
			b3Vec3 vertex2 = { coneRadius * b3Cos( phi2 ), coneRadius * b3Sin( phi2 ), coneHeight };

			draw->DrawSegmentFcn( frameA.p, b3TransformWorldPoint( frameA, vertex1 ), b3_colorCyan, draw->context );
			draw->DrawSegmentFcn( b3TransformWorldPoint( frameA, vertex1 ), b3TransformWorldPoint( frameA, vertex2 ), b3_colorCyan,
								  draw->context );
		}
	}
}

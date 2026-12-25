// SPDX-License-Identifier: MIT

// A figure driven by a learned network, F99 in the roadmap: the network is trained by ProtoMotions with the figures of
// this library in Box3D as its simulator, tools/protomotions/sim/, and computed here, so that a game runs it without
// ProtoMotions, without Python and without ONNX Runtime. Round 249.
//
// What the network sees and does is what its trainer gives it and makes of it, rebuilt here from its description, not
// from its code (tools/protomotions/README.md): the bodies of the figure seen from its root, turned so that the root
// looks ahead, and the same of the motion one decision ahead, the height of the root over the ground and what the
// network gave out the decision before, and for a network that learnt with them the poses of the motion two and three
// decisions ahead, see nbTracker::poses; the numbers normalized with the mean and spread the training measured; layers
// of weights with a ramp between them; the output bent into -1 to 1 and spread over the range of every joint, or, for a
// network of version 2 of the file, turning every joint on from where the motion has it. The joints
// then go there as the simulator of the training drives them, tools/protomotions/sim/nebenan_sim.c: the springs of
// Box3D with the strength, damping and armature the training gave them, toward the targets of the joints.
//
// Deterministic as the rest of the library: every sum in a fixed order, no fused multiply-add (the library is built
// with -ffp-contract=off), and the functions the network needs beyond the four rules computed here from their series,
// not by the libm, whose results differ between systems. The trainer computes with the functions of its platform, so
// the library and the trainer differ in the last digits; tools/protomotions/check_tracker.py measures by how much.
//
// The trainer has x ahead, y left and z up, the library y up and z ahead: a vector (x, y, z) of the library is (z, x,
// y) there, as in nebenan_sim.c.

#include "figure.h"

#include "core.h"
#include "world.h"

#include "nebenan/nebenan.h"

#include <math.h>
#include <stdint.h>
#include <string.h>

#define NB_TRACK_MAX_LAYERS 16

// Thirteen numbers a body: place, rotation as x y z w, velocity, angular velocity
#define NB_TRACK_BODY 13

// Following its animation, behind the network the targets of shoulder and elbow turn a little toward where the hand of
// the animation is, and those of hip and knee toward its foot, by these shares of the error at the end of the limb, see
// nbTrackReachTurn. Taken from tracking-v4-astra, where it helped a network follow recordings, and measured after the
// banks with training 5 in December 2026: on fresh seeds, with the mean of four checkpoints, a third fewer falls.
#define NB_TRACK_REACH_HAND 0.8f
#define NB_TRACK_REACH_FOOT 0.45f

// Following its animation and close to it, behind the network the targets of the joints of trunk, neck, head and arms
// turn a little toward the angle the joint has in the animation as well, by these shares of how far the joint is off
// and by no more than NB_TRACK_FOLLOW_TURN radians, see nbTrackFollowTurn: fully where no bone is further than
// NB_TRACK_FOLLOW_NEAR meters from the animation, now or three decisions on, not at all from NB_TRACK_FOLLOW_FAR, and
// back on over half a second, see nbTrackFollowWeight. One part of the feedback of tracking-v4-astra, where it helped a
// network follow recordings; measured after the banks with training 5 in December 2026, on seeds it was not chosen
// on, the farthest bone is 1 cm closer to the animation with it and the figure falls as often. The legs stay without:
// with them it fell more often under the steering of a gamepad. So does the larger error that feedback showed the
// network, which made the feet slide.
#define NB_TRACK_FOLLOW_TRUNK 0.15f
#define NB_TRACK_FOLLOW_ARM 0.75f
#define NB_TRACK_FOLLOW_TURN 0.25f
#define NB_TRACK_FOLLOW_NEAR 0.16f
#define NB_TRACK_FOLLOW_FAR 0.36f

// How far a bone of a figure that follows its animation may be from where the network sent it, in meters: as far as
// ProtoMotions lets the body go before it ends an episode of the training, round 251. Since December 2026 the figure
// falls only where a bone stays past it for NB_TRACK_HOLD seconds, or at once where its anchor bone goes past it or any
// bone past NB_TRACK_FAR: in a fifth of a second the network caught most bodies again, and half the falls after the
// banks were such. With the network of training 6 it holds 0.3 s: on eight seeds of 144 motions of 30 s after 12 banks
// the figure then fell 5 times steered as by a gamepad and 5 times steered at random instead of 13 and 7 times, the
// bones on average and at worst as far off as before. Beyond NB_TRACK_FAR the network never learned to act. Since 14
// December 2026 the bones of the arms of the humanoid do not count: a hit on a forearm knocks the hand half a meter off
// while the figure stands, and the rule made it fall after three of four such hits of 80 N s, in four of five of them
// upright (its head within 25 degrees above its pelvis, the pelvis above 0.7 m). Without the arms it fell after 13 and
// 8 % of them steered by a gamepad and at random, after hits on the chest and the upper arm as often as before, and
// without hits not once either way (the network of training 6, 12 banks, two seeds, 12 motions of 30 s). With the
// network of training 5 and no hits, leaving the arms out had changed the falls both ways. Since the same day the
// decision after a catch measures the bones against the pose the animation caught, see nbTrackKeep: 540 of 561 falls
// by NB_TRACK_FAR of a figure that stood upright after hits on the forearm came in that decision, measured against the
// aim from before the catch, the foot mostly within 0.3 m of the pose caught. After hits of 80 N s at five places the
// figure stands 2 s later after 1 to 10 percentage points more of them, confirmed on fresh seeds, and without hits it
// falls as rarely. The feet or legs out of NB_TRACK_FAR, or NB_TRACK_FAR at 1.0 m, helped less or kept figures that
// lie on the ground longer in the network; see tools/protomotions/README.md. A body caught leaning far over is measured
// against the aim from before, see NB_TRACK_CATCH_UPRIGHT. A catch starts the NB_TRACK_HOLD
// seconds anew: a figure the animation catches again and again, its pelvis high, does not fall by that rule. Letting
// them run on through a catch changed no measure by more than 0.2 percentage points after hits at five places, and
// nothing without hits: the rule took 0 to 6 of 1100 to 2200 falls, NB_TRACK_FAR and the anchor the others.
#define NB_TRACK_LOST 0.5f
#define NB_TRACK_HOLD 0.3f
#define NB_TRACK_FAR 0.75f

// The decision after a catch measures the bones against the pose caught only where the head of the humanoid stands
// within 75 degrees of straight above its pelvis, the cosine of that here; a body caught leaning farther over is
// measured against the aim from before the catch, see nbTrackKeep. The catch takes the pose of the body itself, so
// measured against it a falling body was never off, and the animation caught it every 0.1 s until its pelvis was low,
// see NB_MATCH_CATCH_LOW: it fell late, low and fast. With the network of training 6 after hits of 80 N s at the center
// of the chest, on the chest the way of the library and on the forearm (12 banks, as by a gamepad and at random, four
// fresh seeds of 12 motions of 30 s), measured against the pose caught at any lean the upper body was down 0.26 to
// 0.30 s after the fall began and the head came down first in 38 to 55 % of the falls; with the limit after 0.34 to
// 0.45 s and in 26 to 34 %, the hands first more often. The figure fell after 0.5 fewer to 2.8 percentage points more
// of the hits and stood as its animation 2 s later as often within 2.3 points, its head hit 0 to 0.2 m/s faster. Of the
// bodies caught past 75 degrees 83 to 92 % fell within 1.5 s anyway. Limits of 30, 45 and 60 degrees, or measuring only
// the first of the catches in a row against its pose, made it fall after up to 6 points more of the hits. Before 14
// December 2026 every decision after a catch measured against the old aim, see NB_TRACK_FAR; see the README of
// tools/protomotions.
#define NB_TRACK_CATCH_UPRIGHT 0.258819073f

// The ghost goes after the bones with its short half-life as the bone farthest from where it was sent gets from the
// first of these to the second, in meters, see nbTrackPullWeight and NB_TRACK_PULL in figure_steer.c
#define NB_TRACK_PULL_NEAR 0.3f
#define NB_TRACK_PULL_FAR 0.45f

// A figure that follows its animation after a bank may go back to it, see nbFigure_StopTracking, where it is calm: where
// at every decision for NB_TRACK_CALM_TIME seconds every bone and the anchor bone were within NB_TRACK_CALM_NEAR meters
// of where the decision before sent them, F103 E4, 13 December 2026. With the network of training 6, asked every 3 s on
// twelve styles, it went back at once in the median for ten styles. Within 0.15 m it went back as smoothly in the
// neutral style but waited 0.4 s in the median and 2.5 to 6.5 s at the 95th percentile, within 0.1 m up to 30 s, see
// the README of tools/protomotions.
#define NB_TRACK_CALM_NEAR 0.2f
#define NB_TRACK_CALM_TIME 0.5f

struct nbTracker
{
	int bones;
	int dofs;
	int inputs;
	int anchor;

	// How many poses of its motion the network sees: the one a decision ahead, and up to NB_TRACK_LEAD of the decisions
	// after it, which the ghost of a figure that follows its animation has shown by then. The file tells it by the
	// number of its inputs, see nbTrackInputs.
	int poses;

	int layerCount;
	int widest;
	int sizes[NB_TRACK_MAX_LAYERS + 1];

	// The decisions a second, how far a normalized input may go, and how high above the first frame of its motion a
	// figure starts, as the training put it there
	float controlHz;
	float clamp;
	float lift;

	const float* mean;
	const float* spread;
	const float* offset;
	const float* scale;

	// The springs of the joints, one value a bone, as the training set them
	const float* hertz;
	const float* ratio;
	const float* torque;
	const float* armature;

	// The weights of a layer for every input in turn, all its outputs next to each other, then its biases
	const float* weights[NB_TRACK_MAX_LAYERS];
	const float* biases[NB_TRACK_MAX_LAYERS];

	// Version 2 and 4 of the file: what the network gives out turns every joint on from where the motion has it one
	// decision ahead, see nbTrackApply; version 1 and 3 is where the joint goes
	bool residual;

	// Version 3 and 4 of the file: the world and the figure the network learnt in, see nbTrackFitsWorld. The steps a
	// second and the substeps of a step, the pull of gravity down in meters per second squared, the height of the root
	// bone standing, nbFigureDef::standHeight, and the mass of all bones in kilograms. Versions 1 and 2 do not have them.
	bool physics;
	float stepRate;
	float subSteps;
	float gravity;
	float standHeight;
	float mass;

	float* data;
	size_t dataSize;
};

typedef struct nbTrack
{
	const nbTracker* tracker;
	int boneCount;

	// The motion as the program gave it
	b3WorldTransform* transforms;
	b3Vec3* velocities;
	b3Vec3* spins;
	int frameCount;
	float frameRate;
	float groundHeight;

	// The ground straight under the anchor bone where the figure found one before the decision coming, see
	// nbTrackSetGround: the height the network is shown the root over, as the training has it
	float probe;
	bool probed;

	// The decisions taken since the figure began to track, and the seconds since the last
	int decisions;
	float wait;

	// Following the animation of the figure instead of a motion, see nbFigure_TrackAnimation: its poses at the last
	// decisions, oldest first, the oldest the one the bones go after, see NB_TRACK_LEAD and nbTrackKeep, of each the
	// seconds it came after the one before, how far the ghost went after the bones in them, see nbTrackPulled, and the
	// height of the ground under it, and which feet of the animation stood on the ground in it, see
	// nbFigure_GetFeetDown; where the last decision sent every bone, how far the bone farthest from there was
	// at the decision after, and where the anchor bone was from there, see nbTrackDrift
	bool animation;
	b3WorldTransform* ahead;
	float aheadTime[NB_TRACK_LEAD + 1];
	b3Vec3 aheadPulled[NB_TRACK_LEAD + 1];
	float aheadGround[NB_TRACK_LEAD + 1];
	bool aheadDown[NB_TRACK_LEAD + 1][2];
	int aheadCount;
	b3WorldTransform* aimed;
	bool hasAimed;
	float error;
	b3Vec3 drift;
	// The same distance with the arms of the humanoid left out, which the figure falls by, see NB_TRACK_LOST
	float lostError;
	// The velocity the ghost had over its last update to go after the bones, see nbTrackPulled, and since the last pose
	// kept the seconds the animation went on and how far the ghost went after the bones
	b3Vec3 pulled;
	float moved;
	b3Vec3 pulledWay;

	// How long a bone has been past NB_TRACK_LOST, in seconds, see nbTrackLost
	float lostTime;
	// How long every bone has stayed within NB_TRACK_CALM_NEAR of where the decision before sent it, see nbTrackCalm
	float calm;
	// Whether the animation caught the body since the last decision: then the poses kept ahead are the newest at the
	// next one, see nbTrackCaught
	bool caught;

	// How much of the turn toward the angles of the animation the joints of trunk and arms take, see nbTrackFollowWeight
	float follow;

	// How much of its short half-life the ghost goes after the bones with, see nbTrackPullWeight
	float pull;

	// Of every joint where its coordinates begin, and the frames of the joint in its two bodies as Box3D keeps them
	int* dofStart;
	b3Quat* frameA;
	b3Quat* frameB;
	bool* boneIsB;

	// Room for one decision: the bodies and the poses of the motion as the network sees them, its inputs, two layers,
	// what it gave out the decision before and now, and the targets of the joints; and where the inputs of a layer are
	// not zero
	float* work;
	size_t workSize;
	float* bodies;
	float* motion;
	float* input;
	float* layers;
	float* previous;
	float* action;
	float* targets;
	int* nonzero;
	int nonzeroCount;
} nbTrack;

//----------------------------------------------------------------------------------------------------------------------
// The functions beyond the four rules, from their series

// e to the power of y for y from 0 to 18: y split into a multiple of the logarithm of 2 and a rest of at most half of
// it, the rest by its series to the tenth power
static float nbTrackExp( float y )
{
	int k = (int)( y * 1.44269504f + 0.5f );
	float r = ( y - (float)k * 0.693145751953125f ) - (float)k * 1.42860682e-6f;
	float p = 1.0f + r * ( 1.0f / 9.0f + r * ( 1.0f / 90.0f ) );
	p = 1.0f + r * ( 1.0f / 8.0f ) * p;
	p = 1.0f + r * ( 1.0f / 7.0f ) * p;
	p = 1.0f + r * ( 1.0f / 6.0f ) * p;
	p = 1.0f + r * ( 1.0f / 5.0f ) * p;
	p = 1.0f + r * ( 1.0f / 4.0f ) * p;
	p = 1.0f + r * ( 1.0f / 3.0f ) * p;
	p = 1.0f + r * ( 1.0f / 2.0f ) * p;
	p = 1.0f + r * p;
	return p * (float)( 1 << k );
}

// The hyperbolic tangent; past 9 it is 1 in single precision
static float nbTrackTanh( float x )
{
	float a = b3AbsFloat( x );
	if ( a > 9.0f )
	{
		return x < 0.0f ? -1.0f : 1.0f;
	}
	float t = 1.0f - 2.0f / ( nbTrackExp( 2.0f * a ) + 1.0f );
	return x < 0.0f ? -t : t;
}

// Cosine and sine: the angle less a multiple of a quarter turn, at most an eighth of a turn, by their series to the
// thirteenth and fourteenth power. The quarter turn in two parts keeps the rest exact for angles of a few turns.
static b3CosSin nbTrackCosSin( float x )
{
	float q = x * 0.636619772f;
	int k = (int)( q < 0.0f ? q - 0.5f : q + 0.5f );
	float y = ( x - (float)k * 1.57079625129699707f ) - (float)k * 7.54978995e-8f;
	float y2 = y * y;
	float s = 1.0f / 6227020800.0f;
	s = 1.0f / 39916800.0f - y2 * s;
	s = 1.0f / 362880.0f - y2 * s;
	s = 1.0f / 5040.0f - y2 * s;
	s = 1.0f / 120.0f - y2 * s;
	s = 1.0f / 6.0f - y2 * s;
	s = y - y * y2 * s;
	float c = 1.0f / 87178291200.0f;
	c = 1.0f / 479001600.0f - y2 * c;
	c = 1.0f / 3628800.0f - y2 * c;
	c = 1.0f / 40320.0f - y2 * c;
	c = 1.0f / 720.0f - y2 * c;
	c = 1.0f / 24.0f - y2 * c;
	c = 0.5f - y2 * c;
	c = 1.0f - y2 * c;
	switch ( k & 3 )
	{
		case 0:
			return ( b3CosSin ){ c, s };
		case 1:
			return ( b3CosSin ){ -s, c };
		case 2:
			return ( b3CosSin ){ -c, -s };
		default:
			return ( b3CosSin ){ s, -c };
	}
}

// The angle of the point (x, y), from minus to plus half a turn: the smaller over the larger of the two, past the
// tangent of 15 degrees turned back by 30 degrees, then the series to the fifteenth power
static float nbTrackAtan2( float y, float x )
{
	if ( x == 0.0f && y == 0.0f )
	{
		return 0.0f;
	}
	float ax = b3AbsFloat( x );
	float ay = b3AbsFloat( y );
	float a = b3MinFloat( ax, ay ) / b3MaxFloat( ax, ay );
	float base = 0.0f;
	if ( a > 0.267949194f )
	{
		a = ( a * 1.73205081f - 1.0f ) / ( a + 1.73205081f );
		base = 0.523598776f;
	}
	float s = a * a;
	float r = 1.0f / 15.0f;
	r = 1.0f / 13.0f - s * r;
	r = 1.0f / 11.0f - s * r;
	r = 1.0f / 9.0f - s * r;
	r = 1.0f / 7.0f - s * r;
	r = 1.0f / 5.0f - s * r;
	r = 1.0f / 3.0f - s * r;
	r = base + ( a - a * s * r );
	if ( ay > ax )
	{
		r = 1.57079633f - r;
	}
	if ( x < 0.0f )
	{
		r = 3.14159265f - r;
	}
	return y < 0.0f ? -r : r;
}

//----------------------------------------------------------------------------------------------------------------------
// Rotations as the trainer writes them, x y z w in four numbers, in its order of operations

static void nbTrackRotate( const float* q, const float* v, float* out )
{
	float w = q[3];
	float a = 2.0f * ( w * w ) - 1.0f;
	float cx = q[1] * v[2] - q[2] * v[1];
	float cy = q[2] * v[0] - q[0] * v[2];
	float cz = q[0] * v[1] - q[1] * v[0];
	float d = q[0] * v[0] + q[1] * v[1] + q[2] * v[2];
	out[0] = v[0] * a + cx * w * 2.0f + q[0] * d * 2.0f;
	out[1] = v[1] * a + cy * w * 2.0f + q[1] * d * 2.0f;
	out[2] = v[2] * a + cz * w * 2.0f + q[2] * d * 2.0f;
}

static void nbTrackMultiply( const float* a, const float* b, float* out )
{
	float x1 = a[0], y1 = a[1], z1 = a[2], w1 = a[3];
	float x2 = b[0], y2 = b[1], z2 = b[2], w2 = b[3];
	float ww = ( z1 + x1 ) * ( x2 + y2 );
	float yy = ( w1 - y1 ) * ( w2 + z2 );
	float zz = ( w1 + y1 ) * ( w2 - z2 );
	float xx = ww + yy + zz;
	float qq = 0.5f * ( xx + ( z1 - x1 ) * ( x2 - y2 ) );
	out[3] = qq - ww + ( z1 - y1 ) * ( y2 - z2 );
	out[0] = qq - xx + ( x1 + w1 ) * ( x2 + w2 );
	out[1] = qq - yy + ( w1 - x1 ) * ( y2 + z2 );
	out[2] = qq - zz + ( z1 + y1 ) * ( w2 - x2 );
}

// A rotation as the axes x and z it turns to, six numbers
static float* nbTrackTanNorm( const float* q, float* out )
{
	const float ahead[3] = { 1.0f, 0.0f, 0.0f };
	const float up[3] = { 0.0f, 0.0f, 1.0f };
	nbTrackRotate( q, ahead, out );
	nbTrackRotate( q, up, out + 3 );
	return out + 6;
}

// The turn about z that takes back where a rotation looks along the ground: the half angles from the cosine and sine of
// the heading, each from the formula that stays exact where the other loses digits
static void nbTrackHeadingInverse( const float* q, float* out )
{
	const float ahead[3] = { 1.0f, 0.0f, 0.0f };
	float dir[3];
	nbTrackRotate( q, ahead, dir );
	float length = sqrtf( dir[0] * dir[0] + dir[1] * dir[1] );
	float halfCos = 1.0f, halfSin = 0.0f;
	if ( length > 0.0f )
	{
		float c = dir[0] / length, s = dir[1] / length;
		if ( c >= 0.0f )
		{
			halfCos = sqrtf( 0.5f * ( 1.0f + c ) );
			halfSin = s / ( 2.0f * halfCos );
		}
		else
		{
			halfSin = sqrtf( 0.5f * ( 1.0f - c ) );
			halfSin = s < 0.0f ? -halfSin : halfSin;
			halfCos = s / ( 2.0f * halfSin );
		}
	}
	out[0] = 0.0f;
	out[1] = 0.0f;
	out[2] = -halfSin;
	out[3] = halfCos;
}

static float* nbTrackPut( const float* heading, const float* v, float* out )
{
	nbTrackRotate( heading, v, out );
	return out + 3;
}

static float* nbTrackPutDifference( const float* heading, const float* a, const float* b, float* out )
{
	float d[3] = { a[0] - b[0], a[1] - b[1], a[2] - b[2] };
	nbTrackRotate( heading, d, out );
	return out + 3;
}

//----------------------------------------------------------------------------------------------------------------------
// One decision

// How many numbers a network sees with so many poses of its motion, see nbTrackObserve
static int nbTrackInputs( int bones, int dofs, int poses )
{
	return 1 + 15 * bones - 3 + 24 * bones + dofs + 18 * bones * ( poses - 1 );
}

// Of a pose of the motion the places seen from the root and from each body, and the rotations seen from the root and
// from each body
static float* nbTrackObservePose( const float* heading, const float* root, const float* bodies, const float* pose, int n,
								  float* o )
{
	for ( int i = 0; i < n; ++i )
	{
		o = nbTrackPutDifference( heading, pose + NB_TRACK_BODY * i, root, o );
	}
	for ( int i = 0; i < n; ++i )
	{
		o = nbTrackPutDifference( heading, pose + NB_TRACK_BODY * i, bodies + NB_TRACK_BODY * i, o );
	}
	for ( int i = 0; i < n; ++i )
	{
		float q[4];
		nbTrackMultiply( heading, pose + NB_TRACK_BODY * i + 3, q );
		o = nbTrackTanNorm( q, o );
	}
	for ( int i = 0; i < n; ++i )
	{
		const float* b = bodies + NB_TRACK_BODY * i + 3;
		float back[4] = { -b[0], -b[1], -b[2], b[3] };
		float q[4];
		nbTrackMultiply( back, pose + NB_TRACK_BODY * i + 3, q );
		o = nbTrackTanNorm( q, o );
	}
	return o;
}

// What the network sees, in the order of its trainer: the root over the ground, the other bodies seen from the root, the
// rotations, velocities and angular velocities of all; then of the motion one decision ahead its pose, see
// nbTrackObservePose, and the velocities and angular velocities against those of the bodies; then what the network gave
// out the decision before; and last the later poses of the motion, for a network that sees more than one
static void nbTrackObserve( const nbTracker* t, const float* bodies, const float* motion, float rootHeight, const float* previous,
							float* out )
{
	int n = t->bones;
	const float* root = bodies + NB_TRACK_BODY * t->anchor;
	float heading[4];
	nbTrackHeadingInverse( root + 3, heading );

	float* o = out;
	*o++ = rootHeight;
	for ( int i = 0; i < n; ++i )
	{
		if ( i != t->anchor )
		{
			o = nbTrackPutDifference( heading, bodies + NB_TRACK_BODY * i, root, o );
		}
	}
	for ( int i = 0; i < n; ++i )
	{
		float q[4];
		nbTrackMultiply( heading, bodies + NB_TRACK_BODY * i + 3, q );
		o = nbTrackTanNorm( q, o );
	}
	for ( int i = 0; i < n; ++i )
	{
		o = nbTrackPut( heading, bodies + NB_TRACK_BODY * i + 7, o );
	}
	for ( int i = 0; i < n; ++i )
	{
		o = nbTrackPut( heading, bodies + NB_TRACK_BODY * i + 10, o );
	}

	o = nbTrackObservePose( heading, root, bodies, motion, n, o );
	for ( int i = 0; i < n; ++i )
	{
		o = nbTrackPutDifference( heading, motion + NB_TRACK_BODY * i + 7, bodies + NB_TRACK_BODY * i + 7, o );
	}
	for ( int i = 0; i < n; ++i )
	{
		o = nbTrackPutDifference( heading, motion + NB_TRACK_BODY * i + 10, bodies + NB_TRACK_BODY * i + 10, o );
	}

	memcpy( o, previous, sizeof( float ) * (size_t)t->dofs );
	o += t->dofs;
	for ( int k = 1; k < t->poses; ++k )
	{
		o = nbTrackObservePose( heading, root, bodies, motion + NB_TRACK_BODY * n * k, n, o );
	}
}

// The layers: every input normalized and held within the clamp, then each layer its biases plus every input in turn
// times its weights, a ramp after all but the last. An input of zero, as the ramp gives many, adds nothing and is left
// out, which changes no sum. The inputs that are not zero are gathered first, in their order, and taken four at a
// time: every output still gets its bias and then each product added in turn, the same operations in the same order
// and so the same bits, but is read and written once for four inputs instead of once for each. The sums were what a
// decision waited for, not the weights: all six layers of 1024 of the network of training 6 fit into the cache of a
// Ryzen 7 7800X3D. Nonzero holds as many numbers as the widest layer.
static void nbTrackForward( const nbTracker* t, const float* input, float* layers, float* output, int* nonzero )
{
	float* x = layers;
	float* y = layers + t->widest;
	for ( int i = 0; i < t->inputs; ++i )
	{
		float v = ( input[i] - t->mean[i] ) / t->spread[i];
		x[i] = b3ClampFloat( v, -t->clamp, t->clamp );
	}

	for ( int l = 0; l < t->layerCount; ++l )
	{
		int in = t->sizes[l], out = t->sizes[l + 1];
		bool last = l == t->layerCount - 1;
		float* to = last ? output : y;
		memcpy( to, t->biases[l], sizeof( float ) * (size_t)out );
		const float* w = t->weights[l];
		int count = 0;
		for ( int i = 0; i < in; ++i )
		{
			if ( x[i] != 0.0f )
			{
				nonzero[count++] = i;
			}
		}
		int k = 0;
		for ( ; k + 4 <= count; k += 4 )
		{
			float x0 = x[nonzero[k]], x1 = x[nonzero[k + 1]], x2 = x[nonzero[k + 2]], x3 = x[nonzero[k + 3]];
			const float* r0 = w + (size_t)nonzero[k] * (size_t)out;
			const float* r1 = w + (size_t)nonzero[k + 1] * (size_t)out;
			const float* r2 = w + (size_t)nonzero[k + 2] * (size_t)out;
			const float* r3 = w + (size_t)nonzero[k + 3] * (size_t)out;
			for ( int j = 0; j < out; ++j )
			{
				float sum = to[j];
				sum += x0 * r0[j];
				sum += x1 * r1[j];
				sum += x2 * r2[j];
				sum += x3 * r3[j];
				to[j] = sum;
			}
		}
		for ( ; k < count; ++k )
		{
			float xi = x[nonzero[k]];
			const float* row = w + (size_t)nonzero[k] * (size_t)out;
			for ( int j = 0; j < out; ++j )
			{
				to[j] += xi * row[j];
			}
		}
		if ( last == false )
		{
			for ( int j = 0; j < out; ++j )
			{
				to[j] = to[j] > 0.0f ? to[j] : 0.0f;
			}
			float* swap = x;
			x = y;
			y = swap;
		}
	}
}

// The output bent into -1 to 1 and spread over the range of every joint
static void nbTrackTargets( const nbTracker* t, const float* action, float* targets )
{
	for ( int k = 0; k < t->dofs; ++k )
	{
		targets[k] = t->offset[k] + t->scale[k] * nbTrackTanh( action[k] );
	}
}

//----------------------------------------------------------------------------------------------------------------------
// The network

nbTracker* nbCreateTracker( const void* data, size_t size )
{
	const unsigned char* bytes = data;
	if ( bytes == NULL || size < 40 || memcmp( bytes, "NBTRACK1", 8 ) != 0 )
	{
		return NULL;
	}

	int head[6];
	memcpy( head, bytes + 8, sizeof( head ) );
	int version = head[0], bones = head[1], dofs = head[2], inputs = head[3], anchor = head[4], layerCount = head[5];
	if ( version < 1 || version > 4 || bones != nb_humanoidBoneCount || dofs < 1 || dofs > 3 * bones || anchor < 0 ||
		 anchor >= bones || layerCount < 1 || layerCount > NB_TRACK_MAX_LAYERS )
	{
		return NULL;
	}
	int poses = 1;
	while ( poses <= NB_TRACK_LEAD && inputs != nbTrackInputs( bones, dofs, poses ) )
	{
		poses += 1;
	}
	if ( inputs != nbTrackInputs( bones, dofs, poses ) )
	{
		return NULL;
	}

	size_t at = 8 + sizeof( head );
	int sizes[NB_TRACK_MAX_LAYERS + 1];
	if ( size < at + sizeof( int ) * (size_t)( layerCount + 1 ) )
	{
		return NULL;
	}
	memcpy( sizes, bytes + at, sizeof( int ) * (size_t)( layerCount + 1 ) );
	at += sizeof( int ) * (size_t)( layerCount + 1 );
	if ( sizes[0] != inputs || sizes[layerCount] != dofs )
	{
		return NULL;
	}

	bool physics = version >= 3;
	size_t floats = 3 + ( physics ? 5 : 0 ) + 2 * (size_t)inputs + 2 * (size_t)dofs + 4 * (size_t)bones;
	int widest = inputs;
	for ( int l = 0; l < layerCount; ++l )
	{
		if ( sizes[l + 1] < 1 || sizes[l + 1] > 65536 )
		{
			return NULL;
		}
		floats += (size_t)sizes[l] * (size_t)sizes[l + 1] + (size_t)sizes[l + 1];
		widest = b3MaxInt( widest, sizes[l + 1] );
	}
	if ( size != at + sizeof( float ) * floats )
	{
		return NULL;
	}

	nbTracker* t = nbAlloc( sizeof( nbTracker ) );
	memset( t, 0, sizeof( nbTracker ) );
	t->bones = bones;
	t->residual = version == 2 || version == 4;
	t->physics = physics;
	t->dofs = dofs;
	t->inputs = inputs;
	t->anchor = anchor;
	t->poses = poses;
	t->layerCount = layerCount;
	t->widest = widest;
	memcpy( t->sizes, sizes, sizeof( int ) * (size_t)( layerCount + 1 ) );
	t->dataSize = sizeof( float ) * floats;
	t->data = nbAlloc( t->dataSize );
	memcpy( t->data, bytes + at, t->dataSize );

	const float* p = t->data;
	t->controlHz = p[0];
	t->clamp = p[1];
	t->lift = p[2];
	p += 3;
	if ( physics )
	{
		t->stepRate = p[0];
		t->subSteps = p[1];
		t->gravity = p[2];
		t->standHeight = p[3];
		t->mass = p[4];
		p += 5;
	}
	t->mean = p;
	p += inputs;
	t->spread = p;
	p += inputs;
	t->offset = p;
	p += dofs;
	t->scale = p;
	p += dofs;
	t->hertz = p;
	p += bones;
	t->ratio = p;
	p += bones;
	t->torque = p;
	p += bones;
	t->armature = p;
	p += bones;
	for ( int l = 0; l < layerCount; ++l )
	{
		t->weights[l] = p;
		p += (size_t)sizes[l] * (size_t)sizes[l + 1];
		t->biases[l] = p;
		p += sizes[l + 1];
	}

	bool valid = t->controlHz > 0.0f && t->clamp > 0.0f && t->lift >= 0.0f && t->lift < 1.0f;
	valid = valid && ( physics == false || ( t->stepRate > 0.0f && t->subSteps >= 1.0f && t->gravity > 0.0f &&
											  t->standHeight > 0.0f && t->mass > 0.0f ) );
	// A network of version 2 turns the joints on from the motion: an offset would turn every joint on for good
	for ( int k = 0; t->residual && k < dofs; ++k )
	{
		valid = valid && t->offset[k] == 0.0f;
	}
	for ( int i = 0; i < inputs; ++i )
	{
		valid = valid && t->spread[i] > 0.0f;
	}
	if ( valid == false )
	{
		nbDestroyTracker( t );
		return NULL;
	}
	return t;
}

void nbDestroyTracker( nbTracker* tracker )
{
	if ( tracker == NULL )
	{
		return;
	}
	nbFree( tracker->data, tracker->dataSize );
	nbFree( tracker, sizeof( nbTracker ) );
}

int nbTracker_GetDofCount( const nbTracker* tracker )
{
	return tracker == NULL ? 0 : tracker->dofs;
}

int nbTracker_GetInputCount( const nbTracker* tracker )
{
	return tracker == NULL ? 0 : tracker->inputs;
}

nbTrackerInfo nbTracker_GetInfo( const nbTracker* tracker )
{
	nbTrackerInfo info;
	memset( &info, 0, sizeof( info ) );
	if ( tracker == NULL )
	{
		return info;
	}
	info.dofCount = tracker->dofs;
	info.inputCount = tracker->inputs;
	info.poseCount = tracker->poses;
	info.residual = tracker->residual;
	info.physics = tracker->physics;
	if ( tracker->physics )
	{
		info.stepRate = tracker->stepRate;
		info.subSteps = (int)tracker->subSteps;
		info.gravity = tracker->gravity;
		info.standHeight = tracker->standHeight;
		info.mass = tracker->mass;
	}
	return info;
}

void nbTracker_Act( const nbTracker* tracker, const float* bodies, const float* motion, float groundHeight, const float* previous,
					float* observation, float* action, float* targets )
{
	if ( tracker == NULL || bodies == NULL || motion == NULL || previous == NULL )
	{
		return;
	}
	const nbTracker* t = tracker;
	size_t size = sizeof( float ) * ( (size_t)t->inputs + 2 * (size_t)t->widest + 2 * (size_t)t->dofs );
	float* work = nbAlloc( size );
	float* input = work;
	float* layers = input + t->inputs;
	float* out = layers + 2 * t->widest;
	float* joints = out + t->dofs;
	int* nonzero = nbAlloc( sizeof( int ) * (size_t)t->widest );
	nbTrackObserve( t, bodies, motion, bodies[NB_TRACK_BODY * t->anchor + 2] - groundHeight, previous, input );
	nbTrackForward( t, input, layers, out, nonzero );
	nbFree( nonzero, sizeof( int ) * (size_t)t->widest );
	nbTrackTargets( t, out, joints );
	if ( observation != NULL )
	{
		memcpy( observation, input, sizeof( float ) * (size_t)t->inputs );
	}
	if ( action != NULL )
	{
		memcpy( action, out, sizeof( float ) * (size_t)t->dofs );
	}
	if ( targets != NULL )
	{
		memcpy( targets, joints, sizeof( float ) * (size_t)t->dofs );
	}
	nbFree( work, size );
}

//----------------------------------------------------------------------------------------------------------------------
// A tracked figure

static int nbTrackDofs( const nbBone* bone )
{
	return bone->joint == nb_hingeJoint ? 1 : bone->joint == nb_ballJoint ? 3 : 0;
}

// A vector of the library in the axes of the trainer
static float* nbTrackTurn( b3Vec3 v, float* out )
{
	out[0] = v.z;
	out[1] = v.x;
	out[2] = v.y;
	return out + 3;
}

// The thirteen numbers of a body seen from a place, in the axes of the trainer
static void nbTrackBody( b3Pos origin, b3WorldTransform transform, b3Vec3 velocity, b3Vec3 spin, float* out )
{
	float* o = nbTrackTurn( b3SubPos( transform.p, origin ), out );
	o = nbTrackTurn( transform.q.v, o );
	*o++ = transform.q.s;
	o = nbTrackTurn( velocity, o );
	nbTrackTurn( spin, o );
}

// The rotation of a rotation vector of the library, its axis times its angle
static b3Quat nbTrackFromVector( b3Vec3 v )
{
	float angle = b3Length( v );
	if ( angle < 1.0e-9f )
	{
		return b3NormalizeQuat( ( b3Quat ){ b3MulSV( 0.5f, v ), 1.0f } );
	}
	b3CosSin cs = nbTrackCosSin( 0.5f * angle );
	return ( b3Quat ){ b3MulSV( cs.sine / angle, v ), cs.cosine };
}

// A rotation of a body as the network sees it, in the axes of the library
static b3Quat nbTrackBodyRotation( const float* bodies, int bone )
{
	const float* q = bodies + NB_TRACK_BODY * bone + 3;
	return ( b3Quat ){ { q[1], q[2], q[0] }, q[3] };
}

// A place of a body as the network sees it, from the anchor bone, in the axes of the library
static b3Vec3 nbTrackPlace( const float* bodies, int bone )
{
	const float* v = bodies + NB_TRACK_BODY * bone;
	return ( b3Vec3 ){ v[1], v[2], v[0] };
}

b3Vec3 nbTrackReachTurn( b3Vec3 lever, b3Vec3 endError, b3Vec3 jointError, float gain )
{
	b3Vec3 error = b3MulAdd( endError, -0.75f, jointError );
	b3Vec3 turn = b3MulSV( gain / ( b3Dot( lever, lever ) + 0.04f ), b3Cross( lever, error ) );
	float angle = b3Length( turn );
	return angle > 0.26f ? b3MulSV( 0.26f / angle, turn ) : turn;
}

// The target of a joint of an arm or a leg turned so that the end of the limb comes closer to where it is in the
// animation, see nbTrackReachTurn. The spring and its torque stay as they are.
static b3Quat nbTrackReachTarget( const nbFigure* f, const nbTrack* track, int bone, b3Quat target )
{
	int end;
	switch ( bone )
	{
		case nb_humanoidUpperArmLeft:
		case nb_humanoidForearmLeft:
			end = nb_humanoidHandLeft;
			break;
		case nb_humanoidUpperArmRight:
		case nb_humanoidForearmRight:
			end = nb_humanoidHandRight;
			break;
		case nb_humanoidThighLeft:
		case nb_humanoidShinLeft:
			end = nb_humanoidFootLeft;
			break;
		case nb_humanoidThighRight:
		case nb_humanoidShinRight:
			end = nb_humanoidFootRight;
			break;
		default:
			return target;
	}
	if ( f->bones[end].parent != end - 1 || f->bones[end - 1].parent != end - 2 )
	{
		return target;
	}
	float gain = end == nb_humanoidHandLeft || end == nb_humanoidHandRight ? NB_TRACK_REACH_HAND : NB_TRACK_REACH_FOOT;
	b3Vec3 now = nbTrackPlace( track->bodies, end );
	b3Vec3 joint = nbTrackPlace( track->bodies, bone );
	b3Vec3 turn = nbTrackReachTurn( b3Sub( now, joint ), b3Sub( nbTrackPlace( track->motion, end ), now ),
									b3Sub( nbTrackPlace( track->motion, bone ), joint ), gain );

	// The turn in the first frame of the joint, against it where the bone is the first body of the joint
	int bodyA = track->boneIsB[bone] ? f->bones[bone].parent : bone;
	b3Quat frame = b3MulQuat( nbTrackBodyRotation( track->bodies, bodyA ), track->frameA[bone] );
	b3Vec3 local = b3InvRotateVector( frame, turn );
	if ( track->boneIsB[bone] == false )
	{
		local = b3Neg( local );
	}
	return b3NormalizeQuat( b3MulQuat( nbTrackFromVector( local ), target ) );
}

float nbTrackFollowWeight( float farthest, float before, float period )
{
	float weight =
		b3ClampFloat( ( NB_TRACK_FOLLOW_FAR - farthest ) / ( NB_TRACK_FOLLOW_FAR - NB_TRACK_FOLLOW_NEAR ), 0.0f, 1.0f );
	return b3MinFloat( weight * weight * ( 3.0f - 2.0f * weight ), before + 2.0f * period );
}

b3Quat nbTrackFollowTurn( b3Quat current, b3Quat reference, float share )
{
	b3Quat gap = b3NormalizeQuat( b3MulQuat( reference, b3Conjugate( current ) ) );
	if ( gap.s < 0.0f )
	{
		gap = b3NegateQuat( gap );
	}
	float halfAngle = nbTrackAtan2( b3Length( gap.v ), gap.s );
	if ( halfAngle > 0.0f )
	{
		share = b3MinFloat( share, 0.5f * NB_TRACK_FOLLOW_TURN / halfAngle );
	}
	return b3NLerp( b3Quat_identity, gap, share );
}

// How far the bone farthest from the animation is from it, now or three decisions on as the bones and the animation
// move: the animation is one decision ahead of the bones, see nbTrackDecide
static float nbTrackFollowFarthest( const nbTrack* track, float period )
{
	float farthest = 0.0f;
	for ( int i = 0; i < track->boneCount; ++i )
	{
		const float* reference = track->motion + NB_TRACK_BODY * i;
		const float* current = track->bodies + NB_TRACK_BODY * i;
		float now = 0.0f, later = 0.0f;
		for ( int axis = 0; axis < 3; ++axis )
		{
			float error = ( reference[axis] - current[axis] ) - period * reference[7 + axis];
			float ahead = error + 3.0f * period * ( reference[7 + axis] - current[7 + axis] );
			now += error * error;
			later += ahead * ahead;
		}
		farthest = b3MaxFloat( farthest, b3MaxFloat( now, later ) );
	}
	return sqrtf( farthest );
}

// The share of how far its joint is off that the target of a bone takes, see NB_TRACK_FOLLOW_TRUNK
static float nbTrackFollowShare( int bone )
{
	switch ( bone )
	{
		case nb_humanoidBelly:
		case nb_humanoidRibs:
		case nb_humanoidLowerChest:
		case nb_humanoidChest:
		case nb_humanoidNeck:
		case nb_humanoidHead:
			return NB_TRACK_FOLLOW_TRUNK;
		case nb_humanoidUpperArmLeft:
		case nb_humanoidForearmLeft:
		case nb_humanoidHandLeft:
		case nb_humanoidUpperArmRight:
		case nb_humanoidForearmRight:
		case nb_humanoidHandRight:
			return NB_TRACK_FOLLOW_ARM;
		default:
			return 0.0f;
	}
}

// The rotation of a joint as Box3D counts it, its second frame against its first, of the bodies as the network sees them
static b3Quat nbTrackJointRotation( const nbTrack* track, const float* bodies, int parent, int bone )
{
	b3Quat relative = b3InvMulQuat( nbTrackBodyRotation( bodies, parent ), nbTrackBodyRotation( bodies, bone ) );
	b3Quat across = track->boneIsB[bone] ? relative : b3Conjugate( relative );
	return b3NormalizeQuat( b3MulQuat( b3InvMulQuat( track->frameA[bone], across ), track->frameB[bone] ) );
}

// The springs pull every joint toward its target: the coordinates of the joint in the frame of its bone at rest, a hinge
// its angle about the z axis of its joint frame, a ball joint a rotation vector, turned into what Box3D pulls the
// second frame of the joint toward against its first, as nebenan_sim.c does for the training
static void nbTrackApply( nbFigure* f, const nbTrack* track, const float* targets )
{
	for ( int i = 1; i < f->boneCount; ++i )
	{
		const nbBone* bone = f->bones + i;
		int dofs = nbTrackDofs( bone );
		if ( dofs == 0 )
		{
			continue;
		}
		const float* dof = targets + track->dofStart[i];
		b3Vec3 vector = dofs == 1 ? b3MulSV( dof[0], b3RotateVector( bone->jointFrame, ( b3Vec3 ){ 0.0f, 0.0f, 1.0f } ) )
								  : ( b3Vec3 ){ dof[1], dof[2], dof[0] };
		// A network of version 2 turns the joint on from where the motion has it, the bone against its parent, as
		// nbsim_set_targets_on does for its training. A motion has the rotation of each body with a sign of its own,
		// and the angle of a hinge is counted from that sign, a full turn off with the other one: the sign of the bone
		// at rest, which a network of version 1 always starts from.
		b3Quat from = bone->rest.q;
		if ( track->tracker->residual )
		{
			from = b3InvMulQuat( nbTrackBodyRotation( track->motion, bone->parent ), nbTrackBodyRotation( track->motion, i ) );
			if ( b3DotQuat( from, bone->rest.q ) < 0.0f )
			{
				from = b3NegateQuat( from );
			}
		}
		b3Quat turned = b3MulQuat( from, nbTrackFromVector( vector ) );
		b3Quat across = track->boneIsB[i] ? turned : b3Conjugate( turned );
		b3Quat target =
			b3NormalizeQuat( b3MulQuat( b3MulQuat( b3Conjugate( track->frameA[i] ), across ), track->frameB[i] ) );
		if ( track->animation )
		{
			float share = f->trackFollowOff ? 0.0f : track->follow * nbTrackFollowShare( i );
			if ( share > 0.0f )
			{
				b3Quat turn = nbTrackFollowTurn( nbTrackJointRotation( track, track->bodies, bone->parent, i ),
												 nbTrackJointRotation( track, track->motion, bone->parent, i ), share );
				target = b3NormalizeQuat( b3MulQuat( turn, target ) );
			}
			if ( f->trackReachOff == false )
			{
				target = nbTrackReachTarget( f, track, i, target );
			}
		}
		if ( dofs == 1 )
		{
			b3RevoluteJoint_SetTargetAngle( bone->jointId, 2.0f * nbTrackAtan2( target.v.z, target.s ) );
		}
		else
		{
			b3SphericalJoint_SetTargetRotation( bone->jointId, target );
		}
	}
}

// The motion at a time since the figure began to track: between two frames the places in a line and the rotations by
// the shorter way, normalized; past the end the last frame, standing still
static void nbTrackSample( const nbTrack* track, double seconds, int bone, b3WorldTransform* transform, b3Vec3* velocity,
						   b3Vec3* spin )
{
	double x = seconds * (double)track->frameRate;
	double nearest = (double)(int64_t)( x + 0.5 );
	if ( x - nearest < 1.0e-6 && nearest - x < 1.0e-6 )
	{
		x = nearest;
	}
	int last = track->frameCount - 1;
	int k = (int)x;
	if ( k >= last )
	{
		*transform = track->transforms[(size_t)last * track->boneCount + bone];
		*velocity = b3Vec3_zero;
		*spin = b3Vec3_zero;
		return;
	}
	float a = (float)( x - (double)k );
	size_t i0 = (size_t)k * track->boneCount + bone, i1 = i0 + track->boneCount;
	if ( a == 0.0f )
	{
		*transform = track->transforms[i0];
		*velocity = track->velocities[i0];
		*spin = track->spins[i0];
		return;
	}
	b3WorldTransform t0 = track->transforms[i0], t1 = track->transforms[i1];
	b3Vec3 step = b3SubPos( t1.p, t0.p );
	transform->p = b3OffsetPos( t0.p, b3MulSV( a, step ) );
	b3Quat q1 = t1.q;
	if ( t0.q.s * q1.s + b3Dot( t0.q.v, q1.v ) < 0.0f )
	{
		q1 = ( b3Quat ){ b3Neg( q1.v ), -q1.s };
	}
	transform->q = b3NormalizeQuat(
		( b3Quat ){ b3Lerp( t0.q.v, q1.v, a ), ( 1.0f - a ) * t0.q.s + a * q1.s } );
	*velocity = b3Lerp( track->velocities[i0], track->velocities[i1], a );
	*spin = b3Lerp( track->spins[i0], track->spins[i1], a );
}

// The velocity of the origin of a bone, where Box3D has that of its center of mass
static b3Vec3 nbTrackOriginVelocity( b3BodyId body )
{
	b3Vec3 spin = b3Body_GetAngularVelocity( body );
	b3Vec3 arm = b3SubPos( b3Body_GetWorldCenter( body ), b3Body_GetPosition( body ) );
	return b3Sub( b3Body_GetLinearVelocity( body ), b3Cross( spin, arm ) );
}

static b3Vec3 nbTrackTurnRate( b3Quat from, b3Quat to, float seconds );

// The velocity and the spin of a bone in the pose of the animation the bones go after: how the animation goes on from
// there to the poses kept after it, of those the least for the velocity and for the spin, as the motions of a training
// have theirs, see NB_TRACK_LEAD, without what the ghost went after the bones on the way, see nbTrackPulled
static void nbTrackGoesOn( const nbTrack* track, int bone, b3Vec3* velocity, b3Vec3* spin )
{
	*velocity = b3Vec3_zero;
	*spin = b3Vec3_zero;
	const b3WorldTransform* from = track->ahead + bone;
	float seconds = 0.0f, least = 0.0f, leastSpin = 0.0f;
	b3Vec3 pulled = b3Vec3_zero;
	bool any = false;
	for ( int k = 1; k < track->aheadCount; ++k )
	{
		seconds += track->aheadTime[k];
		pulled = b3Add( pulled, track->aheadPulled[k] );
		if ( seconds <= 0.0f )
		{
			continue;
		}
		const b3WorldTransform* to = track->ahead + (size_t)k * (size_t)track->boneCount + bone;
		b3Vec3 v = b3MulSV( 1.0f / seconds, b3Sub( b3SubPos( to->p, from->p ), pulled ) );
		b3Vec3 w = nbTrackTurnRate( from->q, to->q, seconds );
		float speed = b3Length( v ), turn = b3Length( w );
		if ( any == false || speed < least )
		{
			*velocity = v;
			least = speed;
		}
		if ( any == false || turn < leastSpin )
		{
			*spin = w;
			leastSpin = turn;
		}
		any = true;
	}
}

// Where the animation has a bone some decisions after the pose the bones go after, the newest pose where it does not
// keep so many yet, without what the ghost went after the bones on the way, see nbTrackPulled. The velocity shown with
// the pose the bones go after leaves that out too, see nbTrackGoesOn, and in a training all poses of a motion go after
// its figure at once, see tools/protomotions/sim/nebenan/residual.py.
static b3WorldTransform nbTrackLater( const nbTrack* track, int bone, int decisions )
{
	int at = b3MinInt( decisions, track->aheadCount - 1 );
	b3Vec3 pulled = b3Vec3_zero;
	for ( int k = 1; k <= at; ++k )
	{
		pulled = b3Add( pulled, track->aheadPulled[k] );
	}
	b3WorldTransform later = track->ahead[(size_t)at * (size_t)track->boneCount + (size_t)bone];
	later.p = b3OffsetPos( later.p, b3Neg( pulled ) );
	return later;
}

// The network decides: what it sees of the bodies now and of the motion one decision ahead, what it gives out, where the
// joints go. Following the animation, the motion one decision ahead is the oldest pose kept of the animation, which
// was that far ahead of the bodies then and has gone on NB_TRACK_LEAD decisions since, see nbFigure_TrackAnimation, with
// how it goes on from there, over the ground the animation stood on there, and how far the bones are from where the
// decision before sent them is the error. A network that sees more poses is shown those kept after that one, see
// nbTrackLater, and of a motion those of the decisions after; their velocities it does not see.
// In three parts, so that the networks of all figures that decide in an update think at once, see nbUpdateFigures, F103
// E5: what the network sees, which reads the bodies and the motion; the network itself, which reads only what it saw and
// its weights and writes only the room of its own figure, on any thread; and where the joints go from what it gave out.
static void nbTrackSee( nbFigure* f, nbTrack* track )
{
	const nbTracker* t = track->tracker;
	b3Pos origin = b3Body_GetPosition( f->bones[t->anchor].bodyId );
	double ahead = (double)( track->decisions + 1 ) / (double)t->controlHz;
	float farthest = 0.0f;
	float farthestKept = 0.0f;
	bool humanoid = f->boneCount == nb_humanoidBoneCount;
	for ( int i = 0; i < f->boneCount; ++i )
	{
		b3BodyId body = f->bones[i].bodyId;
		b3WorldTransform now = b3Body_GetTransform( body );
		nbTrackBody( origin, now, nbTrackOriginVelocity( body ), b3Body_GetAngularVelocity( body ),
					 track->bodies + NB_TRACK_BODY * i );
		b3WorldTransform transform;
		b3Vec3 velocity, spin;
		if ( track->animation )
		{
			if ( track->hasAimed )
			{
				float off = b3Length( b3SubPos( now.p, track->aimed[i].p ) );
				farthest = b3MaxFloat( farthest, off );
				bool arm = humanoid && nb_humanoidUpperArmLeft <= i && i <= nb_humanoidHandRight;
				farthestKept = arm ? farthestKept : b3MaxFloat( farthestKept, off );
				if ( i == t->anchor )
				{
					track->drift = b3SubPos( now.p, track->aimed[i].p );
				}
			}
			transform = track->ahead[i];
			nbTrackGoesOn( track, i, &velocity, &spin );
			track->aimed[i] = transform;
		}
		else
		{
			nbTrackSample( track, ahead, i, &transform, &velocity, &spin );
		}
		nbTrackBody( origin, transform, velocity, spin, track->motion + NB_TRACK_BODY * i );
		for ( int k = 1; k < t->poses; ++k )
		{
			if ( track->animation )
			{
				transform = nbTrackLater( track, i, k );
			}
			else
			{
				double later = (double)( track->decisions + 1 + k ) / (double)t->controlHz;
				nbTrackSample( track, later, i, &transform, &velocity, &spin );
			}
			float* shown = track->motion + NB_TRACK_BODY * ( k * f->boneCount + i );
			nbTrackBody( origin, transform, b3Vec3_zero, b3Vec3_zero, shown );
		}
	}
	if ( track->animation )
	{
		bool still = track->hasAimed && farthest <= NB_TRACK_CALM_NEAR && b3Length( track->drift ) <= NB_TRACK_CALM_NEAR;
		track->calm = still ? track->calm + 1.0f / t->controlHz : 0.0f;
		track->error = farthest;
		track->lostError = farthestKept;
		track->hasAimed = true;
		track->groundHeight = track->aheadGround[0];
		float period = 1.0f / t->controlHz;
		track->follow = nbTrackFollowWeight( nbTrackFollowFarthest( track, period ), track->follow, period );
		track->pull = nbTrackPullWeight( farthest );
	}
	// The training shows the network the anchor bone over the ground straight under it, see get_ground_heights of the
	// terrain of ProtoMotions. Where the figure found none there, the ground under the ghost as it was at the pose the
	// bones go after, or that of the motion.
	if ( track->probed )
	{
		track->groundHeight = track->probe;
		track->probed = false;
	}
	float rootHeight = (float)( origin.y - (double)track->groundHeight );
	nbTrackObserve( t, track->bodies, track->motion, rootHeight, track->previous, track->input );
}

void nbTrackThink( nbFigure* f )
{
	nbTrack* track = f->track;
	nbTrackForward( track->tracker, track->input, track->layers, track->action, track->nonzero );
}

void nbTrackAct( nbFigure* f )
{
	nbTrack* track = f->track;
	const nbTracker* t = track->tracker;
	nbTrackTargets( t, track->action, track->targets );
	memcpy( track->previous, track->action, sizeof( float ) * (size_t)t->dofs );
	nbTrackApply( f, track, track->targets );
	track->decisions += 1;
}

static void nbTrackDecide( nbFigure* f, nbTrack* track )
{
	nbTrackSee( f, track );
	nbTrackThink( f );
	nbTrackAct( f );
}

void nbFreeTrack( nbFigure* f )
{
	nbTrack* track = f->track;
	if ( track == NULL )
	{
		return;
	}
	size_t frames = (size_t)track->frameCount * (size_t)track->boneCount;
	nbFree( track->transforms, sizeof( b3WorldTransform ) * frames );
	nbFree( track->velocities, sizeof( b3Vec3 ) * frames );
	nbFree( track->spins, sizeof( b3Vec3 ) * frames );
	size_t bones = (size_t)track->boneCount;
	nbFree( track->dofStart, sizeof( int ) * bones );
	nbFree( track->frameA, sizeof( b3Quat ) * bones );
	nbFree( track->frameB, sizeof( b3Quat ) * bones );
	nbFree( track->boneIsB, sizeof( bool ) * bones );
	nbFree( track->ahead, sizeof( b3WorldTransform ) * ( track->animation ? ( NB_TRACK_LEAD + 1 ) * bones : 0 ) );
	nbFree( track->aimed, sizeof( b3WorldTransform ) * ( track->animation ? bones : 0 ) );
	nbFree( track->work, track->workSize );
	nbFree( track->nonzero, sizeof( int ) * (size_t)track->nonzeroCount );
	nbFree( track, sizeof( nbTrack ) );
	f->track = NULL;
}

// Whether the network fits the figure: the bones of the humanoid of the library, with as many coordinates of joints as
// the network drives
static bool nbTrackFits( const nbFigure* f, const nbTracker* t )
{
	if ( f->boneCount != t->bones )
	{
		return false;
	}
	int dofs = 0;
	for ( int i = 1; i < f->boneCount; ++i )
	{
		dofs += nbTrackDofs( f->bones + i );
	}
	return dofs == t->dofs;
}

// Whether the world and the figure are those the network learnt in, where its file says, see nbTracker::physics: the
// world steps as often a second and with as many substeps, see nbWorldDef::stepRate and nbGetSubStepCount, gravity pulls
// as hard straight down, and the figure stands as high and weighs as much, each within a percent. A network learns the
// answer of the bodies to its springs at that step and that gravity, and the steps the bones of its size and mass take:
// elsewhere it decides for another body. Until 13 December 2026 the file did not say, and a figure of another size, a
// world at 30 steps a second or on the moon tracked with any network, see the README of tools/protomotions.
nbTrackFit nbTrackWorldFit( const nbWorld* world, const nbFigure* f, const nbTracker* t )
{
	if ( t->physics == false )
	{
		return nb_trackFits;
	}
	float stepRate = world->def.stepRate;
	if ( b3AbsFloat( stepRate - t->stepRate ) > 0.01f * t->stepRate || (float)nbGetSubStepCount( stepRate ) != t->subSteps )
	{
		return nb_trackOtherStepRate;
	}
	b3Vec3 gravity = b3World_GetGravity( world->physicsWorld );
	b3Vec3 off = { gravity.x, gravity.y + t->gravity, gravity.z };
	if ( b3Length( off ) > 0.01f * t->gravity )
	{
		return nb_trackOtherGravity;
	}
	float mass = 0.0f;
	for ( int i = 0; i < f->boneCount; ++i )
	{
		mass += f->bones[i].mass;
	}
	if ( b3AbsFloat( f->def.standHeight - t->standHeight ) > 0.01f * t->standHeight )
	{
		return nb_trackOtherHeight;
	}
	return b3AbsFloat( mass - t->mass ) <= 0.01f * t->mass ? nb_trackFits : nb_trackOtherMass;
}

bool nbTrackFitsWorld( const nbWorld* world, const nbFigure* f, const nbTracker* t )
{
	return nbTrackWorldFit( world, f, t ) == nb_trackFits;
}

bool nbTrackFitsBones( const nbFigure* f, const nbTracker* t )
{
	return nbTrackFits( f, t );
}

// What any tracking takes: where the coordinates of every joint begin, the frames of the joints and room for a decision
static nbTrack* nbCreateTrack( nbFigure* f, const nbTracker* t )
{
	nbFreeTrack( f );
	nbTrack* track = nbAlloc( sizeof( nbTrack ) );
	memset( track, 0, sizeof( nbTrack ) );
	f->track = track;
	track->tracker = t;
	int n = f->boneCount;
	track->boneCount = n;
	track->dofStart = nbAlloc( sizeof( int ) * (size_t)n );
	track->frameA = nbAlloc( sizeof( b3Quat ) * (size_t)n );
	track->frameB = nbAlloc( sizeof( b3Quat ) * (size_t)n );
	track->boneIsB = nbAlloc( sizeof( bool ) * (size_t)n );
	memset( track->frameA, 0, sizeof( b3Quat ) * (size_t)n );
	memset( track->frameB, 0, sizeof( b3Quat ) * (size_t)n );
	memset( track->boneIsB, 0, sizeof( bool ) * (size_t)n );
	track->workSize = sizeof( float ) * ( ( 1 + (size_t)t->poses ) * NB_TRACK_BODY * (size_t)n + (size_t)t->inputs +
										  2 * (size_t)t->widest + 3 * (size_t)t->dofs );
	track->work = nbAlloc( track->workSize );
	memset( track->work, 0, track->workSize );
	track->bodies = track->work;
	track->motion = track->bodies + NB_TRACK_BODY * n;
	track->input = track->motion + t->poses * NB_TRACK_BODY * n;
	track->layers = track->input + t->inputs;
	track->previous = track->layers + 2 * t->widest;
	track->action = track->previous + t->dofs;
	track->targets = track->action + t->dofs;
	track->nonzeroCount = t->widest;
	track->nonzero = nbAlloc( sizeof( int ) * (size_t)t->widest );
	int start = 0;
	for ( int i = 0; i < n; ++i )
	{
		track->dofStart[i] = start;
		start += i == 0 ? 0 : nbTrackDofs( f->bones + i );
	}
	return track;
}

// The bones dynamic and awake, the springs of the joints as in the training
static void nbTrackSprings( nbFigure* f, nbTrack* track )
{
	const nbTracker* t = track->tracker;
	for ( int i = 0; i < f->boneCount; ++i )
	{
		nbBone* bone = f->bones + i;
		b3Body_SetType( bone->bodyId, b3_dynamicBody );
		b3Body_EnableSleep( bone->bodyId, false );
		if ( i == 0 || nbTrackDofs( bone ) == 0 )
		{
			continue;
		}
		track->frameA[i] = b3Joint_GetLocalFrameA( bone->jointId ).q;
		track->frameB[i] = b3Joint_GetLocalFrameB( bone->jointId ).q;
		track->boneIsB[i] = B3_ID_EQUALS( b3Joint_GetBodyB( bone->jointId ), bone->bodyId );
		float hertz = t->hertz[i], ratio = t->ratio[i], torque = t->torque[i], armature = t->armature[i];
		if ( bone->joint == nb_hingeJoint )
		{
			b3RevoluteJoint_EnableSpring( bone->jointId, true );
			b3RevoluteJoint_SetSpringHertz( bone->jointId, hertz );
			b3RevoluteJoint_SetSpringDampingRatio( bone->jointId, ratio );
			b3RevoluteJoint_SetMaxSpringTorque( bone->jointId, torque );
			b3RevoluteJoint_SetArmature( bone->jointId, armature );
			b3RevoluteJoint_SetTargetSpeed( bone->jointId, 0.0f );
		}
		else
		{
			b3SphericalJoint_EnableSpring( bone->jointId, true );
			b3SphericalJoint_SetSpringHertz( bone->jointId, hertz );
			b3SphericalJoint_SetSpringDampingRatio( bone->jointId, ratio );
			b3SphericalJoint_SetMaxSpringTorque( bone->jointId, torque );
			b3SphericalJoint_SetArmature( bone->jointId, armature );
			b3SphericalJoint_SetTargetVelocity( bone->jointId, b3Vec3_zero );
		}
		// What the muscles of the other states last gave the spring, so that they give it again after a knockdown
		bone->springOn = true;
		bone->springHertz = hertz;
		bone->springDamping = ratio;
		bone->springTorque = torque;
	}
}

bool nbTrackCanStart( const nbFigure* f, const nbTracker* tracker, const nbTrackMotion* motion )
{
	if ( motion != NULL && ( motion->transforms == NULL || motion->velocities == NULL || motion->angularVelocities == NULL ||
							 motion->frameCount < 1 || motion->frameRate <= 0.0f ) )
	{
		return false;
	}
	return nbTrackFits( f, tracker );
}

bool nbStartTracking( nbFigure* f, const nbTracker* tracker, const nbTrackMotion* motion, float ground, bool found )
{
	const nbTracker* t = tracker;
	if ( nbTrackCanStart( f, t, motion ) == false )
	{
		return false;
	}

	nbTrack* track = nbCreateTrack( f, t );
	int n = f->boneCount;
	track->frameCount = motion->frameCount;
	track->frameRate = motion->frameRate;
	track->groundHeight = motion->groundHeight;
	nbTrackSetGround( f, ground, found );
	size_t frames = (size_t)motion->frameCount * (size_t)n;
	track->transforms = nbAlloc( sizeof( b3WorldTransform ) * frames );
	track->velocities = nbAlloc( sizeof( b3Vec3 ) * frames );
	track->spins = nbAlloc( sizeof( b3Vec3 ) * frames );
	memcpy( track->transforms, motion->transforms, sizeof( b3WorldTransform ) * frames );
	memcpy( track->velocities, motion->velocities, sizeof( b3Vec3 ) * frames );
	memcpy( track->spins, motion->angularVelocities, sizeof( b3Vec3 ) * frames );

	// The bones placed in the first frame with its velocities, as high above it as the training put them. A hit pressed
	// on them before, see nbPressHit, was meant for where they were and goes.
	nbDropHits( f );
	nbTrackSprings( f, track );
	for ( int i = 0; i < n; ++i )
	{
		b3BodyId body = f->bones[i].bodyId;
		b3WorldTransform place = motion->transforms[i];
		place.p = b3OffsetPos( place.p, ( b3Vec3 ){ 0.0f, t->lift, 0.0f } );
		b3Body_SetTransform( body, place.p, place.q );
		b3Vec3 arm = b3SubPos( b3Body_GetWorldCenter( body ), place.p );
		b3Body_SetLinearVelocity( body, b3Add( motion->velocities[i], b3Cross( motion->angularVelocities[i], arm ) ) );
		b3Body_SetAngularVelocity( body, motion->angularVelocities[i] );
	}

	// The first decision right away, as the training decides right after it places the body
	nbTrackDecide( f, track );
	return true;
}

bool nbStartTrackingAnimation( nbFigure* f, const nbTracker* tracker, float ground, bool found )
{
	const nbTracker* t = tracker;
	if ( nbTrackFits( f, t ) == false )
	{
		return false;
	}

	nbTrack* track = nbCreateTrack( f, t );
	size_t n = (size_t)f->boneCount;
	track->animation = true;
	track->ahead = nbAlloc( sizeof( b3WorldTransform ) * ( NB_TRACK_LEAD + 1 ) * n );
	track->aimed = nbAlloc( sizeof( b3WorldTransform ) * n );
	memcpy( track->aimed, f->targets, sizeof( b3WorldTransform ) * n );
	track->groundHeight = (float)f->frame.p.y;
	nbTrackSetGround( f, ground, found );

	// The bones where they stand with the velocities the animation gave them. Not lifted as the training puts its figures
	// above a motion, see nbFigure_TrackMotion: an animation goes on from where the figure stands. Until 13 December 2026
	// they were lifted by the 5 cm of the network, and a figure taken over walking dropped back onto its feet: in the
	// 0.67 s after the network took over, the pelvis jolted 193 m/s2 in the median, without the lift 19, as anywhere
	// else. On four seeds of 144 motions of 30 s after 12 banks with pushes, steered as by a gamepad and at random,
	// the network of training 6 fell 0 and 1 times without it, 1 and 1 times with it, the bones as far off, F103 E4.
	// Taken every 6 s on four more seeds it fell within 2 s of 5 of 5457 takeovers without the lift and of none with
	// it, but the lift did not save them: the same takeovers played again lifted fell 3 of 4 times, and after 829 of
	// them the bones strayed as far either way. Nor did lifting only as far as a foot lies in the ground, which it
	// does by 1 cm in the median: the moment is hard, at a fast walk, not the foot in the ground. See the README of
	// tools/protomotions.
	nbTrackSprings( f, track );
	return true;
}

// The angular velocity that turns one rotation into another over a time, the shorter way
static b3Vec3 nbTrackTurnRate( b3Quat from, b3Quat to, float seconds )
{
	b3Quat d = b3MulQuat( to, b3Conjugate( from ) );
	if ( d.s < 0.0f )
	{
		d = ( b3Quat ){ b3Neg( d.v ), -d.s };
	}
	float sine = b3Length( d.v );
	if ( sine < 1.0e-9f )
	{
		return b3MulSV( 2.0f / seconds, d.v );
	}
	float angle = 2.0f * nbTrackAtan2( sine, d.s );
	return b3MulSV( angle / ( sine * seconds ), d.v );
}

void nbTrackAnimationMoved( nbFigure* f, float timeStep )
{
	nbTrack* track = f->track;
	if ( track == NULL || track->animation == false || timeStep <= 0.0f )
	{
		return;
	}
	track->moved += timeStep;
	track->pulledWay = b3MulAdd( track->pulledWay, timeStep, track->pulled );
	track->pulled = b3Vec3_zero;
}

// Whether the head of a humanoid stands within 75 degrees of straight above its pelvis, see NB_TRACK_CATCH_UPRIGHT; a
// figure of other bones counts as upright. The up axis of a world with tracked figures is y.
static bool nbTrackCaughtUpright( const nbFigure* f )
{
	if ( f->boneCount != nb_humanoidBoneCount )
	{
		return true;
	}
	b3Vec3 d = b3SubPos( b3Body_GetPosition( f->bones[nb_humanoidHead].bodyId ),
						 b3Body_GetPosition( f->bones[nb_humanoidPelvis].bodyId ) );
	return d.y >= NB_TRACK_CATCH_UPRIGHT * b3Length( d );
}

void nbTrackKeep( nbFigure* f )
{
	nbTrack* track = f->track;
	if ( track == NULL || track->animation == false )
	{
		return;
	}
	size_t row = sizeof( b3WorldTransform ) * (size_t)f->boneCount;
	if ( track->aheadCount > NB_TRACK_LEAD )
	{
		memmove( track->ahead, (char*)track->ahead + row, NB_TRACK_LEAD * row );
		for ( int k = 0; k < NB_TRACK_LEAD; ++k )
		{
			track->aheadTime[k] = track->aheadTime[k + 1];
			track->aheadPulled[k] = track->aheadPulled[k + 1];
			track->aheadGround[k] = track->aheadGround[k + 1];
			track->aheadDown[k][0] = track->aheadDown[k + 1][0];
			track->aheadDown[k][1] = track->aheadDown[k + 1][1];
		}
		track->aheadCount = NB_TRACK_LEAD;
	}
	int at = track->aheadCount++;
	memcpy( (char*)track->ahead + (size_t)at * row, f->targets, row );
	track->aheadTime[at] = track->moved;
	track->aheadPulled[at] = track->pulledWay;
	track->aheadGround[at] = (float)f->frame.p.y;
	nbFigureFeetDown( f, track->aheadDown[at] );
	// After a catch the network goes for the pose the animation took from the body at once, not for the poses it had
	// kept from before, which the body was thrown away from. The bones are measured against that pose in this decision
	// already, not against where the network sent them before the catch, see NB_TRACK_FAR: measured against the old
	// aim, the decision right after a catch dropped a figure that the animation had just caught, which was most falls
	// of a figure that stood upright after a hit. A body caught leaning far over is measured against the old aim, see
	// NB_TRACK_CATCH_UPRIGHT. What the ghost went after the bones on its way to the catch belongs to the poses that are
	// gone: until 25 December 2026 it stayed with the newest one, 3.6 cm in the mean, and in the second decision after
	// a catch the network was shown a pose that stood still as one that went at 0.9 m/s, the mean of 989 catches.
	if ( track->caught )
	{
		track->caught = false;
		track->aheadPulled[at] = b3Vec3_zero;
		for ( int k = 0; k < at; ++k )
		{
			memcpy( (char*)track->ahead + (size_t)k * row, f->targets, row );
			track->aheadPulled[k] = b3Vec3_zero;
			track->aheadGround[k] = track->aheadGround[at];
			track->aheadDown[k][0] = track->aheadDown[at][0];
			track->aheadDown[k][1] = track->aheadDown[at][1];
		}
		if ( track->animation && track->hasAimed && nbTrackCaughtUpright( f ) )
		{
			memcpy( track->aimed, f->targets, row );
		}
	}
	track->moved = 0.0f;
	track->pulledWay = b3Vec3_zero;
}

bool nbTrackShown( const nbFigure* f, int bone, b3WorldTransform* transform, b3Vec3* velocity )
{
	const nbTrack* track = f->track;
	if ( track == NULL || track->animation == false || track->aheadCount == 0 || bone < 0 || bone >= f->boneCount )
	{
		return false;
	}
	b3Vec3 spin;
	*transform = track->ahead[bone];
	nbTrackGoesOn( track, bone, velocity, &spin );
	return true;
}

bool nbTrackShownPose( const nbFigure* f, int bone, int pose, b3Transform* transform )
{
	const nbTrack* track = f->track;
	if ( track == NULL || track->decisions == 0 || bone < 0 || bone >= f->boneCount || pose < 0 || pose >= track->tracker->poses )
	{
		return false;
	}
	const float* shown = track->motion + NB_TRACK_BODY * pose * f->boneCount;
	*transform = ( b3Transform ){ nbTrackPlace( shown, bone ), nbTrackBodyRotation( shown, bone ) };
	return true;
}

void nbTrackPulled( nbFigure* f, b3Vec3 velocity )
{
	if ( f->track != NULL )
	{
		f->track->pulled = velocity;
	}
}

void nbTrackDecideNow( nbFigure* f )
{
	if ( f->track != NULL )
	{
		nbTrackDecide( f, f->track );
	}
}

float nbTrackPeriod( const nbFigure* f )
{
	return f->track == NULL ? 0.0f : 1.0f / f->track->tracker->controlHz;
}

// Which feet stood on the ground in the pose of the animation the bones go after now, the oldest kept, see
// nbFigure_GetFeetDown: the animation runs NB_TRACK_LEAD decisions ahead of them. False where the figure does not
// follow its animation.
bool nbTrackFeetDown( const nbFigure* f, bool* feet )
{
	// Only while the network drives it: the track stays with a figure that fell out of the network until it is given
	// one again, see nbTrackStraying. Until 15 December 2026 a figure that fell and got up told the feet of its last
	// decision before the fall: wrong in 279 of 600 updates walking after it got up with the clips, in 267 after the
	// bank to get up after, see GetUpFeetTest.
	const nbTrack* track = f->track;
	if ( nbTracksAnimation( f ) == false || track->aheadCount == 0 )
	{
		return false;
	}
	feet[0] = track->aheadDown[0][0];
	feet[1] = track->aheadDown[0][1];
	return true;
}

bool nbTracksAnimation( const nbFigure* f )
{
	return f->state == nb_figureTracked && f->track != NULL && f->track->animation;
}

const nbTracker* nbTrackDrivingTracker( const nbFigure* f )
{
	return f->state == nb_figureTracked && f->track != NULL ? f->track->tracker : NULL;
}

bool nbTrackDecidesIn( const nbFigure* f, float timeStep )
{
	const nbTrack* track = f->track;
	return track != NULL && track->wait + timeStep >= ( 1.0f / track->tracker->controlHz ) * ( 1.0f - 1.0e-4f );
}

float nbTrackGround( const nbFigure* f )
{
	return f->track == NULL ? 0.0f : f->track->groundHeight;
}

int nbTrackAnchorBone( const nbFigure* f )
{
	return f->track->tracker->anchor;
}

int nbTrackerAnchor( const nbTracker* tracker )
{
	return tracker->anchor;
}

float nbTrackerLift( const nbTracker* tracker )
{
	return tracker->lift;
}

void nbTrackSetGround( nbFigure* f, float height, bool found )
{
	if ( f->track != NULL )
	{
		f->track->probe = height;
		f->track->probed = found;
	}
}

bool nbUpdateTracked( nbFigure* f, float timeStep )
{
	nbTrack* track = f->track;
	if ( track == NULL )
	{
		return false;
	}
	float period = 1.0f / track->tracker->controlHz;
	track->wait += timeStep;
	if ( track->wait >= period * ( 1.0f - 1.0e-4f ) )
	{
		track->wait -= period;
		nbTrackKeep( f );
		nbTrackSee( f, track );
		return true;
	}
	return false;
}

bool nbTrackCalm( const nbFigure* f )
{
	const nbTrack* track = f->track;
	return track != NULL && track->animation && track->lostTime == 0.0f &&
		   track->calm >= NB_TRACK_CALM_TIME - 1.0e-4f;
}

bool nbTrackStraying( const nbFigure* f )
{
	// Only while the network drives it: a figure that fell keeps its track until it tracks again or goes back to its
	// animation, its error that of the decision before the fall. Until 14 December 2026 the animation of a figure that
	// got up and was not given to the network again caught it every 0.1 s, standing or walking. The arms of the humanoid
	// do not count, as for falling, see NB_TRACK_LOST: since the arms of the animation blend in no faster than
	// NB_MATCH_ARM_RATE, a punching arm alone lagged half a meter behind and the animation caught the whole body, the
	// bank jumping elsewhere. With the network of training 6 on the bank of Punch of 8d, 56 seeds of 6 motions of 30 s,
	// the animation caught it 5 instead of 23 times steered by a gamepad and 27 instead of 33 steered at random, the
	// bones as far off on average; on Elated, ShieldedLeft, ShieldedRight, Neutral and Angry no catch came of an arm
	// alone, every run the same to the bit. Under hits of 80 N s every 3 s on the chest, the right upper arm and the
	// right forearm at the wrist, 12 banks, two seeds, it stood upright 2 s later after 57.8 / 61.4, 60.4 / 69.8 and
	// 59.5 / 60.8 % of them (gamepad / at random) instead of 56.5 / 59.0, 61.5 / 69.2 and 58.9 / 61.8 %, as the noise
	// of about a point allows; a forearm hit away stays farther off, the bones 0.28 instead of 0.23 m on average.
	// 17 December 2026; until then measured with the arms.
	return nbTracksAnimation( f ) && f->track->lostError > NB_TRACK_LOST;
}

void nbTrackCaught( nbFigure* f )
{
	if ( f->track != NULL )
	{
		f->track->caught = true;
	}
}

float nbTrackTime( const nbFigure* f )
{
	const nbTrack* track = f->track;
	if ( track == NULL || track->decisions == 0 )
	{
		return 0.0f;
	}
	return (float)( track->decisions - 1 ) / track->tracker->controlHz + track->wait;
}

b3Vec3 nbTrackDrift( const nbFigure* f )
{
	const nbTrack* track = f->track;
	return track == NULL || track->animation == false || track->hasAimed == false ? b3Vec3_zero : track->drift;
}

bool nbTrackLostRule( float error, float anchorError, float* held, float timeStep )
{
	*held = error > NB_TRACK_LOST ? *held + timeStep : 0.0f;
	return *held >= NB_TRACK_HOLD || anchorError > NB_TRACK_LOST || error > NB_TRACK_FAR;
}

float nbTrackPullWeight( float farthest )
{
	float weight =
		b3ClampFloat( ( farthest - NB_TRACK_PULL_NEAR ) / ( NB_TRACK_PULL_FAR - NB_TRACK_PULL_NEAR ), 0.0f, 1.0f );
	return weight * weight * ( 3.0f - 2.0f * weight );
}


float nbTrackPull( const nbFigure* f )
{
	const nbTrack* track = f->track;
	return track == NULL || track->animation == false ? 0.0f : track->pull;
}

bool nbTrackLost( nbFigure* f, float timeStep )
{
	nbTrack* track = f->track;
	if ( track == NULL || track->animation == false )
	{
		return false;
	}
	return nbTrackLostRule( track->lostError, b3Length( track->drift ), &track->lostTime, timeStep );
}

float nbTrackError( const nbFigure* f )
{
	const nbTrack* track = f->track;
	if ( track == NULL )
	{
		return 0.0f;
	}
	if ( track->animation )
	{
		// Measured at every decision, see nbTrackDecide
		return track->error;
	}
	double seconds = (double)nbTrackTime( f );
	float farthest = 0.0f;
	for ( int i = 0; i < f->boneCount; ++i )
	{
		b3WorldTransform transform;
		b3Vec3 velocity, spin;
		nbTrackSample( track, seconds, i, &transform, &velocity, &spin );
		float d = b3Length( b3SubPos( b3Body_GetPosition( f->bones[i].bodyId ), transform.p ) );
		farthest = b3MaxFloat( farthest, d );
	}
	return farthest;
}

// SPDX-License-Identifier: MIT

// A figure driven by a learned network, F99 in the roadmap: the network is trained by ProtoMotions with the figures of
// this library in Box3D as its simulator, tools/protomotions/sim/, and computed here, so that a game runs it without
// ProtoMotions, without Python and without ONNX Runtime. Round 249.
//
// What the network sees and does is what its trainer gives it and makes of it, rebuilt here from its description, not
// from its code (tools/protomotions/README.md): the bodies of the figure seen from its root, turned so that the root
// looks ahead, and the same of the motion one decision ahead, the height of the root over the ground and what the
// network gave out the decision before; the numbers normalized with the mean and spread the training measured; layers of
// weights with a ramp between them; the output bent into -1 to 1 and spread over the range of every joint, or, for a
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
// bones on average and at worst as far off as before. Beyond NB_TRACK_FAR the network never learned to act.
#define NB_TRACK_LOST 0.5f
#define NB_TRACK_HOLD 0.3f
#define NB_TRACK_FAR 0.75f

// The ghost goes after the bones with its short half-life as the bone farthest from where it was sent gets from the
// first of these to the second, in meters, see nbTrackPullWeight and NB_TRACK_PULL in figure_steer.c
#define NB_TRACK_PULL_NEAR 0.3f
#define NB_TRACK_PULL_FAR 0.45f

struct nbTracker
{
	int bones;
	int dofs;
	int inputs;
	int anchor;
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

	// Version 2 of the file: what the network gives out turns every joint on from where the motion has it one decision
	// ahead, see nbTrackApply; version 1 is where the joint goes
	bool residual;

	float* data;
	size_t dataSize;
};

// Only assisted figures need a reference at physics rate. The animation itself
// has already advanced two decisions beyond what the network sees.
typedef struct nbPreviewPose
{
	b3WorldTransform goal[nb_humanoidBoneCount];
	b3Vec3 velocity[nb_humanoidBoneCount];
	b3Vec3 spin[nb_humanoidBoneCount];
} nbPreviewPose;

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

	// The decisions taken since the figure began to track, and the seconds since the last
	int decisions;
	float wait;

	// Following the animation of the figure instead of a motion, see nbFigure_TrackAnimation: its poses at the last
	// decisions, oldest first, the oldest the one the bones go after, see NB_TRACK_LEAD and nbTrackKeep, of each the
	// seconds it came after the one before, how far the ghost went after the bones in them, see nbTrackPulled, and the
	// height of the ground under it; where the last decision sent every bone, how far the bone farthest from there was
	// at the decision after, and where the anchor bone was from there, see nbTrackDrift
	bool animation;
	nbPreviewPose* preview;
	float previewBlend;
	float balanceEvidence;
	bool supported;
	b3WorldTransform* ahead;
	float aheadTime[NB_TRACK_LEAD + 1];
	b3Vec3 aheadPulled[NB_TRACK_LEAD + 1];
	float aheadGround[NB_TRACK_LEAD + 1];
	int aheadCount;
	b3WorldTransform* aimed;
	bool hasAimed;
	float error;
	b3Vec3 drift;
	// The velocity the ghost had over its last update to go after the bones, see nbTrackPulled, and since the last pose
	// kept the seconds the animation went on and how far the ghost went after the bones
	b3Vec3 pulled;
	float moved;
	b3Vec3 pulledWay;

	// How long a bone has been past NB_TRACK_LOST, in seconds, see nbTrackLost
	float lostTime;

	// How much of the turn toward the angles of the animation the joints of trunk and arms take, see nbTrackFollowWeight
	float follow;

	// How much of its short half-life the ghost goes after the bones with, see nbTrackPullWeight
	float pull;

	// Of every joint where its coordinates begin, and the frames of the joint in its two bodies as Box3D keeps them
	int* dofStart;
	b3Quat* frameA;
	b3Quat* frameB;
	bool* boneIsB;

	// Room for one decision: the bodies and the motion as the network sees them, its inputs, two layers, what it gave out
	// the decision before and now, and the targets of the joints
	float* work;
	size_t workSize;
	float* bodies;
	float* motion;
	float* input;
	float* layers;
	float* previous;
	float* action;
	float* targets;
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

// What the network sees, in the order of its trainer: the root over the ground, the other bodies seen from the root, the
// rotations, velocities and angular velocities of all; then of the motion one decision ahead the places seen from the
// root and from each body, the rotations seen from the root and from each body, and the velocities and angular
// velocities against those of the bodies; then what the network gave out the decision before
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

	for ( int i = 0; i < n; ++i )
	{
		o = nbTrackPutDifference( heading, motion + NB_TRACK_BODY * i, root, o );
	}
	for ( int i = 0; i < n; ++i )
	{
		o = nbTrackPutDifference( heading, motion + NB_TRACK_BODY * i, bodies + NB_TRACK_BODY * i, o );
	}
	for ( int i = 0; i < n; ++i )
	{
		float q[4];
		nbTrackMultiply( heading, motion + NB_TRACK_BODY * i + 3, q );
		o = nbTrackTanNorm( q, o );
	}
	for ( int i = 0; i < n; ++i )
	{
		const float* b = bodies + NB_TRACK_BODY * i + 3;
		float back[4] = { -b[0], -b[1], -b[2], b[3] };
		float q[4];
		nbTrackMultiply( back, motion + NB_TRACK_BODY * i + 3, q );
		o = nbTrackTanNorm( q, o );
	}
	for ( int i = 0; i < n; ++i )
	{
		o = nbTrackPutDifference( heading, motion + NB_TRACK_BODY * i + 7, bodies + NB_TRACK_BODY * i + 7, o );
	}
	for ( int i = 0; i < n; ++i )
	{
		o = nbTrackPutDifference( heading, motion + NB_TRACK_BODY * i + 10, bodies + NB_TRACK_BODY * i + 10, o );
	}

	memcpy( o, previous, sizeof( float ) * (size_t)t->dofs );
}

// The layers: every input normalized and held within the clamp, then each layer its biases plus every input in turn
// times its weights, a ramp after all but the last. An input of zero, as the ramp gives many, adds nothing and is left
// out, which changes no sum.
static void nbTrackForward( const nbTracker* t, const float* input, float* layers, float* output )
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
		for ( int i = 0; i < in; ++i )
		{
			float xi = x[i];
			if ( xi == 0.0f )
			{
				continue;
			}
			const float* row = w + (size_t)i * (size_t)out;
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
	if ( ( version != 1 && version != 2 ) || bones != nb_humanoidBoneCount || dofs < 1 || anchor < 0 || anchor >= bones || layerCount < 1 ||
		 layerCount > NB_TRACK_MAX_LAYERS || inputs != 1 + 15 * bones - 3 + 24 * bones + dofs )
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

	size_t floats = 3 + 2 * (size_t)inputs + 2 * (size_t)dofs + 4 * (size_t)bones;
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
	t->residual = version == 2;
	t->dofs = dofs;
	t->inputs = inputs;
	t->anchor = anchor;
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
	nbTrackObserve( t, bodies, motion, bodies[NB_TRACK_BODY * t->anchor + 2] - groundHeight, previous, input );
	nbTrackForward( t, input, layers, out );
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

// Keep the normal network active while the figure recovers. The final blend has zero
// slope at each end. The force correction starts later than the joint correction.
static float nbPreviewWeight( const nbTrack* track )
{
	float t = track->previewBlend;
	return t * t * ( 3.0f - 2.0f * t );
}

// In the first balance response the network has most of the control over
// the limbs. The original follow and reach corrections return together.
static float nbLimbCorrection( const nbTrack* track )
{
	return track->preview ? 1.0f - 0.8f * ( 1.0f - nbPreviewWeight( track ) ) : 1.0f;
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
	// Leave room for a compensating step and counterbalance with the arms.
	gain *= nbLimbCorrection( track );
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

float nbPreviewShare( const nbFigure* f )
{
	return nbTracksAnimation( f ) && f->track->preview ? nbPreviewWeight( f->track ) : 0.0f;
}

// Track a moving reference with the existing torque-limited springs. Give the network more
// authority on the planted leg. During swing let the hip and knee steer the endpoint again.
static b3Quat nbPreviewTarget( const nbFigure* f, const nbTrack* track, int i, b3Quat target, float weight )
{
	const nbPreviewPose* pose = f->track->preview;
	const nbBone* bone = f->bones + i;
	bool leg = i >= nb_humanoidThighLeft;
	bool foot = i == nb_humanoidFootLeft || i == nb_humanoidFootRight;
	float blend = 0.8f, swing = 0.0f;
	if ( leg )
	{
		int end = i <= nb_humanoidFootLeft ? nb_humanoidFootLeft : nb_humanoidFootRight;
		swing = b3MinFloat( 1.0f, b3Length( pose->velocity[end] ) * 0.75f );
		blend = 0.92f + ( 0.64f - 0.92f ) * ( 1.0f - swing );
	}

	b3Quat ref = nbTrackJointRotation( track, track->motion, bone->parent, i );
	if ( foot )
	{
		b3Quat c = pose->goal[i].q, p = pose->goal[bone->parent].q;
		float lift = b3ClampFloat( -b3RotateVector( c, b3Vec3_axisY ).y, 0.0f, 0.75f ) * 0.5f;
		c = b3MulQuat( c, nbTrackFromVector( (b3Vec3){ lift, 0, 0 } ) );
		b3Quat a = b3MulQuat( track->boneIsB[i] ? p : c, track->frameA[i] );
		b3Quat b = b3MulQuat( track->boneIsB[i] ? c : p, track->frameB[i] );
		ref = b3InvMulQuat( a, b );
	}
	target = b3NLerp( target, ref, blend );
	if ( leg && !foot )
	{
		target = b3NLerp( target, nbTrackReachTarget( f, track, i, target ), swing * 0.5f );
	}
	int ia = track->boneIsB[i] ? bone->parent : i;
	int ib = track->boneIsB[i] ? i : bone->parent;
	b3Quat frame = b3MulQuat( pose->goal[ia].q, track->frameA[i] );
	b3Vec3 spin = b3Sub( pose->spin[ib], pose->spin[ia] );
	b3Vec3 speed = b3MulSV( blend * ( leg ? 0.85f : 1.0f ), b3InvRotateVector( frame, spin ) );
	speed = b3MulSV( weight, speed );
	if ( bone->joint == nb_hingeJoint )
	{
		b3RevoluteJoint_SetTargetSpeed( bone->jointId, speed.z );
		return target.s < 0.0f ? b3NegateQuat( target ) : target;
	}
	b3SphericalJoint_SetTargetVelocity( bone->jointId, speed );
	return target;
}

// The springs pull every joint toward its target: the coordinates of the joint in the frame of its bone at rest, a hinge
// its angle about the z axis of its joint frame, a ball joint a rotation vector, turned into what Box3D pulls the
// second frame of the joint toward against its first, as nebenan_sim.c does for the training
static void nbTrackApply( nbFigure* f, const nbTrack* track, const float* targets )
{
	float preview = track->preview ? nbPreviewWeight( track ) : 0.0f;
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
			float share = track->follow * nbTrackFollowShare( i );
			if ( track->preview && i >= nb_humanoidUpperArmLeft && i < nb_humanoidThighLeft )
			{
				share *= nbLimbCorrection( track );
			}
			if ( share > 0.0f )
			{
				b3Quat turn = nbTrackFollowTurn( nbTrackJointRotation( track, track->bodies, bone->parent, i ),
												 nbTrackJointRotation( track, track->motion, bone->parent, i ), share );
				target = b3NormalizeQuat( b3MulQuat( turn, target ) );
			}
			target = nbTrackReachTarget( f, track, i, target );
			if ( preview > 0.0f )
			{
				b3Quat assisted = nbPreviewTarget( f, track, i, target, preview );
				target = preview == 1.0f ? assisted : b3NLerp( target, assisted, preview );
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

// The reference feet can be planted while the actual feet are still in midair.
void nbPreviewSupport( const nbWorld* world, int index, nbFigure* f, b3Vec3 up )
{
	nbTrack* track = f->track;
	if ( track->preview && track->previewBlend < 1.0f )
	{
		float height;
		track->supported = nbFootOnGround( world, index, f, 0, up, &height ) ||
						   nbFootOnGround( world, index, f, 1, up, &height );
	}
}

// Accumulate stable support over multiple decisions. Flight phases cannot
// advance the blend. A renewed loss of balance can reverse it all the way.
float nbAdvanceRecovery( float share, float* evidence, float moving, float strain, bool supported, float period )
{
	float ready = 0.69f + ( 0.33f - 0.69f ) * moving;
	const float blend = 0.85f;
	if ( share == 0.0f )
	{
		float gain = supported ? b3ClampFloat( 1.6f - strain, 0.0f, 1.0f ) : 0.0f;
		float loss = b3ClampFloat( ( strain - 1.0f ) * 2.0f, 0.0f, 2.0f );
		*evidence = b3ClampFloat( *evidence + period * ( gain - loss ), 0.0f, ready );
		if ( *evidence < ready || !supported || strain > 1.0f )
		{
			return 0.0f;
		}
	}
	float rate = b3ClampFloat( 1.5f - strain, -1.0f, 1.0f );
	if ( !supported && rate > 0.0f )
	{
		rate = 0.0f;
	}
	share = b3ClampFloat( share + period * rate / blend, 0.0f, 1.0f );
	if ( share == 0.0f )
	{
		*evidence = 0.0f;
	}
	return share;
}

// Compare the physical torso with the goal set at the previous decision, before it
// is overwritten. This allows for the lean, speed and gait of the current motion.
static void nbPreviewBalance( nbFigure* f, nbTrack* track, float period )
{
	const int root = nb_humanoidPelvis;
	const int top = nb_humanoidChest;
	b3BodyId hip = f->bones[root].bodyId;
	b3Pos now = b3Body_GetPosition( hip );
	b3Vec3 trunk = b3Normalize( b3SubPos( b3Body_GetPosition( f->bones[top].bodyId ), now ) );
	b3Vec3 aim = b3Normalize( b3SubPos( track->aimed[top].p, track->aimed[root].p ) );
	float lean = b3Length( b3Sub( trunk, aim ) );
	float drift = b3Length( b3SubPos( now, track->aimed[root].p ) );
	const float* v = track->motion + NB_TRACK_BODY * root + 7;
	b3Vec3 speed = { v[1], v[2], v[0] };
	float speedError = b3Length( b3Sub( nbTrackOriginVelocity( hip ), speed ) );

	// Allow for shorter support phases during running. Use the intended pace rather
	// than the speed imparted by the disturbance.
	float pace = f->bank != NULL ? b3Length( f->matchVelocity ) : b3Length( speed );
	float moving = b3ClampFloat( pace / 2.4f, 0.0f, 1.0f );
	float tiltLimit = 0.25f + 0.10f * moving;
	float driftLimit = 0.25f + 0.10f * moving;
	float speedLimit = 1.25f + 0.95f * moving;
	float strain = b3MaxFloat( lean / tiltLimit, b3MaxFloat( drift / driftLimit, speedError / speedLimit ) );
	float oldShare = track->previewBlend;
	track->previewBlend = nbAdvanceRecovery( track->previewBlend, &track->balanceEvidence, moving, strain,
											  track->supported, period );
	if ( oldShare > 0.0f && track->previewBlend == 0.0f )
	{
		nbEndPreview( f );
	}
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

// At a network decision this resolves to ahead[0], the same transform used by
// nbTrackDecide. Between decisions advance within the oldest interval. The
// spring and force controllers use the actual speed of this moving reference,
// while nbTrackGoesOn keeps drift correction out of the neural observations.
static void nbPreviewSample( nbTrack* track, float dt )
{
	nbPreviewPose* p = track->preview;
	if ( p == NULL || track->aheadCount < 2 )
	{
		return;
	}
	float interval = track->aheadTime[1];
	float u = interval > 0.0f ? b3ClampFloat( track->wait / interval, 0.0f, 1.0f ) : 0.0f;
	for ( int i = 0; i < track->boneCount; ++i )
	{
		b3WorldTransform a = track->ahead[i];
		b3WorldTransform b = track->ahead[track->boneCount + i];
		if ( u > 0.0f )
		{
			a.p = b3OffsetPos( a.p, b3MulSV( u, b3SubPos( b.p, a.p ) ) );
			a.q = b3NLerp( a.q, b.q, u );
		}
		if ( dt > 0.0f )
		{
			p->velocity[i] = b3MulSV( 1.0f / dt, b3SubPos( a.p, p->goal[i].p ) );
			p->spin[i] = nbTrackTurnRate( p->goal[i].q, a.q, dt );
		}
		else
		{
			nbTrackGoesOn( track, i, p->velocity + i, p->spin + i );
		}
		p->goal[i] = a;
	}
}

// The network decides: what it sees of the bodies now and of the motion one decision ahead, what it gives out, where the
// joints go. Following the animation, the motion one decision ahead is the oldest pose kept of the animation, which
// was that far ahead of the bodies then and has gone on NB_TRACK_LEAD decisions since, see nbFigure_TrackAnimation, with
// how it goes on from there, over the ground the animation stood on there, and how far the bones are from where the
// decision before sent them is the error.
static void nbTrackDecide( nbFigure* f, nbTrack* track )
{
	const nbTracker* t = track->tracker;
	b3Pos origin = b3Body_GetPosition( f->bones[t->anchor].bodyId );
	double ahead = (double)( track->decisions + 1 ) / (double)t->controlHz;
	float farthest = 0.0f;
	if ( track->preview && track->previewBlend < 1.0f && track->hasAimed )
	{
		nbPreviewBalance( f, track, 1.0f / t->controlHz );
	}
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
				farthest = b3MaxFloat( farthest, b3Length( b3SubPos( now.p, track->aimed[i].p ) ) );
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
	}
	if ( track->animation )
	{
		track->error = farthest;
		track->hasAimed = true;
		track->groundHeight = track->aheadGround[0];
		float period = 1.0f / t->controlHz;
		track->follow = nbTrackFollowWeight( nbTrackFollowFarthest( track, period ), track->follow, period );
		track->pull = nbTrackPullWeight( farthest );
	}
	float rootHeight = (float)( origin.y - (double)track->groundHeight );
	nbTrackObserve( t, track->bodies, track->motion, rootHeight, track->previous, track->input );
	nbTrackForward( t, track->input, track->layers, track->action );
	nbTrackTargets( t, track->action, track->targets );
	memcpy( track->previous, track->action, sizeof( float ) * (size_t)t->dofs );
	nbTrackApply( f, track, track->targets );
	track->decisions += 1;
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
	if ( track->preview )
	{
		nbFree( track->preview, sizeof( nbPreviewPose ) );
	}
	nbFree( track->ahead, sizeof( b3WorldTransform ) * ( track->animation ? ( NB_TRACK_LEAD + 1 ) * bones : 0 ) );
	nbFree( track->aimed, sizeof( b3WorldTransform ) * ( track->animation ? bones : 0 ) );
	nbFree( track->work, track->workSize );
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
	track->workSize = sizeof( float ) * ( 2 * NB_TRACK_BODY * (size_t)n + (size_t)t->inputs + 2 * (size_t)t->widest +
										  3 * (size_t)t->dofs );
	track->work = nbAlloc( track->workSize );
	memset( track->work, 0, track->workSize );
	track->bodies = track->work;
	track->motion = track->bodies + NB_TRACK_BODY * n;
	track->input = track->motion + NB_TRACK_BODY * n;
	track->layers = track->input + t->inputs;
	track->previous = track->layers + 2 * t->widest;
	track->action = track->previous + t->dofs;
	track->targets = track->action + t->dofs;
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

bool nbStartTracking( nbFigure* f, const nbTracker* tracker, const nbTrackMotion* motion )
{
	const nbTracker* t = tracker;
	if ( motion->transforms == NULL || motion->velocities == NULL || motion->angularVelocities == NULL ||
		 motion->frameCount < 1 || motion->frameRate <= 0.0f || nbTrackFits( f, t ) == false )
	{
		return false;
	}

	nbTrack* track = nbCreateTrack( f, t );
	int n = f->boneCount;
	track->frameCount = motion->frameCount;
	track->frameRate = motion->frameRate;
	track->groundHeight = motion->groundHeight;
	size_t frames = (size_t)motion->frameCount * (size_t)n;
	track->transforms = nbAlloc( sizeof( b3WorldTransform ) * frames );
	track->velocities = nbAlloc( sizeof( b3Vec3 ) * frames );
	track->spins = nbAlloc( sizeof( b3Vec3 ) * frames );
	memcpy( track->transforms, motion->transforms, sizeof( b3WorldTransform ) * frames );
	memcpy( track->velocities, motion->velocities, sizeof( b3Vec3 ) * frames );
	memcpy( track->spins, motion->angularVelocities, sizeof( b3Vec3 ) * frames );

	// The bones placed in the first frame with its velocities, as high above it as the training put them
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

bool nbStartTrackingAnimation( nbFigure* f, const nbTracker* tracker, bool preview )
{
	const nbTracker* t = tracker;
	if ( nbTrackFits( f, t ) == false )
	{
		return false;
	}

	nbTrack* track = nbCreateTrack( f, t );
	size_t n = (size_t)f->boneCount;
	track->animation = true;
	if ( preview )
	{
		track->preview = nbAlloc( sizeof( nbPreviewPose ) );
		track->previewBlend = 1.0f;
	}
	track->ahead = nbAlloc( sizeof( b3WorldTransform ) * ( NB_TRACK_LEAD + 1 ) * n );
	track->aimed = nbAlloc( sizeof( b3WorldTransform ) * n );
	memcpy( track->aimed, f->targets, sizeof( b3WorldTransform ) * n );
	track->groundHeight = (float)f->frame.p.y;

	// The bones where they stand with the velocities the animation gave them, as high above the ground as the training
	// put its figures
	nbTrackSprings( f, track );
	for ( size_t i = 0; i < n; ++i )
	{
		b3BodyId body = f->bones[i].bodyId;
		b3WorldTransform place = b3Body_GetTransform( body );
		b3Body_SetTransform( body, b3OffsetPos( place.p, ( b3Vec3 ){ 0.0f, t->lift, 0.0f } ), place.q );
	}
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
		}
		track->aheadCount = NB_TRACK_LEAD;
	}
	int at = track->aheadCount++;
	memcpy( (char*)track->ahead + (size_t)at * row, f->targets, row );
	track->aheadTime[at] = track->moved;
	track->aheadPulled[at] = track->pulledWay;
	track->aheadGround[at] = (float)f->frame.p.y;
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
		nbPreviewSample( f->track, 0.0f );
		nbTrackDecide( f, f->track );
	}
}

float nbTrackPeriod( const nbFigure* f )
{
	return f->track == NULL ? 0.0f : 1.0f / f->track->tracker->controlHz;
}

bool nbTracksAnimation( const nbFigure* f )
{
	return f->state == nb_figureTracked && f->track != NULL && f->track->animation;
}

// Request clearance early when the moving foot is about to pass the supporting leg.
// Give the foot a small share of the usual correction when the target is slow and close.
static b3Vec3 nbPreviewFoot( const nbFigure* f, int i, b3Vec3 a, b3Vec3 v, b3Vec3 current, float dist )
{
	const nbPreviewPose* pose = f->track->preview;
	bool left = i == nb_humanoidFootLeft;
	int other = left ? nb_humanoidFootRight : nb_humanoidFootLeft;
	float sign = left ? 1.0f : -1.0f;
	b3Vec3 side = b3RotateVector( pose->goal[nb_humanoidPelvis].q, b3Vec3_axisX );
	side.y = 0.0f;
	b3Pos goal = pose->goal[i].p;
	float span = sign * b3Dot( side, b3SubPos( goal, pose->goal[other].p ) );
	float swing = b3MinFloat( 1.0f, b3Length( v ) / 2.0f );
	float bias = 150.0f * b3ClampFloat( ( 0.2f - span ) / 0.08f, 0.0f, 1.0f );
	a = b3MulAdd( a, sign * bias * swing, side );
	a = b3MulSV( 1.2f, a );

	// Lift during fast swings, but let the foot come down as its target descends.
	float flat = sqrtf( v.x * v.x + v.z * v.z );
	float height = b3SubPos( goal, b3Body_GetPosition( f->bones[i].bodyId ) ).y;
	a.y += 45.0f * swing;
	a.y += 110.0f * b3ClampFloat( ( flat - 1.0f ) / 2.0f, 0.0f, 1.0f );
	a.y -= 100.0f * b3ClampFloat( ( -height - 0.04f ) / 0.07f, 0.0f, 1.0f );
	float catchUp = b3ClampFloat( ( dist - 0.035f ) / 0.07f, 0.0f, 1.0f );
	a = b3MulSV( b3MaxFloat( 0.12f + 0.88f * swing, catchUp ), a );

	// A planted foot may be sticking even as the bank asks for a fast step.
	// Use the velocity deficit along the requested direction, fading out on landing.
	float lag = ( flat * flat - v.x * current.x - v.z * current.z ) / ( 0.1f + flat );
	float moving = b3ClampFloat( ( flat - 0.35f ) / 1.4f, 0.0f, 1.0f );
	float release = moving * b3ClampFloat( 0.65f * lag, 0.0f, 1.0f ) * b3ClampFloat( ( height + 0.08f ) / 0.05f, 0.0f, 1.0f );
	a = b3MulAdd( a, 40.0f * release, b3Sub( v, current ) );
	a.y = b3MaxFloat( a.y, a.y * ( 1.0f - release ) + 150.0f * release );
	// A tight crossover can leave the moving foot caught on the planted one.
	// Use the closest horizontal approach in the next few ticks. Only the
	// higher, swinging foot gets the additional clearance.
	b3Vec3 between = b3SubPos( goal, pose->goal[other].p );
	b3Vec3 relative = b3Sub( pose->velocity[i], pose->velocity[other] );
	float above = b3ClampFloat( ( between.y - 0.02f ) / 0.06f, 0.0f, 1.0f );
	between.y = relative.y = 0.0f;
	float when = b3ClampFloat( -b3Dot( between, relative ) / ( 0.01f + b3LengthSquared( relative ) ), 0.0f, 0.05f );
	float nearDistance = b3Length( b3MulAdd( between, when, relative ) );
	float cross = b3ClampFloat( ( 0.14f - nearDistance ) / 0.06f, 0.0f, 1.0f );
	a.y += 50.0f * above * cross * swing;
	a = b3MulAdd( a, sign * 40.0f * above * cross * swing, side );
	return a;
}

static void nbPreviewAssist( nbFigure* f, float strength )
{
	const nbPreviewPose* pose = f->track->preview;
	const nbTrack* track = f->track;
	float period = 1.0f / track->tracker->controlHz;
	const float h = 0.05f;

	// A large predicted ankle error needs support from the rest of the leg.
	const int feet[] = { nb_humanoidFootLeft, nb_humanoidFootRight };
	float urgency = 0.0f, fastest = 0.0f;
	for ( int k = 0; k < 2; ++k )
	{
		int i = feet[k];
		b3BodyId body = f->bones[i].bodyId;
		b3Vec3 gap = b3SubPos( pose->goal[i].p, b3Body_GetPosition( body ) );
		float miss = b3Length( b3MulAdd( gap, -period, nbTrackOriginVelocity( body ) ) );
		urgency = b3MaxFloat( urgency, b3ClampFloat( ( miss - 0.06f ) / 0.05f, 0.0f, 1.0f ) );
		fastest = b3MaxFloat( fastest, b3Length( pose->velocity[i] ) );
	}
	float sprint = b3ClampFloat( ( fastest - 7.0f ) / 2.0f, 0.0f, 1.0f );

	for ( int i = 0; i < f->boneCount; ++i )
	{
		b3BodyId body = f->bones[i].bodyId;
		b3Vec3 current = b3Body_GetLinearVelocity( body );
		b3WorldTransform goal = pose->goal[i];
		b3Vec3 end = b3RotateVector( goal.q, b3Body_GetLocalCenter( body ) );
		b3Vec3 offset = b3Add( b3SubPos( goal.p, b3Body_GetWorldCenter( body ) ), end );
		b3Vec3 v = b3Add( pose->velocity[i], b3Cross( pose->spin[i], end ) );
		float dist = b3Length( b3MulAdd( offset, -period, current ) );

		// Initial acceleration of a cubic between center-of-mass states. The target already leads by one period.
		b3Vec3 error = b3MulAdd( b3MulAdd( offset, h - period, v ), -h, current );
		b3Vec3 a = b3MulAdd( b3MulSV( 6.0f / ( h * h ), error ), -2.0f / h, b3Sub( v, current ) );
		bool foot = i == nb_humanoidFootLeft || i == nb_humanoidFootRight;
		if ( foot )
		{
			a = nbPreviewFoot( f, i, a, v, current, dist );
		}
		else
		{
			float need = b3ClampFloat( ( dist - 0.023f ) / ( 0.078f - 0.023f ), 0.0f, 1.0f );
			float support = i >= nb_humanoidThighLeft ? urgency : 0.75f * urgency;
			float gain = 0.09f + ( 1.0f - 0.09f ) * need;
			a = b3MulSV( b3MaxFloat( gain, b3MaxFloat( sprint, support ) ), a );
		}

		// Cap the full correction, including clearance and release, in m/s².
		float cap = foot ? 310.0f : 90.0f;
		float n = b3Length( a );
		float m = b3Body_GetMass( body );
		b3Body_ApplyForceToCenter( body, b3MulSV( strength * m * ( n > cap ? cap / n : 1.0f ), a ), true );
	}
}

// The caller has already changed body velocities. Reapply the last network decision without
// the extra rotation targets or angular speeds. Never advance the network or reset its history.
void nbReleasePreview( nbFigure* f )
{
	if ( !nbTracksAnimation( f ) || !f->track->preview )
	{
		return;
	}
	nbTrack* track = f->track;
	track->previewBlend = 0.0f;
	track->balanceEvidence = 0.0f;
	track->supported = false;
	nbEndPreview( f );
	if ( track->decisions > 0 )
	{
		nbTrackApply( f, track, track->targets );
	}
}

// Step immediately before Box3D consumes the forces. No queued assistance survives a knockdown.
void nbPreviewBeforeStep( nbWorld* world )
{
	for ( int i = 0; i < world->figures.count; ++i )
	{
		nbFigure* f = world->figures.data + i;
		if ( !f->isFree && nbTracksAnimation( f ) && f->track->preview )
		{
			nbTrack* track = f->track;
			float weight = nbPreviewWeight( track );
			// Give the legs time to find support before adding any translational correction.
			if ( weight > 0.35f )
			{
				float force = ( weight - 0.35f ) / 0.65f;
				nbPreviewAssist( f, force * force );
			}
		}
	}
}

// A ragdoll must not keep chasing the last angular velocities of the animation.
void nbEndPreview( nbFigure* f )
{
	if ( !f->track->preview )
	{
		return;
	}
	for ( int i = 1; i < f->boneCount; ++i )
	{
		const nbBone* bone = f->bones + i;
		if ( bone->joint == nb_hingeJoint )
		{
			b3RevoluteJoint_SetTargetSpeed( bone->jointId, 0.0f );
		}
		else if ( bone->joint == nb_ballJoint )
		{
			b3SphericalJoint_SetTargetVelocity( bone->jointId, b3Vec3_zero );
		}
	}
}

void nbUpdateTracked( nbFigure* f, float timeStep )
{
	nbTrack* track = f->track;
	if ( track == NULL )
	{
		return;
	}
	float period = 1.0f / track->tracker->controlHz;
	track->wait += timeStep;
	if ( track->wait >= period * ( 1.0f - 1.0e-4f ) )
	{
		track->wait -= period;
		nbTrackKeep( f );
		nbPreviewSample( track, timeStep );
		nbTrackDecide( f, track );
	}
	else if ( timeStep > 0.0f )
	{
		nbPreviewSample( track, timeStep );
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
	if ( track == NULL || !track->animation || !track->hasAimed )
	{
		return b3Vec3_zero;
	}
	if ( track->preview == NULL || track->previewBlend >= 1.0f )
	{
		return track->drift;
	}

	// Predict how far the body will travel relative to the reference before
	// the next steering correction reaches it. Only steer the animation. Do
	// not move the body or change the displacement tested by nbTrackLost.
	b3Vec3 delta = b3Vec3_zero;
	float mass = 0.0f;
	for ( int i = 0; i < track->boneCount; ++i )
	{
		b3BodyId body = f->bones[i].bodyId;
		float m = b3Body_GetMass( body );
		const float* v = track->motion + NB_TRACK_BODY * i + 7;
		b3Vec3 desired = { v[1], v[2], v[0] };
		delta = b3MulAdd( delta, m, b3Sub( nbTrackOriginVelocity( body ), desired ) );
		mass += m;
	}
	// Allow four control ticks to initiate a step after the queued poses.
	// At 30 Hz this looks 0.20 s ahead. Limit only the extra prediction.
	const float lead = ( NB_TRACK_LEAD + 4.0f ) / track->tracker->controlHz;
	const float maxShift = 0.30f;
	b3Vec3 shift = b3MulSV( lead / b3MaxFloat( mass, 1.0f ), delta );
	float distance = b3Length( shift );
	float fraction = 1.0f - nbPreviewWeight( track );
	if ( distance > maxShift )
	{
		fraction *= maxShift / distance;
	}
	return b3MulAdd( track->drift, fraction, shift );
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

float nbTrackStartLift( const nbFigure* f )
{
	const nbTrack* track = f->track;
	return track == NULL || track->animation == false || track->decisions > 0 ? 0.0f : track->tracker->lift;
}

float nbTrackPull( const nbFigure* f )
{
	const nbTrack* track = f->track;
	if ( track != NULL && track->preview && track->previewBlend < 1.0f )
	{
		return b3MaxFloat( track->pull, 1.0f - nbPreviewWeight( track ) );
	}
	return track == NULL || track->animation == false ? 0.0f : track->pull;
}

bool nbTrackLost( nbFigure* f, float timeStep )
{
	nbTrack* track = f->track;
	if ( track == NULL || track->animation == false )
	{
		return false;
	}
	return nbTrackLostRule( track->error, b3Length( track->drift ), &track->lostTime, timeStep );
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

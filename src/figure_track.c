// SPDX-License-Identifier: MIT

// A figure driven by a learned network, F99 in the roadmap: the network is trained by ProtoMotions with the figures of
// this library in Box3D as its simulator, tools/protomotions/sim/, and computed here, so that a game runs it without
// ProtoMotions, without Python and without ONNX Runtime. Round 249.
//
// What the network sees and does is what its trainer gives it and makes of it, rebuilt here from its description, not
// from its code (tools/protomotions/README.md): the bodies of the figure seen from its root, turned so that the root
// looks ahead, and the same of the motion one decision ahead, the height of the root over the ground and what the
// network gave out the decision before; the numbers normalized with the mean and spread the training measured; layers of
// weights with a ramp between them; the output bent into -1 to 1 and spread over the range of every joint. The joints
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

// Live animation can recover from a brief excursion of a limb.
#define NB_TRACK_LOST 0.5f
#define NB_TRACK_FAR 0.75f
#define NB_TRACK_HOLD 0.2f
#define NB_TRACK_REACH_HAND 0.8f
#define NB_TRACK_REACH_FOOT 0.45f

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

	// Optional version 2 feedback for a recorded motion. The immutable gains belong to the network.
	const float* jointFeedback;
	float positionFeedback, velocityFeedback;
	float feedbackFullDistance, feedbackOffDistance;
	float mirrorWeight;
	float handReach, footReach;

	// The weights of a layer for every input in turn, all its outputs next to each other, then its biases
	const float* weights[NB_TRACK_MAX_LAYERS];
	const float* biases[NB_TRACK_MAX_LAYERS];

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
	float feedbackWeight;

	// The decisions taken since the figure began to track, and the seconds since the last
	int decisions;
	float wait;

	// Following the animation of the figure instead of a motion, see nbFigure_TrackAnimation: its pose of the update
	// before, the velocities of the bones from that pose to the one now, where the last decision sent every bone, how far
	// the bone farthest from there was at the decision after, and where the anchor bone was from there, see nbTrackDrift
	bool animation;
	b3WorldTransform* before;
	b3Vec3* aimVelocities;
	b3Vec3* aimSpins;
	b3WorldTransform* aimed;
	bool hasAimed;
	float error;
	b3Vec3 drift;
	float lostTime;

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
	float* mirrorLayers;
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
							float* out, float feedbackWeight )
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
	float* positionError = o;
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
	float* velocityError = o;
	for ( int i = 0; i < n; ++i )
	{
		o = nbTrackPutDifference( heading, motion + NB_TRACK_BODY * i + 7, bodies + NB_TRACK_BODY * i + 7, o );
	}
	for ( int i = 0; i < n; ++i )
	{
		o = nbTrackPutDifference( heading, motion + NB_TRACK_BODY * i + 10, bodies + NB_TRACK_BODY * i + 10, o );
	}

	// Only the relative error channels receive extra gain. The reference transforms and the measured tracking error
	// stay in world units throughout the simulation.
	if ( feedbackWeight > 0.0f )
	{
		float positionGain = 1.0f + t->positionFeedback * feedbackWeight;
		float velocityGain = 1.0f + t->velocityFeedback * feedbackWeight;
		for ( int i = 0; i < 3 * n; ++i )
		{
			positionError[i] *= positionGain;
			velocityError[i] *= velocityGain;
		}
	}
	memcpy( o, previous, sizeof( float ) * (size_t)t->dofs );
}

// The layers: every input normalized and held within the clamp, then each layer its biases plus every input in turn
// times its weights, a ramp after all but the last. An input of zero, as the ramp gives many, adds nothing and is left
// out, which changes no sum.
static void nbTrackNormalizeInput( const nbTracker* t, const float* input, float* x )
{
	for ( int i = 0; i < t->inputs; ++i )
	{
		float v = ( input[i] - t->mean[i] ) / t->spread[i];
		x[i] = b3ClampFloat( v, -t->clamp, t->clamp );
	}
}

static void nbTrackAccumulate( float* to, const float* row, int count, float value )
{
	for ( int j = 0; j < count; ++j )
	{
		to[j] += value * row[j];
	}
}

static void nbTrackRelu( float* values, int count )
{
	for ( int j = 0; j < count; ++j )
	{
		values[j] = values[j] > 0.0f ? values[j] : 0.0f;
	}
}

// Both evaluations visit each input row in its original order. Sharing the row across the two
// poses reduces weight traffic. Each retains its own activations, including zeros after ReLU.
static void nbTrackEvaluate( const nbTracker* t, float* layers, float* output, float* mirror, float* mirrorOutput )
{
	for ( int l = 0; l < t->layerCount; ++l )
	{
		int in = t->sizes[l], out = t->sizes[l + 1];
		bool last = l == t->layerCount - 1;
		size_t here = (size_t)( l % 2 ) * (size_t)t->widest;
		size_t next = (size_t)( ( l + 1 ) % 2 ) * (size_t)t->widest;
		const float* x = layers + here;
		float* to = last ? output : layers + next;
		memcpy( to, t->biases[l], sizeof( float ) * (size_t)out );
		float* other = NULL;
		if ( mirror != NULL )
		{
			other = last ? mirrorOutput : mirror + next;
			memcpy( other, t->biases[l], sizeof( float ) * (size_t)out );
		}
		for ( int i = 0; i < in; ++i )
		{
			const float* row = t->weights[l] + (size_t)i * (size_t)out;
			float xi = x[i];
			float reflected = mirror != NULL ? mirror[here + (size_t)i] : 0.0f;
			if ( xi != 0.0f && reflected != 0.0f )
			{
				for ( int j = 0; j < out; ++j )
				{
					to[j] += xi * row[j];
					other[j] += reflected * row[j];
				}
			}
			else if ( xi != 0.0f )
			{
				nbTrackAccumulate( to, row, out, xi );
			}
			else if ( reflected != 0.0f )
			{
				nbTrackAccumulate( other, row, out, reflected );
			}
		}
		if ( last == false )
		{
			nbTrackRelu( to, out );
			if ( other != NULL )
			{
				nbTrackRelu( other, out );
			}
		}
	}
}

static void nbTrackForward( const nbTracker* t, const float* input, float* layers, float* output )
{
	nbTrackNormalizeInput( t, input, layers );
	nbTrackEvaluate( t, layers, output, NULL, NULL );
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
	if ( ( version < 1 || version > 4 ) || bones != nb_humanoidBoneCount || dofs < 1 || anchor < 0 || anchor >= bones || layerCount < 1 ||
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
	if ( version >= 2 )
	{
		floats += 4 + (size_t)bones + ( version >= 3 ? 1u : 0u ) + ( version >= 4 ? 2u : 0u );
	}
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
	if ( version >= 2 )
	{
		t->positionFeedback = p[0];
		t->velocityFeedback = p[1];
		t->feedbackFullDistance = p[2];
		t->feedbackOffDistance = p[3];
		t->jointFeedback = p + 4;
		valid = valid && isfinite( p[0] ) && p[0] >= 0.0f && isfinite( p[1] ) && p[1] >= 0.0f &&
				p[2] >= 0.0f && p[2] < p[3] && isfinite( p[3] );
		for ( int i = 0; i < bones; ++i )
		{
			float gain = t->jointFeedback[i];
			valid = valid && gain >= 0.0f && gain <= 1.0f;
		}
	}
	if ( version >= 3 )
	{
		t->mirrorWeight = t->jointFeedback[bones];
		valid = valid && t->mirrorWeight >= 0.0f && t->mirrorWeight <= 1.0f;
	}
	if ( version >= 4 )
	{
		const float* reach = t->jointFeedback + bones + 1;
		t->handReach = reach[0];
		t->footReach = reach[1];
		valid = valid && isfinite( reach[0] ) && reach[0] >= 0.0f && reach[0] <= 4.0f &&
				isfinite( reach[1] ) && reach[1] >= 0.0f && reach[1] <= 4.0f;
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
	nbTrackObserve( t, bodies, motion, bodies[NB_TRACK_BODY * t->anchor + 2] - groundHeight, previous, input, 0.0f );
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

// The bodies and the reference are stored in the trainer's axes. Compare the child to its parent in the axes and
// body order of the actual Box3D joint, the same frame used by the spring target below.
static b3Quat nbTrackBodyRotation( const float* bodies, int bone )
{
	const float* q = bodies + NB_TRACK_BODY * bone + 3;
	return (b3Quat){ { q[1], q[2], q[0] }, q[3] };
}

static b3Quat nbTrackJointRotation( const nbTrack* track, const float* bodies, int parent, int bone )
{
	b3Quat relative = b3InvMulQuat( nbTrackBodyRotation( bodies, parent ), nbTrackBodyRotation( bodies, bone ) );
	b3Quat across = track->boneIsB[bone] ? relative : b3Conjugate( relative );
	return b3NormalizeQuat( b3MulQuat( b3InvMulQuat( track->frameA[bone], across ), track->frameB[bone] ) );
}

// Correct the learned motor target by a fraction of the orientation error along its shorter arc.
// Limit the share of a large error to about 0.25 radians. The joint keeps its original spring and torque limit.
static b3Quat nbTrackCorrectTarget( const nbTrack* track, int parent, int bone, b3Quat target, float gain )
{
	b3Quat current = nbTrackJointRotation( track, track->bodies, parent, bone );
	b3Quat reference = nbTrackJointRotation( track, track->motion, parent, bone );
	b3Quat gap = b3NormalizeQuat( b3MulQuat( reference, b3Conjugate( current ) ) );
	if ( gap.s < 0.0f )
	{
		gap = b3NegateQuat( gap );
	}
	float halfAngle = nbTrackAtan2( b3Length( gap.v ), gap.s );
	float share = halfAngle > 0.0f ? b3MinFloat( gain, 0.125f / halfAngle ) : gain;
	b3Quat correction = b3NLerp( b3Quat_identity, gap, share );
	return b3NormalizeQuat( b3MulQuat( correction, target ) );
}

// Read a position from the observation in Box3D axes.
static b3Vec3 nbTrackWorldPosition( const float* observation, int bone )
{
	const float* v = observation + NB_TRACK_BODY * bone;
	return ( b3Vec3 ){ v[1], v[2], v[0] };
}

b3Vec3 nbTrackReachTurn( b3Vec3 lever, b3Vec3 endError, b3Vec3 jointError, float gain )
{
	b3Vec3 error = b3MulAdd( endError, -0.75f, jointError );
	b3Vec3 turn = b3MulSV( gain / ( b3Dot( lever, lever ) + 0.04f ), b3Cross( lever, error ) );
	float angle = b3Length( turn );
	return angle > 0.26f ? b3MulSV( 0.26f / angle, turn ) : turn;
}

// Pull a hand or foot closer with the two joints of its limb. A small rotation moves the endpoint perpendicular
// to the lever from this joint. The cross product gives the rotation in world axes, then we turn it into the
// actual spring's frame. All motion still comes from the existing torque-limited springs.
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
	bool hand = end == nb_humanoidHandLeft || end == nb_humanoidHandRight;
	float gain = hand ? track->tracker->handReach : track->tracker->footReach;
	if ( track->animation )
	{
		gain = hand ? NB_TRACK_REACH_HAND : NB_TRACK_REACH_FOOT;
	}
	// In the humanoid each three-bone chain is ordered from proximal to distal.
	if ( gain == 0.0f || f->bones[end].parent != end - 1 || f->bones[end - 1].parent != end - 2 )
	{
		return target;
	}

	b3Vec3 currentEnd = nbTrackWorldPosition( track->bodies, end );
	b3Vec3 currentJoint = nbTrackWorldPosition( track->bodies, bone );
	b3Vec3 lever = b3Sub( currentEnd, currentJoint );
	b3Vec3 error = b3Sub( nbTrackWorldPosition( track->motion, end ), currentEnd );
	b3Vec3 jointError = b3Sub( nbTrackWorldPosition( track->motion, bone ), currentJoint );
	b3Vec3 turn = nbTrackReachTurn( lever, error, jointError, gain );
	int bodyA = track->boneIsB[bone] ? f->bones[bone].parent : bone;
	b3Quat frame = b3MulQuat( nbTrackBodyRotation( track->bodies, bodyA ), track->frameA[bone] );
	b3Vec3 localTurn = b3InvRotateVector( frame, turn );
	if ( track->boneIsB[bone] == false )
	{
		localTurn = b3Neg( localTurn );
	}
	return b3NormalizeQuat( b3MulQuat( nbTrackFromVector( localTurn ), target ) );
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
		b3Quat turned = b3MulQuat( bone->rest.q, nbTrackFromVector( vector ) );
		b3Quat across = track->boneIsB[i] ? turned : b3Conjugate( turned );
		b3Quat target =
			b3NormalizeQuat( b3MulQuat( b3MulQuat( b3Conjugate( track->frameA[i] ), across ), track->frameB[i] ) );
		if ( track->feedbackWeight > 0.0f && track->tracker->jointFeedback[i] > 0.0f )
		{
			target = nbTrackCorrectTarget( track, bone->parent, i, target,
										  track->feedbackWeight * track->tracker->jointFeedback[i] );
		}
		if ( track->animation || track->tracker->handReach > 0.0f || track->tracker->footReach > 0.0f )
		{
			target = nbTrackReachTarget( f, track, i, target );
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

// The observation looks one decision ahead. Bring its positions back one decision to estimate the present error,
// then project the relative velocity three decisions ahead. Ease off as either error grows. Reintroduce feedback
// over half a second so a single good frame after a disturbance cannot switch the full correction back on.
static float nbTrackFeedbackWeight( const nbTrack* track )
{
	const nbTracker* t = track->tracker;
	float period = 1.0f / t->controlHz;
	float worstSquared = 0.0f;
	for ( int i = 0; i < track->boneCount; ++i )
	{
		const float* reference = track->motion + NB_TRACK_BODY * i;
		const float* current = track->bodies + NB_TRACK_BODY * i;
		float presentSquared = 0.0f, predictedSquared = 0.0f;
		for ( int axis = 0; axis < 3; ++axis )
		{
			float error = ( reference[axis] - current[axis] ) - period * reference[7 + axis];
			float predicted = error + 3.0f * period * ( reference[7 + axis] - current[7 + axis] );
			presentSquared += error * error;
			predictedSquared += predicted * predicted;
		}
		worstSquared = b3MaxFloat( worstSquared, b3MaxFloat( presentSquared, predictedSquared ) );
	}
	float weight = b3ClampFloat( ( t->feedbackOffDistance - sqrtf( worstSquared ) ) /
									( t->feedbackOffDistance - t->feedbackFullDistance ), 0.0f, 1.0f );
	return b3MinFloat( weight * weight * ( 3.0f - 2.0f * weight ), track->feedbackWeight + 2.0f * period );
}

// Reflection in the sagittal plane swaps the limbs. In the trainer's axes y points left. A position or a
// linear velocity changes the sign of y. A rotation axis or an angular velocity changes the signs of x and z.
static const int nbTrackMirrorBone[nb_humanoidBoneCount] = {
	nb_humanoidPelvis, nb_humanoidBelly, nb_humanoidRibs, nb_humanoidLowerChest, nb_humanoidChest, nb_humanoidNeck,
	nb_humanoidHead, nb_humanoidUpperArmRight, nb_humanoidForearmRight, nb_humanoidHandRight, nb_humanoidUpperArmLeft,
	nb_humanoidForearmLeft, nb_humanoidHandLeft, nb_humanoidThighRight, nb_humanoidShinRight, nb_humanoidFootRight,
	nb_humanoidThighLeft, nb_humanoidShinLeft, nb_humanoidFootLeft
};

static void nbTrackMirrorBodies( const float* source, float* mirrored )
{
	const float sign[NB_TRACK_BODY] = { 1, -1, 1, -1, 1, -1, 1, 1, -1, 1, -1, 1, -1 };
	for ( int i = 0; i < nb_humanoidBoneCount; ++i )
	{
		const float* body = source + NB_TRACK_BODY * nbTrackMirrorBone[i];
		for ( int k = 0; k < NB_TRACK_BODY; ++k )
		{
			*mirrored++ = body[k] * sign[k];
		}
	}
}

// Positive elbow and knee angles have the same meaning on both sides. A ball joint uses a rotation vector.
static float nbTrackMirrorSign( int dofs, int axis )
{
	return dofs == 1 || axis == 1 ? 1.0f : -1.0f;
}

static bool nbTrackCanMirror( const nbFigure* f, const nbTrack* track )
{
	const nbTracker* t = track->tracker;
	if ( t->mirrorWeight == 0.0f || nbTrackMirrorBone[t->anchor] != t->anchor )
	{
		return false;
	}
	for ( int i = 1; i < f->boneCount; ++i )
	{
		int peer = nbTrackMirrorBone[i], parent = f->bones[i].parent;
		int dofs = nbTrackDofs( f->bones + i );
		if ( parent < 0 || f->bones[peer].parent != nbTrackMirrorBone[parent] || dofs != nbTrackDofs( f->bones + peer ) )
		{
			return false;
		}
		if ( dofs == 1 )
		{
			b3Vec3 axis = b3RotateVector( f->bones[i].jointFrame, b3Vec3_axisZ );
			b3Vec3 other = b3RotateVector( f->bones[peer].jointFrame, b3Vec3_axisZ );
			if ( b3Dot( (b3Vec3){ axis.x, -axis.y, -axis.z }, other ) < 0.9999f )
			{
				return false;
			}
		}
		for ( int k = 0; k < dofs; ++k )
		{
			int a = track->dofStart[i] + k, b = track->dofStart[peer] + k;
			if ( t->scale[a] != t->scale[b] || t->offset[a] != nbTrackMirrorSign( dofs, k ) * t->offset[b] )
			{
				return false;
			}
		}
	}
	return true;
}

static void nbTrackMirrorAction( const nbFigure* f, const nbTrack* track, const float* source, float* mirrored )
{
	for ( int i = 1; i < f->boneCount; ++i )
	{
		int dofs = nbTrackDofs( f->bones + i );
		const float* peer = source + track->dofStart[nbTrackMirrorBone[i]];
		for ( int k = 0; k < dofs; ++k )
		{
			mirrored[track->dofStart[i] + k] = nbTrackMirrorSign( dofs, k ) * peer[k];
		}
	}
}

// Evaluate the same policy on the reflected observation and previous action. Blend in that decision after
// reflecting it back into the real joints. Only the real figure advances and collides with the ground.
static void nbTrackBlendMirroredAction( const nbFigure* f, nbTrack* track, float rootHeight )
{
	const nbTracker* t = track->tracker;
	float bodies[nb_humanoidBoneCount * NB_TRACK_BODY], motion[nb_humanoidBoneCount * NB_TRACK_BODY];
	float reflected[3 * nb_humanoidBoneCount], action[3 * nb_humanoidBoneCount];
	nbTrackMirrorBodies( track->bodies, bodies );
	nbTrackMirrorBodies( track->motion, motion );
	nbTrackMirrorAction( f, track, track->previous, reflected );
	nbTrackNormalizeInput( t, track->input, track->layers );
	nbTrackObserve( t, bodies, motion, rootHeight, reflected, track->input, track->feedbackWeight );
	nbTrackNormalizeInput( t, track->input, track->mirrorLayers );
	nbTrackEvaluate( t, track->layers, track->action, track->mirrorLayers, action );
	nbTrackMirrorAction( f, track, action, reflected );
	for ( int k = 0; k < t->dofs; ++k )
	{
		track->action[k] += t->mirrorWeight * ( reflected[k] - track->action[k] );
	}
}

// The network decides: what it sees of the bodies now and of the motion one decision ahead, what it gives out, where the
// joints go. Following the animation, the motion one decision ahead is the pose of the animation now, which runs that
// far ahead of the bodies, see nbFigure_TrackAnimation, over the ground the animation stands on, and how far the bones
// are from where the decision before sent them is the error.
static void nbTrackDecide( nbFigure* f, nbTrack* track )
{
	const nbTracker* t = track->tracker;
	b3Pos origin = b3Body_GetPosition( f->bones[t->anchor].bodyId );
	double ahead = (double)( track->decisions + 1 ) / (double)t->controlHz;
	float farthest = 0.0f;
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
			transform = f->targets[i];
			velocity = track->aimVelocities[i];
			spin = track->aimSpins[i];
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
		track->groundHeight = (float)f->frame.p.y;
	}
	float rootHeight = (float)( origin.y - (double)track->groundHeight );
	if ( track->animation == false && t->jointFeedback != NULL )
	{
		track->feedbackWeight = nbTrackFeedbackWeight( track );
	}
	nbTrackObserve( t, track->bodies, track->motion, rootHeight, track->previous, track->input, track->feedbackWeight );
	if ( track->mirrorLayers != NULL )
	{
		nbTrackBlendMirroredAction( f, track, rootHeight );
	}
	else
	{
		nbTrackForward( t, track->input, track->layers, track->action );
	}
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
	nbFree( track->before, sizeof( b3WorldTransform ) * ( track->animation ? bones : 0 ) );
	nbFree( track->aimVelocities, sizeof( b3Vec3 ) * ( track->animation ? bones : 0 ) );
	nbFree( track->aimSpins, sizeof( b3Vec3 ) * ( track->animation ? bones : 0 ) );
	nbFree( track->aimed, sizeof( b3WorldTransform ) * ( track->animation ? bones : 0 ) );
	if ( track->mirrorLayers != NULL )
	{
		nbFree( track->mirrorLayers, 2 * (size_t)track->tracker->widest * sizeof( float ) );
	}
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
	if ( nbTrackCanMirror( f, track ) )
	{
		track->mirrorLayers = nbAlloc( 2 * (size_t)t->widest * sizeof( float ) );
	}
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

bool nbStartTrackingAnimation( nbFigure* f, const nbTracker* tracker )
{
	const nbTracker* t = tracker;
	if ( nbTrackFits( f, t ) == false )
	{
		return false;
	}

	nbTrack* track = nbCreateTrack( f, t );
	size_t n = (size_t)f->boneCount;
	track->animation = true;
	track->before = nbAlloc( sizeof( b3WorldTransform ) * n );
	track->aimVelocities = nbAlloc( sizeof( b3Vec3 ) * n );
	track->aimSpins = nbAlloc( sizeof( b3Vec3 ) * n );
	track->aimed = nbAlloc( sizeof( b3WorldTransform ) * n );
	memcpy( track->before, f->targets, sizeof( b3WorldTransform ) * n );
	memcpy( track->aimed, f->targets, sizeof( b3WorldTransform ) * n );
	track->groundHeight = (float)f->frame.p.y;

	// Until the animation moves on, it goes on as the bones go toward it: kinematic, they move to where it is now
	for ( size_t i = 0; i < n; ++i )
	{
		b3BodyId body = f->bones[i].bodyId;
		track->aimVelocities[i] = nbTrackOriginVelocity( body );
		track->aimSpins[i] = b3Body_GetAngularVelocity( body );
	}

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
	float rate = 1.0f / timeStep;
	for ( int i = 0; i < f->boneCount; ++i )
	{
		b3WorldTransform now = f->targets[i];
		track->aimVelocities[i] = b3MulSV( rate, b3SubPos( now.p, track->before[i].p ) );
		track->aimSpins[i] = nbTrackTurnRate( track->before[i].q, now.q, timeStep );
		track->before[i] = now;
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

bool nbTracksAnimation( const nbFigure* f )
{
	return f->state == nb_figureTracked && f->track != NULL && f->track->animation;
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
		nbTrackDecide( f, track );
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

// The recorded pose at the current physics time, using the same interpolation as the tracking error.
void nbTrackReferencePose( const nbFigure* f, b3WorldTransform* transforms, int count )
{
	double seconds = (double)nbTrackTime( f );
	for ( int i = 0; i < count; ++i )
	{
		b3Vec3 velocity, spin;
		nbTrackSample( f->track, seconds, i, transforms + i, &velocity, &spin );
	}
}

bool nbTrackLostRule( float error, float anchorError, float* held, float timeStep )
{
	*held = error > NB_TRACK_LOST ? *held + timeStep : 0.0f;
	return *held >= NB_TRACK_HOLD || anchorError > NB_TRACK_LOST || error > NB_TRACK_FAR;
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

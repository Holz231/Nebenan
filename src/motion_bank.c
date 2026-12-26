// SPDX-License-Identifier: MIT

// A bank of recorded motions, F101 in the roadmap: the frames of the recordings of one style of 100STYLE on the bones
// of the library, as tools/protomotions/export_bank.py writes them, for a steering that plays recordings instead of
// computing a gait. The steering looks for the frame to go on from by numbers the bank works out once as it loads:
// where the root goes in the next second, where the feet are and how fast they and the root go. Round R2.
//
// Deterministic as the rest of the library: every sum in a fixed order, no fused multiply-add (the library is built
// with -ffp-contract=off), and no function of the libm but the square root, which IEEE rounds the same everywhere.

#include "core.h"
#include "figure.h"
#include "motion_bank.h"

#include "nebenan/nebenan.h"

#include <float.h>
#include <math.h>
#include <stdint.h>
#include <string.h>

// The bytes of the name of a motion in the file
#define NB_BANK_NAME 32

// Of every frame in the file: the root, its place and rotation, the rotation of every other bone, whether each foot
// stands
#define NB_BANK_WIDTH( bones ) ( 3 + 4 + 4 * ( ( bones ) - 1 ) + 2 )

// How far the joint of a bone may lie past its limits before the frame counts as past them, in radians: 5 degrees
#define NB_BANK_PAST 0.0872665f

// The frames the features look ahead to at 30 frames a second: a third, two thirds and a whole second
#define NB_BANK_AHEAD_COUNT 3

// The frames of a block of the search, see nbMotionBank::blockLow
#define NB_BANK_BLOCK 16

// The humanoid the bank works out its features for, see nbMakeHumanoidBones
#define NB_BANK_HEIGHT 1.8f
#define NB_BANK_MASS 74.0f

// The feet of the humanoid of the library, left then right
static const int nbBankFootBones[2] = { 15, 18 };

struct nbMotionBank
{
	int bones;
	int motionCount;
	int frameCount;
	float frameRate;

	// Of every motion its first frame, and the frames of all of them after it
	int* starts;
	char* names;

	// Of every frame the numbers of the file, its features and whether a steering can go on from it
	float* frames;
	float* features;
	uint8_t* search;

	// The spread of every group of features over the frames to go on from, see nbBankSearch
	float spread[NB_BANK_GROUPS];

	// Of every block of NB_BANK_BLOCK frames the least and the most of every feature over its frames to go on from, so a
	// search can pass over a block that cannot hold a better frame, see nbBankSearch
	int blockCount;
	float* blockLow;
	float* blockHigh;

	int searchCount;
	int pastCount;
	float mostPast;
	size_t bytes;
};

static b3Quat nbBankQuat( const float* p )
{
	return (b3Quat){ { p[0], p[1], p[2] }, p[3] };
}

// The rotation of a bone in a frame of the file, the root's identity
static b3Quat nbBankRotation( const float* frame, int bone )
{
	return bone == 0 ? b3Quat_identity : nbBankQuat( frame + 7 + 4 * ( bone - 1 ) );
}

// The root on the ground and the way it faces in a frame: its place with y at zero, and its z axis laid flat, the way
// the figure looks. A root that looks straight up or down faces where its y axis lies flat instead.
static void nbBankGroundFrame( const float* frame, b3Vec3* origin, b3Vec3* ahead )
{
	b3Quat q = nbBankQuat( frame + 3 );
	b3Vec3 z = b3RotateVector( q, (b3Vec3){ 0.0f, 0.0f, 1.0f } );
	b3Vec3 flat = { z.x, 0.0f, z.z };
	if ( b3Dot( flat, flat ) < 1.0e-6f )
	{
		b3Vec3 y = b3RotateVector( q, (b3Vec3){ 0.0f, 1.0f, 0.0f } );
		flat = (b3Vec3){ y.x, 0.0f, y.z };
	}
	*origin = (b3Vec3){ frame[0], 0.0f, frame[2] };
	*ahead = b3Normalize( flat );
}

// A vector of the world in the frame of a root on the ground that faces ahead: x to its left, y up, z ahead
static b3Vec3 nbBankLocal( b3Vec3 ahead, b3Vec3 v )
{
	b3Vec3 left = { ahead.z, 0.0f, -ahead.x };
	return (b3Vec3){ b3Dot( left, v ), v.y, b3Dot( ahead, v ) };
}

// The centers of the boxes of both feet in the world, for the bones of the humanoid
static void nbBankFeetOf( const nbMotionBank* bank, const nbBoneDef* bones, const float* frame, b3Vec3* feet )
{
	b3Vec3 p[nb_humanoidBoneCount];
	b3Quat q[nb_humanoidBoneCount];
	for ( int i = 0; i < bank->bones; ++i )
	{
		int up = bones[i].parent;
		if ( up < 0 )
		{
			p[i] = (b3Vec3){ frame[0], frame[1], frame[2] };
			q[i] = nbBankQuat( frame + 3 );
			continue;
		}
		q[i] = b3NormalizeQuat( b3MulQuat( q[up], b3MulQuat( bones[i].restTransform.q, nbBankRotation( frame, i ) ) ) );
		p[i] = b3Add( p[up], b3RotateVector( q[up], bones[i].restTransform.p ) );
	}
	for ( int k = 0; k < 2; ++k )
	{
		int foot = nbBankFootBones[k];
		feet[k] = b3Add( p[foot], b3RotateVector( q[foot], bones[foot].center ) );
	}
}

// The group of a feature, see NB_BANK_GROUPS: the way ahead and where the figure faces then, four numbers for each
// third of a second, then the feet, how fast they go and how fast the root goes
static int nbBankGroupOf( int feature )
{
	if ( feature < 12 )
	{
		return ( feature % 4 ) < 2 ? 0 : 1;
	}
	return feature < 18 ? 2 : feature < 24 ? 3 : 4;
}

// The features of every frame, see NB_BANK_FEATURES, and whether a steering can go on from it: a frame with a second of
// its motion ahead of it. A frame nearer the end looks ahead to the last frame of its motion.
static void nbBankFeatures( nbMotionBank* bank, const nbBoneDef* bones )
{
	int width = NB_BANK_WIDTH( bank->bones );
	int aheadFrames[NB_BANK_AHEAD_COUNT];
	for ( int a = 0; a < NB_BANK_AHEAD_COUNT; ++a )
	{
		aheadFrames[a] = (int)( bank->frameRate * (float)( a + 1 ) / (float)NB_BANK_AHEAD_COUNT + 0.5f );
	}
	b3Vec3* feet = nbAlloc( sizeof( b3Vec3 ) * 2 * (size_t)bank->frameCount );
	for ( int i = 0; i < bank->frameCount; ++i )
	{
		nbBankFeetOf( bank, bones, bank->frames + (size_t)i * (size_t)width, feet + 2 * i );
	}

	bank->searchCount = 0;
	for ( int m = 0; m < bank->motionCount; ++m )
	{
		int first = bank->starts[m], last = bank->starts[m + 1] - 1;
		for ( int i = first; i <= last; ++i )
		{
			const float* frame = bank->frames + (size_t)i * (size_t)width;
			float* out = bank->features + (size_t)i * NB_BANK_FEATURES;
			b3Vec3 origin, ahead;
			nbBankGroundFrame( frame, &origin, &ahead );
			for ( int a = 0; a < NB_BANK_AHEAD_COUNT; ++a )
			{
				int j = b3MinInt( i + aheadFrames[a], last );
				b3Vec3 o, f;
				nbBankGroundFrame( bank->frames + (size_t)j * (size_t)width, &o, &f );
				b3Vec3 place = nbBankLocal( ahead, b3Sub( o, origin ) );
				b3Vec3 face = nbBankLocal( ahead, f );
				out[4 * a + 0] = place.x;
				out[4 * a + 1] = place.z;
				out[4 * a + 2] = face.x;
				out[4 * a + 3] = face.z;
			}

			// Velocities from the frame before to the one after, at the ends of a motion from the frame itself
			int before = b3MaxInt( i - 1, first ), after = b3MinInt( i + 1, last );
			float rate = after > before ? bank->frameRate / (float)( after - before ) : 0.0f;
			for ( int k = 0; k < 2; ++k )
			{
				b3Vec3 place = nbBankLocal( ahead, b3Sub( feet[2 * i + k], origin ) );
				b3Vec3 moved = b3MulSV( rate, b3Sub( feet[2 * after + k], feet[2 * before + k] ) );
				b3Vec3 speed = nbBankLocal( ahead, moved );
				out[12 + 3 * k + 0] = place.x;
				out[12 + 3 * k + 1] = place.y;
				out[12 + 3 * k + 2] = place.z;
				out[18 + 3 * k + 0] = speed.x;
				out[18 + 3 * k + 1] = speed.y;
				out[18 + 3 * k + 2] = speed.z;
			}
			const float* a0 = bank->frames + (size_t)before * (size_t)width;
			const float* a1 = bank->frames + (size_t)after * (size_t)width;
			b3Vec3 moved = { rate * ( a1[0] - a0[0] ), rate * ( a1[1] - a0[1] ), rate * ( a1[2] - a0[2] ) };
			b3Vec3 speed = nbBankLocal( ahead, moved );
			out[24] = speed.x;
			out[25] = speed.y;
			out[26] = speed.z;

			bool search = i + aheadFrames[NB_BANK_AHEAD_COUNT - 1] <= last;
			bank->search[i] = search ? 1 : 0;
			bank->searchCount += search ? 1 : 0;
		}
	}
	nbFree( feet, sizeof( b3Vec3 ) * 2 * (size_t)bank->frameCount );

	// The spread of every group: the root of the mean square of its features about their means, over the frames to go
	// on from, the same for every feature of the group so that a group weighs its directions alike
	double mean[NB_BANK_FEATURES] = { 0 };
	double square[NB_BANK_FEATURES] = { 0 };
	for ( int i = 0; i < bank->frameCount; ++i )
	{
		if ( bank->search[i] == 0 )
		{
			continue;
		}
		const float* out = bank->features + (size_t)i * NB_BANK_FEATURES;
		for ( int k = 0; k < NB_BANK_FEATURES; ++k )
		{
			mean[k] += out[k];
			square[k] += (double)out[k] * out[k];
		}
	}
	double count = b3MaxInt( bank->searchCount, 1 );
	double group[NB_BANK_GROUPS] = { 0 };
	int members[NB_BANK_GROUPS] = { 0 };
	for ( int k = 0; k < NB_BANK_FEATURES; ++k )
	{
		double m = mean[k] / count;
		double variance = square[k] / count - m * m;
		int g = nbBankGroupOf( k );
		group[g] += variance > 0.0 ? variance : 0.0;
		members[g] += 1;
	}
	for ( int g = 0; g < NB_BANK_GROUPS; ++g )
	{
		double variance = group[g] / members[g];
		bank->spread[g] = variance > 1.0e-8 ? (float)sqrt( variance ) : 1.0f;
	}

	bank->blockCount = ( bank->frameCount + NB_BANK_BLOCK - 1 ) / NB_BANK_BLOCK;
	bank->blockLow = nbAlloc( sizeof( float ) * NB_BANK_FEATURES * (size_t)bank->blockCount );
	bank->blockHigh = nbAlloc( sizeof( float ) * NB_BANK_FEATURES * (size_t)bank->blockCount );
	for ( int b = 0; b < bank->blockCount; ++b )
	{
		float* low = bank->blockLow + (size_t)b * NB_BANK_FEATURES;
		float* high = bank->blockHigh + (size_t)b * NB_BANK_FEATURES;
		for ( int k = 0; k < NB_BANK_FEATURES; ++k )
		{
			low[k] = FLT_MAX;
			high[k] = -FLT_MAX;
		}
		int end = b3MinInt( ( b + 1 ) * NB_BANK_BLOCK, bank->frameCount );
		for ( int i = b * NB_BANK_BLOCK; i < end; ++i )
		{
			if ( bank->search[i] == 0 )
			{
				continue;
			}
			const float* out = bank->features + (size_t)i * NB_BANK_FEATURES;
			for ( int k = 0; k < NB_BANK_FEATURES; ++k )
			{
				low[k] = b3MinFloat( low[k], out[k] );
				high[k] = b3MaxFloat( high[k], out[k] );
			}
		}
	}
}

// How many frames take a joint more than NB_BANK_PAST past its limits, and how far the farthest goes, limits that follow
// a hinge for its angle in the frame, see nbBoneDef::lowerSwingYBent
static void nbBankCheck( nbMotionBank* bank, const nbBoneDef* bones )
{
	int width = NB_BANK_WIDTH( bank->bones );
	bank->pastCount = 0;
	bank->mostPast = 0.0f;
	b3Quat* rotations = nbAlloc( sizeof( b3Quat ) * (size_t)bank->bones );
	rotations[0] = b3Quat_identity;
	for ( int i = 0; i < bank->frameCount; ++i )
	{
		const float* frame = bank->frames + (size_t)i * (size_t)width;
		for ( int b = 1; b < bank->bones; ++b )
		{
			rotations[b] = nbBankRotation( frame, b );
		}
		float most = 0.0f;
		for ( int b = 1; b < bank->bones; ++b )
		{
			nbJointCheck check = nbCheckPoseJoint( bones, b, rotations );
			most = b3MaxFloat( most, b3MaxFloat( check.twist, check.swing ) );
		}
		bank->pastCount += most > NB_BANK_PAST ? 1 : 0;
		bank->mostPast = b3MaxFloat( bank->mostPast, most );
	}
	nbFree( rotations, sizeof( b3Quat ) * (size_t)bank->bones );
}

static void nbBankFree( nbMotionBank* bank )
{
	int width = NB_BANK_WIDTH( bank->bones );
	nbFree( bank->starts, sizeof( int ) * (size_t)( bank->motionCount + 1 ) );
	nbFree( bank->names, (size_t)bank->motionCount * ( NB_BANK_NAME + 1 ) );
	nbFree( bank->frames, sizeof( float ) * (size_t)width * (size_t)bank->frameCount );
	nbFree( bank->features, sizeof( float ) * NB_BANK_FEATURES * (size_t)bank->frameCount );
	nbFree( bank->search, (size_t)bank->frameCount );
	nbFree( bank->blockLow, sizeof( float ) * NB_BANK_FEATURES * (size_t)bank->blockCount );
	nbFree( bank->blockHigh, sizeof( float ) * NB_BANK_FEATURES * (size_t)bank->blockCount );
	nbFree( bank, sizeof( nbMotionBank ) );
}

nbMotionBank* nbCreateMotionBank( const void* data, size_t size )
{
	const unsigned char* bytes = data;
	if ( bytes == NULL || size < 28 || memcmp( bytes, "NBBANK01", 8 ) != 0 )
	{
		return NULL;
	}

	int head[4];
	float rate;
	memcpy( head, bytes + 8, sizeof( head ) );
	memcpy( &rate, bytes + 24, sizeof( float ) );
	int version = head[0], bones = head[1], motions = head[2];
	if ( version != 1 || bones != nb_humanoidBoneCount || motions < 1 || motions > 100000 || !( rate >= 1.0f && rate <= 1000.0f ) )
	{
		return NULL;
	}

	size_t at = 28, table = (size_t)motions * ( sizeof( int ) + NB_BANK_NAME );
	if ( size < at + table )
	{
		return NULL;
	}
	size_t total = 0;
	for ( int m = 0; m < motions; ++m )
	{
		int frames;
		memcpy( &frames, bytes + at + (size_t)m * ( sizeof( int ) + NB_BANK_NAME ), sizeof( int ) );
		if ( frames < 1 || frames > 10000000 )
		{
			return NULL;
		}
		total += (size_t)frames;
	}
	int width = NB_BANK_WIDTH( bones );
	if ( total > 100000000 || size != at + table + sizeof( float ) * (size_t)width * total )
	{
		return NULL;
	}

	nbMotionBank* bank = nbAlloc( sizeof( nbMotionBank ) );
	memset( bank, 0, sizeof( nbMotionBank ) );
	bank->bones = bones;
	bank->motionCount = motions;
	bank->frameCount = (int)total;
	bank->frameRate = rate;
	bank->starts = nbAlloc( sizeof( int ) * (size_t)( motions + 1 ) );
	bank->names = nbAlloc( (size_t)motions * ( NB_BANK_NAME + 1 ) );
	bank->frames = nbAlloc( sizeof( float ) * (size_t)width * total );
	bank->features = nbAlloc( sizeof( float ) * NB_BANK_FEATURES * total );
	bank->search = nbAlloc( total );

	int start = 0;
	for ( int m = 0; m < motions; ++m )
	{
		const unsigned char* entry = bytes + at + (size_t)m * ( sizeof( int ) + NB_BANK_NAME );
		int frames;
		memcpy( &frames, entry, sizeof( int ) );
		bank->starts[m] = start;
		start += frames;
		char* name = bank->names + (size_t)m * ( NB_BANK_NAME + 1 );
		memcpy( name, entry + sizeof( int ), NB_BANK_NAME );
		name[NB_BANK_NAME] = '\0';
	}
	bank->starts[motions] = start;
	memcpy( bank->frames, bytes + at + table, sizeof( float ) * (size_t)width * total );

	// Every number a real number, every rotation a rotation: a file that is not is no bank
	for ( size_t i = 0; i < (size_t)width * total; ++i )
	{
		if ( !( bank->frames[i] > -1.0e6f && bank->frames[i] < 1.0e6f ) )
		{
			nbBankFree( bank );
			return NULL;
		}
	}

	nbBoneDef rig[nb_humanoidBoneCount];
	nbMakeHumanoidBones( NB_BANK_HEIGHT, NB_BANK_MASS, rig, nb_humanoidBoneCount );
	nbBankFeatures( bank, rig );
	nbBankCheck( bank, rig );
	bank->bytes = sizeof( nbMotionBank ) + sizeof( int ) * (size_t)( motions + 1 ) + (size_t)motions * ( NB_BANK_NAME + 1 ) +
				  sizeof( float ) * ( (size_t)width + NB_BANK_FEATURES ) * total + total +
				  2 * sizeof( float ) * NB_BANK_FEATURES * (size_t)bank->blockCount;
	return bank;
}

void nbDestroyMotionBank( nbMotionBank* bank )
{
	if ( bank != NULL )
	{
		nbBankFree( bank );
	}
}

nbMotionBankInfo nbMotionBank_GetInfo( const nbMotionBank* bank )
{
	nbMotionBankInfo info = { 0 };
	if ( bank != NULL )
	{
		info.motionCount = bank->motionCount;
		info.frameCount = bank->frameCount;
		info.frameRate = bank->frameRate;
		info.searchCount = bank->searchCount;
		info.pastCount = bank->pastCount;
		info.mostPast = bank->mostPast;
		info.bytes = bank->bytes;
	}
	return info;
}

const char* nbMotionBank_GetMotionName( const nbMotionBank* bank, int motion )
{
	if ( bank == NULL || motion < 0 || motion >= bank->motionCount )
	{
		return NULL;
	}
	return bank->names + (size_t)motion * ( NB_BANK_NAME + 1 );
}

int nbMotionBank_GetMotionStart( const nbMotionBank* bank, int motion )
{
	return bank == NULL || motion < 0 || motion >= bank->motionCount ? 0 : bank->starts[motion];
}

int nbMotionBank_GetMotionFrames( const nbMotionBank* bank, int motion )
{
	return bank == NULL || motion < 0 || motion >= bank->motionCount ? 0 : bank->starts[motion + 1] - bank->starts[motion];
}

bool nbMotionBank_GetFrame( const nbMotionBank* bank, int frame, b3Quat* rotations, int capacity, b3Transform* root, bool* feet )
{
	if ( bank == NULL || frame < 0 || frame >= bank->frameCount )
	{
		return false;
	}
	int width = NB_BANK_WIDTH( bank->bones );
	const float* f = bank->frames + (size_t)frame * (size_t)width;
	if ( rotations != NULL )
	{
		int count = b3MinInt( capacity, bank->bones );
		for ( int b = 0; b < count; ++b )
		{
			rotations[b] = nbBankRotation( f, b );
		}
	}
	if ( root != NULL )
	{
		root->p = (b3Vec3){ f[0], f[1], f[2] };
		root->q = nbBankQuat( f + 3 );
	}
	if ( feet != NULL )
	{
		feet[0] = f[width - 2] > 0.5f;
		feet[1] = f[width - 1] > 0.5f;
	}
	return true;
}

bool nbMotionBank_GetFeatures( const nbMotionBank* bank, int frame, float* features, int capacity, bool* search )
{
	if ( bank == NULL || frame < 0 || frame >= bank->frameCount )
	{
		return false;
	}
	if ( features != NULL )
	{
		int count = b3MinInt( capacity, NB_BANK_FEATURES );
		memcpy( features, bank->features + (size_t)frame * NB_BANK_FEATURES, sizeof( float ) * (size_t)b3MaxInt( count, 0 ) );
	}
	if ( search != NULL )
	{
		*search = bank->search[frame] != 0;
	}
	return true;
}

int nbBankMotionOf( const nbMotionBank* bank, int frame )
{
	int low = 0, high = bank->motionCount - 1;
	while ( low < high )
	{
		int middle = ( low + high + 1 ) / 2;
		if ( bank->starts[middle] <= frame )
		{
			low = middle;
		}
		else
		{
			high = middle - 1;
		}
	}
	return low;
}

int nbBankLastFrame( const nbMotionBank* bank, int frame )
{
	return bank->starts[nbBankMotionOf( bank, frame ) + 1] - 1;
}

float nbBankCost( const nbMotionBank* bank, int frame, const float* query, const float* weights )
{
	float scale[NB_BANK_GROUPS];
	for ( int g = 0; g < NB_BANK_GROUPS; ++g )
	{
		scale[g] = weights[g] / ( bank->spread[g] * bank->spread[g] );
	}
	const float* f = bank->features + (size_t)frame * NB_BANK_FEATURES;
	float cost = 0.0f;
	for ( int k = 0; k < NB_BANK_FEATURES; ++k )
	{
		float d = f[k] - query[k];
		cost += scale[nbBankGroupOf( k )] * d * d;
	}
	return cost;
}

int nbBankSearch( const nbMotionBank* bank, const float* query, const float* weights, float* cost )
{
	// The scale of every feature, its group's weight over the square of the group's spread
	float scale[NB_BANK_FEATURES];
	for ( int k = 0; k < NB_BANK_FEATURES; ++k )
	{
		int g = nbBankGroupOf( k );
		scale[k] = weights[g] / ( bank->spread[g] * bank->spread[g] );
	}
	int best = -1;
	float bestCost = FLT_MAX;
	for ( int b = 0; b < bank->blockCount; ++b )
	{
		// The least a frame of the block can cost: how far the query lies outside the span of every feature over it. A
		// block without frames to go on from has its least above its most and costs FLT_MAX.
		const float* low = bank->blockLow + (size_t)b * NB_BANK_FEATURES;
		const float* high = bank->blockHigh + (size_t)b * NB_BANK_FEATURES;
		float least = 0.0f;
		for ( int k = 0; k < NB_BANK_FEATURES && least < bestCost; ++k )
		{
			if ( low[k] > high[k] )
			{
				least = FLT_MAX;
				break;
			}
			float d = query[k] < low[k] ? low[k] - query[k] : query[k] > high[k] ? query[k] - high[k] : 0.0f;
			least += scale[k] * d * d;
		}
		if ( least >= bestCost )
		{
			continue;
		}
		int end = b3MinInt( ( b + 1 ) * NB_BANK_BLOCK, bank->frameCount );
		for ( int i = b * NB_BANK_BLOCK; i < end; ++i )
		{
			if ( bank->search[i] == 0 )
			{
				continue;
			}
			const float* f = bank->features + (size_t)i * NB_BANK_FEATURES;
			float sum = 0.0f;
			for ( int k = 0; k < NB_BANK_FEATURES && sum < bestCost; ++k )
			{
				float d = f[k] - query[k];
				sum += scale[k] * d * d;
			}
			if ( sum < bestCost )
			{
				bestCost = sum;
				best = i;
			}
		}
	}
	*cost = bestCost;
	return best;
}

bool nbBankWithin( const float* features, float vx, float vz, float reach )
{
	// The way ahead holds where the root is a third of a second on, see nbBankGroupOf
	float x = features[24] - vx, z = features[26] - vz;
	float ax = 3.0f * features[0] - vx, az = 3.0f * features[1] - vz;
	return x * x + z * z <= reach * reach && ax * ax + az * az <= reach * reach;
}

// How far a point lies outside a span, 0 inside it
static float nbBankOutside( float value, float low, float high )
{
	return value < low ? low - value : value > high ? value - high : 0.0f;
}

int nbBankSearchWithin( const nbMotionBank* bank, const float* query, const float* weights, float vx, float vz, float reach,
						float* cost )
{
	float scale[NB_BANK_FEATURES];
	for ( int k = 0; k < NB_BANK_FEATURES; ++k )
	{
		int g = nbBankGroupOf( k );
		scale[k] = weights[g] / ( bank->spread[g] * bank->spread[g] );
	}
	int best = -1;
	float bestCost = FLT_MAX;
	for ( int b = 0; b < bank->blockCount; ++b )
	{
		const float* low = bank->blockLow + (size_t)b * NB_BANK_FEATURES;
		const float* high = bank->blockHigh + (size_t)b * NB_BANK_FEATURES;
		if ( low[0] > high[0] )
		{
			continue;
		}
		// A block whose frames all go out of reach, now or in the mean ahead
		float x = nbBankOutside( vx, low[24], high[24] ), z = nbBankOutside( vz, low[26], high[26] );
		float ax = nbBankOutside( vx, 3.0f * low[0], 3.0f * high[0] ), az = nbBankOutside( vz, 3.0f * low[1], 3.0f * high[1] );
		if ( x * x + z * z > reach * reach || ax * ax + az * az > reach * reach )
		{
			continue;
		}
		float least = 0.0f;
		for ( int k = 0; k < NB_BANK_FEATURES && least < bestCost; ++k )
		{
			float d = query[k] < low[k] ? low[k] - query[k] : query[k] > high[k] ? query[k] - high[k] : 0.0f;
			least += scale[k] * d * d;
		}
		if ( least >= bestCost )
		{
			continue;
		}
		int end = b3MinInt( ( b + 1 ) * NB_BANK_BLOCK, bank->frameCount );
		for ( int i = b * NB_BANK_BLOCK; i < end; ++i )
		{
			const float* f = bank->features + (size_t)i * NB_BANK_FEATURES;
			if ( bank->search[i] == 0 || nbBankWithin( f, vx, vz, reach ) == false )
			{
				continue;
			}
			float sum = 0.0f;
			for ( int k = 0; k < NB_BANK_FEATURES && sum < bestCost; ++k )
			{
				float d = f[k] - query[k];
				sum += scale[k] * d * d;
			}
			if ( sum < bestCost )
			{
				bestCost = sum;
				best = i;
			}
		}
	}
	*cost = bestCost;
	return best;
}

const float* nbBankFeaturesAt( const nbMotionBank* bank, float time )
{
	int frame = b3ClampInt( (int)time, 0, bank->frameCount - 1 );
	return bank->features + (size_t)frame * NB_BANK_FEATURES;
}

void nbBankSample( const nbMotionBank* bank, float time, b3Quat* pose, b3Transform* root, b3Vec3* ground, float* heading )
{
	int width = NB_BANK_WIDTH( bank->bones );
	int a = b3ClampInt( (int)time, 0, bank->frameCount - 1 );
	int b = b3MinInt( a + 1, nbBankLastFrame( bank, a ) );
	float alpha = b3ClampFloat( time - (float)a, 0.0f, 1.0f );
	const float* fa = bank->frames + (size_t)a * (size_t)width;
	const float* fb = bank->frames + (size_t)b * (size_t)width;
	pose[0] = b3Quat_identity;
	for ( int i = 1; i < bank->bones; ++i )
	{
		pose[i] = b3NLerp( nbBankRotation( fa, i ), nbBankRotation( fb, i ), alpha );
	}

	b3Vec3 pa = { fa[0], fa[1], fa[2] };
	b3Vec3 pb = { fb[0], fb[1], fb[2] };
	b3Vec3 place = b3Lerp( pa, pb, alpha );
	b3Quat q = b3NLerp( nbBankQuat( fa + 3 ), nbBankQuat( fb + 3 ), alpha );
	float frame[7] = { place.x, place.y, place.z, q.v.x, q.v.y, q.v.z, q.s };
	b3Vec3 origin, ahead;
	nbBankGroundFrame( frame, &origin, &ahead );
	*ground = origin;
	*heading = b3Atan2( ahead.x, ahead.z );

	// The root in the frame on the ground: up at its height over the point, turned back by the heading
	b3Quat face = b3MakeQuatFromAxisAngle( b3Vec3_axisY, *heading );
	root->p = (b3Vec3){ 0.0f, place.y, 0.0f };
	root->q = b3NormalizeQuat( b3InvMulQuat( face, q ) );
}

void nbBankFeet( const nbMotionBank* bank, float time, bool* feet )
{
	int width = NB_BANK_WIDTH( bank->bones );
	int frame = b3ClampInt( (int)time, 0, bank->frameCount - 1 );
	const float* f = bank->frames + (size_t)frame * (size_t)width;
	feet[0] = f[width - 2] > 0.5f;
	feet[1] = f[width - 1] > 0.5f;
}

// How far a rotation is from another, without its sign: 1 less the cosine of half the angle between them, which grows
// as the angle and needs no arc cosine, so it is the same to the bit everywhere
static float nbBankApart( b3Quat a, b3Quat b )
{
	return 1.0f - fabsf( b3DotQuat( a, b ) );
}

// What a meter of height costs against a bone turned apart, see nbBankFindLying, and the root against a bone: a pose
// that lies with the pelvis as high and turned as the frame counts most, then its limbs. And what a radian costs that
// the bone turned farthest has to go: the pose the figure lies in fades into the frame in a set time, and one that goes
// half round about swings its limb through whatever is in the way.
#define NB_LYING_HEIGHT 10.0f
#define NB_LYING_ROOT 4.0f
#define NB_LYING_TURN 1.0f

// Of this many frames one after the other only the nearest is a candidate: those beside it lead the same way
#define NB_LYING_STRETCH 8

int nbBankFindLying( const nbMotionBank* bank, const b3Quat* pose, b3Transform root, float scale, float stands,
					 nbLyingFrame* frames, int capacity )
{
	int count = 0;
	int bones = bank->bones < nb_humanoidBoneCount ? bank->bones : nb_humanoidBoneCount;
	int width = NB_BANK_WIDTH( bank->bones );
	for ( int m = 0; m < bank->motionCount; ++m )
	{
		int first = bank->starts[m];
		int half = first + ( bank->starts[m + 1] - first ) / 2;
		// A motion that ends lying gets nobody up. The recording 140_03 of CMU is cut where the capture lost a foot,
		// and its first part ends with the pelvis 0.25 m high: until 24 December 2026 one in seven get-ups took it, and
		// where it ended the figure shot up by 0.65 m in 0.15 s to walk after its bank.
		if ( bank->frames[(size_t)( bank->starts[m + 1] - 1 ) * (size_t)width + 1] * scale < stands )
		{
			continue;
		}
		nbLyingFrame near = { -1, FLT_MAX };
		for ( int frame = first; frame < half; ++frame )
		{
			const float* row = bank->frames + (size_t)frame * (size_t)width;
			// The root turned back by the way it faces on the ground, as nbBankSample gives it
			b3Vec3 origin, ahead;
			nbBankGroundFrame( row, &origin, &ahead );
			b3Quat face = b3MakeQuatFromAxisAngle( b3Vec3_axisY, b3Atan2( ahead.x, ahead.z ) );
			b3Quat turned = b3NormalizeQuat( b3InvMulQuat( face, nbBankQuat( row + 3 ) ) );
			float d = row[1] * scale - root.p.y;
			// The figure may take the frame facing any way over the ground, see nbLyingTurn: what counts is how far its
			// root is turned apart but for that, 1 less the cosine of half the angle left as in nbBankApart
			b3Quat between = b3MulQuat( root.q, b3Conjugate( turned ) );
			float apart = 1.0f - sqrtf( between.s * between.s + between.v.y * between.v.y );
			float farthest = apart;
			float c = NB_LYING_HEIGHT * d * d + NB_LYING_ROOT * apart;
			for ( int i = 1; i < bones; ++i )
			{
				apart = nbBankApart( nbBankRotation( row, i ), pose[i] );
				farthest = b3MaxFloat( farthest, apart );
				c += apart;
			}
			// The angle of the bone turned farthest, from the cosine of its half
			float cosine = b3ClampFloat( 1.0f - farthest, 0.0f, 1.0f );
			c += NB_LYING_TURN * 2.0f * b3Atan2( sqrtf( 1.0f - cosine * cosine ), cosine );
			if ( c < near.cost )
			{
				near = (nbLyingFrame){ frame, c };
			}
			if ( ( frame - first ) % NB_LYING_STRETCH < NB_LYING_STRETCH - 1 && frame < half - 1 )
			{
				continue;
			}

			// The nearest of the stretch to its place among those so far
			int at = count < capacity ? count : capacity;
			while ( at > 0 && near.cost < frames[at - 1].cost )
			{
				if ( at < capacity )
				{
					frames[at] = frames[at - 1];
				}
				at -= 1;
			}
			if ( at < capacity )
			{
				frames[at] = near;
				count = count < capacity ? count + 1 : capacity;
			}
			near = (nbLyingFrame){ -1, FLT_MAX };
		}
	}
	return count;
}

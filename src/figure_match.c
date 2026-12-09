// SPDX-License-Identifier: MIT

// Motion matching: a steered humanoid takes its motion from recorded motions instead of the gait the library computes,
// see nbFigure_SetMotionBase. The roadmap since round 236: "Motion Matching über die eigenen Clips … bleibt die Grundlage
// für die Zielbewegung", and after training 4 of F99 a network that follows recorded motion, also motion it never saw,
// while the computed gait is what it loses.
//
// The idea, as it is widely described, not code of any engine: every frame of the recordings gets a few numbers that say
// where the feet are and go, how fast the hip goes and where the body will be and face over the next second. As the
// figure moves, the steering says where it wants to be over the next second, a spring from the velocity it has toward
// the one it is steered to, and every tenth of a second the frame whose numbers lie nearest to those of the frame that
// plays now, with the way the steering wants, is searched for over all frames. Where it is another frame than the one
// that plays, the figure goes on from there, and the difference between the two poses dies away over a tenth of a second
// as a damped spring (inertialization), so the pose never jumps; so does the difference of the ways the two frames go
// over the ground, so the figure never changes its pace at once. The figure moves over the ground as the recording moves
// its body; where the steering wants it stays near the figure, never the other way round, so the figure does not slide
// over the ground. Only its heading turns toward that of the steering. Asked to go faster than any recording goes, it
// goes as fast as they go.
//
// Deterministic as the rest of the library: every search in the order of the frames, ties to the first, no function of
// the libm but sqrt and sqrtf, which round exactly, and the decay of the springs from nbDecay.

#include "figure.h"

#include "core.h"
#include "world.h"

#include "nebenan/nebenan.h"

#include <float.h>
#include <math.h>
#include <string.h>

// The numbers of a frame: both feet where they are and how fast they go, the hip how fast it goes, all in the frame of
// the body on the ground, then where that frame will be and which way it will face a third, two thirds and a whole
// second later
#define NB_MATCH_FEATURES 27
#define NB_MATCH_FUTURES 3
static const float nbMatchFuture[NB_MATCH_FUTURES] = { 1.0f / 3.0f, 2.0f / 3.0f, 1.0f };

// How much each group of numbers counts: feet places, feet velocities, hip velocity, future places, future facings, as
// commonly used for a gait from recordings; the future facings count most, so a figure turns when it is steered to
enum
{
	nb_matchFeetPlace,
	nb_matchFeetVelocity,
	nb_matchHipVelocity,
	nb_matchFuturePlace,
	nb_matchFutureFacing,
	nb_matchGroupCount
};
static const int nbMatchGroupStart[nb_matchGroupCount + 1] = { 0, 6, 12, 15, 21, 27 };
static const float nbMatchGroupWeight[nb_matchGroupCount] = { 0.75f, 1.0f, 1.0f, 1.0f, 1.5f };

// The search runs every this many seconds, and at once where the steered velocity changes by more than NB_MATCH_ASK in
// meters per second or the motion that plays ends
#define NB_MATCH_PERIOD 0.1f
#define NB_MATCH_ASK 0.5f

// A frame of the motion that plays within this many seconds of where it plays is not taken: going on is better
#define NB_MATCH_NEAR 0.2f

// The difference between two poses at a change of frame dies away with this half-life in seconds
#define NB_MATCH_BLEND_HALFLIFE 0.1f

// The difference between the ways two frames go over the ground, their velocity and turn, dies away with this one: a
// body changes its pace by what its feet can push, a change of 1.8 m/s with this half-life at most 4.6 m/s^2, where the
// frame that comes in would have it at once
#define NB_MATCH_GROUND_HALFLIFE 0.2f

// The velocity the steering wants comes in with this half-life in seconds, the heading with this one
#define NB_MATCH_VELOCITY_HALFLIFE 0.27f
#define NB_MATCH_HEADING_HALFLIFE 0.2f

// The figure goes where its recording takes it and is never pulled toward where the steering wants it: a network that
// follows the figure gets only motion a person made. Instead the steering stays near the figure, never farther from it
// than this many meters for a figure of 1.8 m, so the future it asks for stays one the figure can reach. Only the
// heading of the figure goes toward that of the steering, with this half-life, also standing, but never faster than this
// many radians per second on top of its recording: the rest of a turn comes from frames that turn. Without that bound
// the figure turned 170 degrees on the spot in 0.62 s at up to 400 degrees per second, twisting on its feet, and a
// network that followed it fell 12 times in 72 motions of 30 s, 8 of them turning on the spot; with it 0.83 to 0.98 s
// at up to 239, and 6 falls.
#define NB_MATCH_REACH 0.5f
#define NB_MATCH_TURN_HALFLIFE 0.3f
#define NB_MATCH_TURN_SPEED 1.0f

// The frame of the body on the ground in each frame of a recording: the pelvis over the ground, its way smoothed over
// this many frames to each side, and facing where the pelvis faces, smoothed over this many
#define NB_MATCH_PLACE_SMOOTH 3
#define NB_MATCH_FACE_SMOOTH 8

// The humanoid the motions are made for, see nbMakeHumanoidBones and tools/protomotions/export_motionbase.py
#define NB_MATCH_HEIGHT 1.8f
#define NB_MATCH_MASS 80.0f

#define NB_MATCH_NAME 32

struct nbMotionBase
{
	int boneCount;
	int motionCount;
	int frameCount;
	float rate;

	// Of every motion its first frame, and the end after the last; its name
	int* motionStart;
	char* names;

	// Of every frame: the rotation of every bone against its rest pose, the pelvis in the world of the recording, the
	// frame of the body on the ground and its heading, the numbers, already normalized and weighted, and whether a search
	// may take it: one second of the motion has to follow
	b3Quat* rotations;
	b3Vec3* rootPlace;
	b3Quat* rootRotation;
	b3Vec3* groundPlace;
	float* groundHeading;
	float* features;
	bool* candidate;

	// What the numbers are normalized with: their mean, and one over the spread of their group times its weight
	float mean[NB_MATCH_FEATURES];
	float scale[NB_MATCH_FEATURES];

	// The fastest the frame of the body goes over a second of any motion, in meters per second for a figure of 1.8 m
	float topSpeed;
};

typedef struct nbMatch
{
	const nbMotionBase* base;

	// Where the motion plays, in frames from the first of the base, and how long until the next search
	float time;
	float wait;
	bool searchNow;
	b3Vec3 askedAt;

	// The frame of the body on the ground where the motion played at the last update, in the world of the recording
	b3Vec3 groundWas;
	float headingWas;

	// The steering as a spring: where it wants the figure on the ground, how fast it goes there and how that changes,
	// its heading and how fast that turns, and the heading it wants
	b3Pos simPlace;
	b3Vec3 simVelocity;
	b3Vec3 simAcceleration;
	float simHeading;
	float simTurn;
	float wantHeading;

	// What dies away of the pose the figure came from at the last change of frame: of every bone a rotation vector and
	// its rate, then of the root its place and rotation and their rates
	b3Vec3* offset;
	b3Vec3* offsetRate;
	b3Vec3 rootOffset;
	b3Vec3 rootOffsetRate;
	b3Vec3 rootTurn;
	b3Vec3 rootTurnRate;

	// What dies away of the way the figure went over the ground before the last change of frame: the velocity in the frame
	// of the body and how it turned, with their rates
	b3Vec3 groundOffset;
	b3Vec3 groundOffsetRate;
	b3Vec3 turnOffset;
	b3Vec3 turnOffsetRate;

	// The pose of the last update, as it went out
	b3Quat* pose;
	b3Transform root;
	bool started;

	int searches;
	int changes;
} nbMatch;

//----------------------------------------------------------------------------------------------------------------------
// Little math

// The direction a heading faces on the ground, zero facing +z, about up
static b3Vec3 nbHeadingAhead( float heading )
{
	b3CosSin cs = b3ComputeCosSin( heading );
	return (b3Vec3){ cs.sine, 0.0f, cs.cosine };
}

static float nbAheadHeading( b3Vec3 ahead )
{
	return b3Atan2( ahead.x, ahead.z );
}

// A vector on the ground turned by minus a heading: into the frame of something that faces it
static b3Vec3 nbIntoHeading( float heading, b3Vec3 v )
{
	b3CosSin cs = b3ComputeCosSin( heading );
	return (b3Vec3){ cs.cosine * v.x - cs.sine * v.z, v.y, cs.sine * v.x + cs.cosine * v.z };
}

static b3Vec3 nbOutOfHeading( float heading, b3Vec3 v )
{
	b3CosSin cs = b3ComputeCosSin( heading );
	return (b3Vec3){ cs.cosine * v.x + cs.sine * v.z, v.y, -cs.sine * v.x + cs.cosine * v.z };
}

static b3Quat nbHeadingQuat( float heading )
{
	b3CosSin cs = b3ComputeCosSin( 0.5f * heading );
	return (b3Quat){ { 0.0f, cs.sine, 0.0f }, cs.cosine };
}

// The rotation vector of a unit quaternion, the shorter way round, and back
static b3Vec3 nbQuatLog( b3Quat q )
{
	if ( q.s < 0.0f )
	{
		q = b3NegateQuat( q );
	}
	float length = sqrtf( q.v.x * q.v.x + q.v.y * q.v.y + q.v.z * q.v.z );
	if ( length < 1.0e-8f )
	{
		return b3MulSV( 2.0f, q.v );
	}
	float angle = 2.0f * b3Atan2( length, q.s );
	return b3MulSV( angle / length, q.v );
}

static b3Quat nbQuatExp( b3Vec3 v )
{
	float angle = b3Length( v );
	if ( angle < 1.0e-8f )
	{
		return b3NormalizeQuat( (b3Quat){ b3MulSV( 0.5f, v ), 1.0f } );
	}
	b3CosSin cs = b3ComputeCosSin( 0.5f * angle );
	return (b3Quat){ b3MulSV( cs.sine / angle, v ), cs.cosine };
}

// The damping of a critically damped spring of this half-life, over two
static float nbHalfDamping( float halfLife )
{
	return 0.5f * 4.0f * 0.69314718f / ( halfLife + 1.0e-5f );
}

// A value and its rate that die away as a critically damped spring
static void nbDecaySpring( b3Vec3* x, b3Vec3* v, float halfLife, float dt )
{
	float y = nbHalfDamping( halfLife );
	b3Vec3 j1 = b3MulAdd( *v, y, *x );
	float eydt = nbDecay( y * dt );
	*x = b3MulSV( eydt, b3MulAdd( *x, dt, j1 ) );
	*v = b3MulSV( eydt, b3MulSub( *v, y * dt, j1 ) );
}

// Where a critically damped velocity spring from velocity v and acceleration a toward goal takes a point in dt, and the
// velocity and acceleration it has then
static void nbVelocitySpring( b3Vec3* x, b3Vec3* v, b3Vec3* a, b3Vec3 goal, float halfLife, float dt )
{
	float y = nbHalfDamping( halfLife );
	b3Vec3 j0 = b3Sub( *v, goal );
	b3Vec3 j1 = b3MulAdd( *a, y, j0 );
	float eydt = nbDecay( y * dt );
	float yy = y * y;
	b3Vec3 xt = b3MulSV( eydt, b3Add( b3MulSV( -1.0f / yy, j1 ), b3MulSV( -1.0f / y, b3MulAdd( j0, dt, j1 ) ) ) );
	xt = b3Add( xt, b3Add( b3MulSV( 1.0f / yy, j1 ), b3MulSV( 1.0f / y, j0 ) ) );
	xt = b3MulAdd( xt, dt, goal );
	*x = b3Add( *x, xt );
	*v = b3Add( b3MulSV( eydt, b3MulAdd( j0, dt, j1 ) ), goal );
	*a = b3MulSV( eydt, b3MulSub( *a, y * dt, j1 ) );
}

// An angle that goes toward a goal as a critically damped spring
static void nbAngleSpring( float* x, float* v, float goal, float halfLife, float dt )
{
	float y = nbHalfDamping( halfLife );
	float j0 = nbWrapAngle( *x - goal );
	float j1 = *v + j0 * y;
	float eydt = nbDecay( y * dt );
	*x = nbWrapAngle( eydt * ( j0 + j1 * dt ) + goal );
	*v = eydt * ( *v - j1 * y * dt );
}

//----------------------------------------------------------------------------------------------------------------------
// The base

// The bones in the world of the recording of one frame, from the rest pose of the humanoid
static void nbMatchPoseBones( const nbBoneDef* bones, int count, b3Vec3 rootPlace, b3Quat rootRotation,
							  const b3Quat* rotations, b3Vec3* places, b3Quat* turns )
{
	places[0] = rootPlace;
	turns[0] = rootRotation;
	for ( int i = 1; i < count; ++i )
	{
		int up = bones[i].parent;
		turns[i] = b3NormalizeQuat( b3MulQuat( turns[up], b3MulQuat( bones[i].restTransform.q, rotations[i] ) ) );
		places[i] = b3Add( places[up], b3RotateVector( turns[up], bones[i].restTransform.p ) );
	}
}

// The frame of the body on the ground of every frame of a motion: the pelvis over the ground, smoothed, facing where the
// pelvis faces, smoothed
static void nbMatchGround( nbMotionBase* b, int start, int end )
{
	for ( int i = start; i < end; ++i )
	{
		b3Vec3 place = b3Vec3_zero;
		int n = 0;
		for ( int j = i - NB_MATCH_PLACE_SMOOTH; j <= i + NB_MATCH_PLACE_SMOOTH; ++j )
		{
			int k = b3ClampInt( j, start, end - 1 );
			place = b3Add( place, (b3Vec3){ b->rootPlace[k].x, 0.0f, b->rootPlace[k].z } );
			n += 1;
		}
		b->groundPlace[i] = b3MulSV( 1.0f / (float)n, place );

		b3Vec3 ahead = b3Vec3_zero;
		for ( int j = i - NB_MATCH_FACE_SMOOTH; j <= i + NB_MATCH_FACE_SMOOTH; ++j )
		{
			int k = b3ClampInt( j, start, end - 1 );
			b3Vec3 z = b3RotateVector( b->rootRotation[k], b3Vec3_axisZ );
			z.y = 0.0f;
			ahead = b3Add( ahead, b3Normalize( z ) );
		}
		b->groundHeading[i] = nbAheadHeading( ahead );
	}
}

nbMotionBase* nbCreateMotionBase( const void* data, size_t size )
{
	const unsigned char* bytes = data;
	if ( bytes == NULL || size < 24 || memcmp( bytes, "NBMBASE1", 8 ) != 0 )
	{
		return NULL;
	}
	int head[3];
	memcpy( head, bytes + 8, sizeof( head ) );
	float rate;
	memcpy( &rate, bytes + 20, sizeof( float ) );
	int version = head[0], bones = head[1], motions = head[2];
	if ( version != 1 || bones != nb_humanoidBoneCount || motions < 1 || rate < 10.0f || rate > 240.0f )
	{
		return NULL;
	}

	// Count the frames first
	size_t row = (size_t)( 7 + 4 * bones ) * sizeof( float );
	size_t at = 24;
	int frames = 0;
	for ( int m = 0; m < motions; ++m )
	{
		int count;
		if ( size < at + NB_MATCH_NAME + sizeof( int ) )
		{
			return NULL;
		}
		memcpy( &count, bytes + at + NB_MATCH_NAME, sizeof( int ) );
		if ( count < 2 || (size_t)count > ( size - at ) / row )
		{
			return NULL;
		}
		at += NB_MATCH_NAME + sizeof( int ) + (size_t)count * row;
		frames += count;
	}
	if ( at != size )
	{
		return NULL;
	}

	nbMotionBase* b = nbAlloc( sizeof( nbMotionBase ) );
	memset( b, 0, sizeof( nbMotionBase ) );
	b->boneCount = bones;
	b->motionCount = motions;
	b->frameCount = frames;
	b->rate = rate;
	b->motionStart = nbAlloc( sizeof( int ) * (size_t)( motions + 1 ) );
	b->names = nbAlloc( (size_t)motions * NB_MATCH_NAME );
	b->rotations = nbAlloc( sizeof( b3Quat ) * (size_t)frames * (size_t)bones );
	b->rootPlace = nbAlloc( sizeof( b3Vec3 ) * (size_t)frames );
	b->rootRotation = nbAlloc( sizeof( b3Quat ) * (size_t)frames );
	b->groundPlace = nbAlloc( sizeof( b3Vec3 ) * (size_t)frames );
	b->groundHeading = nbAlloc( sizeof( float ) * (size_t)frames );
	b->features = nbAlloc( sizeof( float ) * (size_t)frames * NB_MATCH_FEATURES );
	b->candidate = nbAlloc( sizeof( bool ) * (size_t)frames );

	at = 24;
	int frame = 0;
	for ( int m = 0; m < motions; ++m )
	{
		memcpy( b->names + (size_t)m * NB_MATCH_NAME, bytes + at, NB_MATCH_NAME );
		b->names[(size_t)m * NB_MATCH_NAME + NB_MATCH_NAME - 1] = 0;
		int count;
		memcpy( &count, bytes + at + NB_MATCH_NAME, sizeof( int ) );
		at += NB_MATCH_NAME + sizeof( int );
		b->motionStart[m] = frame;
		for ( int i = 0; i < count; ++i, ++frame )
		{
			float v[7 + 4 * nb_humanoidBoneCount];
			memcpy( v, bytes + at, row );
			at += row;
			b->rootPlace[frame] = (b3Vec3){ v[0], v[1], v[2] };
			b->rootRotation[frame] = b3NormalizeQuat( (b3Quat){ { v[3], v[4], v[5] }, v[6] } );
			for ( int k = 0; k < bones; ++k )
			{
				const float* q = v + 7 + 4 * k;
				b->rotations[(size_t)frame * (size_t)bones + (size_t)k] =
					k == 0 ? b3Quat_identity : b3NormalizeQuat( (b3Quat){ { q[0], q[1], q[2] }, q[3] } );
			}
		}
	}
	b->motionStart[motions] = frame;

	// The frame of the body on the ground, then the numbers of every frame
	nbBoneDef rig[nb_humanoidBoneCount];
	nbMakeHumanoidBones( NB_MATCH_HEIGHT, NB_MATCH_MASS, rig, nb_humanoidBoneCount );
	int futureFrames[NB_MATCH_FUTURES];
	for ( int k = 0; k < NB_MATCH_FUTURES; ++k )
	{
		futureFrames[k] = (int)( nbMatchFuture[k] * rate + 0.5f );
	}
	for ( int m = 0; m < motions; ++m )
	{
		int start = b->motionStart[m], end = b->motionStart[m + 1];
		nbMatchGround( b, start, end );
		for ( int i = start; i < end; ++i )
		{
			b3Vec3 places[3][nb_humanoidBoneCount];
			b3Quat turns[nb_humanoidBoneCount];
			for ( int s = 0; s < 3; ++s )
			{
				int k = b3ClampInt( i - 1 + s, start, end - 1 );
				nbMatchPoseBones( rig, bones, b->rootPlace[k], b->rootRotation[k], b->rotations + (size_t)k * (size_t)bones,
								  places[s], turns );
			}
			int before = b3ClampInt( i - 1, start, end - 1 ), after = b3ClampInt( i + 1, start, end - 1 );
			float across = rate / (float)b3MaxInt( after - before, 1 );
			float heading = b->groundHeading[i];
			b3Vec3 ground = b->groundPlace[i];
			float* x = b->features + (size_t)i * NB_MATCH_FEATURES;
			const int feet[2] = { nb_humanoidFootLeft, nb_humanoidFootRight };
			for ( int f = 0; f < 2; ++f )
			{
				b3Vec3 place = nbIntoHeading( heading, b3Sub( places[1][feet[f]], ground ) );
				b3Vec3 velocity = nbIntoHeading( heading, b3MulSV( across, b3Sub( places[2][feet[f]], places[0][feet[f]] ) ) );
				x[3 * f + 0] = place.x;
				x[3 * f + 1] = place.y;
				x[3 * f + 2] = place.z;
				x[6 + 3 * f + 0] = velocity.x;
				x[6 + 3 * f + 1] = velocity.y;
				x[6 + 3 * f + 2] = velocity.z;
			}
			b3Vec3 hip = nbIntoHeading( heading, b3MulSV( across, b3Sub( places[2][0], places[0][0] ) ) );
			x[12] = hip.x;
			x[13] = hip.y;
			x[14] = hip.z;
			b->candidate[i] = i + futureFrames[NB_MATCH_FUTURES - 1] < end;
			for ( int k = 0; k < NB_MATCH_FUTURES; ++k )
			{
				int j = b3MinInt( i + futureFrames[k], end - 1 );
				b3Vec3 place = nbIntoHeading( heading, b3Sub( b->groundPlace[j], ground ) );
				b3Vec3 ahead = nbIntoHeading( heading, nbHeadingAhead( b->groundHeading[j] ) );
				x[15 + 2 * k] = place.x;
				x[15 + 2 * k + 1] = place.z;
				x[21 + 2 * k] = ahead.x;
				x[21 + 2 * k + 1] = ahead.z;
			}
			if ( b->candidate[i] )
			{
				float far = x[15 + 2 * ( NB_MATCH_FUTURES - 1 )], aside = x[15 + 2 * ( NB_MATCH_FUTURES - 1 ) + 1];
				b->topSpeed =
					b3MaxFloat( b->topSpeed, sqrtf( far * far + aside * aside ) / nbMatchFuture[NB_MATCH_FUTURES - 1] );
			}
		}
	}

	// Normalize: the mean of every number, and the spread of its group, the mean of the spreads of its numbers, over the
	// frames a search may take
	int used = 0;
	double sum[NB_MATCH_FEATURES] = { 0 };
	for ( int i = 0; i < frames; ++i )
	{
		if ( b->candidate[i] )
		{
			used += 1;
			for ( int k = 0; k < NB_MATCH_FEATURES; ++k )
			{
				sum[k] += b->features[(size_t)i * NB_MATCH_FEATURES + (size_t)k];
			}
		}
	}
	if ( used == 0 )
	{
		nbDestroyMotionBase( b );
		return NULL;
	}
	double square[NB_MATCH_FEATURES] = { 0 };
	for ( int k = 0; k < NB_MATCH_FEATURES; ++k )
	{
		b->mean[k] = (float)( sum[k] / used );
	}
	for ( int i = 0; i < frames; ++i )
	{
		if ( b->candidate[i] )
		{
			for ( int k = 0; k < NB_MATCH_FEATURES; ++k )
			{
				double d = b->features[(size_t)i * NB_MATCH_FEATURES + (size_t)k] - b->mean[k];
				square[k] += d * d;
			}
		}
	}
	for ( int g = 0; g < nb_matchGroupCount; ++g )
	{
		double spread = 0.0;
		for ( int k = nbMatchGroupStart[g]; k < nbMatchGroupStart[g + 1]; ++k )
		{
			spread += sqrt( square[k] / used );
		}
		spread /= ( nbMatchGroupStart[g + 1] - nbMatchGroupStart[g] );
		for ( int k = nbMatchGroupStart[g]; k < nbMatchGroupStart[g + 1]; ++k )
		{
			b->scale[k] = spread > 1.0e-6 ? (float)( nbMatchGroupWeight[g] / spread ) : 0.0f;
		}
	}
	for ( int i = 0; i < frames; ++i )
	{
		float* x = b->features + (size_t)i * NB_MATCH_FEATURES;
		for ( int k = 0; k < NB_MATCH_FEATURES; ++k )
		{
			x[k] = ( x[k] - b->mean[k] ) * b->scale[k];
		}
	}
	return b;
}

void nbDestroyMotionBase( nbMotionBase* b )
{
	if ( b == NULL )
	{
		return;
	}
	size_t frames = (size_t)b->frameCount;
	nbFree( b->motionStart, sizeof( int ) * (size_t)( b->motionCount + 1 ) );
	nbFree( b->names, (size_t)b->motionCount * NB_MATCH_NAME );
	nbFree( b->rotations, sizeof( b3Quat ) * frames * (size_t)b->boneCount );
	nbFree( b->rootPlace, sizeof( b3Vec3 ) * frames );
	nbFree( b->rootRotation, sizeof( b3Quat ) * frames );
	nbFree( b->groundPlace, sizeof( b3Vec3 ) * frames );
	nbFree( b->groundHeading, sizeof( float ) * frames );
	nbFree( b->features, sizeof( float ) * frames * NB_MATCH_FEATURES );
	nbFree( b->candidate, sizeof( bool ) * frames );
	nbFree( b, sizeof( nbMotionBase ) );
}

int nbMotionBase_GetMotionCount( const nbMotionBase* b )
{
	return b == NULL ? 0 : b->motionCount;
}

int nbMotionBase_GetFrameCount( const nbMotionBase* b )
{
	return b == NULL ? 0 : b->frameCount;
}

float nbMotionBase_GetFrameRate( const nbMotionBase* b )
{
	return b == NULL ? 0.0f : b->rate;
}

const char* nbMotionBase_GetMotionName( const nbMotionBase* b, int motion )
{
	return b == NULL || motion < 0 || motion >= b->motionCount ? NULL : b->names + (size_t)motion * NB_MATCH_NAME;
}

//----------------------------------------------------------------------------------------------------------------------
// The figure

static int nbMatchMotionOf( const nbMotionBase* b, int frame )
{
	int low = 0, high = b->motionCount - 1;
	while ( low < high )
	{
		int mid = ( low + high + 1 ) / 2;
		if ( b->motionStart[mid] <= frame )
		{
			low = mid;
		}
		else
		{
			high = mid - 1;
		}
	}
	return low;
}

// The pose of the base at a time in frames, between two frames of one motion
static void nbMatchSample( const nbMotionBase* b, float time, b3Quat* rotations, b3Vec3* rootPlace, b3Quat* rootRotation,
						   b3Vec3* ground, float* heading )
{
	int i = (int)time;
	int motion = nbMatchMotionOf( b, i );
	int last = b->motionStart[motion + 1] - 1;
	int j = b3MinInt( i + 1, last );
	float alpha = b3ClampFloat( time - (float)i, 0.0f, 1.0f );
	const b3Quat* qa = b->rotations + (size_t)i * (size_t)b->boneCount;
	const b3Quat* qb = b->rotations + (size_t)j * (size_t)b->boneCount;
	if ( rotations != NULL )
	{
		for ( int k = 0; k < b->boneCount; ++k )
		{
			b3Quat to = b3DotQuat( qa[k], qb[k] ) < 0.0f ? b3NegateQuat( qb[k] ) : qb[k];
			rotations[k] = b3NLerp( qa[k], to, alpha );
		}
	}
	*rootPlace = b3Lerp( b->rootPlace[i], b->rootPlace[j], alpha );
	b3Quat to = b3DotQuat( b->rootRotation[i], b->rootRotation[j] ) < 0.0f ? b3NegateQuat( b->rootRotation[j] )
																				: b->rootRotation[j];
	*rootRotation = b3NLerp( b->rootRotation[i], to, alpha );
	*ground = b3Lerp( b->groundPlace[i], b->groundPlace[j], alpha );
	*heading = nbWrapAngle( b->groundHeading[i] + alpha * nbWrapAngle( b->groundHeading[j] - b->groundHeading[i] ) );
}

// The root in the frame of the body on the ground
static b3Transform nbMatchRoot( b3Vec3 rootPlace, b3Quat rootRotation, b3Vec3 ground, float heading, float scale )
{
	b3Vec3 p = nbIntoHeading( heading, b3Sub( rootPlace, ground ) );
	b3Transform root = { b3MulSV( scale, p ), b3InvMulQuat( nbHeadingQuat( heading ), rootRotation ) };
	return root;
}

nbMatch* nbCreateMatch( const nbMotionBase* base )
{
	nbMatch* m = nbAlloc( sizeof( nbMatch ) );
	memset( m, 0, sizeof( nbMatch ) );
	m->base = base;
	m->offset = nbAlloc( sizeof( b3Vec3 ) * (size_t)base->boneCount );
	m->offsetRate = nbAlloc( sizeof( b3Vec3 ) * (size_t)base->boneCount );
	m->pose = nbAlloc( sizeof( b3Quat ) * (size_t)base->boneCount );
	memset( m->offset, 0, sizeof( b3Vec3 ) * (size_t)base->boneCount );
	memset( m->offsetRate, 0, sizeof( b3Vec3 ) * (size_t)base->boneCount );
	return m;
}

void nbDestroyMatch( nbMatch* m )
{
	if ( m == NULL )
	{
		return;
	}
	int bones = m->base->boneCount;
	nbFree( m->offset, sizeof( b3Vec3 ) * (size_t)bones );
	nbFree( m->offsetRate, sizeof( b3Vec3 ) * (size_t)bones );
	nbFree( m->pose, sizeof( b3Quat ) * (size_t)bones );
	nbFree( m, sizeof( nbMatch ) );
}

const nbMotionBase* nbMatchBase( const nbMatch* m )
{
	return m->base;
}

void nbResetMatch( nbMatch* m )
{
	m->started = false;
}

// The cost of a frame against the query, stopping once it is past the best
static float nbMatchCost( const float* x, const float* query, float best )
{
	float cost = 0.0f;
	for ( int k = 0; k < NB_MATCH_FEATURES; ++k )
	{
		float d = x[k] - query[k];
		cost += d * d;
		if ( cost >= best )
		{
			return cost;
		}
	}
	return cost;
}

// Search the base for the frame nearest the query, the frame that plays first, then every frame in order, ties to the
// first. Frames of the motion that plays near where it plays are left out.
static int nbMatchSearch( const nbMotionBase* b, int now, const float* query )
{
	int best = -1;
	float bestCost = FLT_MAX;
	if ( now >= 0 && b->candidate[now] )
	{
		best = now;
		bestCost = nbMatchCost( b->features + (size_t)now * NB_MATCH_FEATURES, query, FLT_MAX );
	}
	int motion = now >= 0 ? nbMatchMotionOf( b, now ) : -1;
	int near = (int)( NB_MATCH_NEAR * b->rate + 0.5f );
	for ( int i = 0; i < b->frameCount; ++i )
	{
		if ( b->candidate[i] == false )
		{
			continue;
		}
		if ( motion >= 0 && i >= now - near && i <= now + near && i >= b->motionStart[motion] &&
			 i < b->motionStart[motion + 1] )
		{
			continue;
		}
		float cost = nbMatchCost( b->features + (size_t)i * NB_MATCH_FEATURES, query, bestCost );
		if ( cost < bestCost )
		{
			bestCost = cost;
			best = i;
		}
	}
	return best;
}

// Begin where the figure stands: the frame of the base that stands still nearest the steering, no blending
static void nbMatchStart( nbMatch* m, b3Pos place, float heading, const float* query )
{
	const nbMotionBase* b = m->base;
	int best = nbMatchSearch( b, -1, query );
	m->time = (float)b3MaxInt( best, 0 );
	m->wait = NB_MATCH_PERIOD;
	m->searchNow = false;
	b3Vec3 rootPlace;
	b3Quat rootRotation;
	nbMatchSample( b, m->time, NULL, &rootPlace, &rootRotation, &m->groundWas, &m->headingWas );
	m->simPlace = place;
	m->simVelocity = b3Vec3_zero;
	m->simAcceleration = b3Vec3_zero;
	m->simHeading = heading;
	m->simTurn = 0.0f;
	m->wantHeading = heading;
	memset( m->offset, 0, sizeof( b3Vec3 ) * (size_t)b->boneCount );
	memset( m->offsetRate, 0, sizeof( b3Vec3 ) * (size_t)b->boneCount );
	m->rootOffset = b3Vec3_zero;
	m->rootOffsetRate = b3Vec3_zero;
	m->rootTurn = b3Vec3_zero;
	m->rootTurnRate = b3Vec3_zero;
	m->groundOffset = b3Vec3_zero;
	m->groundOffsetRate = b3Vec3_zero;
	m->turnOffset = b3Vec3_zero;
	m->turnOffsetRate = b3Vec3_zero;
	m->started = true;
}

// The query: the pose part from the frame that plays, the future from the spring of the steering, seen from the figure
static void nbMatchQuery( const nbMatch* m, b3Pos place, float heading, float scale, float* query )
{
	const nbMotionBase* b = m->base;
	int now = b3ClampInt( (int)( m->time + 0.5f ), 0, b->frameCount - 1 );
	// Before the first frame plays, the feet and the hip as on average
	const float* x = b->features + (size_t)now * NB_MATCH_FEATURES;
	for ( int k = 0; k < 15; ++k )
	{
		query[k] = m->started ? x[k] : 0.0f;
	}
	float inverse = 1.0f / scale;
	for ( int k = 0; k < NB_MATCH_FUTURES; ++k )
	{
		b3Vec3 p = b3Vec3_zero;
		b3Vec3 v = m->simVelocity;
		b3Vec3 a = m->simAcceleration;
		nbVelocitySpring( &p, &v, &a, m->askedAt, NB_MATCH_VELOCITY_HALFLIFE, nbMatchFuture[k] );
		b3Vec3 from = b3Add( b3SubPos( m->simPlace, place ), p );
		from.y = 0.0f;
		b3Vec3 seen = nbIntoHeading( heading, b3MulSV( inverse, from ) );
		float h = m->simHeading;
		float turn = m->simTurn;
		nbAngleSpring( &h, &turn, m->wantHeading, NB_MATCH_HEADING_HALFLIFE, nbMatchFuture[k] );
		b3Vec3 ahead = nbIntoHeading( heading, nbHeadingAhead( h ) );
		query[15 + 2 * k] = ( seen.x - b->mean[15 + 2 * k] ) * b->scale[15 + 2 * k];
		query[15 + 2 * k + 1] = ( seen.z - b->mean[15 + 2 * k + 1] ) * b->scale[15 + 2 * k + 1];
		query[21 + 2 * k] = ( ahead.x - b->mean[21 + 2 * k] ) * b->scale[21 + 2 * k];
		query[21 + 2 * k + 1] = ( ahead.z - b->mean[21 + 2 * k + 1] ) * b->scale[21 + 2 * k + 1];
	}
}

// The local angular velocity of every bone of the base at a time, the velocity of the root in the frame on the ground,
// and how fast that frame goes over the ground, in its own axes, and turns
static void nbMatchRates( const nbMotionBase* b, float time, float scale, b3Vec3* spins, b3Vec3* rootVelocity,
						  b3Vec3* rootSpin, b3Vec3* groundVelocity, float* groundTurn )
{
	b3Quat qa[nb_humanoidBoneCount], qb[nb_humanoidBoneCount];
	b3Vec3 pa, pb, ga, gb;
	b3Quat ra, rb;
	float ha, hb;
	float step = 0.5f;
	nbMatchSample( b, time, qa, &pa, &ra, &ga, &ha );
	nbMatchSample( b, time + step, qb, &pb, &rb, &gb, &hb );
	float rate = b->rate / step;
	for ( int k = 0; k < b->boneCount; ++k )
	{
		spins[k] = b3MulSV( rate, nbQuatLog( b3InvMulQuat( qa[k], qb[k] ) ) );
	}
	b3Transform a = nbMatchRoot( pa, ra, ga, ha, scale );
	b3Transform c = nbMatchRoot( pb, rb, gb, hb, scale );
	*rootVelocity = b3MulSV( rate, b3Sub( c.p, a.p ) );
	*rootSpin = b3MulSV( rate, nbQuatLog( b3InvMulQuat( a.q, c.q ) ) );
	*groundVelocity = b3MulSV( rate * scale, nbIntoHeading( ha, b3Sub( gb, ga ) ) );
	groundVelocity->y = 0.0f;
	*groundTurn = rate * nbWrapAngle( hb - ha );
}

// Go on to another frame: what the figure had dies away from there
static void nbMatchChange( nbMatch* m, int frame, float scale )
{
	const nbMotionBase* b = m->base;
	int bones = b->boneCount;
	b3Vec3 spinFrom[nb_humanoidBoneCount], spinTo[nb_humanoidBoneCount];
	b3Vec3 rootVelocityFrom, rootVelocityTo, rootSpinFrom, rootSpinTo, groundFrom, groundTo;
	float turnFrom, turnTo;
	nbMatchRates( b, m->time, scale, spinFrom, &rootVelocityFrom, &rootSpinFrom, &groundFrom, &turnFrom );
	nbMatchRates( b, (float)frame, scale, spinTo, &rootVelocityTo, &rootSpinTo, &groundTo, &turnTo );

	b3Quat to[nb_humanoidBoneCount];
	b3Vec3 rootPlace;
	b3Quat rootRotation;
	b3Vec3 ground;
	float heading;
	nbMatchSample( b, (float)frame, to, &rootPlace, &rootRotation, &ground, &heading );
	b3Transform root = nbMatchRoot( rootPlace, rootRotation, ground, heading, scale );
	for ( int k = 1; k < bones; ++k )
	{
		// The pose that went out, with what was dying away, against the new one
		m->offset[k] = nbQuatLog( b3InvMulQuat( to[k], m->pose[k] ) );
		m->offsetRate[k] = b3Add( m->offsetRate[k], b3Sub( spinFrom[k], spinTo[k] ) );
	}
	m->rootOffset = b3Sub( m->root.p, root.p );
	m->rootOffsetRate = b3Add( m->rootOffsetRate, b3Sub( rootVelocityFrom, rootVelocityTo ) );
	m->rootTurn = nbQuatLog( b3InvMulQuat( root.q, m->root.q ) );
	m->rootTurnRate = b3Add( m->rootTurnRate, b3Sub( rootSpinFrom, rootSpinTo ) );
	m->groundOffset = b3Add( m->groundOffset, b3Sub( groundFrom, groundTo ) );
	m->turnOffset.y += turnFrom - turnTo;

	m->time = (float)frame;
	m->groundWas = ground;
	m->headingWas = heading;
	m->changes += 1;
}

void nbUpdateMatch( nbMatch* m, const nbSteer* steer, float scale, float timeStep, b3Pos* place, float* heading,
					b3Quat* pose, b3Transform* root, b3Vec3* velocity )
{
	const nbMotionBase* b = m->base;
	int bones = b->boneCount;
	float query[NB_MATCH_FEATURES];

	// What the steering wants
	b3Vec3 asked = steer->velocity;
	asked.y = 0.0f;
	// No faster than the recordings go: beyond, the search took the fastest frames there are, the hardest starts of a run
	float top = b->topSpeed * scale;
	float askedSpeed = b3Length( asked );
	if ( askedSpeed > top && askedSpeed > 0.0f )
	{
		asked = b3MulSV( top / askedSpeed, asked );
	}
	if ( steer->faceVelocity )
	{
		if ( b3Length( asked ) > 0.1f )
		{
			m->wantHeading = nbAheadHeading( asked );
		}
	}
	else
	{
		m->wantHeading = steer->heading;
	}

	if ( m->started == false )
	{
		m->askedAt = asked;
		m->simPlace = *place;
		m->simHeading = *heading;
		m->wantHeading = steer->faceVelocity ? *heading : steer->heading;
		m->simVelocity = b3Vec3_zero;
		m->simAcceleration = b3Vec3_zero;
		m->simTurn = 0.0f;
		nbMatchQuery( m, *place, *heading, scale, query );
		nbMatchStart( m, *place, *heading, query );
		b3Vec3 rp, g;
		b3Quat rq;
		float h;
		nbMatchSample( b, m->time, m->pose, &rp, &rq, &g, &h );
		m->root = nbMatchRoot( rp, rq, g, h, scale );

		// The pose the figure has, from its gait or as it got up, dies away into the first frame
		for ( int k = 1; k < bones; ++k )
		{
			m->offset[k] = nbQuatLog( b3InvMulQuat( m->pose[k], pose[k] ) );
		}

		// The way of the first frame over the ground comes in from the velocity the figure had, without a turn
		b3Vec3 spins[nb_humanoidBoneCount], rootVelocity, rootSpin, groundVelocity;
		float groundTurn;
		nbMatchRates( b, m->time, scale, spins, &rootVelocity, &rootSpin, &groundVelocity, &groundTurn );
		b3Vec3 had = nbIntoHeading( *heading, *velocity );
		had.y = 0.0f;
		m->groundOffset = b3Sub( had, groundVelocity );
		m->turnOffset.y = -groundTurn;
	}

	// The spring of the steering
	if ( b3Length( b3Sub( asked, m->askedAt ) ) > NB_MATCH_ASK )
	{
		m->searchNow = true;
	}
	m->askedAt = asked;
	b3Vec3 simMove = b3Vec3_zero;
	nbVelocitySpring( &simMove, &m->simVelocity, &m->simAcceleration, asked, NB_MATCH_VELOCITY_HALFLIFE, timeStep );
	m->simPlace = b3OffsetPos( m->simPlace, simMove );
	nbAngleSpring( &m->simHeading, &m->simTurn, m->wantHeading, NB_MATCH_HEADING_HALFLIFE, timeStep );

	// Search
	int motion = nbMatchMotionOf( b, (int)m->time );
	float end = (float)( b->motionStart[motion + 1] - 1 );
	m->wait -= timeStep;
	bool ends = m->time + timeStep * b->rate >= end - 1.0f;
	if ( m->wait <= 0.0f || m->searchNow || ends )
	{
		nbMatchQuery( m, *place, *heading, scale, query );
		int now = b3ClampInt( (int)( m->time + 0.5f ), 0, b->frameCount - 1 );
		int best = nbMatchSearch( b, ends ? -1 : now, query );
		m->searches += 1;
		if ( best >= 0 && best != now )
		{
			nbMatchChange( m, best, scale );
		}
		m->wait = NB_MATCH_PERIOD;
		m->searchNow = false;
	}

	// Play on
	motion = nbMatchMotionOf( b, (int)m->time );
	end = (float)( b->motionStart[motion + 1] - 1 );
	m->time = b3MinFloat( m->time + timeStep * b->rate, end );
	b3Quat sample[nb_humanoidBoneCount];
	b3Vec3 rootPlace, ground;
	b3Quat rootRotation;
	float groundHeading;
	nbMatchSample( b, m->time, sample, &rootPlace, &rootRotation, &ground, &groundHeading );

	// The way the recording goes over the ground in this update, in the frame of the body, onto the figure
	b3Vec3 move = b3MulSV( scale, nbIntoHeading( m->headingWas, b3Sub( ground, m->groundWas ) ) );
	move.y = 0.0f;
	float turn = nbWrapAngle( groundHeading - m->headingWas );

	// With what dies away of the way before the last change: the figure does not change its pace from one update to the
	// next
	nbDecaySpring( &m->groundOffset, &m->groundOffsetRate, NB_MATCH_GROUND_HALFLIFE, timeStep );
	nbDecaySpring( &m->turnOffset, &m->turnOffsetRate, NB_MATCH_GROUND_HALFLIFE, timeStep );
	move = b3MulAdd( move, timeStep, m->groundOffset );
	turn += timeStep * m->turnOffset.y;
	m->groundWas = ground;
	m->headingWas = groundHeading;
	b3Vec3 moved = nbOutOfHeading( *heading, move );
	*place = b3OffsetPos( *place, moved );
	*heading = nbWrapAngle( *heading + turn );

	// The steering stays within reach of the figure, and the heading of the figure goes toward that of the steering
	b3Vec3 gap = b3SubPos( m->simPlace, *place );
	gap.y = 0.0f;
	float distance = b3Length( gap );
	if ( distance > NB_MATCH_REACH * scale )
	{
		m->simPlace = b3OffsetPos( *place, b3MulSV( NB_MATCH_REACH * scale / distance, gap ) );
	}
	float headingGap = nbWrapAngle( m->simHeading - *heading );
	float headingStep = headingGap * ( 1.0f - nbDecay( nbHalfDamping( NB_MATCH_TURN_HALFLIFE ) * 2.0f * timeStep ) );
	headingStep = b3ClampFloat( headingStep, -NB_MATCH_TURN_SPEED * timeStep, NB_MATCH_TURN_SPEED * timeStep );
	*heading = nbWrapAngle( *heading + headingStep );

	// The pose: the sample with what dies away of the pose before
	b3Transform sampleRoot = nbMatchRoot( rootPlace, rootRotation, ground, groundHeading, scale );
	pose[0] = b3Quat_identity;
	for ( int k = 1; k < bones; ++k )
	{
		nbDecaySpring( m->offset + k, m->offsetRate + k, NB_MATCH_BLEND_HALFLIFE, timeStep );
		pose[k] = b3NormalizeQuat( b3MulQuat( sample[k], nbQuatExp( m->offset[k] ) ) );
	}
	nbDecaySpring( &m->rootOffset, &m->rootOffsetRate, NB_MATCH_BLEND_HALFLIFE, timeStep );
	nbDecaySpring( &m->rootTurn, &m->rootTurnRate, NB_MATCH_BLEND_HALFLIFE, timeStep );
	root->p = b3Add( sampleRoot.p, m->rootOffset );
	root->q = b3NormalizeQuat( b3MulQuat( sampleRoot.q, nbQuatExp( m->rootTurn ) ) );
	memcpy( m->pose, pose, sizeof( b3Quat ) * (size_t)bones );
	m->root = *root;
	*velocity = timeStep > 0.0f ? b3MulSV( 1.0f / timeStep, moved ) : b3Vec3_zero;
}

void nbMatchInfo( const nbMatch* m, int* motion, float* seconds, int* searches, int* changes )
{
	const nbMotionBase* b = m->base;
	int at = nbMatchMotionOf( b, (int)m->time );
	*motion = at;
	*seconds = ( m->time - (float)b->motionStart[at] ) / b->rate;
	*searches = m->searches;
	*changes = m->changes;
}

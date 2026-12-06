// style245.h: the clips of round 245, for stance202.c and swing245.c. A clip of the gait the library made itself, see
// nbMakeHumanoidGaitClip, is changed so that its legs swing as no gait of the library has them, in the middle of the
// swing of each foot and not where the foot lifts and lands: the knee bent farther (kick), the thigh turned farther
// ahead so the knee comes up (lift), the toes pointed farther down (toe), each by its angle times the square of the
// sine over the swing, about the x axis of the bone; and the times the clip says its feet lift and land moved (shift),
// later for a positive time, while its poses stay. Clips of a program differ from the gait of the library in all of
// that, and what a figure does with the legs of such a clip can be set against what the clip itself has.
#pragma once

#include "nebenan/nebenan.h"

#include <math.h>

// Angles in radians, the shift in seconds
typedef struct Style245
{
	float kick;
	float lift;
	float toe;
	float shift;
} Style245;

// What a clip has its left leg do, see StyleMeasure245: how far the lowest corner of the sole gets under where it is
// lowest while the foot stands, in meters, while the foot swings; how much knee and ankle change their way from one
// keyframe to the next, the mean and the most over the cycle, in meters; the most the knee bends, in radians, and how
// high the ankle gets over where it is lowest, in meters; and in the mean over the keyframes that have the ankle more
// than STYLE_AIR_245 over where it is lowest, the foot in the air: the bend of the knee, how far the thigh points ahead
// of straight down and how far the toes point down, in radians, and how high the ankle is, in meters
typedef struct StyleOwn245
{
	float under;
	float kneeJolt, kneeJoltMost;
	float ankleJolt, ankleJoltMost;
	float knee, ankleUp;
	float kneeAir, thighAir, toesAir, ankleAir;
} StyleOwn245;

#define STYLE_AIR_245 0.05f

static float StyleWrap245( float t, float cycle )
{
	return t - cycle * floorf( t / cycle );
}

// The bones of a keyframe in the frame of the figure
static void StylePose245( const nbBoneDef* bones, const nbKeyframe* key, b3Transform* out )
{
	out[0] = key->root;
	for ( int i = 1; i < nb_humanoidBoneCount; ++i )
	{
		b3Transform parent = out[bones[i].parent];
		out[i].p = b3Add( parent.p, b3RotateVector( parent.q, bones[i].restTransform.p ) );
		out[i].q = b3NormalizeQuat( b3MulQuat( b3MulQuat( parent.q, bones[i].restTransform.q ), key->rotations[i] ) );
	}
}

// How high the lowest corner of the sole of a foot is in a pose
static float StyleSole245( const nbBoneDef* bones, const b3Transform* pose, int foot )
{
	b3Vec3 h = bones[foot].halfExtents, c = bones[foot].center;
	float low = 1.0e9f;
	for ( int k = 0; k < 4; ++k )
	{
		b3Vec3 local = { c.x + ( k & 1 ? h.x : -h.x ), c.y + ( k & 2 ? h.y : -h.y ), c.z - h.z };
		low = fminf( low, pose[foot].p.y + b3RotateVector( pose[foot].q, local ).y );
	}
	return low;
}

// The cosine of the angle between thigh and shin, smaller the farther the knee is bent
static float StyleKnee245( const b3Transform* pose, int shin )
{
	b3Vec3 thigh = b3Normalize( b3Sub( pose[shin].p, pose[shin - 1].p ) );
	return b3Dot( thigh, b3Normalize( b3Sub( pose[shin + 1].p, pose[shin].p ) ) );
}

// How far the toes of a foot point along its shin, as a cosine: larger the farther they point down from the leg
static float StyleToes245( const b3Transform* pose, int foot )
{
	b3Vec3 shin = b3Normalize( b3Sub( pose[foot].p, pose[foot - 1].p ) );
	return b3Dot( b3RotateVector( pose[foot].q, b3Vec3_axisY ), shin );
}

// Change a clip of the gait in place, see above: rotations are the rotations its keyframes point to
static void StyleClip245( nbGaitClipDef* gait, b3Quat* rotations, const nbBoneDef* bones, Style245 style )
{
	const nbKeyframe* keys = gait->clip.keyframes;
	int count = gait->clip.keyframeCount;
	float cycle = keys[count - 1].time - keys[0].time;
	for ( int k = 0; k < 2; ++k )
	{
		int thigh = nb_humanoidThighLeft + 3 * k;
		float swing = StyleWrap245( gait->footDown[k] - gait->footUp[k], cycle );
		// which way each turn goes, from the keyframe nearest the middle of the swing: the thigh so the knee comes ahead,
		// the shin so the knee bends, the foot so the toes point down
		int middle = 0;
		float nearest = 1.0e9f;
		for ( int i = 0; i < count; ++i )
		{
			float off = fabsf( StyleWrap245( keys[i].time - keys[0].time - gait->footUp[k], cycle ) - 0.5f * swing );
			if ( off < nearest )
			{
				nearest = off;
				middle = i;
			}
		}
		float sign[3];
		for ( int c = 0; c < 3; ++c )
		{
			b3Quat* q = rotations + middle * nb_humanoidBoneCount + thigh + c;
			b3Quat kept = *q;
			b3Transform before[nb_humanoidBoneCount], after[nb_humanoidBoneCount];
			StylePose245( bones, keys + middle, before );
			*q = b3NormalizeQuat( b3MulQuat( kept, b3MakeQuatFromAxisAngle( b3Vec3_axisX, 0.05f ) ) );
			StylePose245( bones, keys + middle, after );
			*q = kept;
			bool more = c == 0	 ? after[thigh + 1].p.z > before[thigh + 1].p.z
						: c == 1 ? StyleKnee245( after, thigh + 1 ) < StyleKnee245( before, thigh + 1 )
								 : StyleToes245( after, thigh + 2 ) > StyleToes245( before, thigh + 2 );
			sign[c] = more ? 1.0f : -1.0f;
		}
		float angles[3] = { style.lift, style.kick, style.toe };
		for ( int i = 0; i < count; ++i )
		{
			float since = StyleWrap245( keys[i].time - keys[0].time - gait->footUp[k], cycle );
			if ( since > swing )
			{
				continue;
			}
			float s = sinf( 3.14159265f * since / swing );
			for ( int c = 0; c < 3; ++c )
			{
				b3Quat* q = rotations + i * nb_humanoidBoneCount + thigh + c;
				*q = b3NormalizeQuat( b3MulQuat( *q, b3MakeQuatFromAxisAngle( b3Vec3_axisX, sign[c] * angles[c] * s * s ) ) );
			}
		}
	}
	for ( int k = 0; k < 2; ++k )
	{
		gait->footUp[k] = StyleWrap245( gait->footUp[k] + style.shift, cycle );
		gait->footDown[k] = StyleWrap245( gait->footDown[k] + style.shift, cycle );
	}
}

// What a clip of the gait has its left leg do, see StyleOwn245. Before its marks are shifted.
static StyleOwn245 StyleMeasure245( const nbGaitClipDef* gait, const nbBoneDef* bones )
{
	const nbKeyframe* keys = gait->clip.keyframes;
	// the last keyframe is the first again, a cycle on
	int n = gait->clip.keyframeCount - 1;
	float cycle = keys[n].time - keys[0].time;
	float swing = StyleWrap245( gait->footDown[0] - gait->footUp[0], cycle );
	static b3Vec3 knee[256], ankle[256];
	static float bends[256], thighs[256], toes[256];
	float stand = 1.0e9f, swung = 1.0e9f, ankleLow = 1.0e9f;
	StyleOwn245 own = { 0 };
	float bend = 1.0f, ankleTop = -1.0e9f;
	for ( int i = 0; i < n && i < 256; ++i )
	{
		b3Transform pose[nb_humanoidBoneCount];
		StylePose245( bones, keys + i, pose );
		knee[i] = pose[nb_humanoidShinLeft].p;
		ankle[i] = pose[nb_humanoidFootLeft].p;
		ankleLow = fminf( ankleLow, ankle[i].y );
		b3Vec3 thigh = b3Sub( knee[i], pose[nb_humanoidThighLeft].p );
		bends[i] = acosf( fmaxf( fminf( StyleKnee245( pose, nb_humanoidShinLeft ), 1.0f ), -1.0f ) );
		thighs[i] = atan2f( thigh.z, -thigh.y );
		toes[i] = asinf( fmaxf( fminf( -b3RotateVector( pose[nb_humanoidFootLeft].q, b3Vec3_axisY ).y, 1.0f ), -1.0f ) );
		float low = StyleSole245( bones, pose, nb_humanoidFootLeft );
		float since = StyleWrap245( keys[i].time - keys[0].time - gait->footUp[0], cycle );
		if ( since > swing )
		{
			stand = fminf( stand, low );
			continue;
		}
		swung = fminf( swung, low );
		bend = fminf( bend, StyleKnee245( pose, nb_humanoidShinLeft ) );
		ankleTop = fmaxf( ankleTop, ankle[i].y );
	}
	own.under = fmaxf( stand - swung, 0.0f );
	own.knee = acosf( fmaxf( fminf( bend, 1.0f ), -1.0f ) );
	own.ankleUp = ankleTop - ankleLow;
	int air = 0;
	for ( int i = 0; i < n && i < 256; ++i )
	{
		if ( ankle[i].y - ankleLow > STYLE_AIR_245 )
		{
			own.kneeAir += bends[i];
			own.thighAir += thighs[i];
			own.toesAir += toes[i];
			own.ankleAir += ankle[i].y - ankleLow;
			air += 1;
		}
	}
	if ( air > 0 )
	{
		own.kneeAir /= (float)air;
		own.thighAir /= (float)air;
		own.toesAir /= (float)air;
		own.ankleAir /= (float)air;
	}
	for ( int i = 0; i < n && i < 256; ++i )
	{
		int a = ( i + n - 1 ) % n, b = ( i + 1 ) % n;
		float k = b3Length( b3Add( b3Sub( knee[b], b3MulSV( 2.0f, knee[i] ) ), knee[a] ) );
		b3Vec3 d = b3Add( b3Sub( ankle[b], b3MulSV( 2.0f, ankle[i] ) ), ankle[a] );
		float j = sqrtf( d.y * d.y + d.z * d.z );
		own.kneeJolt += k / (float)n;
		own.kneeJoltMost = fmaxf( own.kneeJoltMost, k );
		own.ankleJolt += j / (float)n;
		own.ankleJoltMost = fmaxf( own.ankleJoltMost, j );
	}
	return own;
}

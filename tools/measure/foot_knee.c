// foot_knee.c label bank...: the feet of the frames of the banks against the bend of their knee. Per span of the bend:
// how many feet, how far the toes turn in (out negative) in 0.5, 2, 50, 98 and 99.5 % of them, the toes lifted
// (lowered negative) and the sole tilted in the median, and the share of the feet more than 5 degrees past their
// limits, as nbCheckPoseJoint takes them, with the toes let in by 25 degrees as now and by more from a bend of 90
// degrees on, in a line up to 120. Built against the library and Box3D of build-sim:
//   gcc -O2 -DNDEBUG -std=c17 -I include -I extern/box3d/include tools/measure/foot_knee.c
//     build-sim/src/libnebenan.a build-sim/extern/box3d/src/libbox3d.a -lm -lpthread -o foot_knee
#include "nebenan/nebenan.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BONES nb_humanoidBoneCount
#define DEGREE ( 180.0f / B3_PI )
#define SPANS 7
#define TRIES 6
static const float spanFrom[SPANS + 1] = { -10.0f, 5.0f, 30.0f, 60.0f, 90.0f, 120.0f, 140.0f, 181.0f };
static const float tries[TRIES] = { 25.0f, 30.0f, 35.0f, 45.0f, 55.0f, 60.0f };

typedef struct Foot
{
	float in, up, tilt;
} Foot;

static int Compare( const void* a, const void* b )
{
	float x = ( (const Foot*)a )->in, y = ( (const Foot*)b )->in;
	return x < y ? -1 : x > y ? 1 : 0;
}

static int CompareFloat( const void* a, const void* b )
{
	float x = *(const float*)a, y = *(const float*)b;
	return x < y ? -1 : x > y ? 1 : 0;
}

int main( int argc, char** argv )
{
	if ( argc < 3 )
	{
		return 1;
	}
	nbBoneDef bones[BONES];
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, BONES );
	const int feet[2] = { nb_humanoidFootLeft, nb_humanoidFootRight };
	Foot* all[SPANS];
	long count[SPANS] = { 0 }, room[SPANS] = { 0 };
	long past[SPANS][TRIES] = { { 0 } }, pastIn[SPANS][TRIES] = { { 0 } }, pastOut[SPANS] = { 0 }, pastOther[SPANS] = { 0 };
	for ( int s = 0; s < SPANS; ++s )
	{
		all[s] = NULL;
	}
	long frames = 0;
	for ( int a = 2; a < argc; ++a )
	{
		FILE* file = fopen( argv[a], "rb" );
		if ( file == NULL )
		{
			return 1;
		}
		fseek( file, 0, SEEK_END );
		long length = ftell( file );
		fseek( file, 0, SEEK_SET );
		unsigned char* bytes = malloc( (size_t)length );
		if ( fread( bytes, 1, (size_t)length, file ) != (size_t)length )
		{
			return 1;
		}
		fclose( file );
		nbMotionBank* bank = nbCreateMotionBank( bytes, (size_t)length );
		if ( bank == NULL )
		{
			return 1;
		}
		nbMotionBankInfo info = nbMotionBank_GetInfo( bank );
		for ( int k = 0; k < info.frameCount; ++k )
		{
			b3Quat rotations[BONES];
			b3Transform root;
			nbMotionBank_GetFrame( bank, k, rotations, BONES, &root, NULL );
			frames += 1;
			for ( int side = 0; side < 2; ++side )
			{
				int foot = feet[side];
				int shin = bones[foot].parent;
				const nbBoneDef* shinDef = bones + shin;
				b3Quat h = b3MulQuat( b3MulQuat( b3Conjugate( shinDef->jointFrame ), rotations[shin] ), shinDef->jointFrame );
				h = b3NormalizeQuat( h );
				h = h.s < 0.0f ? b3NegateQuat( h ) : h;
				float bend = -b3GetTwistAngle( h ) * DEGREE;
				const nbBoneDef* def = bones + foot;
				b3Quat q = b3MulQuat( b3MulQuat( b3Conjugate( def->jointFrame ), rotations[foot] ), def->jointFrame );
				q = b3NormalizeQuat( q );
				q = q.s < 0.0f ? b3NegateQuat( q ) : q;
				float twist = b3GetTwistAngle( q ) * DEGREE;
				float w = sqrtf( q.v.z * q.v.z + q.s * q.s );
				float sx = 0.0f, sy = 0.0f;
				if ( w > 1.0e-6f )
				{
					if ( def->swingAfterTwist )
					{
						b3Quat t = { { 0.0f, 0.0f, q.v.z / w }, q.s / w };
						q = b3MulQuat( b3MulQuat( b3Conjugate( t ), q ), t );
					}
					float inv = 1.0f / ( w * ( 1.0f + w ) );
					sx = 4.0f * atanf( ( q.s * q.v.x - q.v.z * q.v.y ) * inv ) * DEGREE;
					sy = 4.0f * atanf( ( q.v.z * q.v.x + q.s * q.v.y ) * inv ) * DEGREE;
				}
				int span = 0;
				while ( span + 1 < SPANS && bend >= spanFrom[span + 1] )
				{
					span += 1;
				}
				if ( count[span] == room[span] )
				{
					room[span] = room[span] == 0 ? 4096 : 2 * room[span];
					all[span] = realloc( all[span], sizeof( Foot ) * (size_t)room[span] );
				}
				all[span][count[span]++] = (Foot){ side == 0 ? sy : -sy, sx, side == 0 ? twist : -twist };
				for ( int t = 0; t < TRIES; ++t )
				{
					nbBoneDef tried[BONES];
					memcpy( tried, bones, sizeof( tried ) );
					float share = bend <= 90.0f ? 0.0f : bend >= 120.0f ? 1.0f : ( bend - 90.0f ) / 30.0f;
					float in = ( 25.0f + share * ( tries[t] - 25.0f ) ) / DEGREE;
					if ( side == 0 )
					{
						tried[foot].upperSwingYBent = in;
					}
					else
					{
						tried[foot].lowerSwingYBent = -in;
					}
					nbJointCheck check = nbCheckPoseJoint( tried, foot, rotations );
					float far = check.twist > check.swing ? check.twist : check.swing;
					if ( far * DEGREE > 5.0f )
					{
						past[span][t] += 1;
						int limit = check.twist > check.swing ? (int)check.twistLimit : (int)check.swingLimit;
						bool inward = limit == ( side == 0 ? (int)nb_limitUpperSwingY : (int)nb_limitLowerSwingY );
						bool outward = limit == ( side == 0 ? (int)nb_limitLowerSwingY : (int)nb_limitUpperSwingY );
						pastIn[span][t] += inward ? 1 : 0;
						if ( t == 0 )
						{
							pastOut[span] += outward ? 1 : 0;
							pastOther[span] += inward || outward ? 0 : 1;
						}
					}
				}
			}
		}
		nbDestroyMotionBank( bank );
		free( bytes );
	}
	printf( "== %s: %ld frames\n", argv[1], frames );
	printf( "knee bent       feet    toes in 0.5%%   2%%  50%%  98%% 99.5%%  up50 tilt50 | past now: all  in  out other |"
			" past with the toes in from 90 to 120 by 30   35   45   55   60\n" );
	long sums[TRIES] = { 0 }, feetAll = 0;
	for ( int s = 0; s < SPANS; ++s )
	{
		feetAll += count[s];
		for ( int t = 0; t < TRIES; ++t )
		{
			sums[t] += past[s][t];
		}
		if ( count[s] == 0 )
		{
			continue;
		}
		long n = count[s];
		qsort( all[s], (size_t)n, sizeof( Foot ), Compare );
		float* ups = malloc( sizeof( float ) * (size_t)n );
		float* tilts = malloc( sizeof( float ) * (size_t)n );
		for ( long i = 0; i < n; ++i )
		{
			ups[i] = all[s][i].up;
			tilts[i] = all[s][i].tilt;
		}
		qsort( ups, (size_t)n, sizeof( float ), CompareFloat );
		qsort( tilts, (size_t)n, sizeof( float ), CompareFloat );
		printf( "%4.0f to %4.0f %9ld        %5.0f %5.0f %4.0f %4.0f %5.0f %5.0f %5.0f  | %7.2f%% %5.2f %5.2f %5.2f |"
				"                                   %6.2f %6.2f %6.2f %6.2f %6.2f\n",
				spanFrom[s], spanFrom[s + 1], n, all[s][(long)( 0.005 * ( n - 1 ) )].in, all[s][(long)( 0.02 * ( n - 1 ) )].in,
				all[s][n / 2].in, all[s][(long)( 0.98 * ( n - 1 ) )].in, all[s][(long)( 0.995 * ( n - 1 ) )].in, ups[n / 2],
				tilts[n / 2], 100.0 * past[s][0] / n, 100.0 * pastIn[s][0] / n, 100.0 * pastOut[s] / n, 100.0 * pastOther[s] / n,
				100.0 * past[s][1] / n, 100.0 * past[s][2] / n, 100.0 * past[s][3] / n, 100.0 * past[s][4] / n,
				100.0 * past[s][5] / n );
		free( ups );
		free( tilts );
	}
	printf( "all feet %ld: past now %.3f %%, with 30: %.3f, 35: %.3f, 45: %.3f, 55: %.3f, 60: %.3f\n", feetAll,
			100.0 * sums[0] / feetAll, 100.0 * sums[1] / feetAll, 100.0 * sums[2] / feetAll, 100.0 * sums[3] / feetAll,
			100.0 * sums[4] / feetAll, 100.0 * sums[5] / feetAll );
	return 0;
}

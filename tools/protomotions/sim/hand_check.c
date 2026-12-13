// hand_check.c: the wrists of the recordings, with the turn of the forearm where the figure had it and where a human has it
//   hand_check file.nbbank ...
// Until round 263 the ball joint of the hand split its rotation q into a swing and then a twist about the long axis of the
// hand, q = swing * twist: the hand bent first and turned about itself after. In a human arm the forearm turns (radius
// about ulna) before the wrist bends: q = twist * swing', as the hand of the library has it since, see
// nbBoneDef::swingAfterTwist. Both have the same twist and the same size of swing; swing' is swing turned about the long
// axis by the twist. For each frame and hand: past the limits with the swing first, and with the twist first. Per bank and
// in all. With HAND_BEND=degrees the hand bends that far toward the palm and back instead of its limits about y.
#define _CRT_SECURE_NO_WARNINGS
#include "nebenan/nebenan.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BONES nb_humanoidBoneCount
#define DEGREE ( 180.0f / B3_PI )
#define BINS 7200

static unsigned char* ReadFile( const char* path, size_t* size )
{
	FILE* file = fopen( path, "rb" );
	if ( file == NULL )
	{
		return NULL;
	}
	fseek( file, 0, SEEK_END );
	long length = ftell( file );
	fseek( file, 0, SEEK_SET );
	unsigned char* bytes = length > 0 ? malloc( (size_t)length ) : NULL;
	if ( bytes != NULL && fread( bytes, 1, (size_t)length, file ) != (size_t)length )
	{
		free( bytes );
		bytes = NULL;
	}
	fclose( file );
	*size = bytes != NULL ? (size_t)length : 0;
	return bytes;
}

typedef struct Spread
{
	long long count[BINS];
	long long total;
} Spread;

static void Add( Spread* s, float degrees )
{
	int bin = (int)floorf( ( degrees + 360.0f ) * 10.0f );
	bin = bin < 0 ? 0 : ( bin >= BINS ? BINS - 1 : bin );
	s->count[bin] += 1;
	s->total += 1;
}

static float Percentile( const Spread* s, double share )
{
	long long want = (long long)( share * (double)s->total );
	long long seen = 0;
	for ( int i = 0; i < BINS; ++i )
	{
		seen += s->count[i];
		if ( seen > want )
		{
			return (float)i / 10.0f - 360.0f + 0.05f;
		}
	}
	return 360.0f;
}

// Swing about x and y as Box3D's limit takes them, four arc tangents of the tangent of a quarter
static void SwingAngles( b3Quat q, float* x, float* y )
{
	float w = sqrtf( q.v.z * q.v.z + q.s * q.s );
	float inv = 1.0f / ( w * ( 1.0f + w ) );
	*x = 4.0f * atanf( ( q.s * q.v.x - q.v.z * q.v.y ) * inv ) * DEGREE;
	*y = 4.0f * atanf( ( q.v.z * q.v.x + q.s * q.v.y ) * inv ) * DEGREE;
}

static Spread spreads[2][2][2]; // side, swing first or after the twist, x or y
static double largestZ = 0.0;
static double largestCheck = 0.0;

int main( int argc, char** argv )
{
	nbBoneDef bones[BONES];
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, BONES );
	// HAND_BEND=degrees: the hand bends that far toward the palm and back, as a human wrist, 70 to 80 either way
	const char* bend = getenv( "HAND_BEND" );
	if ( bend != NULL )
	{
		for ( int i = nb_humanoidHandLeft; i <= nb_humanoidHandRight; i += nb_humanoidHandRight - nb_humanoidHandLeft )
		{
			bones[i].lowerSwingY = -(float)atof( bend ) / DEGREE;
			bones[i].upperSwingY = (float)atof( bend ) / DEGREE;
		}
	}
	const int hands[2] = { nb_humanoidHandLeft, nb_humanoidHandRight };
	long long all = 0, pastNow[2] = { 0, 0 }, pastTurned[2] = { 0, 0 }, swingNow[2] = { 0, 0 }, swingTurned[2] = { 0, 0 };
	printf( "bank: frames | hand left past by more than 5 degrees with the swing first, with the twist first | hand right the same\n" );
	for ( int a = 1; a < argc; ++a )
	{
		size_t size = 0;
		unsigned char* bytes = ReadFile( argv[a], &size );
		nbMotionBank* bank = bytes != NULL ? nbCreateMotionBank( bytes, size ) : NULL;
		free( bytes );
		if ( bank == NULL )
		{
			printf( "%s: does not load\n", argv[a] );
			return 1;
		}
		nbMotionBankInfo info = nbMotionBank_GetInfo( bank );
		long long bankNow[2] = { 0, 0 }, bankTurned[2] = { 0, 0 };
		for ( int k = 0; k < info.frameCount; ++k )
		{
			b3Quat rotations[BONES];
			nbMotionBank_GetFrame( bank, k, rotations, BONES, NULL, NULL );
			for ( int h = 0; h < 2; ++h )
			{
				const nbBoneDef* def = bones + hands[h];
				b3Quat q = b3NormalizeQuat(
					b3MulQuat( b3MulQuat( b3Conjugate( def->jointFrame ), rotations[hands[h]] ), def->jointFrame ) );
				q = q.s < 0.0f ? b3NegateQuat( q ) : q;
				float w = sqrtf( q.v.z * q.v.z + q.s * q.s );
				if ( w < 1.0e-6f )
				{
					continue;
				}
				b3Quat twist = { { 0.0f, 0.0f, q.v.z / w }, q.s / w };
				// q = twist * turned, so turned = conjugate(twist) * q, a swing of the same size about another axis
				b3Quat turned = b3MulQuat( b3Conjugate( twist ), q );
				largestZ = fmax( largestZ, fabs( (double)turned.v.z ) );
				// The rotation whose split with the swing first has the swing turned and the same twist: turned * twist
				b3Quat asLibrary = b3MulQuat( turned, twist );
				b3Quat rotation = b3MulQuat( b3MulQuat( def->jointFrame, asLibrary ), b3Conjugate( def->jointFrame ) );

				// The hand as it was until round 263, swing first, and as the library has it now, twist first, see
				// nbBoneDef::swingAfterTwist. The check with the twist first must read as that of the turned rotation with the
				// swing first: largestCheck says how far apart they come out.
				nbBoneDef first = *def;
				first.swingAfterTwist = false;
				nbBoneDef after = *def;
				after.swingAfterTwist = true;
				nbJointCheck now = nbCheckJoint( &first, rotations[hands[h]] );
				nbJointCheck then = nbCheckJoint( &after, rotations[hands[h]] );
				nbJointCheck asFirst = nbCheckJoint( &first, rotation );
				largestCheck = fmax( largestCheck, fabs( (double)( then.swing - asFirst.swing ) ) );
				largestCheck = fmax( largestCheck, fabs( (double)( then.twist - asFirst.twist ) ) );
				float farNow = now.twist > now.swing ? now.twist : now.swing;
				float farThen = then.twist > then.swing ? then.twist : then.swing;
				bankNow[h] += farNow > 5.0f / DEGREE;
				bankTurned[h] += farThen > 5.0f / DEGREE;
				swingNow[h] += now.swing > 5.0f / DEGREE;
				swingTurned[h] += then.swing > 5.0f / DEGREE;

				float x, y;
				SwingAngles( q, &x, &y );
				Add( &spreads[h][0][0], x );
				Add( &spreads[h][0][1], y );
				SwingAngles( turned, &x, &y );
				Add( &spreads[h][1][0], x );
				Add( &spreads[h][1][1], y );
			}
		}
		const char* name = strrchr( argv[a], '/' );
		name = name != NULL ? name + 1 : argv[a];
		printf( "%-24s %6d | %5.1f %5.1f %% | %5.1f %5.1f %%\n", name, info.frameCount,
				100.0 * bankNow[0] / info.frameCount, 100.0 * bankTurned[0] / info.frameCount,
				100.0 * bankNow[1] / info.frameCount, 100.0 * bankTurned[1] / info.frameCount );
		for ( int h = 0; h < 2; ++h )
		{
			pastNow[h] += bankNow[h];
			pastTurned[h] += bankTurned[h];
		}
		all += info.frameCount;
		nbDestroyMotionBank( bank );
	}
	printf( "all %lld frames | left %.2f -> %.2f %% | right %.2f -> %.2f %%\n", all, 100.0 * pastNow[0] / all,
			100.0 * pastTurned[0] / all, 100.0 * pastNow[1] / all, 100.0 * pastTurned[1] / all );
	printf( "swing alone more than 5 past: left %.2f -> %.2f %%, right %.2f -> %.2f %%\n", 100.0 * swingNow[0] / all,
			100.0 * swingTurned[0] / all, 100.0 * swingNow[1] / all, 100.0 * swingTurned[1] / all );
	printf( "largest twist left in the turned swing: %.2e (should be 0)\n", largestZ );
	printf( "largest difference of the check with the twist first from that of the turned rotation: %.2e degrees\n",
			largestCheck * DEGREE );
	const char* sides[2] = { "left", "right" };
	for ( int h = 0; h < 2; ++h )
	{
		const nbBoneDef* def = bones + hands[h];
		printf( "hand %s, limits x %.0f..%.0f y %.0f..%.0f; percentiles 0.5 2 50 98 99.5\n", sides[h],
				def->lowerSwingX * DEGREE, def->upperSwingX * DEGREE, def->lowerSwingY * DEGREE, def->upperSwingY * DEGREE );
		for ( int t = 0; t < 2; ++t )
		{
			for ( int c = 0; c < 2; ++c )
			{
				const Spread* s = &spreads[h][t][c];
				printf( "  %-7s swing %c %7.1f %7.1f %7.1f %7.1f %7.1f\n", t == 0 ? "first" : "after", c == 0 ? 'x' : 'y',
						Percentile( s, 0.005 ), Percentile( s, 0.02 ), Percentile( s, 0.5 ), Percentile( s, 0.98 ),
						Percentile( s, 0.995 ) );
			}
		}
	}
	return 0;
}

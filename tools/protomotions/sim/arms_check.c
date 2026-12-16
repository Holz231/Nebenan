// arms_check.c: how far the bones of the recordings lie in each other, and the arms turned out of the body:
//   nebenan_arms_check [--out DIR] file.nbbank ...
// For every frame of the banks that tools/protomotions/export_bank.py wrote, the two bones of the humanoid of the
// library that lie deepest in each other of those no joint joins, as far as deeper than at rest, see nbCheckPose: per
// bank in how many frames more than 2 cm, in how many of those with an arm, the deepest and the pairs most often. With
// --out, each bank is also written to DIR under its name with the arms of every motion turned out of the body, see
// nbHumanoidArmsOut, and measured again: how many arms turned and how far, how many still lie in a bone, and how far the
// upper arms and forearms turn from frame to frame before and after, the most of the two of a side in 99 and 999 of
// a thousand frames. Prints, returns 0 if all banks load and are written.
#define _CRT_SECURE_NO_WARNINGS
#include "nebenan/nebenan.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BONES nb_humanoidBoneCount
#define ROW ( 3 + 4 + 4 * ( BONES - 1 ) + 2 )
#define NAME_BYTES 32
#define DEGREE ( 180.0f / B3_PI )
#define TOLERANCE 0.005f

static const char* names[BONES] = { "pelvis", "belly", "ribs", "lower chest", "chest", "neck", "head", "upper arm L",
									"forearm L", "hand L", "upper arm R", "forearm R", "hand R", "thigh L", "shin L",
									"foot L", "thigh R", "shin R", "foot R" };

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

static bool IsArm( int bone )
{
	return bone >= nb_humanoidUpperArmLeft && bone <= nb_humanoidHandRight;
}

static int Compare( const void* a, const void* b )
{
	float x = *(const float*)a, y = *(const float*)b;
	return x < y ? -1 : ( x > y ? 1 : 0 );
}

// The rotations of a row of the file, the root's identity
static void RowRotations( const float* row, b3Quat* rotations )
{
	rotations[0] = b3Quat_identity;
	for ( int i = 1; i < BONES; ++i )
	{
		const float* r = row + 7 + 4 * ( i - 1 );
		rotations[i] = (b3Quat){ { r[0], r[1], r[2] }, r[3] };
	}
}

static float Angle( b3Quat a, b3Quat b )
{
	float dot = fabsf( a.v.x * b.v.x + a.v.y * b.v.y + a.v.z * b.v.z + a.s * b.s );
	return 2.0f * acosf( dot < 1.0f ? dot : 1.0f );
}

// How far the upper arms and forearms turn from frame to frame within each motion, the most of a side, sorted
static float* ArmTurns( const float* rows, const int* lengths, int motions, int* count )
{
	long long frames = 0;
	for ( int m = 0; m < motions; ++m )
	{
		frames += lengths[m];
	}
	float* turns = malloc( sizeof( float ) * (size_t)( 2 * frames + 1 ) );
	int n = 0;
	long long k = 0;
	for ( int m = 0; m < motions; ++m )
	{
		for ( int j = 0; j < lengths[m]; ++j, ++k )
		{
			if ( j == 0 )
			{
				continue;
			}
			b3Quat before[BONES], after[BONES];
			RowRotations( rows + ( k - 1 ) * ROW, before );
			RowRotations( rows + k * ROW, after );
			for ( int side = 0; side < 2; ++side )
			{
				int arm = side == 0 ? nb_humanoidUpperArmLeft : nb_humanoidUpperArmRight;
				float a = Angle( before[arm], after[arm] ), b = Angle( before[arm + 1], after[arm + 1] );
				turns[n++] = a > b ? a : b;
			}
		}
	}
	qsort( turns, (size_t)n, sizeof( float ), Compare );
	*count = n;
	return turns;
}

// The deepest pair of every frame, measured and printed for one bank
static void Measure( const nbRigDef* rig, const char* name, const float* rows, long long frames )
{
	long long deep = 0, arm = 0;
	float most = 0.0f;
	int mostA = -1, mostB = -1;
	static long long pairs[BONES][BONES];
	memset( pairs, 0, sizeof( pairs ) );
	for ( long long k = 0; k < frames; ++k )
	{
		b3Quat rotations[BONES];
		RowRotations( rows + k * ROW, rotations );
		nbPoseCheck check = nbCheckPose( rig, rotations, NULL, 0 );
		if ( check.boneA >= 0 && check.depth > 0.02f )
		{
			deep += 1;
			pairs[check.boneA][check.boneB] += 1;
			arm += IsArm( check.boneA ) || IsArm( check.boneB ) ? 1 : 0;
		}
		if ( check.boneA >= 0 && check.depth > most )
		{
			most = check.depth;
			mostA = check.boneA;
			mostB = check.boneB;
		}
	}
	printf( "%-22s %7lld frames, 2 cm in each other %5.1f %%, with an arm %5.1f %%, deepest %4.1f cm (%s, %s);", name, frames,
			100.0 * deep / ( frames > 0 ? frames : 1 ), 100.0 * arm / ( frames > 0 ? frames : 1 ), 100.0f * most,
			mostA >= 0 ? names[mostA] : "-", mostB >= 0 ? names[mostB] : "-" );
	for ( int t = 0; t < 3; ++t )
	{
		long long best = 0;
		int bestA = -1, bestB = -1;
		for ( int a = 0; a < BONES; ++a )
		{
			for ( int b = 0; b < BONES; ++b )
			{
				if ( pairs[a][b] > best )
				{
					best = pairs[a][b];
					bestA = a;
					bestB = b;
				}
			}
		}
		if ( bestA < 0 )
		{
			break;
		}
		printf( " %s, %s %.1f %%", names[bestA], names[bestB], 100.0 * best / frames );
		pairs[bestA][bestB] = 0;
	}
	printf( "\n" );
}

int main( int argc, char** argv )
{
	const char* out = NULL;
	int first = 1;
	if ( argc > 2 && strcmp( argv[1], "--out" ) == 0 )
	{
		out = argv[2];
		first = 3;
	}
	if ( first >= argc )
	{
		fprintf( stderr, "usage: nebenan_arms_check [--out DIR] file.nbbank ...\n" );
		return 1;
	}

	nbBoneDef bones[BONES];
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, BONES );
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = BONES;
	int failed = 0;
	for ( int a = first; a < argc; ++a )
	{
		const char* name = argv[a];
		for ( const char* p = argv[a]; *p != '\0'; ++p )
		{
			name = *p == '/' || *p == '\\' ? p + 1 : name;
		}
		size_t size = 0;
		unsigned char* bytes = ReadFile( argv[a], &size );
		int head[4] = { 0 };
		if ( bytes == NULL || size < 28 || memcmp( bytes, "NBBANK01", 8 ) != 0 )
		{
			printf( "%s: not a bank\n", name );
			failed = 1;
			free( bytes );
			continue;
		}
		memcpy( head, bytes + 8, sizeof( head ) );
		int motions = head[2];
		size_t at = 28;
		int* lengths = malloc( sizeof( int ) * (size_t)( motions > 0 ? motions : 1 ) );
		long long frames = 0;
		for ( int m = 0; m < motions && at + 4 + NAME_BYTES <= size; ++m )
		{
			memcpy( lengths + m, bytes + at, 4 );
			at += 4 + NAME_BYTES;
			frames += lengths[m];
		}
		if ( head[1] != BONES || at + (size_t)frames * ROW * sizeof( float ) != size )
		{
			printf( "%s: not a bank of the humanoid\n", name );
			failed = 1;
			free( lengths );
			free( bytes );
			continue;
		}
		float* rows = (float*)( bytes + at );
		Measure( &rig, name, rows, frames );
		if ( out == NULL )
		{
			free( lengths );
			free( bytes );
			continue;
		}

		int countBefore = 0;
		float* before = ArmTurns( rows, lengths, motions, &countBefore );
		nbArmsOutResult all = { 0, 0.0f, 0.0f, 0 };
		long long k = 0;
		for ( int m = 0; m < motions; ++m )
		{
			b3Quat* rotations = malloc( sizeof( b3Quat ) * BONES * (size_t)( lengths[m] > 0 ? lengths[m] : 1 ) );
			for ( int j = 0; j < lengths[m]; ++j )
			{
				RowRotations( rows + ( k + j ) * ROW, rotations + (size_t)j * BONES );
			}
			nbArmsOutResult result = nbHumanoidArmsOut( &rig, rotations, lengths[m], TOLERANCE );
			for ( int j = 0; j < lengths[m]; ++j )
			{
				for ( int i = nb_humanoidUpperArmLeft; i <= nb_humanoidHandRight; ++i )
				{
					float* r = rows + ( k + j ) * ROW + 7 + 4 * ( i - 1 );
					b3Quat q = rotations[(size_t)j * BONES + i];
					r[0] = q.v.x;
					r[1] = q.v.y;
					r[2] = q.v.z;
					r[3] = q.s;
				}
			}
			all.armsTurned += result.armsTurned;
			all.mostTurn = result.mostTurn > all.mostTurn ? result.mostTurn : all.mostTurn;
			all.sumTurn += result.sumTurn;
			all.armsStillIn += result.armsStillIn;
			k += lengths[m];
			free( rotations );
		}
		int countAfter = 0;
		float* after = ArmTurns( rows, lengths, motions, &countAfter );
		char path[4096];
		snprintf( path, sizeof( path ), "%s/%s", out, name );
		FILE* file = fopen( path, "wb" );
		if ( file == NULL || fwrite( bytes, 1, size, file ) != size )
		{
			printf( "%s: cannot write %s\n", name, path );
			failed = 1;
		}
		if ( file != NULL )
		{
			fclose( file );
		}
		Measure( &rig, "  arms out", rows, frames );
		int n = countBefore > 0 ? countBefore : 1;
		printf( "  arms turned in %.1f %% of the frames and sides, by %.1f degrees in the mean, at most %.1f; still in a bone "
				"%d; from frame to frame %.1f and %.1f degrees in 99 and 999 of a thousand, before %.1f and %.1f\n",
				50.0 * all.armsTurned / ( frames > 0 ? frames : 1 ), all.armsTurned > 0 ? DEGREE * all.sumTurn / all.armsTurned : 0.0f,
				DEGREE * all.mostTurn, all.armsStillIn, countAfter > 0 ? DEGREE * after[countAfter * 99 / 100] : 0.0f,
				countAfter > 0 ? DEGREE * after[countAfter * 999 / 1000] : 0.0f, DEGREE * before[n * 99 / 100],
				DEGREE * before[n * 999 / 1000] );
		free( before );
		free( after );
		free( lengths );
		free( bytes );
	}
	return failed;
}

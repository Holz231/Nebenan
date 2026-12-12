// bank_check.c: banks of recorded motions as the library loads them, F101 in the roadmap, without Python:
//   nebenan_bank_check file.nbbank ...
// For every bank that tools/protomotions/export_bank.py wrote: loads it with nbCreateMotionBank, the fastest of three
// times, and checks that every frame comes back to the bit as the file has it, every rotation, the root and the feet,
// and that a second load works out the same features to the bit, all of them real numbers. Prints what the bank holds,
// its memory and the time to load it, how many frames take a joint more than 5 degrees past its limits, and of every
// bone how often, and of every motion how long each foot stands, both at once and neither, and how often a foot sets
// down a second. Returns 0 if every check holds for every bank.
#define _CRT_SECURE_NO_WARNINGS
#include "nebenan/nebenan.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BONES nb_humanoidBoneCount
#define WIDTH ( 3 + 4 + 4 * ( BONES - 1 ) + 2 )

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

// Seconds since the ticks of b3GetTicks, the clock of Box3D that every platform has
static double Since( uint64_t ticks )
{
	return 1.0e-3 * (double)b3GetMilliseconds( ticks );
}

static int Same( float a, float b )
{
	return memcmp( &a, &b, sizeof( float ) ) == 0;
}

// Every frame as the file has it, to the bit
static int Rounds( const nbMotionBank* bank, const unsigned char* bytes, int motions )
{
	nbMotionBankInfo info = nbMotionBank_GetInfo( bank );
	const float* data = (const float*)( bytes + 28 + (size_t)motions * 36 );
	for ( int i = 0; i < info.frameCount; ++i )
	{
		b3Quat rotations[BONES];
		b3Transform root;
		bool feet[2];
		if ( nbMotionBank_GetFrame( bank, i, rotations, BONES, &root, feet ) == false )
		{
			return 0;
		}
		const float* f = data + (size_t)i * WIDTH;
		int same = Same( root.p.x, f[0] ) && Same( root.p.y, f[1] ) && Same( root.p.z, f[2] ) && Same( root.q.v.x, f[3] ) &&
				   Same( root.q.v.y, f[4] ) && Same( root.q.v.z, f[5] ) && Same( root.q.s, f[6] );
		same = same && rotations[0].v.x == 0.0f && rotations[0].v.y == 0.0f && rotations[0].v.z == 0.0f && rotations[0].s == 1.0f;
		for ( int b = 1; b < BONES && same; ++b )
		{
			const float* q = f + 7 + 4 * ( b - 1 );
			same = Same( rotations[b].v.x, q[0] ) && Same( rotations[b].v.y, q[1] ) && Same( rotations[b].v.z, q[2] ) &&
				   Same( rotations[b].s, q[3] );
		}
		same = same && feet[0] == ( f[WIDTH - 2] > 0.5f ) && feet[1] == ( f[WIDTH - 1] > 0.5f );
		if ( same == 0 )
		{
			printf( "  frame %d does not come back as the file has it\n", i );
			return 0;
		}
	}
	return 1;
}

// The features of two loads the same to the bit, and real numbers
static int Steady( const nbMotionBank* a, const nbMotionBank* b )
{
	nbMotionBankInfo info = nbMotionBank_GetInfo( a );
	for ( int i = 0; i < info.frameCount; ++i )
	{
		float fa[NB_BANK_FEATURES], fb[NB_BANK_FEATURES];
		bool sa, sb;
		nbMotionBank_GetFeatures( a, i, fa, NB_BANK_FEATURES, &sa );
		nbMotionBank_GetFeatures( b, i, fb, NB_BANK_FEATURES, &sb );
		if ( memcmp( fa, fb, sizeof( fa ) ) != 0 || sa != sb )
		{
			printf( "  frame %d has other features on a second load\n", i );
			return 0;
		}
		for ( int k = 0; k < NB_BANK_FEATURES; ++k )
		{
			if ( !( fa[k] > -1.0e4f && fa[k] < 1.0e4f ) )
			{
				printf( "  frame %d has feature %d out of the numbers\n", i, k );
				return 0;
			}
		}
	}
	return 1;
}

static void Feet( const nbMotionBank* bank, int motion )
{
	int start = nbMotionBank_GetMotionStart( bank, motion ), frames = nbMotionBank_GetMotionFrames( bank, motion );
	int stand[2] = { 0, 0 }, both = 0, none = 0, downs[2] = { 0, 0 };
	bool before[2] = { false, false };
	for ( int i = 0; i < frames; ++i )
	{
		bool feet[2];
		nbMotionBank_GetFrame( bank, start + i, NULL, 0, NULL, feet );
		for ( int k = 0; k < 2; ++k )
		{
			stand[k] += feet[k] ? 1 : 0;
			downs[k] += i > 0 && feet[k] && before[k] == false ? 1 : 0;
			before[k] = feet[k];
		}
		both += feet[0] && feet[1] ? 1 : 0;
		none += feet[0] == false && feet[1] == false ? 1 : 0;
	}
	float seconds = (float)frames / nbMotionBank_GetInfo( bank ).frameRate;
	printf( "  %-24s %6.1f s, stands left %3.0f %%, right %3.0f %%, both %3.0f %%, neither %3.0f %%, sets down %.2f and %.2f a "
			"second\n",
			nbMotionBank_GetMotionName( bank, motion ), seconds, 100.0f * stand[0] / frames, 100.0f * stand[1] / frames,
			100.0f * both / frames, 100.0f * none / frames, downs[0] / seconds, downs[1] / seconds );
}

// Of every bone how many frames take its joint more than 5 degrees past its limits, the bones with any
static void Joints( const nbMotionBank* bank )
{
	nbBoneDef bones[BONES];
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, BONES );
	nbMotionBankInfo info = nbMotionBank_GetInfo( bank );
	int count[BONES] = { 0 };
	float most[BONES] = { 0 };
	for ( int i = 0; i < info.frameCount; ++i )
	{
		b3Quat rotations[BONES];
		nbMotionBank_GetFrame( bank, i, rotations, BONES, NULL, NULL );
		for ( int b = 1; b < BONES; ++b )
		{
			nbJointCheck check = nbCheckJoint( bones + b, rotations[b] );
			float past = fmaxf( check.twist, check.swing );
			count[b] += past > 0.0872665f ? 1 : 0;
			most[b] = fmaxf( most[b], past );
		}
	}
	printf( "  past 5 degrees:" );
	for ( int b = 1; b < BONES; ++b )
	{
		if ( count[b] > 0 )
		{
			printf( " %s %.1f %% (%.0f)", bones[b].name, 100.0f * count[b] / info.frameCount, most[b] * 57.29578f );
		}
	}
	printf( "\n" );
}

int main( int argc, char** argv )
{
	if ( argc < 2 )
	{
		printf( "nebenan_bank_check file.nbbank ...: banks of recorded motions as the library loads them\n" );
		return 1;
	}
	int failed = 0;
	for ( int a = 1; a < argc; ++a )
	{
		size_t size;
		unsigned char* bytes = ReadFile( argv[a], &size );
		nbMotionBank* bank = bytes != NULL ? nbCreateMotionBank( bytes, size ) : NULL;
		if ( bank == NULL )
		{
			printf( "%s: the library does not take it\n", argv[a] );
			failed = 1;
			free( bytes );
			continue;
		}
		double fastest = 1.0e9;
		for ( int k = 0; k < 3; ++k )
		{
			uint64_t t0 = b3GetTicks();
			nbMotionBank* again = nbCreateMotionBank( bytes, size );
			fastest = fmin( fastest, Since( t0 ) );
			nbDestroyMotionBank( again );
		}
		nbMotionBankInfo info = nbMotionBank_GetInfo( bank );
		nbMotionBank* second = nbCreateMotionBank( bytes, size );
		int rounds = Rounds( bank, bytes, info.motionCount );
		int steady = Steady( bank, second );
		nbDestroyMotionBank( second );
		printf( "%s: %d motions, %d frames, %.1f s at %.0f a second, %d to go on from; %.2f MB, %.1f bytes a frame, "
				"loaded in %.1f ms; "
				"%d frames (%.1f %%) take a joint more than 5 degrees past its limits, the farthest %.1f degrees; "
				"frames as in the file: %s, features the same on a second load: %s\n",
				argv[a], info.motionCount, info.frameCount, info.frameCount / info.frameRate, info.frameRate, info.searchCount,
				info.bytes / 1.0e6, (double)info.bytes / info.frameCount, 1000.0 * fastest, info.pastCount,
				100.0 * info.pastCount / info.frameCount,
				info.mostPast * 57.29578f, rounds ? "yes" : "NO", steady ? "yes" : "NO" );
		Joints( bank );
		for ( int m = 0; m < info.motionCount; ++m )
		{
			Feet( bank, m );
		}
		failed = failed || rounds == 0 || steady == 0;
		nbDestroyMotionBank( bank );
		free( bytes );
	}
	return failed;
}

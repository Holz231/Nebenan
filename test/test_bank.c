// SPDX-License-Identifier: MIT

// A bank of recorded motions, F101 in the roadmap, see motion_bank.c: the file as tools/protomotions/export_bank.py
// writes it, here two small motions made up in place, taken whole and only as it is meant, every frame back to the bit,
// and the features the bank finds frames by, the same on every load. That a bank of 100STYLE loads checks
// tools/protomotions/sim/bank_check.c.

#include "test_macros.h"

#include "nebenan/nebenan.h"

#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#define BANK_BONES nb_humanoidBoneCount
#define BANK_WIDTH ( 3 + 4 + 4 * ( BANK_BONES - 1 ) + 2 )

typedef struct BankFile
{
	unsigned char* data;
	size_t size;
	int frames[2];
} BankFile;

// Two motions at 30 frames a second: the first walks ahead along +z at 1 m/s for 40 frames, upright, in the rest pose,
// the feet standing in turns; the second stands for 5 frames, turned a quarter to the left
static void MakeBankFile( BankFile* file )
{
	file->frames[0] = 40;
	file->frames[1] = 5;
	int total = file->frames[0] + file->frames[1];
	int head[4] = { 1, BANK_BONES, 2, 0 };
	float rate = 30.0f;
	file->size = 8 + sizeof( head ) + sizeof( float ) + 2 * ( sizeof( int ) + 32 ) + sizeof( float ) * BANK_WIDTH * (size_t)total;
	file->data = calloc( 1, file->size );
	unsigned char* p = file->data;
	memcpy( p, "NBBANK01", 8 );
	memcpy( p + 8, head, sizeof( head ) );
	memcpy( p + 24, &rate, sizeof( float ) );
	const char* names[2] = { "Test_FW", "Test_ID" };
	for ( int m = 0; m < 2; ++m )
	{
		memcpy( p + 28 + m * 36, &file->frames[m], sizeof( int ) );
		memcpy( p + 28 + m * 36 + 4, names[m], strlen( names[m] ) );
	}
	float* f = (float*)( p + 28 + 2 * 36 );
	for ( int i = 0; i < total; ++i )
	{
		float* row = f + (size_t)i * BANK_WIDTH;
		bool walk = i < file->frames[0];
		row[0] = 0.0f;
		row[1] = 0.98f;
		row[2] = walk ? (float)i / 30.0f : 0.0f;
		// A quarter turn about up, x y z w
		row[3] = 0.0f;
		row[4] = walk ? 0.0f : 0.70710678f;
		row[5] = 0.0f;
		row[6] = walk ? 1.0f : 0.70710678f;
		for ( int b = 1; b < BANK_BONES; ++b )
		{
			row[7 + 4 * ( b - 1 ) + 3] = 1.0f;
		}
		row[BANK_WIDTH - 2] = walk ? (float)( ( i / 10 ) % 2 ) : 1.0f;
		row[BANK_WIDTH - 1] = walk ? (float)( 1 - ( i / 10 ) % 2 ) : 1.0f;
	}
}

// The file is taken whole and only as it is meant, and every frame comes back as the file has it
static int BankFileTest( void )
{
	BankFile file;
	MakeBankFile( &file );

	ENSURE( nbCreateMotionBank( NULL, file.size ) == NULL );
	ENSURE( nbCreateMotionBank( file.data, file.size - 4 ) == NULL );
	ENSURE( nbCreateMotionBank( file.data, 20 ) == NULL );
	unsigned char* copy = malloc( file.size );
	memcpy( copy, file.data, file.size );
	copy[7] = '2';
	ENSURE( nbCreateMotionBank( copy, file.size ) == NULL );
	memcpy( copy, file.data, file.size );
	int bones = 12;
	memcpy( copy + 12, &bones, sizeof( int ) );
	ENSURE( nbCreateMotionBank( copy, file.size ) == NULL );
	memcpy( copy, file.data, file.size );
	float nan = NAN;
	memcpy( copy + file.size - 8, &nan, sizeof( float ) );
	ENSURE( nbCreateMotionBank( copy, file.size ) == NULL );
	free( copy );

	nbMotionBank* bank = nbCreateMotionBank( file.data, file.size );
	ENSURE( bank != NULL );
	nbMotionBankInfo info = nbMotionBank_GetInfo( bank );
	ENSURE( info.motionCount == 2 );
	ENSURE( info.frameCount == 45 );
	ENSURE( info.frameRate == 30.0f );
	// A frame with a whole second of its motion ahead of it: the first 10 of the walk, none of the 5 that stand
	ENSURE( info.searchCount == 10 );
	// The rest pose lies within every limit
	ENSURE( info.pastCount == 0 );
	ENSURE( info.bytes > sizeof( float ) * BANK_WIDTH * 45 );
	ENSURE( strcmp( nbMotionBank_GetMotionName( bank, 0 ), "Test_FW" ) == 0 );
	ENSURE( strcmp( nbMotionBank_GetMotionName( bank, 1 ), "Test_ID" ) == 0 );
	ENSURE( nbMotionBank_GetMotionName( bank, 2 ) == NULL );
	ENSURE( nbMotionBank_GetMotionStart( bank, 1 ) == 40 );
	ENSURE( nbMotionBank_GetMotionFrames( bank, 1 ) == 5 );

	const float* f = (const float*)( file.data + 28 + 2 * 36 );
	for ( int i = 0; i < info.frameCount; ++i )
	{
		b3Quat rotations[BANK_BONES];
		b3Transform root;
		bool feet[2];
		ENSURE( nbMotionBank_GetFrame( bank, i, rotations, BANK_BONES, &root, feet ) );
		const float* row = f + (size_t)i * BANK_WIDTH;
		ENSURE( memcmp( &root.p.x, row + 0, sizeof( float ) ) == 0 );
		ENSURE( memcmp( &root.p.z, row + 2, sizeof( float ) ) == 0 );
		ENSURE( memcmp( &root.q.v.y, row + 4, sizeof( float ) ) == 0 );
		ENSURE( memcmp( &root.q.s, row + 6, sizeof( float ) ) == 0 );
		ENSURE( rotations[0].s == 1.0f && rotations[BANK_BONES - 1].s == 1.0f );
		ENSURE( feet[0] == ( row[BANK_WIDTH - 2] > 0.5f ) && feet[1] == ( row[BANK_WIDTH - 1] > 0.5f ) );
	}
	ENSURE( nbMotionBank_GetFrame( bank, 45, NULL, 0, NULL, NULL ) == false );
	ENSURE( nbMotionBank_GetFrame( bank, -1, NULL, 0, NULL, NULL ) == false );

	nbDestroyMotionBank( bank );
	free( file.data );
	return 0;
}

// The features of the walk are where it goes, and every load works them out to the bit alike
static int BankFeatureTest( void )
{
	BankFile file;
	MakeBankFile( &file );
	nbMotionBank* bank = nbCreateMotionBank( file.data, file.size );
	nbMotionBank* again = nbCreateMotionBank( file.data, file.size );
	ENSURE( bank != NULL && again != NULL );

	float features[NB_BANK_FEATURES];
	bool search;
	ENSURE( nbMotionBank_GetFeatures( bank, 5, features, NB_BANK_FEATURES, &search ) );
	ENSURE( search );
	// A third, two thirds and a whole second ahead it is that far ahead, facing ahead
	for ( int a = 0; a < 3; ++a )
	{
		ENSURE_SMALL( features[4 * a + 0], 1.0e-6f );
		ENSURE_SMALL( features[4 * a + 1] - (float)( a + 1 ) / 3.0f, 1.0e-5f );
		ENSURE_SMALL( features[4 * a + 2], 1.0e-6f );
		ENSURE_SMALL( features[4 * a + 3] - 1.0f, 1.0e-6f );
	}
	// The left foot on its left, the right one on its right, both near the ground, neither moving but with the root
	ENSURE( features[12] > 0.05f && features[15] < -0.05f );
	ENSURE_SMALL( features[12] + features[15], 1.0e-5f );
	ENSURE( features[13] < 0.2f && features[16] < 0.2f );
	ENSURE_SMALL( features[20] - 1.0f, 1.0e-4f );
	ENSURE_SMALL( features[23] - 1.0f, 1.0e-4f );
	// The root goes ahead at 1 m/s
	ENSURE_SMALL( features[24], 1.0e-5f );
	ENSURE_SMALL( features[26] - 1.0f, 1.0e-4f );

	// Nearer the end it looks ahead to the last frame and is no frame to go on from
	ENSURE( nbMotionBank_GetFeatures( bank, 30, features, NB_BANK_FEATURES, &search ) );
	ENSURE( search == false );
	ENSURE_SMALL( features[9] - 9.0f / 30.0f, 1.0e-5f );

	// The turned stand: it faces its own ahead, and goes nowhere
	ENSURE( nbMotionBank_GetFeatures( bank, 42, features, NB_BANK_FEATURES, &search ) );
	ENSURE( search == false );
	ENSURE_SMALL( features[3] - 1.0f, 1.0e-5f );
	ENSURE_SMALL( features[1], 1.0e-6f );
	ENSURE_SMALL( features[26], 1.0e-6f );

	nbMotionBankInfo info = nbMotionBank_GetInfo( bank );
	for ( int i = 0; i < info.frameCount; ++i )
	{
		float a[NB_BANK_FEATURES], b[NB_BANK_FEATURES];
		ENSURE( nbMotionBank_GetFeatures( bank, i, a, NB_BANK_FEATURES, NULL ) );
		ENSURE( nbMotionBank_GetFeatures( again, i, b, NB_BANK_FEATURES, NULL ) );
		ENSURE( memcmp( a, b, sizeof( a ) ) == 0 );
	}

	nbDestroyMotionBank( bank );
	nbDestroyMotionBank( again );
	free( file.data );
	return 0;
}

int BankTest( void );

int BankTest( void )
{
	RUN_TEST( BankFileTest );
	RUN_TEST( BankFeatureTest );
	return 0;
}

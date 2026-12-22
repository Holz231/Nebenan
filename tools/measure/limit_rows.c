// limit_rows.c BANK OUT: every joint of every frame of a bank that lies past a limit, as nbCheckPoseJoint takes it, in
// rows
// of 8 float32: motion, frame, bone, limit past which it lies most, how far, how far past the twist and the swing,
// all in degrees, and the limit of the swing. The motions' names and frame counts go to stdout.
// limit_where.py reads them, as <Style>.rows and <Style>.names. Build in the repo, after build-sim:
//   gcc -O2 -DNDEBUG -std=c17 -I include -I extern/box3d/include tools/measure/limit_rows.c build-sim/src/libnebenan.a
//     build-sim/extern/box3d/src/libbox3d.a -lm -lpthread -o limit_rows
#include "nebenan/nebenan.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define BONES nb_humanoidBoneCount
#define DEGREE ( 180.0f / B3_PI )

int main( int argc, char** argv )
{
	if ( argc < 3 )
	{
		return 1;
	}
	nbBoneDef bones[BONES];
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, BONES );
	FILE* file = fopen( argv[1], "rb" );
	FILE* out = fopen( argv[2], "wb" );
	if ( file == NULL || out == NULL )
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
	for ( int m = 0; m < info.motionCount; ++m )
	{
		int start = nbMotionBank_GetMotionStart( bank, m );
		int count = nbMotionBank_GetMotionFrames( bank, m );
		printf( "%s %d\n", nbMotionBank_GetMotionName( bank, m ), count );
		for ( int k = 0; k < count; ++k )
		{
			b3Quat rotations[BONES];
			b3Transform root;
			nbMotionBank_GetFrame( bank, start + k, rotations, BONES, &root, NULL );
			for ( int i = 1; i < BONES; ++i )
			{
				nbJointCheck c = nbCheckPoseJoint( bones, i, rotations );
				float far = c.twist > c.swing ? c.twist : c.swing;
				if ( far <= 0.0f )
				{
					continue;
				}
				int limit = c.twist > c.swing ? (int)c.twistLimit : (int)c.swingLimit;
				float row[8] = { (float)m, (float)k, (float)i, (float)limit, far * DEGREE, c.twist * DEGREE,
								 c.swing * DEGREE, (float)c.swingLimit };
				fwrite( row, sizeof( float ), 8, out );
			}
		}
	}
	fclose( out );
	nbDestroyMotionBank( bank );
	free( bytes );
	return 0;
}

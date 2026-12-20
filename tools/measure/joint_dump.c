// joint_dump.c BANK: one line per frame and bone of a bank: motion, frame in it, height of the root, up axis of the
// pelvis, bone, swing x, swing y, twist (a hinge: its angle), how far past its limits and which limit, as
// nbCheckPoseJoint takes them, the swing in the frame of the joint about its limit center, and the direction of the bone
// in the frame of its parent. joint_past.py reads the lines. Build in the repo, after build-sim:
//   gcc -O2 -DNDEBUG -std=c17 -I include -I extern/box3d/include tools/measure/joint_dump.c build-sim/src/libnebenan.a
//     build-sim/extern/box3d/src/libbox3d.a -lm -lpthread -o joint_dump
#include "nebenan/nebenan.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

#define BONES nb_humanoidBoneCount
#define DEGREE ( 180.0f / B3_PI )

int main( int argc, char** argv )
{
	if ( argc < 2 )
	{
		return 1;
	}
	nbBoneDef bones[BONES];
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, BONES );
	FILE* file = fopen( argv[1], "rb" );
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
	printf( "motion\tframe\troot_y\tup_y\tbone\tsx\tsy\ttw\tpast\tlimit\tdx\tdy\tdz\n" );
	for ( int m = 0; m < info.motionCount; ++m )
	{
		const char* name = nbMotionBank_GetMotionName( bank, m );
		int start = nbMotionBank_GetMotionStart( bank, m );
		int count = nbMotionBank_GetMotionFrames( bank, m );
		for ( int k = 0; k < count; ++k )
		{
			b3Quat rotations[BONES];
			b3Transform root;
			nbMotionBank_GetFrame( bank, start + k, rotations, BONES, &root, NULL );
			b3Quat pelvis = b3MulQuat( root.q, rotations[0] );
			b3Vec3 up = b3RotateVector( pelvis, (b3Vec3){ 0.0f, 1.0f, 0.0f } );
			for ( int i = 1; i < BONES; ++i )
			{
				const nbBoneDef* def = bones + i;
				nbJointCheck check = nbCheckPoseJoint( bones, i, rotations );
				float far = check.twist > check.swing ? check.twist : check.swing;
				int limit = check.twist > check.swing ? (int)check.twistLimit : (int)check.swingLimit;
				b3Quat q = b3MulQuat( b3MulQuat( b3Conjugate( def->jointFrame ), rotations[i] ), def->jointFrame );
				q = b3NormalizeQuat( q );
				b3Quat c = def->limitCenter;
				if ( def->joint == nb_ballJoint && ( c.v.x != 0.0f || c.v.y != 0.0f || c.v.z != 0.0f ) )
				{
					q = b3NormalizeQuat( b3InvMulQuat( b3NormalizeQuat( c ), q ) );
				}
				q = q.s < 0.0f ? b3NegateQuat( q ) : q;
				float twist = b3GetTwistAngle( q ) * DEGREE;
				float sx = 0.0f, sy = 0.0f;
				float w = sqrtf( q.v.z * q.v.z + q.s * q.s );
				if ( def->joint == nb_ballJoint && w > 1.0e-6f )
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
				// the bone along its own y axis, in the frame of its parent
				b3Vec3 d = b3RotateVector( b3MulQuat( def->restTransform.q, rotations[i] ), (b3Vec3){ 0.0f, 1.0f, 0.0f } );
				printf( "%s\t%d\t%.3f\t%.3f\t%d\t%.2f\t%.2f\t%.2f\t%.2f\t%d\t%.4f\t%.4f\t%.4f\n", name, k, root.p.y, up.y, i,
						sx, sy, twist, far * DEGREE, limit, d.x, d.y, d.z );
			}
		}
	}
	nbDestroyMotionBank( bank );
	free( bytes );
	return 0;
}

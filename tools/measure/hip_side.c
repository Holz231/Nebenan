// hip_side.c: how far the left thigh of the figure goes to the side at each bend of the hip: the largest angle from the
// midplane of the pelvis at which nbCheckPoseJoint still finds the swing within the cone, for the thigh bent 0 to 140
// degrees forward in that plane. Built against the measuring copy of limits_wider.patch, NB_LIM_HIP_OUT gives the
// columns for a wider cone. Build in the repo, after build-sim:
//   gcc -O2 -DNDEBUG -std=c17 -I include -I extern/box3d/include tools/measure/hip_side.c build-sim/src/libnebenan.a
//     build-sim/extern/box3d/src/libbox3d.a -lm -lpthread -o hip_side
#include "nebenan/nebenan.h"

#include <math.h>
#include <stdio.h>

#define BONES nb_humanoidBoneCount
#define RAD ( B3_PI / 180.0f )

static b3Quat arc( b3Vec3 from, b3Vec3 to )
{
	b3Vec3 axis = b3Cross( from, to );
	float s = b3Length( axis ), c = b3Dot( from, to );
	if ( s < 1.0e-6f )
	{
		return b3Quat_identity;
	}
	float angle = atan2f( s, c );
	axis = b3MulSV( 1.0f / s, axis );
	float h = 0.5f * angle;
	return (b3Quat){ { axis.x * sinf( h ), axis.y * sinf( h ), axis.z * sinf( h ) }, cosf( h ) };
}

int main( void )
{
	nbBoneDef bones[BONES];
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, BONES );
	int thigh = 13;
	// the rest direction of the thigh in the frame of the pelvis
	b3Vec3 rest = b3RotateVector( bones[thigh].restTransform.q, (b3Vec3){ 0.0f, 1.0f, 0.0f } );
	printf( "thigh %s, rest direction %.3f %.3f %.3f, swing y %.1f..%.1f, x %.1f..%.1f\n", bones[thigh].name, rest.x, rest.y,
			rest.z, bones[thigh].lowerSwingY / RAD, bones[thigh].upperSwingY / RAD, bones[thigh].lowerSwingX / RAD,
			bones[thigh].upperSwingX / RAD );
	printf( "bend forward | farthest to the side, +x of the pelvis | -x\n" );
	for ( int f = 0; f <= 140; f += 10 )
	{
		float most[2] = { -1.0f, -1.0f };
		for ( int sign = 0; sign < 2; ++sign )
		{
			for ( float s = 0.0f; s <= 90.0f; s += 0.25f )
			{
				float sx = ( sign == 0 ? 1.0f : -1.0f ) * sinf( s * RAD );
				b3Vec3 d = { sx, -cosf( s * RAD ) * cosf( f * RAD ), cosf( s * RAD ) * sinf( f * RAD ) };
				b3Quat rotations[BONES];
				for ( int i = 0; i < BONES; ++i )
				{
					rotations[i] = b3Quat_identity;
				}
				// the rotation of the bone from rest, in its own frame: rest * r turns the y axis to d
				b3Quat world = arc( rest, d );
				rotations[thigh] = b3MulQuat( b3MulQuat( b3Conjugate( bones[thigh].restTransform.q ), world ),
											  bones[thigh].restTransform.q );
				nbJointCheck check = nbCheckPoseJoint( bones, thigh, rotations );
				if ( check.swing <= 0.0f )
				{
					most[sign] = s;
				}
				else if ( most[sign] >= 0.0f )
				{
					break;
				}
			}
		}
		printf( "%4d | %5.1f | %5.1f\n", f, most[0], most[1] );
	}
	return 0;
}

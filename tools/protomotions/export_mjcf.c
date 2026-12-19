// export_mjcf.c [height [mass]]: the humanoid of nbMakeHumanoidBones as a model of MuJoCo (MJCF) on the standard
// output, for a trainer that takes its body from such a file, as ProtoMotions does, see README.md here. Height in
// meters and mass in kilograms, 1.8 and 74 without them.
//
// Every bone is a body of the same name with spaces as underscores, its shape a geom of its mass, its joint at the
// origin of the body, which is the pivot of the joint in the library too. The root has a free joint and is as high that
// the lowest point of the rest pose, its legs straight, is on the ground: the stand height of the library is lower, a
// figure of the library stands with its knees a little bent. A hinge of the library is a hinge with its range. A ball
// joint is three hinges in a row about the x, the y and the z axis of the body, named after the bone with _x, _y and
// _z, as ProtoMotions has the joints of its human bodies and takes their three angles for one rotation. Each has the
// range the library has about that axis: the axes of the joint frames of the humanoid lie along those of its bones,
// so two of the three are its swing in two directions and one its twist. Between the directions the library limits the
// swing by a quarter of an ellipse, and the three ranges are a box about the axes, not around all the library lets a
// joint do: of the rotations within the limits of the library, sampled by a scratch tool on 16 December 2026, 12.2 %
// of the shoulder lie outside the box, by up to 94 degrees, 13.9 % of the wrist by up to 28, and 18.7 % of the hip, by
// up to 26 in its spread and 33 in its twist; of those in the box 58 to 79 % lie within the library. ProtoMotions takes
// the box only for the targets of the recovery at random and its widest bound for the scale of the output, which
// reaches every rotation of the library, and nothing clamps to it. Limits about a center, see nbBoneDef::limitCenter, lie
// about the swing of the center: of the hip from 20 degrees back to 140 forward, 72.5 out and 45 in, as far as the cone
// reaches about the thigh bent 70 degrees forward. Swing limits that follow the hinge of the parent, see
// nbBoneDef::lowerSwingYBent, have the range they reach at most: the ankle turns the toes 45 degrees out and 25 in, as
// far as with the knee bent 30 degrees and more, and Box3D in the simulator holds them for the knee as it stands. Every
// joint has a motor of the most torque its motors have in the library,
// nbFigureMotors::maxTorque times nbBoneDef::strength, as the gear of a motor with a control from -1 to 1, and the
// same as the range of the force of its actuators, actuatorfrcrange, which is where ProtoMotions reads it.
//
// The library has y up and z ahead, MuJoCo z up and, as ProtoMotions has its robots, x ahead: a point (x, y, z) of the
// library is (z, x, y) in the file, and every frame is turned the same way.
#include "nebenan/nebenan.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

// The most torque the motors of a figure have on a joint of strength 1, nbFigureMotors::maxTorque
static float s_maxTorque;

// A vector of the library in the axes of the file
static b3Vec3 Turn( b3Vec3 v )
{
	return ( b3Vec3 ){ v.z, v.x, v.y };
}

static void Name( const nbBoneDef* bone, char* name, int capacity )
{
	snprintf( name, capacity, "%s", bone->name );
	for ( char* c = name; *c != 0; ++c )
	{
		*c = *c == ' ' ? '_' : *c;
	}
}

static void Indent( int depth )
{
	for ( int i = 0; i < depth; ++i )
	{
		printf( "  " );
	}
}

static void Hinge( int depth, const char* name, const char* suffix, const nbBoneDef* bone, b3Vec3 axis, float lower, float upper )
{
	b3Vec3 a = Turn( b3RotateVector( bone->jointFrame, axis ) );
	Indent( depth );
	printf( "<joint name=\"%s%s\" type=\"hinge\" axis=\"%.6f %.6f %.6f\" range=\"%.6f %.6f\"", name, suffix, a.x, a.y, a.z, lower,
			upper );
	printf( " actuatorfrcrange=\"%.3f %.3f\"", -s_maxTorque * bone->strength, s_maxTorque * bone->strength );
	if ( bone->armature > 0.0f )
	{
		printf( " armature=\"%.6f\"", bone->armature );
	}
	printf( "/>\n" );
}

// How far the lowest point of the shapes of the rest pose lies under the root
static float Lowest( const nbBoneDef* bones, int count )
{
	b3Transform world[nb_humanoidBoneCount];
	float lowest = 0.0f;
	for ( int i = 0; i < count; ++i )
	{
		const nbBoneDef* bone = bones + i;
		world[i] = i == 0 ? b3Transform_identity : b3MulTransforms( world[bone->parent], bone->restTransform );
		if ( bone->shape == nb_capsuleBone )
		{
			float a = b3TransformPoint( world[i], bone->start ).y, b = b3TransformPoint( world[i], bone->end ).y;
			lowest = b3MinFloat( lowest, b3MinFloat( a, b ) - bone->radius );
			continue;
		}
		for ( int k = 0; k < 8; ++k )
		{
			b3Vec3 h = bone->halfExtents;
			b3Vec3 corner = { k & 1 ? h.x : -h.x, k & 2 ? h.y : -h.y, k & 4 ? h.z : -h.z };
			lowest = b3MinFloat( lowest, b3TransformPoint( world[i], b3Add( bone->center, corner ) ).y );
		}
	}
	return -lowest;
}

static void Body( const nbBoneDef* bones, int count, int index, int depth, float standHeight, float friction )
{
	const nbBoneDef* bone = bones + index;
	char name[64];
	Name( bone, name, sizeof( name ) );
	b3Vec3 p = index == 0 ? ( b3Vec3 ){ 0.0f, 0.0f, standHeight } : Turn( bone->restTransform.p );
	b3Quat rest = index == 0 ? b3Quat_identity : bone->restTransform.q;
	b3Vec3 v = Turn( rest.v );
	Indent( depth );
	printf( "<body name=\"%s\" pos=\"%.6f %.6f %.6f\" quat=\"%.7f %.7f %.7f %.7f\">\n", name, p.x, p.y, p.z, rest.s, v.x, v.y,
			v.z );
	if ( index == 0 )
	{
		Indent( depth + 1 );
		printf( "<freejoint name=\"root\"/>\n" );
	}
	else if ( bone->joint == nb_hingeJoint )
	{
		Hinge( depth + 1, name, "", bone, ( b3Vec3 ){ 0.0f, 0.0f, 1.0f }, bone->lowerAngle, bone->upperAngle );
	}
	else if ( bone->joint == nb_ballJoint )
	{
		bool cone =
			bone->lowerSwingX == 0.0f && bone->upperSwingX == 0.0f && bone->lowerSwingY == 0.0f && bone->upperSwingY == 0.0f;
		// the ranges about the axes of the joint frame: the swing about x and y, the twist about z, about the center of the
		// limits: its swing about x and y as the rotation vector has it, see nbBoneDef::limitCenter
		b3Quat c = bone->limitCenter;
		float sine = sqrtf( c.v.x * c.v.x + c.v.y * c.v.y + c.v.z * c.v.z );
		float sign = c.s < 0.0f ? -1.0f : 1.0f;
		float turn = sine > 0.0f ? 2.0f * atan2f( sine, sign * c.s ) / sine * sign : 0.0f;
		float centerX = turn * c.v.x;
		float centerY = turn * c.v.y;
		// The ranges hold the swing of the center only: a center with a twist, or one about a cone alone, would need
		// the twist range moved and the cone turned too, which no bone has yet
		if ( fabsf( c.v.z ) > 1.0e-6f || ( cone && sine > 0.0f ) )
		{
			fprintf( stderr, "%s: a center of the limits with a twist, or about a cone alone, is not written yet\n", name );
			exit( 1 );
		}
		// Swing limits about y that follow the hinge of the parent as far as they reach, see nbBoneDef::lowerSwingYBent
		bool bends = bone->lowerSwingYBent != 0.0f || bone->upperSwingYBent != 0.0f;
		float lowerY = bends ? fminf( bone->lowerSwingY, bone->lowerSwingYBent ) : bone->lowerSwingY;
		float upperY = bends ? fmaxf( bone->upperSwingY, bone->upperSwingYBent ) : bone->upperSwingY;
		const float lower[3] = { cone ? -bone->coneAngle : centerX + bone->lowerSwingX,
								 cone ? -bone->coneAngle : centerY + lowerY, bone->lowerAngle };
		const float upper[3] = { cone ? bone->coneAngle : centerX + bone->upperSwingX,
								 cone ? bone->coneAngle : centerY + upperY, bone->upperAngle };
		const b3Vec3 units[3] = { { 1.0f, 0.0f, 0.0f }, { 0.0f, 1.0f, 0.0f }, { 0.0f, 0.0f, 1.0f } };
		const char* suffixes[3] = { "_x", "_y", "_z" };
		for ( int k = 0; k < 3; ++k )
		{
			// the axis of the joint frame that lies along this axis of the body in the file, and which way
			int found = -1;
			float along = 0.0f;
			for ( int j = 0; j < 3; ++j )
			{
				float d = b3Dot( Turn( b3RotateVector( bone->jointFrame, units[j] ) ), units[k] );
				if ( d > 0.999f || d < -0.999f )
				{
					found = j;
					along = d;
				}
			}
			if ( found < 0 )
			{
				fprintf( stderr, "the joint frame of %s does not lie along the axes of its bone\n", name );
				exit( 1 );
			}
			Indent( depth + 1 );
			printf( "<joint name=\"%s%s\" type=\"hinge\" axis=\"%g %g %g\" range=\"%.6f %.6f\"", name, suffixes[k], units[k].x,
					units[k].y, units[k].z, along > 0.0f ? lower[found] : -upper[found],
					along > 0.0f ? upper[found] : -lower[found] );
			printf( " actuatorfrcrange=\"%.3f %.3f\"", -s_maxTorque * bone->strength, s_maxTorque * bone->strength );
			if ( bone->armature > 0.0f )
			{
				printf( " armature=\"%.6f\"", bone->armature );
			}
			printf( "/>\n" );
		}
	}
	Indent( depth + 1 );
	float grip = bone->friction > 0.0f ? bone->friction : friction;
	if ( bone->shape == nb_capsuleBone )
	{
		b3Vec3 a = Turn( bone->start ), b = Turn( bone->end );
		printf( "<geom name=\"%s\" type=\"capsule\" fromto=\"%.6f %.6f %.6f %.6f %.6f %.6f\" size=\"%.6f\" mass=\"%.6f\" "
				"friction=\"%.3f\"/>\n",
				name, a.x, a.y, a.z, b.x, b.y, b.z, bone->radius, bone->mass, grip );
	}
	else
	{
		// a box, the rounded one by its outer faces
		b3Vec3 c = Turn( bone->center ), h = Turn( bone->halfExtents );
		printf(
			"<geom name=\"%s\" type=\"box\" pos=\"%.6f %.6f %.6f\" size=\"%.6f %.6f %.6f\" mass=\"%.6f\" friction=\"%.3f\"/>\n",
			name, c.x, c.y, c.z, h.x, h.y, h.z, bone->mass, grip );
	}
	for ( int i = index + 1; i < count; ++i )
	{
		if ( bones[i].parent == index )
		{
			Body( bones, count, i, depth + 1, standHeight, friction );
		}
	}
	Indent( depth );
	printf( "</body>\n" );
}

int main( int argc, char** argv )
{
	float height = argc > 1 ? (float)atof( argv[1] ) : 1.8f;
	float mass = argc > 2 ? (float)atof( argv[2] ) : 74.0f;
	static nbBoneDef bones[nb_humanoidBoneCount];
	float standHeight = nbMakeHumanoidBones( height, mass, bones, nb_humanoidBoneCount );
	nbFigureMotors motors = nbDefaultFigureMotors();
	s_maxTorque = motors.maxTorque;
	nbRigDef rig = nbDefaultRigDef();
	float restHeight = Lowest( bones, nb_humanoidBoneCount );
	printf( "<!-- The humanoid of Nebenan, nbMakeHumanoidBones( %g, %g ), written by tools/protomotions/export_mjcf.c: x "
			"ahead, y left, z up, the root %g m over the ground, its legs straight; the stand height of the library is %g m. "
			"-->\n",
			height, mass, restHeight, standHeight );
	printf( "<mujoco model=\"nebenan_humanoid\">\n" );
	printf( "  <compiler angle=\"radian\" autolimits=\"true\"/>\n" );
	printf( "  <worldbody>\n" );
	Body( bones, nb_humanoidBoneCount, 0, 2, restHeight, rig.friction );
	printf( "  </worldbody>\n" );
	printf( "  <actuator>\n" );
	for ( int i = 1; i < nb_humanoidBoneCount; ++i )
	{
		char name[64];
		Name( bones + i, name, sizeof( name ) );
		float torque = motors.maxTorque * bones[i].strength;
		const char* suffixes[3] = { "_x", "_y", "_z" };
		int hinges = bones[i].joint == nb_ballJoint ? 3 : bones[i].joint == nb_hingeJoint ? 1 : 0;
		for ( int k = 0; k < hinges; ++k )
		{
			const char* suffix = hinges == 3 ? suffixes[k] : "";
			printf( "    <motor name=\"%s%s\" joint=\"%s%s\" gear=\"%.3f\" ctrlrange=\"-1 1\"/>\n", name, suffix, name, suffix,
					torque );
		}
	}
	printf( "  </actuator>\n" );
	printf( "</mujoco>\n" );
	return 0;
}

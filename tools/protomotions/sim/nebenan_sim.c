// nebenan_sim.c: humanoids of the library in Box3D as a simulator for a trainer that steps many of them at once, as
// ProtoMotions does, see README.md beside this file. Built as a shared library and called from Python,
// nebenan/env.py.
//
// Each figure is made by the library, nbCreateFigure with the bones of nbMakeHumanoidBones, so its bodies, shapes,
// masses, joints and their limits are those of the game. Then the library is left out: a standing figure of the library
// is moved along its animation, not simulated, and here its bones are dynamic bodies that only Box3D steps. The trainer
// drives them through the springs of the joints, which pull each joint toward a target, the motors of the library:
// set_springs gives every joint its stiffness, damping and most torque, set_targets the targets of a step.
//
// The figures live in a number of worlds, one for each thread of the caller: step_world steps one world and reads its
// figures, and different worlds may be stepped at the same time. Figures of one world pass through each other, they
// touch only the ground, which is flat or a mesh of triangles that every world has, and themselves: bones that are not
// joined collide, as in the library, see nbRigDef::selfCollision.
//
// Everything goes in and out as the trainer has it, in the axes of the model of export_mjcf.c: x ahead, y left, z up,
// where the library has y up and z ahead, and quaternions as x y z w. A joint has the coordinates of that model: a
// hinge its angle, a ball joint the three numbers of a rotation vector, its axis times its angle in radians, in the
// frame of its body at rest; and their speeds, the angular velocity of the body against its parent in that frame.
#define NBSIM_BUILD
#include "nebenan_sim.h"

#include "nebenan/nebenan.h"

#include <math.h>
#include <stdlib.h>
#include <string.h>

#define N nb_humanoidBoneCount

typedef struct Env
{
	nbFigureId figure;
	b3BodyId body[N];
	b3JointId joint[N];
	// the shapes of every bone and the friction the library gave each, see nbsim_set_friction
	b3ShapeId shapes[N][4];
	float friction[N][4];
	int shapeCount[N];
	// a force held on a point of a bone over every step until it is set again, see nbsim_force: the bone, -1 for none,
	// the force in the world and the point in the frame of the bone
	int forceBone;
	b3Vec3 force, forceAt;
} Env;

static struct
{
	int envCount, worldCount, dofCount;
	b3WorldId* physics;
	b3ShapeId* ground; // one ground shape per world, hull or mesh
	nbWorldId* worlds;
	Env* envs;
	// the ground as a mesh, shared by the worlds, NULL for flat ground
	b3MeshData* terrain;
	nbBoneDef bones[N];
	// where the coordinates of the joint of a bone begin and how many it has
	int dofStart[N], dofs[N];
	// the axis of a hinge in the frame of its bone, the frames of the joint in its two bodies, whether the bone is the
	// second of them
	b3Vec3 hinge[N];
	b3Quat frameA[N], frameB[N];
	bool boneIsB[N];
	// whether the angle of the hinge of Box3D grows with the coordinate of the joint, 1, or against it, -1
	float hingeSign[N];
	// the height of the root bone of a figure standing, nbFigureDef::standHeight
	float stand;
} s;

// A vector of the library in the axes of the model, and back
static b3Vec3 Turn( b3Vec3 v )
{
	return ( b3Vec3 ){ v.z, v.x, v.y };
}

static b3Vec3 Back( const float* m )
{
	return ( b3Vec3 ){ m[1], m[2], m[0] };
}

static void Put( float* out, b3Vec3 v )
{
	b3Vec3 m = Turn( v );
	out[0] = m.x;
	out[1] = m.y;
	out[2] = m.z;
}

// The rotation of a rotation vector, and the rotation vector of a rotation, its angle within half a turn
static b3Quat FromVector( b3Vec3 v )
{
	float angle = b3Length( v );
	if ( angle < 1.0e-9f )
	{
		return b3NormalizeQuat( ( b3Quat ){ b3MulSV( 0.5f, v ), 1.0f } );
	}
	float half = 0.5f * angle;
	return ( b3Quat ){ b3MulSV( sinf( half ) / angle, v ), cosf( half ) };
}

static b3Vec3 ToVector( b3Quat q )
{
	if ( q.s < 0.0f )
	{
		q = ( b3Quat ){ b3Neg( q.v ), -q.s };
	}
	float sine = b3Length( q.v );
	if ( sine < 1.0e-9f )
	{
		return b3MulSV( 2.0f, q.v );
	}
	return b3MulSV( 2.0f * atan2f( sine, q.s ) / sine, q.v );
}

// The rotation of the joint of a bone out of its coordinates, in the frame of the bone at rest
static b3Quat JointRotation( int bone, const float* dof )
{
	if ( s.dofs[bone] == 1 )
	{
		return FromVector( b3MulSV( dof[0], s.hinge[bone] ) );
	}
	return FromVector( Back( dof ) );
}

// What the spring of the joint of a bone pulls toward for its coordinates: the second frame of the joint against the
// first
static b3Quat JointTarget( int bone, const float* dof )
{
	// the bone against its parent, then across the joint
	b3Quat turned = b3MulQuat( s.bones[bone].restTransform.q, JointRotation( bone, dof ) );
	b3Quat across = s.boneIsB[bone] ? turned : b3Conjugate( turned );
	return b3NormalizeQuat( b3MulQuat( b3MulQuat( b3Conjugate( s.frameA[bone] ), across ), s.frameB[bone] ) );
}

static float HingeAngle( b3Quat target )
{
	return 2.0f * atan2f( target.v.z, target.s );
}

NBSIM_API int nbsim_bodies( void )
{
	return N;
}

NBSIM_API int nbsim_dofs( void )
{
	return s.dofCount;
}

// How many coordinates the joint of a bone has: 1 for a hinge, 3 for a ball joint, 0 for the root and a fixed joint
// The world and the figure the training runs in, as a file of a network says them, see nbCreateTracker: the pull of
// gravity down in meters per second squared, the height of the root bone of a figure standing and the mass of all its
// bones in kilograms. Zeros before nbsim_create.
NBSIM_API void nbsim_physics( float* out )
{
	out[0] = out[1] = out[2] = 0.0f;
	if ( s.envCount == 0 )
	{
		return;
	}
	out[0] = -b3World_GetGravity( s.physics[0] ).y;
	out[1] = s.stand;
	for ( int i = 0; i < N; ++i )
	{
		out[2] += s.bones[i].mass;
	}
}

NBSIM_API int nbsim_bone_dofs( int bone )
{
	return bone < 0 || bone >= N ? 0 : s.dofs[bone];
}

NBSIM_API void nbsim_destroy( void )
{
	for ( int w = 0; w < s.worldCount; ++w )
	{
		nbDestroyWorld( s.worlds[w] );
		b3DestroyWorld( s.physics[w] );
	}
	if ( s.terrain != NULL )
	{
		b3DestroyMesh( s.terrain );
	}
	free( s.physics );
	free( s.ground );
	free( s.worlds );
	free( s.envs );
	memset( &s, 0, sizeof( s ) );
}

// Makes the worlds and the figures, with the gravity of Box3D or without any. The ground is flat with its top at height
// 0, or a mesh of triangles when there are any: three numbers a vertex in the axes of the model and three vertices a
// triangle, counter-clockwise seen from above, as ProtoMotions has its terrain. With a friction above 0 the ground has
// that one, else the one Box3D gives a shape. Returns the number of coordinates of the joints of a figure, 0 if the
// worlds could not be made.
NBSIM_API int nbsim_create( int envCount, int worldCount, int gravity, float friction, const float* vertices, int vertexCount,
							const int* triangles, int triangleCount )
{
	if ( s.envCount > 0 )
	{
		nbsim_destroy();
	}
	if ( envCount < 1 || worldCount < 1 || worldCount > envCount )
	{
		return 0;
	}
	if ( triangleCount > 0 )
	{
		b3Vec3* points = malloc( (size_t)vertexCount * sizeof( b3Vec3 ) );
		for ( int i = 0; i < vertexCount; ++i )
		{
			points[i] = Back( vertices + 3 * (size_t)i );
		}
		// the turn of the axes keeps the sense of the triangles. Their shared edges are marked, so a foot that slides
		// over the ground does not catch on the edge between two triangles of one plane.
		b3MeshDef md = { 0 };
		md.vertices = points;
		md.indices = (int32_t*)triangles;
		md.vertexCount = vertexCount;
		md.triangleCount = triangleCount;
		md.identifyEdges = true;
		s.terrain = b3CreateMesh( &md, NULL, 0 );
		free( points );
		if ( s.terrain == NULL )
		{
			return 0;
		}
	}
	s.envCount = envCount;
	s.worldCount = worldCount;
	s.physics = calloc( (size_t)worldCount, sizeof( b3WorldId ) );
	s.ground = calloc( (size_t)worldCount, sizeof( b3ShapeId ) );
	s.worlds = calloc( (size_t)worldCount, sizeof( nbWorldId ) );
	s.envs = calloc( (size_t)envCount, sizeof( Env ) );
	float stand = nbMakeHumanoidBones( 1.8f, 74.0f, s.bones, N );
	s.stand = stand;
	s.dofCount = 0;
	for ( int i = 0; i < N; ++i )
	{
		s.dofStart[i] = s.dofCount;
		s.dofs[i] = i == 0 ? 0 : s.bones[i].joint == nb_hingeJoint ? 1 : s.bones[i].joint == nb_ballJoint ? 3 : 0;
		s.dofCount += s.dofs[i];
		s.hinge[i] = b3RotateVector( s.bones[i].jointFrame, ( b3Vec3 ){ 0.0f, 0.0f, 1.0f } );
	}
	for ( int w = 0; w < worldCount; ++w )
	{
		b3WorldDef wd = b3DefaultWorldDef();
		wd.enableSleep = false;
		if ( gravity == 0 )
		{
			wd.gravity = b3Vec3_zero;
		}
		s.physics[w] = b3CreateWorld( &wd );
		b3BodyDef bd = b3DefaultBodyDef();
		b3ShapeDef sd = b3DefaultShapeDef();
		if ( friction > 0.0f )
		{
			sd.baseMaterial.friction = friction;
		}
		if ( s.terrain != NULL )
		{
			s.ground[w] =
				b3CreateMeshShape( b3CreateBody( s.physics[w], &bd ), &sd, s.terrain, ( b3Vec3 ){ 1.0f, 1.0f, 1.0f } );
		}
		else
		{
			bd.position = b3ToPos( ( b3Vec3 ){ 0.0f, -1.0f, 0.0f } );
			b3BoxHull box = b3MakeBoxHull( 4000.0f, 1.0f, 4000.0f );
			s.ground[w] = b3CreateHullShape( b3CreateBody( s.physics[w], &bd ), &sd, &box.base );
		}
		nbWorldDef def = nbDefaultWorldDef();
		def.physicsWorld = s.physics[w];
		s.worlds[w] = nbCreateWorld( &def );
	}
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = s.bones;
	rig.boneCount = N;
	for ( int e = 0; e < envCount; ++e )
	{
		Env* env = s.envs + e;
		nbFigureDef fd = nbDefaultFigureDef();
		fd.rig = &rig;
		fd.standHeight = stand;
		env->figure = nbCreateFigure( s.worlds[e % worldCount], &fd );
		env->forceBone = -1;
		if ( nbFigure_IsValid( env->figure ) == false )
		{
			nbsim_destroy();
			return 0;
		}
		for ( int i = 0; i < N; ++i )
		{
			env->body[i] = nbFigure_GetBody( env->figure, i );
			b3Body_SetType( env->body[i], b3_dynamicBody );
			b3Body_EnableSleep( env->body[i], false );
			// a figure touches the ground and what lies on it, and itself as the library has it: its bones that are not
			// joined collide, nbRigDef::selfCollision, so the network learns with the body of the game. Its group, which
			// the library gave it, stays; figures of one world have groups of their own and pass through each other, as
			// their categories do not take each other.
			b3ShapeId shapes[8];
			int count = b3Body_GetShapes( env->body[i], shapes, 8 );
			for ( int k = 0; k < count; ++k )
			{
				b3Filter filter = b3Shape_GetFilter( shapes[k] );
				filter.categoryBits = 2;
				filter.maskBits = 1;
				b3Shape_SetFilter( shapes[k], filter, false );
			}
			env->shapeCount[i] = count < 4 ? count : 4;
			for ( int k = 0; k < env->shapeCount[i]; ++k )
			{
				env->shapes[i][k] = shapes[k];
				env->friction[i][k] = b3Shape_GetFriction( shapes[k] );
			}
			if ( i > 0 )
			{
				env->joint[i] = nbFigure_GetJoint( env->figure, i );
			}
		}
	}
	for ( int i = 1; i < N; ++i )
	{
		b3JointId joint = s.envs[0].joint[i];
		s.frameA[i] = b3Joint_GetLocalFrameA( joint ).q;
		s.frameB[i] = b3Joint_GetLocalFrameB( joint ).q;
		s.boneIsB[i] = B3_ID_EQUALS( b3Joint_GetBodyB( joint ), s.envs[0].body[i] );
		if ( s.dofs[i] == 1 )
		{
			float none = 0.0f, some = 0.25f;
			s.hingeSign[i] = HingeAngle( JointTarget( i, &some ) ) < HingeAngle( JointTarget( i, &none ) ) ? -1.0f : 1.0f;
		}
	}
	return s.dofCount;
}

// The cycles per second of the spring of the joint of a bone that make it as stiff as a stiffness in newton meters per
// radian, with an armature in kilogram square meters: the rule of the library, nbFigure_GetSpringHertz, in the pose the
// first figure has now, so that the network learns with the springs the library gives it.
NBSIM_API float nbsim_hertz( int bone, float stiffness, float armature )
{
	if ( bone < 1 || bone >= N )
	{
		return 0.0f;
	}
	return nbFigure_GetSpringHertz( s.envs[0].figure, bone, stiffness, armature );
}

// The spring of the joint of every bone, one value a bone, the first unused: its cycles per second, its damping ratio,
// the most torque it pulls with and the armature of the joint
NBSIM_API void nbsim_set_springs( const float* hertz, const float* ratio, const float* torque, const float* armature )
{
	for ( int e = 0; e < s.envCount; ++e )
	{
		for ( int i = 1; i < N; ++i )
		{
			b3JointId joint = s.envs[e].joint[i];
			if ( s.dofs[i] == 1 )
			{
				b3RevoluteJoint_EnableSpring( joint, true );
				b3RevoluteJoint_SetSpringHertz( joint, hertz[i] );
				b3RevoluteJoint_SetSpringDampingRatio( joint, ratio[i] );
				b3RevoluteJoint_SetMaxSpringTorque( joint, torque[i] );
				b3RevoluteJoint_SetArmature( joint, armature[i] );
			}
			else if ( s.dofs[i] == 3 )
			{
				b3SphericalJoint_EnableSpring( joint, true );
				b3SphericalJoint_SetSpringHertz( joint, hertz[i] );
				b3SphericalJoint_SetSpringDampingRatio( joint, ratio[i] );
				b3SphericalJoint_SetMaxSpringTorque( joint, torque[i] );
				b3SphericalJoint_SetArmature( joint, armature[i] );
			}
		}
	}
}

// The targets of the springs of every figure: for each the coordinates of its joints, as the trainer has them
NBSIM_API void nbsim_set_targets( const float* targets )
{
	for ( int e = 0; e < s.envCount; ++e )
	{
		const float* row = targets + (size_t)e * (size_t)s.dofCount;
		for ( int i = 1; i < N; ++i )
		{
			if ( s.dofs[i] == 0 )
			{
				continue;
			}
			b3Quat target = JointTarget( i, row + s.dofStart[i] );
			if ( s.dofs[i] == 1 )
			{
				b3RevoluteJoint_SetTargetAngle( s.envs[e].joint[i], HingeAngle( target ) );
			}
			else
			{
				b3SphericalJoint_SetTargetRotation( s.envs[e].joint[i], target );
			}
		}
	}
}

// The targets of the springs as corrections on a pose: for each figure the rotations of its bodies in the world, x y z w
// in the axes of the model, as a motion has them, and for each joint coordinates as set_targets takes them. The spring of
// a joint pulls to where the pose has the joint, its bone against the parent of its bone, turned on by the rotation of
// its coordinates in the frame of the bone; with coordinates of 0 the springs pull the figure into the pose. The library
// does the same for a network of version 2, see nbTrackApply.
NBSIM_API void nbsim_set_targets_on( const float* rotations, const float* corrections )
{
	for ( int e = 0; e < s.envCount; ++e )
	{
		const float* rot = rotations + (size_t)e * (size_t)N * 4;
		const float* row = corrections + (size_t)e * (size_t)s.dofCount;
		for ( int i = 1; i < N; ++i )
		{
			if ( s.dofs[i] == 0 )
			{
				continue;
			}
			int up = s.bones[i].parent;
			b3Quat parent = b3NormalizeQuat( ( b3Quat ){ Back( rot + 4 * up ), rot[4 * up + 3] } );
			b3Quat child = b3NormalizeQuat( ( b3Quat ){ Back( rot + 4 * i ), rot[4 * i + 3] } );
			// The pose has the rotation of each body with a sign of its own, and the angle of a hinge is counted from
			// that sign, a full turn off with the other one: the sign of the bone at rest, as set_targets has it
			b3Quat pose = b3InvMulQuat( parent, child );
			if ( b3DotQuat( pose, s.bones[i].restTransform.q ) < 0.0f )
			{
				pose = b3NegateQuat( pose );
			}
			b3Quat turned = b3MulQuat( pose, JointRotation( i, row + s.dofStart[i] ) );
			b3Quat across = s.boneIsB[i] ? turned : b3Conjugate( turned );
			b3Quat target = b3NormalizeQuat( b3MulQuat( b3MulQuat( b3Conjugate( s.frameA[i] ), across ), s.frameB[i] ) );
			if ( s.dofs[i] == 1 )
			{
				b3RevoluteJoint_SetTargetAngle( s.envs[e].joint[i], HingeAngle( target ) );
			}
			else
			{
				b3SphericalJoint_SetTargetRotation( s.envs[e].joint[i], target );
			}
		}
	}
}

// Puts figures where the trainer wants them: for each of count figures its place in envs, the place, rotation,
// velocity and angular velocity of its root in the world and the coordinates of its joints and their speeds. Every
// body gets the place and the velocity that follow from them.
NBSIM_API void nbsim_reset( int count, const int* envs, const float* rootPos, const float* rootRot, const float* rootVel,
							const float* rootSpin, const float* dofPos, const float* dofVel )
{
	for ( int n = 0; n < count; ++n )
	{
		const Env* env = s.envs + envs[n];
		const float* pos = dofPos + (size_t)n * (size_t)s.dofCount;
		const float* vel = dofVel + (size_t)n * (size_t)s.dofCount;
		b3Vec3 p[N], v[N], spin[N];
		b3Quat q[N];
		p[0] = Back( rootPos + 3 * n );
		q[0] = b3NormalizeQuat( ( b3Quat ){ Back( rootRot + 4 * n ), rootRot[4 * n + 3] } );
		v[0] = Back( rootVel + 3 * n );
		spin[0] = Back( rootSpin + 3 * n );
		for ( int i = 1; i < N; ++i )
		{
			int up = s.bones[i].parent;
			b3Quat frame = b3MulQuat( q[up], s.bones[i].restTransform.q );
			q[i] = b3NormalizeQuat( b3MulQuat( frame, JointRotation( i, pos + s.dofStart[i] ) ) );
			p[i] = b3Add( p[up], b3RotateVector( q[up], s.bones[i].restTransform.p ) );
			b3Vec3 turning = s.dofs[i] == 1 ? b3MulSV( vel[s.dofStart[i]], s.hinge[i] ) : Back( vel + s.dofStart[i] );
			spin[i] = b3Add( spin[up], b3RotateVector( frame, turning ) );
			v[i] = b3Add( v[up], b3Cross( spin[up], b3Sub( p[i], p[up] ) ) );
		}
		for ( int i = 0; i < N; ++i )
		{
			b3Body_SetTransform( env->body[i], b3ToPos( p[i] ), q[i] );
			// Box3D has the velocity of the center of mass
			b3Vec3 arm = b3SubPos( b3Body_GetWorldCenter( env->body[i] ), b3ToPos( p[i] ) );
			b3Body_SetLinearVelocity( env->body[i], b3Add( v[i], b3Cross( spin[i], arm ) ) );
			b3Body_SetAngularVelocity( env->body[i], spin[i] );
			// Drop the previous episode's solver state without disturbing other figures in the same world.
			b3Body_ResetContacts( env->body[i] );
			if ( i > 0 )
			{
				b3Joint_ResetDriveState( env->joint[i] );
			}
		}
		// A hit pressed in the last step of the episode before, see nbsim_hit, was meant for that one: ProtoMotions
		// presses hits after the step of the physics and resets the episodes that ended after that, so without this
		// the figure took it in the first step of the next episode.
		nbFigure_DropHits( env->figure );
	}
}

// The friction between the given figures and what they touch, as a factor on that the library gives them: Box3D takes
// the square root of the product of the frictions of two shapes, so every shape of a figure gets that of the library
// times the square of its factor. 1 gives the friction of the library back exactly.
NBSIM_API void nbsim_set_friction( int count, const int* envs, const float* factors )
{
	for ( int n = 0; n < count; ++n )
	{
		Env* env = s.envs + envs[n];
		float square = factors[n] * factors[n];
		for ( int i = 0; i < N; ++i )
		{
			for ( int k = 0; k < env->shapeCount[i]; ++k )
			{
				b3Shape_SetFriction( env->shapes[i][k], env->friction[i][k] * square );
			}
		}
	}
}

// The friction of every shape of a figure now, bone by bone, at most four a bone, zero where a bone has fewer
NBSIM_API void nbsim_get_friction( int env, float* out )
{
	for ( int i = 0; i < N; ++i )
	{
		for ( int k = 0; k < 4; ++k )
		{
			out[4 * i + k] = k < s.envs[env].shapeCount[i] ? b3Shape_GetFriction( s.envs[env].shapes[i][k] ) : 0.0f;
		}
	}
}

// Adds a velocity and an angular velocity about the root to whole figures, a push: for each of count figures its place
// in envs and the two vectors in the world
NBSIM_API void nbsim_push( int count, const int* envs, const float* velocity, const float* spin )
{
	for ( int n = 0; n < count; ++n )
	{
		const Env* env = s.envs + envs[n];
		b3Vec3 v = Back( velocity + 3 * n ), w = Back( spin + 3 * n );
		b3Pos root = b3Body_GetPosition( env->body[0] );
		for ( int i = 0; i < N; ++i )
		{
			b3Vec3 more = b3Add( v, b3Cross( w, b3SubPos( b3Body_GetWorldCenter( env->body[i] ), root ) ) );
			b3Body_SetLinearVelocity( env->body[i], b3Add( b3Body_GetLinearVelocity( env->body[i] ), more ) );
			b3Body_SetAngularVelocity( env->body[i], b3Add( b3Body_GetAngularVelocity( env->body[i] ), w ) );
		}
	}
}

// Where a hit along the direction lands on a bone: a ray along it, across it by spot times the reach of the bone from
// its center of mass, meets the surface of the bone first there. Where it passes the bone it comes in nearer the line
// through the center of mass, at half the offset and so on; that line always meets it.
static b3Pos HitPoint( b3BodyId body, b3Vec3 direction, const float* spot )
{
	b3Pos center = b3Body_GetWorldCenter( body );
	b3AABB box = b3Body_ComputeAABB( body );
	float reach = 0.5f * b3Length( b3Sub( box.upperBound, box.lowerBound ) );
	b3Vec3 side = b3Normalize( b3Cross( direction, fabsf( direction.y ) < 0.9f ? b3Vec3_axisY : b3Vec3_axisX ) );
	b3Vec3 other = b3Cross( direction, side );
	b3ShapeId shapes[8];
	int shapeCount = b3Body_GetShapes( body, shapes, 8 );
	b3Vec3 translation = b3MulSV( 4.0f * reach, direction );
	float share = 1.0f;
	for ( int tries = 0; tries < 12; ++tries, share *= 0.5f )
	{
		b3Vec3 across = spot == NULL ? b3Vec3_zero
									 : b3MulAdd( b3MulSV( share * reach * spot[0], side ), share * reach * spot[1], other );
		b3Pos origin = b3OffsetPos( center, b3MulAdd( across, -2.0f * reach, direction ) );
		float nearest = 2.0f;
		b3Pos point = center;
		for ( int k = 0; k < shapeCount; ++k )
		{
			b3WorldCastOutput output = b3Shape_RayCast( shapes[k], origin, translation );
			if ( output.hit && output.fraction < nearest )
			{
				nearest = output.fraction;
				point = output.point;
			}
		}
		if ( nearest <= 1.0f )
		{
			return point;
		}
	}
	return b3OffsetPos( center, b3MulSV( -0.1f, direction ) );
}

// A hit on one bone of each of count figures, as a game hits a figure a network drives, see nbFigure_PressHit: for each
// its place in envs, the bone in the order of the library and the impulse in newton seconds in the world. It comes in
// along the impulse as a shot or a blow does, across it by spots, two numbers in the disc of radius 1 for each hit
// (NULL for none), times the reach of the bone from its center of mass, see HitPoint, and lands where it meets the
// surface of the bone: a hit off the line through the center of mass turns the bone, one at the wrist the forearm, as
// a game hits. It acts there as a force over the next step of nbsim_step_world, which lays it on as nbWorld_Step does.
// points, where not NULL, takes where each landed, in the world in the axes of the model. Until 14 December 2026 every
// hit came in 10 cm before the center of mass, against the impulse: on the line of the impulse through the center, so
// with no lever, and the training never saw a hit turn a bone as a game turns it.
NBSIM_API void nbsim_hit( int count, const int* envs, const int* bones, const float* impulses, const float* spots,
						  float* points )
{
	for ( int n = 0; n < count; ++n )
	{
		const Env* env = s.envs + envs[n];
		int bone = bones[n];
		b3Vec3 impulse = Back( impulses + 3 * n );
		float length = b3Length( impulse );
		if ( bone < 0 || bone >= N || length <= 0.0f )
		{
			continue;
		}
		b3Pos point = HitPoint( env->body[bone], b3MulSV( 1.0f / length, impulse ), spots == NULL ? NULL : spots + 2 * n );
		nbFigure_PressHit( env->figure, bone, impulse, point );
		if ( points != NULL )
		{
			Put( points + 3 * n, b3ToVec3( point ) );
		}
	}
}

// The arms of a series of poses of the humanoid turned out of its body, see nbHumanoidArmsOut, for the motions of
// export_motion.py and the banks of export_bank.py: poseCount poses of the rotations of the 19 bones against their rest
// pose, x y z w, the root's first and unused, in the axes of the library, changed in place. Needs no figure and no
// create. Writes the arms turned, the most and the sum of their turns in radians and the arms still in a bone to result.
NBSIM_API void nbsim_arms_out( float* rotations, int poseCount, float tolerance, float* result )
{
	result[0] = result[1] = result[2] = result[3] = 0.0f;
	if ( poseCount <= 0 )
	{
		return;
	}
	nbBoneDef bones[N];
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, N );
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = N;
	b3Quat* poses = malloc( sizeof( b3Quat ) * N * (size_t)poseCount );
	if ( poses == NULL )
	{
		result[3] = -1.0f;
		return;
	}
	for ( int k = 0; k < N * poseCount; ++k )
	{
		const float* r = rotations + 4 * k;
		poses[k] = (b3Quat){ { r[0], r[1], r[2] }, r[3] };
	}
	nbArmsOutResult turned = nbHumanoidArmsOut( &rig, poses, poseCount, tolerance );
	for ( int k = 0; k < N * poseCount; ++k )
	{
		float* r = rotations + 4 * k;
		r[0] = poses[k].v.x;
		r[1] = poses[k].v.y;
		r[2] = poses[k].v.z;
		r[3] = poses[k].s;
	}
	free( poses );
	result[0] = (float)turned.armsTurned;
	result[1] = turned.mostTurn;
	result[2] = turned.sumTurn;
	result[3] = (float)turned.armsStillIn;
}

// The legs of a series of poses of the humanoid turned apart, see nbHumanoidLegsOut, for the motions of
// export_motion.py and the banks of export_bank.py: poseCount poses of the rotations of the 19 bones against their rest
// pose, x y z w, the root's first, its rotation in the world, which gives the axes of the stances, in the axes of the
// library, changed in place but for the root's, and of every pose whether
// the left and the right foot stand, nonzero where they do. Needs no figure and no create. Writes the legs turned, the
// most and the sum of their turns in radians, the poses whose legs still lie in each other and the turns a hip held to
// result.
NBSIM_API void nbsim_legs_out( float* rotations, const unsigned char* feet, int poseCount, float tolerance, float* result )
{
	result[0] = result[1] = result[2] = result[3] = result[4] = 0.0f;
	if ( poseCount <= 0 )
	{
		return;
	}
	nbBoneDef bones[N];
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, N );
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = N;
	b3Quat* poses = malloc( sizeof( b3Quat ) * N * (size_t)poseCount );
	bool* stands = malloc( sizeof( bool ) * 2 * (size_t)poseCount );
	if ( poses == NULL || stands == NULL )
	{
		free( poses );
		free( stands );
		result[3] = -1.0f;
		return;
	}
	for ( int k = 0; k < N * poseCount; ++k )
	{
		const float* r = rotations + 4 * k;
		poses[k] = (b3Quat){ { r[0], r[1], r[2] }, r[3] };
	}
	for ( int k = 0; k < 2 * poseCount; ++k )
	{
		stands[k] = feet[k] != 0;
	}
	nbLegsOutResult turned = nbHumanoidLegsOut( &rig, poses, stands, poseCount, tolerance );
	for ( int k = 0; k < N * poseCount; ++k )
	{
		float* r = rotations + 4 * k;
		r[0] = poses[k].v.x;
		r[1] = poses[k].v.y;
		r[2] = poses[k].v.z;
		r[3] = poses[k].s;
	}
	free( stands );
	free( poses );
	result[0] = (float)turned.legsTurned;
	result[1] = turned.mostTurn;
	result[2] = turned.sumTurn;
	result[3] = (float)turned.legsStillIn;
	result[4] = (float)turned.legsHeld;
}

// The thighs of a series of poses of the humanoid that twist past their limits turned back, the foot taking the rest,
// see nbHumanoidLegsUntwist, for the motions of export_motion.py and the banks of export_bank.py: poseCount poses of
// the rotations of the 19 bones against their rest pose, x y z w, the root's first and unused, in the axes of the
// library, changed in place. Needs no figure and no create. Writes the legs turned, the most and the sum of their turns
// in radians and the legs whose thigh still twists past its limits to result, -1 as the last where it found no memory.
NBSIM_API void nbsim_legs_untwist( float* rotations, int poseCount, float* result )
{
	result[0] = result[1] = result[2] = result[3] = 0.0f;
	if ( poseCount <= 0 )
	{
		return;
	}
	nbBoneDef bones[N];
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, N );
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = N;
	b3Quat* poses = malloc( sizeof( b3Quat ) * N * (size_t)poseCount );
	if ( poses == NULL )
	{
		result[3] = -1.0f;
		return;
	}
	for ( int k = 0; k < N * poseCount; ++k )
	{
		const float* r = rotations + 4 * k;
		poses[k] = (b3Quat){ { r[0], r[1], r[2] }, r[3] };
	}
	nbLegsUntwistResult turned = nbHumanoidLegsUntwist( &rig, poses, poseCount );
	for ( int k = 0; k < N * poseCount; ++k )
	{
		float* r = rotations + 4 * k;
		r[0] = poses[k].v.x;
		r[1] = poses[k].v.y;
		r[2] = poses[k].v.z;
		r[3] = poses[k].s;
	}
	free( poses );
	result[0] = (float)turned.legsTurned;
	result[1] = turned.mostTurn;
	result[2] = turned.sumTurn;
	result[3] = (float)turned.legsHeld;
}

// The feet of a series of poses of the humanoid that lie past the limits of their ankles turned back to them, see
// nbHumanoidFeetWithin, for the motions of export_motion.py: poseCount poses of the rotations of the 19 bones against
// their rest pose, x y z w, the root's first and unused, in the axes of the library, changed in place. Needs no figure
// and no create. Writes the feet turned and the most and the sum of their turns in radians to result, and -1 as its
// fourth number where it found no memory, 0 otherwise.
NBSIM_API void nbsim_feet_within( float* rotations, int poseCount, float* result )
{
	result[0] = result[1] = result[2] = result[3] = 0.0f;
	if ( poseCount <= 0 )
	{
		return;
	}
	nbBoneDef bones[N];
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, N );
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = N;
	b3Quat* poses = malloc( sizeof( b3Quat ) * N * (size_t)poseCount );
	if ( poses == NULL )
	{
		result[3] = -1.0f;
		return;
	}
	for ( int k = 0; k < N * poseCount; ++k )
	{
		const float* r = rotations + 4 * k;
		poses[k] = (b3Quat){ { r[0], r[1], r[2] }, r[3] };
	}
	nbFeetWithinResult turned = nbHumanoidFeetWithin( &rig, poses, poseCount );
	for ( int k = 0; k < N * poseCount; ++k )
	{
		float* r = rotations + 4 * k;
		r[0] = poses[k].v.x;
		r[1] = poses[k].v.y;
		r[2] = poses[k].v.z;
		r[3] = poses[k].s;
	}
	free( poses );
	result[0] = (float)turned.feetTurned;
	result[1] = turned.mostTurn;
	result[2] = turned.sumTurn;
}

// The elbows of a series of poses of the humanoid that lie past a limit turned back to it, the upper arm turned
// so that the wrist stays on its line from the shoulder, see nbHumanoidElbowsWithin, for the motions of
// export_motion.py and the banks of export_bank.py: poseCount poses of the rotations of the 19 bones against their rest
// pose, x y z w, the root's first and unused, in the axes of the library, changed in place. Needs no figure and no
// create. Writes the elbows turned, the most and the sum of their turns in radians and the arms whose shoulder held the
// upper arm to result, -1 as the last where it found no memory.
NBSIM_API void nbsim_elbows_within( float* rotations, int poseCount, float* result )
{
	result[0] = result[1] = result[2] = result[3] = 0.0f;
	if ( poseCount <= 0 )
	{
		return;
	}
	nbBoneDef bones[N];
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, N );
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = N;
	b3Quat* poses = malloc( sizeof( b3Quat ) * N * (size_t)poseCount );
	if ( poses == NULL )
	{
		result[3] = -1.0f;
		return;
	}
	for ( int k = 0; k < N * poseCount; ++k )
	{
		const float* r = rotations + 4 * k;
		poses[k] = (b3Quat){ { r[0], r[1], r[2] }, r[3] };
	}
	nbElbowsWithinResult turned = nbHumanoidElbowsWithin( &rig, poses, poseCount );
	for ( int k = 0; k < N * poseCount; ++k )
	{
		float* r = rotations + 4 * k;
		r[0] = poses[k].v.x;
		r[1] = poses[k].v.y;
		r[2] = poses[k].v.z;
		r[3] = poses[k].s;
	}
	free( poses );
	result[0] = (float)turned.elbowsTurned;
	result[1] = turned.mostTurn;
	result[2] = turned.sumTurn;
	result[3] = (float)turned.armsHeld;
}

// What a series of poses of the humanoid lies past the limits of its hips, its trunk, its neck and its wrists taken
// from them, for the motions of export_motion.py and the banks of export_bank.py: the pelvis tilted where a thigh
// stretches back too far, nbHumanoidHipsWithin, then what a bone of trunk, neck and head lies past its limits handed to
// the bones next to it, nbHumanoidTrunkWithin, then the hands turned back, nbHumanoidHandsWithin. PoseCount poses of
// the rotations of the 19 bones against their rest pose, x y z w, the root's first and unused, and of the root in the
// world, its place x y z and its rotation x y z w, in the axes of the library, all changed in place. parts tells which:
// 1 the hips, 2 the trunk, 4 the hands, summed. Needs no figure and no create. Writes 11 numbers to result: the poses
// tilted, the most and the sum of their tilts in radians and the poses held back; the chains shared along,
// the most and the sum of their turns and the chains still past; the hands turned, the most and the sum of their turns;
// and -1 as the first where it found no memory.
NBSIM_API void nbsim_joints_within( float* rotations, float* roots, int poseCount, int parts, float* result )
{
	for ( int i = 0; i < 11; ++i )
	{
		result[i] = 0.0f;
	}
	if ( poseCount <= 0 )
	{
		return;
	}
	nbBoneDef bones[N];
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, N );
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = N;
	b3Quat* poses = malloc( sizeof( b3Quat ) * N * (size_t)poseCount );
	b3Transform* frames = malloc( sizeof( b3Transform ) * (size_t)poseCount );
	if ( poses == NULL || frames == NULL )
	{
		free( poses );
		free( frames );
		result[0] = -1.0f;
		return;
	}
	for ( int k = 0; k < N * poseCount; ++k )
	{
		const float* r = rotations + 4 * k;
		poses[k] = (b3Quat){ { r[0], r[1], r[2] }, r[3] };
	}
	for ( int k = 0; k < poseCount; ++k )
	{
		const float* r = roots + 7 * k;
		frames[k] = (b3Transform){ { r[0], r[1], r[2] }, { { r[3], r[4], r[5] }, r[6] } };
	}
	if ( ( parts & 1 ) != 0 )
	{
		nbHipsWithinResult hips = nbHumanoidHipsWithin( &rig, poses, frames, poseCount );
		result[0] = (float)hips.posesTilted;
		result[1] = hips.mostTilt;
		result[2] = hips.sumTilt;
		result[3] = (float)hips.posesHeld;
	}
	if ( ( parts & 2 ) != 0 )
	{
		nbTrunkWithinResult trunk = nbHumanoidTrunkWithin( &rig, poses, poseCount );
		result[4] = (float)trunk.chainsShared;
		result[5] = trunk.mostTurn;
		result[6] = trunk.sumTurn;
		result[7] = (float)trunk.chainsPast;
	}
	if ( ( parts & 4 ) != 0 )
	{
		nbHandsWithinResult hands = nbHumanoidHandsWithin( &rig, poses, poseCount );
		result[8] = (float)hands.handsTurned;
		result[9] = hands.mostTurn;
		result[10] = hands.sumTurn;
	}
	for ( int k = 0; k < N * poseCount; ++k )
	{
		float* r = rotations + 4 * k;
		r[0] = poses[k].v.x;
		r[1] = poses[k].v.y;
		r[2] = poses[k].v.z;
		r[3] = poses[k].s;
	}
	for ( int k = 0; k < poseCount; ++k )
	{
		float* r = roots + 7 * k;
		r[0] = frames[k].p.x;
		r[1] = frames[k].p.y;
		r[2] = frames[k].p.z;
		r[3] = frames[k].q.v.x;
		r[4] = frames[k].q.v.y;
		r[5] = frames[k].q.v.z;
		r[6] = frames[k].q.s;
	}
	free( poses );
	free( frames );
}

// How far every joint of a series of poses of the humanoid lies past its limits, see nbCheckPoseJoint, for the motions of
// export_motion.py, which turns a hand up as far as its wrist lets it, see hands_flat there: poseCount poses of the
// rotations of the 19 bones against their rest pose, x y z w, the root's first and unused, in the axes of the library.
// Needs no figure and no create. Writes per pose and bone the swing and the twist past their limits in radians, two
// numbers a bone, negative within them, and zero for the root.
NBSIM_API void nbsim_joints_past( const float* rotations, int poseCount, float* past )
{
	nbBoneDef bones[N];
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, N );
	for ( int k = 0; k < poseCount; ++k )
	{
		b3Quat pose[N];
		for ( int i = 0; i < N; ++i )
		{
			const float* r = rotations + 4 * ( N * k + i );
			pose[i] = (b3Quat){ { r[0], r[1], r[2] }, r[3] };
		}
		float* out = past + 2 * N * k;
		out[0] = out[1] = 0.0f;
		for ( int i = 1; i < N; ++i )
		{
			nbJointCheck check = nbCheckPoseJoint( bones, i, pose );
			out[2 * i] = check.swing;
			out[2 * i + 1] = check.twist;
		}
	}
}

// The mass of every bone of a figure in kilograms, in the order of the library
NBSIM_API void nbsim_masses( float* masses )
{
	for ( int i = 0; i < N; ++i )
	{
		masses[i] = b3Body_GetMass( s.envs[0].body[i] );
	}
}

// The center of mass of a figure and its angular momentum about it in newton meter seconds, for tests: out[0..2] and
// out[3..5], in the world and in the axes of the model; over its bones their mass times the lever of their centers of
// mass times their velocity and their inertia times their angular velocity, as tools/measure/hit_lever.c has it.
NBSIM_API void nbsim_spin( int env, float* out )
{
	float mass = 0.0f;
	b3Vec3 sum = b3Vec3_zero;
	for ( int i = 0; i < N; ++i )
	{
		float m = b3Body_GetMass( s.envs[env].body[i] );
		mass += m;
		sum = b3MulAdd( sum, m, b3ToVec3( b3Body_GetWorldCenter( s.envs[env].body[i] ) ) );
	}
	b3Vec3 center = b3MulSV( 1.0f / mass, sum );
	b3Vec3 angular = b3Vec3_zero;
	for ( int i = 0; i < N; ++i )
	{
		b3BodyId body = s.envs[env].body[i];
		float m = b3Body_GetMass( body );
		b3Vec3 w = b3Body_GetAngularVelocity( body );
		b3Quat q = b3Body_GetRotation( body );
		b3Matrix3 inertia = b3Body_GetLocalRotationalInertia( body );
		b3Vec3 spin = b3RotateVector( q, b3MulMV( inertia, b3InvRotateVector( q, w ) ) );
		b3Vec3 lever = b3Sub( b3ToVec3( b3Body_GetWorldCenter( body ) ), center );
		angular = b3Add( angular, b3Add( b3MulSV( m, b3Cross( lever, b3Body_GetLinearVelocity( body ) ) ), spin ) );
	}
	Put( out, center );
	Put( out + 3, angular );
}

// The momentum of a figure in newton seconds, for tests: over its bones their mass times the velocity of their centers of
// mass, in the world and in the axes of the model. The velocities nbsim_read_world gives are those of the places of the
// bones, which differ from those of their centers where a bone turns.
NBSIM_API void nbsim_momentum( int env, float* out )
{
	b3Vec3 sum = b3Vec3_zero;
	for ( int i = 0; i < N; ++i )
	{
		sum = b3MulAdd( sum, b3Body_GetMass( s.envs[env].body[i] ), b3Body_GetLinearVelocity( s.envs[env].body[i] ) );
	}
	b3Vec3 model = Turn( sum );
	out[0] = model.x;
	out[1] = model.y;
	out[2] = model.z;
}

// Reads a figure into the rows of the arrays that are its own: of every body its place, rotation, velocity and angular
// velocity in the world, and the coordinates of the joints and their speeds. With seconds above 0, the length of the
// last step, also the force the ground pushes every body with, averaged over that step, and the torque the spring of
// every joint pulled with, along its coordinates; with 0 these two arrays stay as they are.
static void ReadFigure( int e, float seconds, float* bodyPos, float* bodyRot, float* bodyVel, float* bodySpin,
						float* bodyForce, float* dofPos, float* dofVel, float* dofForce )
{
	const Env* env = s.envs + e;
	b3Vec3 p[N], spin[N];
	b3Quat q[N];
	for ( int i = 0; i < N; ++i )
	{
		size_t row = (size_t)e * N + (size_t)i;
		b3Pos place = b3Body_GetPosition( env->body[i] );
		p[i] = b3SubPos( place, b3ToPos( b3Vec3_zero ) );
		q[i] = b3Body_GetRotation( env->body[i] );
		spin[i] = b3Body_GetAngularVelocity( env->body[i] );
		b3Vec3 arm = b3SubPos( b3Body_GetWorldCenter( env->body[i] ), place );
		b3Vec3 v = b3Sub( b3Body_GetLinearVelocity( env->body[i] ), b3Cross( spin[i], arm ) );
		Put( bodyPos + 3 * row, p[i] );
		Put( bodyRot + 4 * row, q[i].v );
		bodyRot[4 * row + 3] = q[i].s;
		Put( bodyVel + 3 * row, v );
		Put( bodySpin + 3 * row, spin[i] );
		if ( seconds > 0.0f )
		{
			b3Vec3 force = b3Vec3_zero;
			b3ContactData contacts[8];
			int count = b3Body_GetContactData( env->body[i], contacts, 8 );
			for ( int c = 0; c < count; ++c )
			{
				// Only report the ground pushing on this body. Bones of the same figure can touch too.
				// The normal points from A to B, so the impulse on the body is positive when A is the ground.
				b3ShapeId ground = s.ground[e % s.worldCount];
				bool groundIsA = B3_ID_EQUALS( contacts[c].shapeIdA, ground );
				if ( groundIsA == false && B3_ID_EQUALS( contacts[c].shapeIdB, ground ) == false )
				{
					continue;
				}
				for ( int m = 0; m < contacts[c].manifoldCount; ++m )
				{
					const b3Manifold* manifold = contacts[c].manifolds + m;
					float impulse = 0.0f;
					for ( int k = 0; k < manifold->pointCount; ++k )
					{
						impulse += manifold->points[k].totalNormalImpulse;
					}
					force = b3Add( force, b3MulSV( ( groundIsA ? impulse : -impulse ) / seconds, manifold->normal ) );
				}
			}
			Put( bodyForce + 3 * row, force );
		}
	}
	float* pos = dofPos + (size_t)e * (size_t)s.dofCount;
	float* vel = dofVel + (size_t)e * (size_t)s.dofCount;
	float* pull = seconds > 0.0f ? dofForce + (size_t)e * (size_t)s.dofCount : NULL;
	for ( int i = 1; i < N; ++i )
	{
		int up = s.bones[i].parent;
		b3Quat frame = b3MulQuat( q[up], s.bones[i].restTransform.q );
		b3Vec3 turned = ToVector( b3MulQuat( b3Conjugate( frame ), q[i] ) );
		b3Vec3 turning = b3RotateVector( b3Conjugate( frame ), b3Sub( spin[i], spin[up] ) );
		if ( s.dofs[i] == 1 )
		{
			pos[s.dofStart[i]] = b3Dot( turned, s.hinge[i] );
			vel[s.dofStart[i]] = b3Dot( turning, s.hinge[i] );
			if ( seconds > 0.0f )
			{
				pull[s.dofStart[i]] = s.hingeSign[i] * b3RevoluteJoint_GetSpringTorque( env->joint[i] );
			}
		}
		else if ( s.dofs[i] == 3 )
		{
			Put( pos + s.dofStart[i], turned );
			Put( vel + s.dofStart[i], turning );
			if ( seconds > 0.0f )
			{
				// Box3D has the torque on the second body of the joint, in the world
				b3Vec3 torque = b3SphericalJoint_GetSpringTorque( env->joint[i] );
				torque = b3RotateVector( b3Conjugate( frame ), s.boneIsB[i] ? torque : b3Neg( torque ) );
				Put( pull + s.dofStart[i], torque );
			}
		}
	}
}

// Reads the figures of a world, see ReadFigure. Different worlds may be read at the same time.
NBSIM_API void nbsim_read_world( int world, float seconds, float* bodyPos, float* bodyRot, float* bodyVel, float* bodySpin,
								 float* bodyForce, float* dofPos, float* dofVel, float* dofForce )
{
	for ( int e = world; e < s.envCount; e += s.worldCount )
	{
		ReadFigure( e, seconds, bodyPos, bodyRot, bodyVel, bodySpin, bodyForce, dofPos, dofVel, dofForce );
	}
}

// Reads the given figures alone, after a reset or a push of them, but for the forces of a step: the others stand where
// they stood when they were read last.
NBSIM_API void nbsim_read_envs( int count, const int* envs, float* bodyPos, float* bodyRot, float* bodyVel,
								float* bodySpin, float* dofPos, float* dofVel )
{
	for ( int n = 0; n < count; ++n )
	{
		ReadFigure( envs[n], 0.0f, bodyPos, bodyRot, bodyVel, bodySpin, NULL, dofPos, dofVel, NULL );
	}
}

// The most worlds there can be at once. A library before 30 December 2026 does not have this and takes 16.
NBSIM_API int nbsim_most_worlds( void )
{
	return B3_MAX_WORLDS;
}

// The substeps a game takes for a step at that many steps a second, see nbGetSubStepCount
NBSIM_API int nbsim_substeps( float stepRate )
{
	return nbGetSubStepCount( stepRate );
}

// Steps a world by the seconds given, in substeps, as often as asked. Different worlds may be stepped at once.
NBSIM_API void nbsim_step_world( int world, float seconds, int substeps, int times )
{
	for ( int k = 0; k < times; ++k )
	{
		// Box3D lets go of a force after every step: the forces of nbsim_force are laid on again before each, and the hits
		// of nbsim_hit before the first, as nbWorld_Step lays them on. nbFigure_LayHits also sets the limits of the ankles
		// for the knees as they stand, see nbBoneDef::lowerSwingYBent, as nbWorld_Step does.
		for ( int e = world; e < s.envCount; e += s.worldCount )
		{
			const Env* env = s.envs + e;
			nbFigure_LayHits( env->figure, seconds );
			if ( env->forceBone >= 0 )
			{
				b3BodyId body = env->body[env->forceBone];
				b3Body_ApplyForce( body, env->force, b3Body_GetWorldPoint( body, env->forceAt ), true );
			}
		}
		b3World_Step( s.physics[world], seconds, substeps );
	}
}

// Forces held on the figures from now on, over every step of nbsim_step_world until the next call, for a push as a
// recording has it (E16 in the roadmap): every figure not among the count given has none any more. For each its place in
// envs, the bone in the order of the library, the force in newtons in the world and the point it acts on in the frame of
// the bone, both in the axes of the model. A bone below 0 or a force of length 0 is none. Call it between steps, not
// while a world steps.
NBSIM_API void nbsim_force( int count, const int* envs, const int* bones, const float* forces, const float* points )
{
	for ( int e = 0; e < s.envCount; ++e )
	{
		s.envs[e].forceBone = -1;
	}
	for ( int n = 0; n < count; ++n )
	{
		Env* env = s.envs + envs[n];
		b3Vec3 force = Back( forces + 3 * n );
		if ( bones[n] < 0 || bones[n] >= N || b3Length( force ) <= 0.0f )
		{
			continue;
		}
		env->forceBone = bones[n];
		env->force = force;
		env->forceAt = Back( points + 3 * n );
	}
}

// The network of a figure of the library that tracks a motion, F99 in the roadmap, computed by the library as a game
// computes it, nbTracker_Act: tools/protomotions/export_tracker.py sets what it gives beside what ProtoMotions computes
// for the same bodies. Loads the file export_tracker.py wrote and returns the number of inputs of the network, 0 if the
// library does not take the file; with no data it only lets go of the last network.
static nbTracker* tracker;

NBSIM_API int nbsim_tracker_load( const void* data, size_t size )
{
	nbDestroyTracker( tracker );
	tracker = data == NULL ? NULL : nbCreateTracker( data, size );
	return nbTracker_GetInputCount( tracker );
}

// How many poses of its motion the network loaded last sees, 0 without one
NBSIM_API int nbsim_tracker_poses( void )
{
	return nbTracker_GetInfo( tracker ).poseCount;
}

// One decision of the network: of every body and of the motion one decision ahead thirteen numbers, place, rotation as x
// y z w, velocity and angular velocity, in the world and in the axes of the model, of the motion as many poses after
// each other as the network sees; the height of the ground under the root and what the network gave out the decision
// before. Gives what the network saw, what it gave out and the targets of the joints.
NBSIM_API void nbsim_tracker_act( const float* bodies, const float* motion, float groundHeight, const float* previous,
								  float* observation, float* action, float* targets )
{
	nbTracker_Act( tracker, bodies, motion, groundHeight, previous, observation, action, targets );
}

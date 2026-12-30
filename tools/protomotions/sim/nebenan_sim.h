// nebenan_sim.h: what the shared library of nebenan_sim.c gives, see there for each function
#pragma once

#include <stddef.h>

#if defined( _WIN32 ) && defined( NBSIM_BUILD )
#define NBSIM_API __declspec( dllexport )
#elif defined( _WIN32 )
#define NBSIM_API __declspec( dllimport )
#else
#define NBSIM_API __attribute__( ( visibility( "default" ) ) )
#endif

NBSIM_API int nbsim_create( int envCount, int worldCount, int gravity, float friction, const float* vertices, int vertexCount,
							const int* triangles, int triangleCount );
NBSIM_API void nbsim_destroy( void );
NBSIM_API int nbsim_bodies( void );
NBSIM_API int nbsim_dofs( void );
NBSIM_API int nbsim_bone_dofs( int bone );
// gravity down, the height of a figure standing and the mass of its bones, as a file of a network says them
NBSIM_API void nbsim_physics( float* out );
// the friction of figures with what they touch, a factor on that of the library each
NBSIM_API void nbsim_set_friction( int count, const int* envs, const float* factors );
NBSIM_API void nbsim_get_friction( int env, float* out );
NBSIM_API float nbsim_hertz( int bone, float stiffness, float armature );
NBSIM_API void nbsim_set_springs( const float* hertz, const float* ratio, const float* torque, const float* armature );
NBSIM_API void nbsim_set_targets( const float* targets );
NBSIM_API void nbsim_set_targets_on( const float* rotations, const float* corrections );
NBSIM_API void nbsim_reset( int count, const int* envs, const float* rootPos, const float* rootRot, const float* rootVel,
							const float* rootSpin, const float* dofPos, const float* dofVel );
NBSIM_API void nbsim_push( int count, const int* envs, const float* velocity, const float* spin );
NBSIM_API void nbsim_hit( int count, const int* envs, const int* bones, const float* impulses, const float* spots,
						  float* points );
NBSIM_API void nbsim_spin( int env, float* out );
NBSIM_API void nbsim_force( int count, const int* envs, const int* bones, const float* forces, const float* points );
NBSIM_API void nbsim_masses( float* masses );
NBSIM_API void nbsim_arms_out( float* rotations, int poseCount, float tolerance, float* result );
NBSIM_API void nbsim_legs_out( float* rotations, const unsigned char* feet, int poseCount, float tolerance, float* result );
NBSIM_API void nbsim_legs_untwist( float* rotations, int poseCount, float* result );
NBSIM_API void nbsim_feet_within( float* rotations, int poseCount, float* result );
NBSIM_API void nbsim_joints_within( float* rotations, float* roots, int poseCount, int parts, float* result );
NBSIM_API void nbsim_elbows_within( float* rotations, int poseCount, float* result );
NBSIM_API void nbsim_joints_past( const float* rotations, int poseCount, float* past );
NBSIM_API void nbsim_momentum( int env, float* out );
NBSIM_API int nbsim_most_worlds( void );
NBSIM_API void nbsim_read_world( int world, float seconds, float* bodyPos, float* bodyRot, float* bodyVel, float* bodySpin,
								 float* bodyForce, float* dofPos, float* dofVel, float* dofForce );
NBSIM_API void nbsim_read_envs( int count, const int* envs, float* bodyPos, float* bodyRot, float* bodyVel,
								float* bodySpin, float* dofPos, float* dofVel );
NBSIM_API int nbsim_substeps( float stepRate );
NBSIM_API void nbsim_step_world( int world, float seconds, int substeps, int times );
NBSIM_API int nbsim_tracker_load( const void* data, size_t size );
NBSIM_API int nbsim_tracker_poses( void );
NBSIM_API void nbsim_tracker_act( const float* bodies, const float* motion, float groundHeight, const float* previous,
								  float* observation, float* action, float* targets );

// sim_check.c: the shared library of nebenan_sim.c without Python. Figures in worlds of their own stand on the springs
// of their joints for a second; the run is repeated, and repeated with all figures in one world, and each time every
// figure has to end where it ended before, to the bit. Returns 0 if so.
#include "nebenan_sim.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENVS 6
#define BONES 64

// Runs the figures and writes where their bodies end and the largest force of the ground on one of them
static int Run( int worlds, float* places, float* push )
{
	int dofs = nbsim_create( ENVS, worlds, 1 );
	int bodies = nbsim_bodies();
	if ( dofs == 0 || bodies > BONES )
	{
		return 0;
	}
	float hertz[BONES] = { 0 }, ratio[BONES], torque[BONES], armature[BONES];
	for ( int i = 0; i < bodies; ++i )
	{
		hertz[i] = i == 0 ? 0.0f : nbsim_hertz( i, 800.0f, 0.02f );
		ratio[i] = 1.0f;
		torque[i] = 150.0f;
		armature[i] = 0.02f;
	}
	nbsim_set_springs( hertz, ratio, torque, armature );
	size_t bodyCount = (size_t)ENVS * (size_t)bodies, dofCount = (size_t)ENVS * (size_t)dofs;
	float* body = calloc( bodyCount * 16, sizeof( float ) );
	float* dof = calloc( dofCount * 4, sizeof( float ) );
	float *rot = body + bodyCount * 3, *vel = body + bodyCount * 7, *spin = body + bodyCount * 10, *force = body + bodyCount * 13;
	int envs[ENVS];
	float rootPos[ENVS * 3] = { 0 }, rootRot[ENVS * 4] = { 0 }, zero[ENVS * 3] = { 0 };
	for ( int e = 0; e < ENVS; ++e )
	{
		envs[e] = e;
		// the figures a little apart and at different heights, so they do not all do the same
		rootPos[3 * e] = 2.0f * (float)e;
		rootPos[3 * e + 2] = 0.98f + 0.01f * (float)e;
		rootRot[4 * e + 3] = 1.0f;
	}
	nbsim_reset( ENVS, envs, rootPos, rootRot, zero, zero, dof + dofCount * 3, dof + dofCount * 3 );
	nbsim_set_targets( dof + dofCount * 3 );
	*push = 0.0f;
	for ( int step = 0; step < 60; ++step )
	{
		for ( int w = 0; w < worlds; ++w )
		{
			nbsim_step_world( w, 1.0f / 60.0f, 4, 1 );
			nbsim_read_world( w, 1.0f / 60.0f, body, rot, vel, spin, force, dof, dof + dofCount, dof + dofCount * 2 );
		}
		for ( size_t k = 0; k < bodyCount; ++k )
		{
			*push = fmaxf( *push, force[3 * k + 2] );
		}
	}
	int fine = 1;
	for ( size_t k = 0; k < bodyCount * 3; ++k )
	{
		fine = fine && isfinite( body[k] );
	}
	memcpy( places, body, bodyCount * 3 * sizeof( float ) );
	free( body );
	free( dof );
	nbsim_destroy();
	return fine;
}

int main( void )
{
	static float a[ENVS * BONES * 3], b[ENVS * BONES * 3], c[ENVS * BONES * 3];
	float pushA, pushB, pushC;
	if ( Run( 3, a, &pushA ) == 0 || Run( 3, b, &pushB ) == 0 || Run( 1, c, &pushC ) == 0 )
	{
		printf( "the figures could not be made or left the numbers\n" );
		return 1;
	}
	int again = memcmp( a, b, sizeof( a ) ) == 0, together = memcmp( a, c, sizeof( a ) ) == 0;
	printf( "%d figures for a second: the ground pushes a body with up to %.0f N, the root of the first ends %.3f m high; "
			"a second run the same to the bit: %s, all in one world the same: %s\n",
			ENVS, (double)pushA, (double)a[2], again ? "yes" : "no", together ? "yes" : "no" );
	return again && together && pushA > 100.0f ? 0 : 1;
}

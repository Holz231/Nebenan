// sim_check.c: the shared library of nebenan_sim.c without Python. Figures in worlds of their own stand on the springs
// of their joints for a second; the run is repeated, and repeated with all figures in one world, and each time every
// figure has to end where it ended before, to the bit. Then the same on a ground of triangles with waves a hand high.
// Returns 0 if all of it holds.
#include "nebenan_sim.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define ENVS 6
#define BONES 64

// The ground as a mesh, GRID cells of half a meter each way: waves a hand high, in the axes of the model, z up
#define GRID 40
static float groundPoints[( GRID + 1 ) * ( GRID + 1 ) * 3];
static int groundCorners[GRID * GRID * 6];

static float GroundHeight( float x, float y )
{
	return 0.05f * ( sinf( 1.3f * x ) + cosf( 1.7f * y ) ) + 0.1f;
}

static void MakeGround( void )
{
	for ( int j = 0; j <= GRID; ++j )
	{
		for ( int i = 0; i <= GRID; ++i )
		{
			float* p = groundPoints + 3 * ( j * ( GRID + 1 ) + i );
			p[0] = 0.5f * (float)i - 4.0f;
			p[1] = 0.5f * (float)j - 10.0f;
			p[2] = GroundHeight( p[0], p[1] );
		}
	}
	for ( int j = 0; j < GRID; ++j )
	{
		for ( int i = 0; i < GRID; ++i )
		{
			int a = j * ( GRID + 1 ) + i, b = a + 1, c = a + GRID + 1, d = c + 1;
			int* t = groundCorners + 6 * ( j * GRID + i );
			// counter-clockwise seen from above
			t[0] = a, t[1] = b, t[2] = d;
			t[3] = a, t[4] = d, t[5] = c;
		}
	}
}

// Runs the figures, on flat ground or on the mesh, and writes where their bodies end and the largest force of the
// ground on one of them
static int Run( int worlds, int mesh, float* places, float* push )
{
	int dofs =
		mesh ? nbsim_create( ENVS, worlds, 1, 1.0f, groundPoints, ( GRID + 1 ) * ( GRID + 1 ), groundCorners, GRID * GRID * 2 )
			 : nbsim_create( ENVS, worlds, 1, 0.0f, NULL, 0, NULL, 0 );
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
		rootPos[3 * e + 2] = 0.98f + 0.01f * (float)e + ( mesh ? GroundHeight( rootPos[3 * e], 0.0f ) + 0.06f : 0.0f );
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
	int fine = 1;
	MakeGround();
	for ( int mesh = 0; mesh < 2; ++mesh )
	{
		float pushA, pushB, pushC;
		if ( Run( 3, mesh, a, &pushA ) == 0 || Run( 3, mesh, b, &pushB ) == 0 || Run( 1, mesh, c, &pushC ) == 0 )
		{
			printf( "the figures could not be made or left the numbers\n" );
			return 1;
		}
		int again = memcmp( a, b, sizeof( a ) ) == 0, together = memcmp( a, c, sizeof( a ) ) == 0;
		// on the mesh the height of the root of the first figure above the ground under it
		float height = a[2] - ( mesh ? GroundHeight( a[0], a[1] ) : 0.0f );
		printf( "%d figures for a second on %s: the ground pushes a body with up to %.0f N, the root of the first ends "
				"%.3f m above it; a second run the same to the bit: %s, all in one world the same: %s\n",
				ENVS, mesh ? "a mesh with waves" : "flat ground", (double)pushA, (double)height, again ? "yes" : "no",
				together ? "yes" : "no" );
		fine = fine && again && together && pushA > 100.0f && height > 0.5f;
	}
	return fine ? 0 : 1;
}

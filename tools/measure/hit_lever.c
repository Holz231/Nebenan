// Diagnosis: does a hit act where it hits? A hit with the impulse J at the point p changes the angular momentum of the
// whole body about its center of mass C by (p - C) x J, however the joints share it afterwards; and the bone it lands on
// starts to turn about its own center by its lever. This puts hits on a humanoid standing at rest, its bones dynamic
// and still, at many points of every bone, in four horizontal directions, two ways: as the library spreads a hit over
// the bones of a figure a network drives (nbFigure_SpreadHit, the way of nbFigure_ApplyHit), and as one impulse at the
// point of the bone (b3Body_ApplyLinearImpulse), and reads right after it, without a step, the momentum and the angular
// momentum of the body and the spin of the bone hit.
// Build, from the root of the repository with the library built in build-unit (or any build of it):
//   cc -O2 -std=gnu17 -Iinclude -Iextern/box3d/include -o hit_lever tools/measure/hit_lever.c (on one line with)
//     build-unit/src/libnebenan.a build-unit/extern/box3d/src/libbox3d.a -lm -lpthread
// usage: hit_lever
#include "nebenan/nebenan.h"

#include "box3d/box3d.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#define BONES 19

static const char* names[BONES] = { "pelvis", "belly", "ribs", "lower chest", "chest", "neck", "head",
									"upper arm l", "forearm l", "hand l", "upper arm r", "forearm r", "hand r",
									"thigh l", "shin l", "foot l", "thigh r", "shin r", "foot r" };

static nbFigureId figure;

static void Still( void )
{
	for ( int i = 0; i < BONES; ++i )
	{
		b3BodyId body = nbFigure_GetBody( figure, i );
		b3Body_SetLinearVelocity( body, b3Vec3_zero );
		b3Body_SetAngularVelocity( body, b3Vec3_zero );
	}
}

static b3Vec3 Center( void )
{
	b3Vec3 sum = b3Vec3_zero;
	float mass = 0.0f;
	for ( int i = 0; i < BONES; ++i )
	{
		b3BodyId body = nbFigure_GetBody( figure, i );
		float m = b3Body_GetMass( body );
		sum = b3MulAdd( sum, m, b3ToVec3( b3Body_GetWorldCenter( body ) ) );
		mass += m;
	}
	return b3MulSV( 1.0f / mass, sum );
}

// Momentum and angular momentum about c of all bones
static void Momenta( b3Vec3 c, b3Vec3* momentum, b3Vec3* angular )
{
	*momentum = b3Vec3_zero;
	*angular = b3Vec3_zero;
	for ( int i = 0; i < BONES; ++i )
	{
		b3BodyId body = nbFigure_GetBody( figure, i );
		float m = b3Body_GetMass( body );
		b3Vec3 v = b3Body_GetLinearVelocity( body );
		b3Vec3 w = b3Body_GetAngularVelocity( body );
		b3Quat q = b3Body_GetRotation( body );
		b3Matrix3 inertia = b3Body_GetLocalRotationalInertia( body );
		b3Vec3 spin = b3RotateVector( q, b3MulMV( inertia, b3InvRotateVector( q, w ) ) );
		b3Vec3 r = b3Sub( b3ToVec3( b3Body_GetWorldCenter( body ) ), c );
		*momentum = b3MulAdd( *momentum, m, v );
		*angular = b3Add( *angular, b3Add( b3MulSV( m, b3Cross( r, v ) ), spin ) );
	}
}

typedef struct
{
	double expected, got, missing, missingUp, missingFlat, spin;
	int count;
} Sum;

int main( void )
{
	b3WorldDef worldDef = b3DefaultWorldDef();
	worldDef.enableSleep = false;
	b3WorldId physics = b3CreateWorld( &worldDef );
	b3BodyDef groundDef = b3DefaultBodyDef();
	groundDef.position = b3ToPos( (b3Vec3){ 0.0f, -1.0f, 0.0f } );
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	b3BoxHull box = b3MakeBoxHull( 40.0f, 1.0f, 40.0f );
	b3CreateHullShape( b3CreateBody( physics, &groundDef ), &shapeDef, &box.base );
	nbWorldDef def = nbDefaultWorldDef();
	def.physicsWorld = physics;
	def.workerCount = 1;
	def.asyncStep = false;
	nbWorldId world = nbCreateWorld( &def );
	nbBoneDef bones[BONES];
	float stand = nbMakeHumanoidBones( 1.8f, 74.0f, bones, BONES );
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = BONES;
	nbFigureDef figureDef = nbDefaultFigureDef();
	figureDef.rig = &rig;
	figureDef.standHeight = stand;
	figure = nbCreateFigure( world, &figureDef );
	nbWorld_Step( world, 1.0f / 60.0f, nbGetSubStepCount( 60.0f ) );
	// the bones dynamic in the pose it stands in
	nbFigure_Knockdown( figure );
	if ( nbFigure_GetState( figure ) != nb_figureRagdoll )
	{
		printf( "the figure did not go slack\n" );
		return 1;
	}

	const float size = 50.0f;
	const float reach = 0.08f;
	b3Vec3 offsets[7] = { { 0, 0, 0 },	   { reach, 0, 0 }, { -reach, 0, 0 }, { 0, reach, 0 },
						  { 0, -reach, 0 }, { 0, 0, reach }, { 0, 0, -reach } };
	b3Vec3 directions[4] = { { 1, 0, 0 }, { -1, 0, 0 }, { 0, 0, 1 }, { 0, 0, -1 } };
	Sum spread[BONES], point[BONES];
	memset( spread, 0, sizeof( spread ) );
	memset( point, 0, sizeof( point ) );
	double worstMomentum = 0.0, worstPoint = 0.0;
	b3Vec3 c = Center();
	for ( int bone = 0; bone < BONES; ++bone )
	{
		b3BodyId hit = nbFigure_GetBody( figure, bone );
		for ( int o = 0; o < 7; ++o )
		{
			for ( int d = 0; d < 4; ++d )
			{
				b3Vec3 impulse = b3MulSV( size, directions[d] );
				b3Vec3 at = b3Add( b3ToVec3( b3Body_GetWorldCenter( hit ) ), offsets[o] );
				b3Vec3 expected = b3Cross( b3Sub( at, c ), impulse );
				float big = b3Length( expected );
				for ( int way = 0; way < 2; ++way )
				{
					Still();
					if ( way == 0 )
					{
						nbFigure_SpreadHit( figure, bone, impulse, b3ToPos( at ) );
					}
					else
					{
						b3Body_ApplyLinearImpulse( hit, impulse, b3ToPos( at ), true );
					}
					b3Vec3 momentum, angular;
					Momenta( c, &momentum, &angular );
					worstMomentum = fmax( worstMomentum, (double)b3Length( b3Sub( momentum, impulse ) ) );
					b3Vec3 missing = b3Sub( expected, angular );
					if ( way == 1 )
					{
						worstPoint = fmax( worstPoint, (double)b3Length( missing ) );
					}
					Sum* s = way == 0 ? spread + bone : point + bone;
					s->expected += big;
					s->got += big > 0.0f ? b3Dot( angular, expected ) / big : 0.0f;
					s->missing += b3Length( missing );
					s->missingUp += fabsf( missing.y );
					s->missingFlat += sqrtf( missing.x * missing.x + missing.z * missing.z );
					s->spin += b3Length( b3Body_GetAngularVelocity( hit ) );
					s->count += 1;
				}
			}
		}
	}
	Still();

	printf( "hits of %.0f N s at the center of every bone and %.2f m from it along each axis, in four directions over "
			"the ground; the angular momentum about the center of mass of the body (N m s)\n",
			(double)size, (double)reach );
	printf( "momentum of the body = impulse within %.2g N s in both ways; the impulse at the point gives (p - C) x J "
			"within %.2g N m s\n\n",
			worstMomentum, worstPoint );
	printf( "%-12s %9s %10s %10s %9s %9s %11s %11s\n", "bone hit", "(p-C)xJ", "spread got", "missing", "of it up",
			"of it flat", "spin spread", "spin point" );
	double e = 0, g = 0, m = 0, mu = 0, mf = 0;
	for ( int bone = 0; bone < BONES; ++bone )
	{
		Sum* s = spread + bone;
		double n = s->count;
		printf( "%-12s %9.2f %10.2f %10.2f %9.2f %9.2f %11.2f %11.2f\n", names[bone], s->expected / n, s->got / n,
				s->missing / n, s->missingUp / n, s->missingFlat / n, s->spin / n, point[bone].spin / n );
		e += s->expected;
		g += s->got;
		m += s->missing;
		mu += s->missingUp;
		mf += s->missingFlat;
	}
	printf( "\nall bones: the spread gives %.0f %% of the angular momentum of the hit along it, misses %.2f N m s of "
			"%.2f in the mean (%.2f about the vertical, %.2f about axes over the ground)\n",
			100.0 * g / e, m / (BONES * 28.0), e / (BONES * 28.0), mu / (BONES * 28.0), mf / (BONES * 28.0) );
	printf( "spin: rad/s of the bone hit right after the hit, mean over its points\n" );

	nbDestroyWorld( world );
	b3DestroyWorld( physics );
	return 0;
}

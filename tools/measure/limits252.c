// limits252.c: where the pose of a steered humanoid of the library leaves the limits of its joints, bone by bone, round
// 252, as nbFigure_CheckPose finds it every update. The humanoid is the one nebenan_gait_check records for the
// training of a network (tools/protomotions/sim/gait_check.c): 1.8 m and 74 kg, the stance and the gait of the
// library, no clips.
//   limits252 corpus COUNT SECONDS SEED
// steers it at random as nebenan_gait_check --corpus does, the same program for the same seed, and writes one line of
// JSON: over how many updates a joint lay more than a degree past its limits, in how many of them one of the spine
// (belly to chest), of neck and head and of the legs, and for every bone the most it lay past, in degrees, and in how
// many updates more than a degree; and the two bones deepest in each other, the most in mm and in how many updates
// more than 20 mm, all of them and those with a hand.
//   limits252 aside
// goes aside with its heading held, to eleven sides at four speeds for 5 s from standing, and turns on the spot, one
// line of JSON each: the same counts over the stretch, and how far pelvis, chest and head face from the heading in its
// second half, in degrees in the mean.
#include "nebenan/nebenan.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BONES nb_humanoidBoneCount
#define RATE 60
#define PI 3.14159265f
#define DEGREE ( PI / 180.0f )

typedef struct Scene
{
	b3WorldId physics;
	nbWorldId world;
	nbFigureId figure;
	nbBoneDef bones[BONES];
	nbRigDef rig;
} Scene;

static int Create( Scene* s )
{
	b3WorldDef wd = b3DefaultWorldDef();
	wd.enableSleep = false;
	s->physics = b3CreateWorld( &wd );
	b3BodyDef bd = b3DefaultBodyDef();
	bd.position = b3ToPos( ( b3Vec3 ){ 0.0f, -1.0f, 0.0f } );
	b3ShapeDef sd = b3DefaultShapeDef();
	sd.baseMaterial.friction = 1.0f;
	b3BoxHull box = b3MakeBoxHull( 2000.0f, 1.0f, 2000.0f );
	b3CreateHullShape( b3CreateBody( s->physics, &bd ), &sd, &box.base );
	nbWorldDef def = nbDefaultWorldDef();
	def.physicsWorld = s->physics;
	s->world = nbCreateWorld( &def );
	float stand = nbMakeHumanoidBones( 1.8f, 74.0f, s->bones, BONES );
	s->rig = nbDefaultRigDef();
	s->rig.bones = s->bones;
	s->rig.boneCount = BONES;
	nbFigureDef fd = nbDefaultFigureDef();
	fd.rig = &s->rig;
	fd.standHeight = stand;
	fd.steered = true;
	s->figure = nbCreateFigure( s->world, &fd );
	return nbFigure_IsValid( s->figure );
}

static void Destroy( Scene* s )
{
	nbDestroyWorld( s->world );
	b3DestroyWorld( s->physics );
}

typedef struct Tally
{
	float worst[BONES];
	int over[BONES];
	int steps, anyOver, spineOver, topOver, legOver;
	// the two bones deepest in each other in every update: the most, and in how many updates a hand lay more than 20
	// mm in a thigh and anything in anything
	float deep, handDeep;
	int deepSteps, handSteps;
	double pelvisYaw, chestYaw, headYaw;
	int yawSteps;
} Tally;

static void Add( Tally* t, nbFigureId f )
{
	float past[BONES];
	nbPoseCheck check = nbFigure_CheckPose( f, past, BONES );
	if ( check.boneA >= 0 )
	{
		bool hand = check.boneA == nb_humanoidHandLeft || check.boneA == nb_humanoidHandRight ||
					check.boneB == nb_humanoidHandLeft || check.boneB == nb_humanoidHandRight;
		t->deep = check.depth > t->deep ? check.depth : t->deep;
		t->deepSteps += check.depth > 0.02f;
		if ( hand )
		{
			t->handDeep = check.depth > t->handDeep ? check.depth : t->handDeep;
			t->handSteps += check.depth > 0.02f;
		}
	}
	bool any = false, spine = false, top = false, leg = false;
	for ( int i = 0; i < BONES; ++i )
	{
		t->worst[i] = past[i] > t->worst[i] ? past[i] : t->worst[i];
		bool over = past[i] > DEGREE;
		t->over[i] += over;
		any = any || over;
		spine = spine || ( over && i >= nb_humanoidBelly && i <= nb_humanoidChest );
		top = top || ( over && ( i == nb_humanoidNeck || i == nb_humanoidHead ) );
		leg = leg || ( over && i >= nb_humanoidThighLeft );
	}
	t->steps += 1;
	t->anyOver += any;
	t->spineOver += spine;
	t->topOver += top;
	t->legOver += leg;
}

// How far pelvis, chest and head face from a heading about up, in degrees
static void AddYaw( Tally* t, nbFigureId f, float heading )
{
	int bones[3] = { nb_humanoidPelvis, nb_humanoidChest, nb_humanoidHead };
	double* sums[3] = { &t->pelvisYaw, &t->chestYaw, &t->headYaw };
	for ( int j = 0; j < 3; ++j )
	{
		b3Quat q = b3Body_GetRotation( nbFigure_GetBody( f, bones[j] ) );
		b3Vec3 ahead = b3RotateVector( q, b3Vec3_axisZ );
		float yaw = atan2f( ahead.x, ahead.z ) - heading;
		yaw = yaw > PI ? yaw - 2.0f * PI : ( yaw < -PI ? yaw + 2.0f * PI : yaw );
		*sums[j] += fabsf( yaw ) / DEGREE;
	}
	t->yawSteps += 1;
}

static void Print( const char* head, const Tally* t )
{
	printf( "{%s\"steps\": %d, \"over\": %d, \"spineOver\": %d, \"topOver\": %d, \"legOver\": %d", head, t->steps, t->anyOver,
			t->spineOver, t->topOver, t->legOver );
	printf( ", \"deep\": %.1f, \"deepSteps\": %d, \"handDeep\": %.1f, \"handSteps\": %d", (double)( 1000.0f * t->deep ),
			t->deepSteps, (double)( 1000.0f * t->handDeep ), t->handSteps );
	if ( t->yawSteps > 0 )
	{
		printf( ", \"pelvisYaw\": %.2f, \"chestYaw\": %.2f, \"headYaw\": %.2f", t->pelvisYaw / t->yawSteps,
				t->chestYaw / t->yawSteps, t->headYaw / t->yawSteps );
	}
	printf( ", \"worst\": [" );
	for ( int i = 0; i < BONES; ++i )
	{
		printf( "%s%.3f", i > 0 ? ", " : "", (double)( t->worst[i] / DEGREE ) );
	}
	printf( "], \"overBy\": [" );
	for ( int i = 0; i < BONES; ++i )
	{
		printf( "%s%d", i > 0 ? ", " : "", t->over[i] );
	}
	printf( "]}\n" );
}

// The random program of nebenan_gait_check --corpus: a number from 0 to 1, the same sequence for the same seed
static float Random( uint64_t* state )
{
	*state = *state * 6364136223846793005ull + 1442695040888963407ull;
	return (float)( *state >> 40 ) / (float)( 1u << 24 );
}

static float Between( uint64_t* state, float low, float high )
{
	return low + ( high - low ) * Random( state );
}

static float Heading( nbFigureId figure )
{
	b3Quat q = nbFigure_GetFrame( figure ).q;
	return 2.0f * atan2f( q.v.y, q.s );
}

static b3Vec3 Toward( float angle, float speed )
{
	return ( b3Vec3 ){ speed * sinf( angle ), 0.0f, speed * cosf( angle ) };
}

static int Corpus( int count, float seconds, uint64_t seed )
{
	int steps = (int)( seconds * RATE + 0.5f );
	uint64_t state = seed * 2654435761ull + 1ull;
	Tally all;
	memset( &all, 0, sizeof( all ) );
	for ( int m = 0; m < count; ++m )
	{
		Scene s;
		if ( Create( &s ) == 0 )
		{
			return 1;
		}
		int frame = 1;
		while ( frame <= steps )
		{
			float length = Between( &state, 1.5f, 5.0f );
			float pick = Random( &state );
			float now = Heading( s.figure );
			b3Vec3 velocity = b3Vec3_zero;
			float heading = now, bend = 0.0f;
			bool face = true;
			if ( pick < 0.15f )
			{
				face = false;
			}
			else if ( pick < 0.25f )
			{
				heading = now + Between( &state, -PI, PI );
				face = false;
			}
			else if ( pick < 0.55f )
			{
				float way = now + Between( &state, -0.75f * PI, 0.75f * PI );
				velocity = Toward( way, Between( &state, 0.3f, 1.6f ) );
				bend = Random( &state ) < 0.4f ? Between( &state, -0.5f * PI, 0.5f * PI ) : 0.0f;
			}
			else if ( pick < 0.75f )
			{
				float way = now + Between( &state, -0.5f * PI, 0.5f * PI );
				velocity = Toward( way, Between( &state, 1.6f, 3.5f ) );
				bend = Random( &state ) < 0.4f ? Between( &state, -0.33f * PI, 0.33f * PI ) : 0.0f;
			}
			else
			{
				face = false;
				velocity = Toward( now + Between( &state, 0.25f * PI, 1.75f * PI ), Between( &state, 0.3f, 1.2f ) );
			}
			int partSteps = (int)( length * RATE + 0.5f );
			for ( int j = 0; j < partSteps && frame <= steps; ++j )
			{
				b3Quat turn = b3MakeQuatFromAxisAngle( b3Vec3_axisY, bend * (float)j / (float)partSteps );
				nbSteer steer = { b3RotateVector( turn, velocity ), heading, face, false };
				nbFigure_Steer( s.figure, &steer );
				nbWorld_Step( s.world, 1.0f / RATE, nbGetSubStepCount( 60.0f ) );
				Add( &all, s.figure );
				frame += 1;
			}
		}
		Destroy( &s );
	}
	char head[128];
	snprintf( head, sizeof( head ), "\"corpus\": %d, \"seconds\": %g, \"seed\": %llu, ", count, (double)seconds,
			  (unsigned long long)seed );
	Print( head, &all );
	return 0;
}

// Aside with the heading held, or turning on the spot by angle: a second standing, the stretch, two seconds after it
static int Stretch( float angle, float speed, bool turn )
{
	Scene s;
	if ( Create( &s ) == 0 )
	{
		return 1;
	}
	Tally go;
	memset( &go, 0, sizeof( go ) );
	float seconds = turn ? 2.0f : 5.0f;
	int steps = (int)( seconds * RATE );
	for ( int k = 0; k < RATE + steps + 2 * RATE; ++k )
	{
		nbSteer steer = { b3Vec3_zero, 0.0f, false, false };
		if ( turn && k >= RATE )
		{
			steer.heading = angle;
		}
		else if ( k >= RATE && k < RATE + steps )
		{
			steer.velocity = Toward( angle, speed );
		}
		nbFigure_Steer( s.figure, &steer );
		nbWorld_Step( s.world, 1.0f / RATE, nbGetSubStepCount( 60.0f ) );
		if ( k >= RATE && k < RATE + steps )
		{
			Add( &go, s.figure );
			if ( turn == false && k >= RATE + steps / 2 )
			{
				AddYaw( &go, s.figure, 0.0f );
			}
		}
	}
	char head[128];
	snprintf( head, sizeof( head ), "\"%s\": %.0f, \"speed\": %.1f, ", turn ? "turn" : "aside", (double)( angle / DEGREE ),
			  (double)speed );
	Print( head, &go );
	Destroy( &s );
	return 0;
}

int main( int argc, char** argv )
{
	if ( argc > 4 && strcmp( argv[1], "corpus" ) == 0 )
	{
		return Corpus( atoi( argv[2] ), (float)atof( argv[3] ), (uint64_t)atoll( argv[4] ) );
	}
	if ( argc > 1 && strcmp( argv[1], "aside" ) == 0 )
	{
		const float angles[] = { 30, 45, 60, 90, 120, 135, 150, 180, 210, 270, 330 };
		const float speeds[] = { 0.3f, 0.6f, 0.9f, 1.2f };
		int failed = 0;
		for ( int a = 0; a < (int)( sizeof( angles ) / sizeof( angles[0] ) ); ++a )
		{
			for ( int v = 0; v < 4; ++v )
			{
				failed |= Stretch( angles[a] * DEGREE, speeds[v], false );
			}
		}
		const float turns[] = { 45, 90, 135, 180, -90 };
		for ( int t = 0; t < 5; ++t )
		{
			failed |= Stretch( turns[t] * DEGREE, 0.0f, true );
		}
		return failed;
	}
	printf( "limits252 corpus COUNT SECONDS SEED | limits252 aside\n" );
	return 1;
}

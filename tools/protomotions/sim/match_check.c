// match_check.c: a steered humanoid that walks after a bank of motions against one that walks with the gait of the
// library, F101 in the roadmap, round 257, without a network and without IK:
//   nebenan_match_check [--preview] [--track TRACKER] [--bank FILE] [--push ACROSS UP SPIN [SOONEST LATEST]] program [walk [run]]
//   nebenan_match_check [--preview] [--track TRACKER] [--bank FILE] [--push ...] random COUNT SECONDS [SEED]
//   nebenan_match_check [--preview] [--track TRACKER] [--bank FILE] [--push ...] pad COUNT SECONDS [SEED]
//   nebenan_match_check [--bank FILE] cost FIGURES SECONDS [SEED]
//   nebenan_match_check --bank FILE raw
//   nebenan_match_check --bank FILE corpus DIR COUNT SECONDS [SEED [hard|pad]]
// The first steers the figure through the program of nebenan_gait_check, stand, walk, run, stop, walk backward, rest,
// to the side, pause, a bend and an end, at the speeds given, by default 0.8 m/s walking and 1.4 running. The second
// steers it COUNT times SECONDS long at random, the same for the same SEED: it stands, turns on the spot, walks and
// runs where it faces, and goes to the side, backward and at a slant with its heading held, from 0.3 up to 2.5 m/s,
// for 1.5 to 5 s each. With pad it is steered as a player with a gamepad steers a figure, see PadPart. Without --bank
// the figure walks with the gait of the library.
// For every part, and for all of it: how long the figure took to go 80 percent as fast as it was steered and to face
// within 15 degrees of where it was steered, how far its speed was off and its way across where it was steered over
// the second half of the part, how fast a foot that stands slid over the ground (see nbFigure_GetFeetDown, median and
// 95th percentile), the share of updates in which a joint lay more than 5 degrees past its limits (nbFigure_CheckPose),
// the hardest jolt of the pelvis (how fast its velocity changed between updates, m/s squared) and how often the figure
// went over to another frame. It runs the program again and with four threads: every bone has to end where it ended,
// to the bit.
// The third steers FIGURES figures at random for SECONDS and tells how long a step of the world takes. The fourth tells
// how fast a foot that stands slides in the recordings of the bank themselves, the measure for the figure. The fifth,
// for training 5 (F101 R6): COUNT motions of SECONDS each, steered at random as in the second, the same for the same
// SEED, recorded as DIR/library_bank_000.bin and on in the format of nebenan_gait_check --corpus (NBMOTION): every bone
// at every step of 1/60 s, its place, rotation, the velocity of its origin and its angular velocity. With hard, for
// training 6, the parts last 0.6 to 2.5 s and come where the figure fell after the banks: a turn of 120 to 180 degrees
// while running in three of ten, one of 60 to 120 in one of ten, a short stand to start from in two, a walk or run in any
// direction in two and the side or back with the heading held in two. With pad, for training 7, as a player with a
// gamepad steers it, the parts of the second form pad.
// With --track the network of the file export_tracker.py writes drives the bones of the figure toward its animation,
// see nbFigure_TrackAnimation, F101 R4: it tells how often the network lost the bones and the figure fell, and how far
// the bones were from where the decision before sent them; a fallen figure gets up and is tracked again.
// With --track and --push the figure gets a push every SOONEST to LATEST seconds, by default 2 to 5, while the network
// drives it, as a training gives them (training 6, mimic_match6.py: 0.3 0.1 0.3; training 7, mimic_match7.py: 0.5 0.1
// 0.5 1.5 4): the whole figure gets a velocity of up to ACROSS m/s along each axis over the ground and up to UP m/s up
// or down, and turns about its root at up to SPIN rad/s about each axis, the same as nbsim_push gives it in training.
// It tells how many pushes landed and how often the figure fell within 2 s of one. The pushes are the same for the
// same SEED, and the same for every run of the program.
#define _CRT_SECURE_NO_WARNINGS
#include "nebenan/nebenan.h"

#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BONES nb_humanoidBoneCount
#define BODY 13
#define RATE 60
#define PI 3.14159265f
#define MOST_UPDATES 200000

typedef struct Part
{
	const char* name;
	float seconds;
	b3Vec3 velocity;
	float heading;
	bool faceVelocity;
	float turn;
} Part;

static Part program[] = {
	{ "stand", 3.0f, { 0.0f, 0.0f, 0.0f }, 0.0f, true, 0.0f },		{ "walk", 8.0f, { 0.0f, 0.0f, 1.0f }, 0.0f, true, 0.0f },
	{ "run", 6.0f, { 0.0f, 0.0f, 1.0f }, 0.0f, true, 0.0f },		{ "stop", 3.0f, { 0.0f, 0.0f, 0.0f }, 0.0f, true, 0.0f },
	{ "back", 6.0f, { 0.0f, 0.0f, -0.75f }, 0.0f, false, 0.0f },	{ "rest", 2.0f, { 0.0f, 0.0f, 0.0f }, 0.0f, false, 0.0f },
	{ "side", 6.0f, { 0.65f, 0.0f, 0.0f }, 0.0f, false, 0.0f },		{ "pause", 2.0f, { 0.0f, 0.0f, 0.0f }, 0.0f, false, 0.0f },
	{ "bend", 6.0f, { 0.0f, 0.0f, 1.0f }, 0.0f, true, 1.5707963f }, { "end", 3.0f, { 0.0f, 0.0f, 0.0f }, 0.0f, true, 0.0f },
};
#define PROGRAM_COUNT ( (int)( sizeof( program ) / sizeof( program[0] ) ) )

static nbMotionBank* bank = NULL;

// With --track the network that drives the bones toward the animation, see nbFigure_TrackAnimation
static nbTracker* tracker = NULL;

// With --push: how hard, and the pushes of one run, drawn anew from the same seed for every run
#define PUSH_FELL 2.0f
static bool pushing = false;
static float pushAcross = 0.0f, pushUp = 0.0f, pushSpin = 0.0f, pushSoonest = 2.0f, pushLatest = 5.0f;
static uint32_t pushSeed = 1u, pushState;
static float pushClock, pushNext, pushedAt;

typedef struct Scene
{
	b3WorldId physics;
	nbWorldId world;
	nbFigureId figures[64];
	int count;
	nbBoneDef bones[BONES];
	nbRigDef rig;
	nbTaskSystem* pool;
} Scene;

// Keep --track on the unassisted controller for a paired comparison.
static bool usePreview;

static bool StartTracking( nbFigureId figure, const nbTracker* net )
{
	return usePreview ? nbFigure_TrackAnimationWithPreview( figure, net ) : nbFigure_TrackAnimation( figure, net );
}

static int CreateScene( Scene* s, int count, int threads )
{
	b3WorldDef worldDef = b3DefaultWorldDef();
	worldDef.enableSleep = false;
	s->pool = NULL;
	if ( threads > 1 )
	{
		s->pool = nbCreateTaskSystem( threads - 1 );
		worldDef.workerCount = (uint32_t)threads;
		worldDef.enqueueTask = nbEnqueueTask;
		worldDef.finishTask = nbFinishTask;
		worldDef.userTaskContext = s->pool;
	}
	s->physics = b3CreateWorld( &worldDef );
	b3BodyDef bodyDef = b3DefaultBodyDef();
	bodyDef.position = b3ToPos( ( b3Vec3 ){ 0.0f, -1.0f, 0.0f } );
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	shapeDef.baseMaterial.friction = 1.0f;
	b3BoxHull box = b3MakeBoxHull( 4000.0f, 1.0f, 4000.0f );
	b3CreateHullShape( b3CreateBody( s->physics, &bodyDef ), &shapeDef, &box.base );
	nbWorldDef def = nbDefaultWorldDef();
	def.physicsWorld = s->physics;
	def.workerCount = threads;
	def.taskSystem = s->pool;
	def.asyncStep = false;
	s->world = nbCreateWorld( &def );

	float stand = nbMakeHumanoidBones( 1.8f, 74.0f, s->bones, BONES );
	s->rig = nbDefaultRigDef();
	s->rig.bones = s->bones;
	s->rig.boneCount = BONES;
	s->count = count;
	for ( int i = 0; i < count; ++i )
	{
		nbFigureDef figureDef = nbDefaultFigureDef();
		figureDef.rig = &s->rig;
		figureDef.standHeight = stand;
		figureDef.steered = true;
		figureDef.position = b3ToPos( ( b3Vec3 ){ 6.0f * (float)( i % 8 ), 0.0f, 6.0f * (float)( i / 8 ) } );
		s->figures[i] = nbCreateFigure( s->world, &figureDef );
		if ( nbFigure_IsValid( s->figures[i] ) == false )
		{
			return 0;
		}
		if ( bank != NULL )
		{
			nbFigure_SetMotionBank( s->figures[i], bank );
		}
		if ( tracker != NULL && StartTracking( s->figures[i], tracker ) == false )
		{
			return 0;
		}
	}
	return 1;
}

static void DestroyScene( Scene* s )
{
	nbDestroyWorld( s->world );
	b3DestroyWorld( s->physics );
	if ( s->pool != NULL )
	{
		nbDestroyTaskSystem( s->pool );
	}
}

typedef struct Watch
{
	int updates;
	int past;
	float jolt;
	float reached;
	float faced;
	float speedOff;
	float acrossOff;
	int steady;
	float* slides;
	int slideCount;
	int fell;

	// With --track: how often the network lost the bones and the figure fell, how far the bones were from where the
	// decision before sent them, in the mean and at most, over the updates it tracked
	int falls;
	float error;
	float worst;
	int tracked;

	// With --push: the pushes that landed, and the falls within PUSH_FELL seconds of one
	int pushes;
	int pushFalls;
} Watch;

static int CompareFloats( const void* a, const void* b )
{
	float x = *(const float*)a, y = *(const float*)b;
	return x < y ? -1 : x > y;
}

static float Percentile( float* values, int count, float share )
{
	if ( count == 0 )
	{
		return 0.0f;
	}
	qsort( values, (size_t)count, sizeof( float ), CompareFloats );
	return values[b3MinInt( (int)( share * (float)count ), count - 1 )];
}

static float Heading( nbFigureId figure )
{
	b3Quat q = b3Body_GetRotation( nbFigure_GetBody( figure, 0 ) );
	b3Vec3 z = b3RotateVector( q, (b3Vec3){ 0.0f, 0.0f, 1.0f } );
	return atan2f( z.x, z.z );
}

static b3Vec3 FootCenter( Scene* s, nbFigureId figure, int foot )
{
	b3WorldTransform t = b3Body_GetTransform( nbFigure_GetBody( figure, foot ) );
	b3Pos p = b3TransformWorldPoint( t, s->bones[foot].center );
	return (b3Vec3){ (float)p.x, (float)p.y, (float)p.z };
}

static float Wrap( float a )
{
	while ( a > PI )
	{
		a -= 2.0f * PI;
	}
	while ( a < -PI )
	{
		a += 2.0f * PI;
	}
	return a;
}

static uint32_t Random( uint32_t* state );
static float Uniform( uint32_t* state, float low, float high );

// A push of the whole figure, as nbsim_push gives it in training: every bone gets the velocity, and the spin about the
// root, with the velocity that spin gives its center of mass
static void Push( nbFigureId figure )
{
	// One draw a statement: C leaves the order of the expressions of an initializer open
	b3Vec3 v, w;
	v.x = Uniform( &pushState, -pushAcross, pushAcross );
	v.y = Uniform( &pushState, -pushUp, pushUp );
	v.z = Uniform( &pushState, -pushAcross, pushAcross );
	w.x = Uniform( &pushState, -pushSpin, pushSpin );
	w.y = Uniform( &pushState, -pushSpin, pushSpin );
	w.z = Uniform( &pushState, -pushSpin, pushSpin );
	b3Pos root = b3Body_GetPosition( nbFigure_GetBody( figure, 0 ) );
	for ( int i = 0; i < BONES; ++i )
	{
		b3BodyId body = nbFigure_GetBody( figure, i );
		b3Vec3 more = b3Add( v, b3Cross( w, b3SubPos( b3Body_GetWorldCenter( body ), root ) ) );
		b3Body_SetLinearVelocity( body, b3Add( b3Body_GetLinearVelocity( body ), more ) );
		b3Body_SetAngularVelocity( body, b3Add( b3Body_GetAngularVelocity( body ), w ) );
	}
	if ( usePreview && ( b3LengthSquared( v ) > 0.0f || b3LengthSquared( w ) > 0.0f ) )
	{
		nbFigure_ReleasePreview( figure );
	}
}

// One part on the first figure of the scene, watched; the others steered alike
static void RunPart( Scene* s, const Part* part, Watch* w, float start )
{
	int steps = (int)( part->seconds * RATE + 0.5f );
	float speed = b3Length( part->velocity );
	b3Vec3 before = b3Vec3_zero, pelvisBefore = b3Vec3_zero, feetBefore[2] = { b3Vec3_zero, b3Vec3_zero };
	bool downBefore[2] = { false, false };
	b3Pos last = b3Body_GetPosition( nbFigure_GetBody( s->figures[0], 0 ) );
	float reached = -1.0f, faced = -1.0f;
	int filled = 0;
	for ( int step = 0; step < steps; ++step )
	{
		float t = (float)step / RATE;
		float turn = part->turn * t / part->seconds;
		b3CosSin cs = b3ComputeCosSin( turn );
		b3Vec3 velocity = { cs.cosine * part->velocity.x + cs.sine * part->velocity.z, 0.0f,
							-cs.sine * part->velocity.x + cs.cosine * part->velocity.z };
		nbSteer steer = { velocity, part->heading, part->faceVelocity, false };
		for ( int i = 0; i < s->count; ++i )
		{
			// Standing animated again after a fall, the network drives it again
			if ( tracker != NULL && nbFigure_GetState( s->figures[i] ) == nb_figureAnimated )
			{
				StartTracking( s->figures[i], tracker );
			}
			nbFigure_Steer( s->figures[i], &steer );
		}
		nbFigureId f = s->figures[0];
		bool wasTracked = nbFigure_GetState( f ) == nb_figureTracked;
		if ( pushing )
		{
			pushClock += 1.0f / RATE;
			if ( pushClock >= pushNext )
			{
				pushNext = pushClock + Uniform( &pushState, pushSoonest, pushLatest );
				if ( wasTracked )
				{
					Push( f );
					pushedAt = pushClock;
					w->pushes += 1;
				}
			}
		}
		nbWorld_Step( s->world, 1.0f / RATE, 4 );

		int state = nbFigure_GetState( f );
		if ( wasTracked && state != nb_figureTracked )
		{
			w->falls += 1;
			w->pushFalls += pushing && pushedAt >= 0.0f && pushClock - pushedAt <= PUSH_FELL ? 1 : 0;
		}
		if ( state == nb_figureTracked )
		{
			float error = nbFigure_GetTrackError( f );
			w->error += error;
			w->worst = fmaxf( w->worst, error );
			w->tracked += 1;
		}
		if ( state != nb_figureAnimated && state != nb_figureTracked )
		{
			w->fell += 1;
			continue;
		}
		w->updates += 1;
		nbPoseCheck check = nbFigure_CheckPose( f, NULL, 0 );
		w->past += check.past > 0.0872665f ? 1 : 0;

		// The way of the pelvis over the ground, smoothed over half a second
		b3Pos now = b3Body_GetPosition( nbFigure_GetBody( f, 0 ) );
		b3Vec3 moved = b3SubPos( now, last );
		last = now;
		b3Vec3 v = { moved.x * RATE, 0.0f, moved.z * RATE };
		b3Vec3 pelvis = { moved.x * RATE, moved.y * RATE, moved.z * RATE };
		if ( step > 1 )
		{
			w->jolt = fmaxf( w->jolt, b3Length( b3Sub( pelvis, pelvisBefore ) ) * RATE );
		}
		pelvisBefore = pelvis;
		before = filled == 0 ? v : b3Lerp( before, v, 1.0f / 15.0f );
		filled += 1;
		float flat = b3Length( before );
		if ( speed > 0.0f && reached < 0.0f && flat >= 0.8f * speed )
		{
			reached = t;
		}
		float want = part->faceVelocity ? ( speed > 0.0f ? atan2f( velocity.x, velocity.z ) : Heading( f ) ) : part->heading;
		if ( faced < 0.0f && fabsf( Wrap( Heading( f ) - want ) ) < 15.0f * PI / 180.0f )
		{
			faced = t;
		}
		if ( t >= 0.5f * part->seconds )
		{
			w->speedOff += fabsf( flat - speed );
			if ( speed > 0.0f && flat > 0.1f )
			{
				float across = Wrap( atan2f( before.x, before.z ) - atan2f( velocity.x, velocity.z ) );
				w->acrossOff += fabsf( across ) * 180.0f / PI;
			}
			w->steady += 1;
		}

		// A foot that stands, and stood the update before: how fast it slid over the ground
		bool down[2];
		nbFigure_GetFeetDown( f, down );
		for ( int k = 0; k < 2; ++k )
		{
			b3Vec3 c = FootCenter( s, f, k == 0 ? nb_humanoidFootLeft : nb_humanoidFootRight );
			if ( down[k] && downBefore[k] && w->slideCount < MOST_UPDATES )
			{
				b3Vec3 d = b3Sub( c, feetBefore[k] );
				w->slides[w->slideCount++] = sqrtf( d.x * d.x + d.z * d.z ) * RATE;
			}
			feetBefore[k] = c;
			downBefore[k] = down[k];
		}
	}
	(void)start;
	w->reached = reached;
	w->faced = faced;
}

static void Report( const char* name, Watch* w, int switches )
{
	float slide50 = Percentile( w->slides, w->slideCount, 0.5f );
	float slide95 = Percentile( w->slides, w->slideCount, 0.95f );
	printf( "%-8s reached %5.2f s, faced %5.2f s, speed off %.2f m/s, way off %4.1f deg, slides %.3f / %.3f m/s, past %4.1f %%, "
			"jolt %5.1f m/s2, switches %d, fell %d",
			name, (double)w->reached, (double)w->faced, w->steady ? (double)( w->speedOff / w->steady ) : 0.0,
			w->steady ? (double)( w->acrossOff / w->steady ) : 0.0, (double)slide50, (double)slide95,
			w->updates ? 100.0 * w->past / w->updates : 0.0, (double)w->jolt, switches, w->fell );
	if ( tracker != NULL )
	{
		printf( ", falls %d, error %.6f / %.6f m", w->falls, w->tracked ? (double)( w->error / w->tracked ) : 0.0, (double)w->worst );
	}
	if ( pushing )
	{
		printf( ", pushes %d, falls after a push %d", w->pushes, w->pushFalls );
	}
	printf( "\n" );
}

static uint32_t Hash( Scene* s )
{
	uint32_t h = 2166136261u;
	for ( int i = 0; i < s->count; ++i )
	{
		for ( int b = 0; b < BONES; ++b )
		{
			b3WorldTransform t = b3Body_GetTransform( nbFigure_GetBody( s->figures[i], b ) );
			const unsigned char* p = (const unsigned char*)&t;
			for ( size_t k = 0; k < sizeof( t ); ++k )
			{
				h = ( h ^ p[k] ) * 16777619u;
			}
		}
	}
	return h;
}

static uint32_t Random( uint32_t* state )
{
	*state = *state * 1664525u + 1013904223u;
	return *state >> 8;
}

static float Uniform( uint32_t* state, float low, float high )
{
	return low + ( high - low ) * (float)Random( state ) / 16777216.0f;
}

// A random part, as the second form of the program has them
static Part RandomPart( uint32_t* state )
{
	Part p = { "random", Uniform( state, 1.5f, 5.0f ), b3Vec3_zero, 0.0f, true, 0.0f };
	int kind = (int)( Random( state ) % 4 );
	float angle = Uniform( state, -PI, PI );
	b3CosSin cs = b3ComputeCosSin( angle );
	if ( kind == 0 )
	{
		p.name = "stand";
		p.heading = angle;
		p.faceVelocity = false;
	}
	else if ( kind == 1 || kind == 2 )
	{
		float speed = kind == 1 ? Uniform( state, 0.3f, 1.4f ) : Uniform( state, 1.4f, 2.5f );
		p.name = kind == 1 ? "walk" : "run";
		p.velocity = (b3Vec3){ speed * cs.sine, 0.0f, speed * cs.cosine };
	}
	else
	{
		float speed = Uniform( state, 0.3f, 1.2f );
		// two draws, one after the other: in one expression their order is the compiler's to choose
		float away = Uniform( state, 0.6f, 2.8f );
		away *= Random( state ) % 2 ? 1.0f : -1.0f;
		b3CosSin go = b3ComputeCosSin( angle + away );
		p.name = "held";
		p.heading = angle;
		p.faceVelocity = false;
		p.velocity = (b3Vec3){ speed * go.sine, 0.0f, speed * go.cosine };
	}
	return p;
}

// A part as a player with a gamepad steers a figure in third person: it faces where it goes, runs with the stick
// pushed through or walks, holds a way for 2 to 8 s and often bends it by up to 60 degrees meanwhile. From one part
// to the next the way changes at once, as a stick does: in half of the parts by up to 45 degrees, in three of ten by
// 45 to 120, in two of ten by 120 to 180. In 15 of 100 parts the figure stands for 1 to 4 s.
static Part PadPart( uint32_t* state, float* angle, bool* moving )
{
	Part p = { "stand", Uniform( state, 1.0f, 4.0f ), b3Vec3_zero, 0.0f, true, 0.0f };
	if ( Random( state ) % 100 < 15 )
	{
		*moving = false;
		return p;
	}
	p.seconds = Uniform( state, 2.0f, 8.0f );
	uint32_t how = Random( state ) % 100;
	float side = Random( state ) % 2 ? 1.0f : -1.0f;
	float change = how < 50 ? Uniform( state, 0.0f, 0.7854f ) : how < 80 ? Uniform( state, 0.7854f, 2.0944f ) : Uniform( state, 2.0944f, PI );
	float fresh = Uniform( state, -PI, PI );
	*angle = *moving ? Wrap( *angle + side * change ) : fresh;
	bool run = Random( state ) % 100 < 60;
	float speed = run ? Uniform( state, 2.0f, 2.5f ) : Uniform( state, 0.8f, 1.4f );
	float bend = Uniform( state, -1.0472f, 1.0472f );
	p.turn = Random( state ) % 2 ? bend : 0.0f;
	p.name = run ? "run" : "walk";
	b3CosSin cs = b3ComputeCosSin( *angle );
	p.velocity = (b3Vec3){ speed * cs.sine, 0.0f, speed * cs.cosine };
	*angle = Wrap( *angle + p.turn );
	*moving = true;
	return p;
}

static int Run( const Part* parts, int count, int threads, uint32_t* hash, bool report )
{
	Scene s;
	if ( CreateScene( &s, 1, threads ) == 0 )
	{
		return 0;
	}
	Watch all = { 0 };
	all.slides = malloc( sizeof( float ) * MOST_UPDATES );
	int switchesBefore = 0;
	pushState = pushSeed;
	pushClock = 0.0f;
	pushNext = Uniform( &pushState, pushSoonest, pushLatest );
	pushedAt = -1.0f;
	for ( int p = 0; p < count; ++p )
	{
		Watch w = { 0 };
		w.slides = malloc( sizeof( float ) * MOST_UPDATES );
		RunPart( &s, parts + p, &w, 0.0f );
		nbFigureInfo info = nbFigure_GetInfo( s.figures[0] );
		int switches = info.matchSwitches - switchesBefore;
		switchesBefore = info.matchSwitches;
		if ( report )
		{
			Report( parts[p].name, &w, switches );
		}
		all.updates += w.updates;
		all.past += w.past;
		all.jolt = fmaxf( all.jolt, w.jolt );
		all.speedOff += w.speedOff;
		all.acrossOff += w.acrossOff;
		all.steady += w.steady;
		all.fell += w.fell;
		all.falls += w.falls;
		all.error += w.error;
		all.worst = fmaxf( all.worst, w.worst );
		all.tracked += w.tracked;
		all.pushes += w.pushes;
		all.pushFalls += w.pushFalls;
		for ( int k = 0; k < w.slideCount && all.slideCount < MOST_UPDATES; ++k )
		{
			all.slides[all.slideCount++] = w.slides[k];
		}
		free( w.slides );
	}
	if ( report )
	{
		all.reached = -1.0f;
		all.faced = -1.0f;
		Report( "all", &all, switchesBefore );
	}
	free( all.slides );
	*hash = Hash( &s );
	DestroyScene( &s );
	return 1;
}

// Thirteen numbers of every bone of the figure as it is now, the velocity that of the origin of the bone, where Box3D
// has that of its center of mass, as nebenan_gait_check records them
static void Record( nbFigureId figure, float* out )
{
	for ( int i = 0; i < BONES; ++i )
	{
		b3BodyId body = nbFigure_GetBody( figure, i );
		b3WorldTransform t = b3Body_GetTransform( body );
		b3Vec3 spin = b3Body_GetAngularVelocity( body );
		b3Vec3 arm = b3SubPos( b3Body_GetWorldCenter( body ), t.p );
		b3Vec3 velocity = b3Sub( b3Body_GetLinearVelocity( body ), b3Cross( spin, arm ) );
		float row[BODY] = { (float)t.p.x, (float)t.p.y, (float)t.p.z, t.q.v.x, t.q.v.y, t.q.v.z, t.q.s,
							velocity.x,	  velocity.y,	velocity.z,	  spin.x,  spin.y,	spin.z };
		memcpy( out + BODY * i, row, sizeof( row ) );
	}
}

static int Write( const char* path, const float* frames, int count )
{
	FILE* file = fopen( path, "wb" );
	if ( file == NULL )
	{
		return 0;
	}
	int head[3] = { 1, BONES, count };
	float rate = (float)RATE, ground = 0.0f;
	fwrite( "NBMOTION", 1, 8, file );
	fwrite( head, sizeof( int ), 3, file );
	fwrite( &rate, sizeof( float ), 1, file );
	fwrite( &ground, sizeof( float ), 1, file );
	fwrite( frames, sizeof( float ), (size_t)count * BONES * BODY, file );
	fclose( file );
	return 1;
}

// The fifth form: motions of the figure steered after the bank at random, for training 5 to learn on
// A part of the hard corpus: facing is where the figure faces after the part before and becomes where it faces after
// this one
static Part HardPart( uint32_t* state, float* facing )
{
	Part p = { "run", Uniform( state, 1.0f, 2.5f ), b3Vec3_zero, 0.0f, true, 0.0f };
	int kind = (int)( Random( state ) % 10 );
	float side = Random( state ) % 2 ? 1.0f : -1.0f;
	float angle;
	if ( kind < 3 )
	{
		angle = *facing + side * Uniform( state, 2.1f, PI );
	}
	else if ( kind == 3 )
	{
		angle = *facing + side * Uniform( state, 1.05f, 2.1f );
	}
	else if ( kind < 6 )
	{
		p.name = "stand";
		p.seconds = Uniform( state, 0.6f, 1.5f );
		p.heading = *facing + Uniform( state, -1.0f, 1.0f );
		p.faceVelocity = false;
		*facing = p.heading;
		return p;
	}
	else if ( kind < 8 )
	{
		angle = Uniform( state, -PI, PI );
	}
	else
	{
		float speed = Uniform( state, 0.3f, 1.2f );
		b3CosSin go = b3ComputeCosSin( *facing + side * Uniform( state, 0.6f, 2.8f ) );
		p.name = "held";
		p.seconds = Uniform( state, 1.0f, 2.5f );
		p.heading = *facing;
		p.faceVelocity = false;
		p.velocity = (b3Vec3){ speed * go.sine, 0.0f, speed * go.cosine };
		return p;
	}
	float speed = kind < 6 ? Uniform( state, 1.6f, 2.5f ) : Uniform( state, 0.3f, 2.5f );
	b3CosSin cs = b3ComputeCosSin( angle );
	p.name = speed < 1.4f ? "walk" : "run";
	p.velocity = (b3Vec3){ speed * cs.sine, 0.0f, speed * cs.cosine };
	*facing = angle;
	return p;
}

static int Corpus( const char* dir, int count, float seconds, uint32_t seed, bool hard, bool pad )
{
	int steps = (int)( seconds * RATE + 0.5f );
	float* frames = malloc( sizeof( float ) * (size_t)( steps + 1 ) * BONES * BODY );
	int written = 0;
	for ( int m = 0; m < count; ++m )
	{
		Scene s;
		if ( CreateScene( &s, 1, 1 ) == 0 )
		{
			printf( "the figure could not be made\n" );
			free( frames );
			return 1;
		}
		nbFigureId f = s.figures[0];
		Record( f, frames );
		int frame = 1;
		bool animated = true;
		float stood = 0.0f, walked = 0.0f, ran = 0.0f, held = 0.0f, facing = 0.0f, angle = 0.0f;
		bool moving = false;
		while ( frame <= steps && animated )
		{
			Part part = pad ? PadPart( &seed, &angle, &moving ) : hard ? HardPart( &seed, &facing ) : RandomPart( &seed );
			float* share = strcmp( part.name, "stand" ) == 0 ? &stood
						   : strcmp( part.name, "walk" ) == 0 ? &walked
						   : strcmp( part.name, "run" ) == 0  ? &ran
															  : &held;
			int partSteps = (int)( part.seconds * RATE + 0.5f );
			for ( int k = 0; k < partSteps && frame <= steps && animated; ++k )
			{
				// A part of pad bends its way as it goes, as in RunPart
				b3Vec3 velocity = part.velocity;
				if ( part.turn != 0.0f )
				{
					b3CosSin cs = b3ComputeCosSin( part.turn * (float)k / RATE / part.seconds );
					velocity = (b3Vec3){ cs.cosine * part.velocity.x + cs.sine * part.velocity.z, 0.0f,
										 -cs.sine * part.velocity.x + cs.cosine * part.velocity.z };
				}
				nbSteer steer = { velocity, part.heading, part.faceVelocity, false };
				nbFigure_Steer( f, &steer );
				nbWorld_Step( s.world, 1.0f / RATE, 4 );
				animated = nbFigure_GetState( f ) == nb_figureAnimated;
				if ( animated )
				{
					Record( f, frames + (size_t)frame * BONES * BODY );
					frame += 1;
					*share += 1.0f / RATE;
				}
			}
		}
		char path[1024];
		snprintf( path, sizeof( path ), "%s/library_bank_%03d.bin", dir, m );
		if ( frame > RATE && Write( path, frames, frame ) )
		{
			written += 1;
		}
		printf( "%s: %d frames, standing and turning %.0f s, walking %.0f s, running %.0f s, heading held %.0f s%s\n", path,
				frame, (double)stood, (double)walked, (double)ran, (double)held, animated ? "" : ", left its animation" );
		DestroyScene( &s );
	}
	free( frames );
	printf( "%d of %d motions written\n", written, count );
	nbDestroyMotionBank( bank );
	return written == count ? 0 : 1;
}

// How fast a foot that stands slides in the recordings of the bank themselves, played frame by frame on the bones of
// the humanoid of 1.8 m: the measure the figure that walks after the bank is held to
static int Raw( void )
{
	nbBoneDef bones[BONES];
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, BONES );
	nbMotionBankInfo info = nbMotionBank_GetInfo( bank );
	float* slides = malloc( sizeof( float ) * 2 * (size_t)info.frameCount );
	int count = 0;
	for ( int m = 0; m < info.motionCount; ++m )
	{
		int start = nbMotionBank_GetMotionStart( bank, m ), frames = nbMotionBank_GetMotionFrames( bank, m );
		b3Vec3 before[2] = { b3Vec3_zero, b3Vec3_zero };
		bool downBefore[2] = { false, false };
		for ( int i = 0; i < frames; ++i )
		{
			b3Quat pose[BONES];
			b3Transform root;
			bool down[2];
			nbMotionBank_GetFrame( bank, start + i, pose, BONES, &root, down );
			b3Vec3 p[BONES];
			b3Quat q[BONES];
			for ( int b = 0; b < BONES; ++b )
			{
				int up = bones[b].parent;
				if ( up < 0 )
				{
					p[b] = root.p;
					q[b] = root.q;
					continue;
				}
				q[b] = b3NormalizeQuat( b3MulQuat( q[up], b3MulQuat( bones[b].restTransform.q, pose[b] ) ) );
				p[b] = b3Add( p[up], b3RotateVector( q[up], bones[b].restTransform.p ) );
			}
			for ( int k = 0; k < 2; ++k )
			{
				int foot = k == 0 ? nb_humanoidFootLeft : nb_humanoidFootRight;
				b3Vec3 c = b3Add( p[foot], b3RotateVector( q[foot], bones[foot].center ) );
				if ( down[k] && downBefore[k] )
				{
					b3Vec3 d = b3Sub( c, before[k] );
					slides[count++] = sqrtf( d.x * d.x + d.z * d.z ) * info.frameRate;
				}
				before[k] = c;
				downBefore[k] = down[k];
			}
		}
	}
	float slide50 = Percentile( slides, count, 0.5f );
	float slide95 = Percentile( slides, count, 0.95f );
	printf( "raw      slides %.3f / %.3f m/s over %d frames of standing feet\n", (double)slide50, (double)slide95, count );
	free( slides );
	return 0;
}

int main( int argc, char** argv )
{
	int a = 1;
	if ( a < argc && strcmp( argv[a], "--preview" ) == 0 )
	{
		usePreview = true;
		++a;
	}
	while ( a + 1 < argc && strcmp( argv[a], "--track" ) == 0 )
	{
		FILE* file = fopen( argv[a + 1], "rb" );
		if ( file == NULL )
		{
			printf( "no file %s\n", argv[a + 1] );
			return 1;
		}
		fseek( file, 0, SEEK_END );
		long size = ftell( file );
		fseek( file, 0, SEEK_SET );
		unsigned char* bytes = malloc( (size_t)size );
		size_t got = fread( bytes, 1, (size_t)size, file );
		fclose( file );
		tracker = got == (size_t)size ? nbCreateTracker( bytes, (size_t)size ) : NULL;
		free( bytes );
		if ( tracker == NULL )
		{
			printf( "the library does not take %s\n", argv[a + 1] );
			return 1;
		}
		a += 2;
	}
	if ( a + 1 < argc && strcmp( argv[a], "--bank" ) == 0 )
	{
		FILE* file = fopen( argv[a + 1], "rb" );
		if ( file == NULL )
		{
			printf( "no file %s\n", argv[a + 1] );
			return 1;
		}
		fseek( file, 0, SEEK_END );
		long size = ftell( file );
		fseek( file, 0, SEEK_SET );
		unsigned char* bytes = malloc( (size_t)size );
		size_t got = fread( bytes, 1, (size_t)size, file );
		fclose( file );
		bank = got == (size_t)size ? nbCreateMotionBank( bytes, (size_t)size ) : NULL;
		free( bytes );
		if ( bank == NULL )
		{
			printf( "the library does not take %s\n", argv[a + 1] );
			return 1;
		}
		a += 2;
	}
	if ( a + 3 < argc && strcmp( argv[a], "--push" ) == 0 )
	{
		pushAcross = (float)atof( argv[a + 1] );
		pushUp = (float)atof( argv[a + 2] );
		pushSpin = (float)atof( argv[a + 3] );
		pushing = tracker != NULL;
		if ( pushing == false )
		{
			printf( "--push needs --track: only a figure the network drives is pushed\n" );
			return 1;
		}
		a += 4;
		char* end = NULL;
		if ( a + 1 < argc && ( strtod( argv[a], &end ), end != argv[a] && *end == 0 ) )
		{
			pushSoonest = (float)atof( argv[a] );
			pushLatest = (float)atof( argv[a + 1] );
			a += 2;
		}
		if ( pushSoonest <= 0.0f || pushLatest < pushSoonest )
		{
			printf( "--push: SOONEST above 0 and LATEST not below it\n" );
			return 1;
		}
	}
	if ( a >= argc )
	{
		printf( "nebenan_match_check [--preview] [--track TRACKER] [--bank FILE] [--push ACROSS UP SPIN [SOONEST LATEST]] "
				"program [walk [run]] | random COUNT SECONDS [SEED] | pad COUNT SECONDS [SEED] | cost FIGURES SECONDS [SEED] | raw | "
				"corpus DIR COUNT SECONDS [SEED [hard|pad]]\n" );
		return 1;
	}

	Part parts[4096];
	int count = 0;
	if ( strcmp( argv[a], "raw" ) == 0 && bank != NULL )
	{
		int result = Raw();
		nbDestroyMotionBank( bank );
		return result;
	}
	if ( strcmp( argv[a], "corpus" ) == 0 && a + 3 < argc && bank != NULL && tracker == NULL )
	{
		return Corpus( argv[a + 1], atoi( argv[a + 2] ), (float)atof( argv[a + 3] ),
					   a + 4 < argc ? (uint32_t)atoi( argv[a + 4] ) : 1u, a + 5 < argc && strcmp( argv[a + 5], "hard" ) == 0,
					   a + 5 < argc && strcmp( argv[a + 5], "pad" ) == 0 );
	}
	if ( strcmp( argv[a], "program" ) == 0 )
	{
		float walk = a + 1 < argc ? (float)atof( argv[a + 1] ) : 0.8f;
		float run = a + 2 < argc ? (float)atof( argv[a + 2] ) : 1.4f;
		for ( int p = 0; p < PROGRAM_COUNT; ++p )
		{
			parts[count] = program[p];
			float share = strcmp( program[p].name, "run" ) == 0 ? run : walk;
			parts[count].velocity = b3MulSV( share, program[p].velocity );
			count += 1;
		}
	}
	else if ( strcmp( argv[a], "random" ) == 0 && a + 2 < argc )
	{
		int motions = atoi( argv[a + 1] );
		float seconds = (float)atof( argv[a + 2] );
		uint32_t seed = a + 3 < argc ? (uint32_t)atoi( argv[a + 3] ) : 1u;
		pushSeed = seed ^ 0x9e3779b9u;
		for ( int m = 0; m < motions; ++m )
		{
			float t = 0.0f;
			while ( t < seconds && count < 4096 )
			{
				parts[count] = RandomPart( &seed );
				t += parts[count].seconds;
				count += 1;
			}
		}
	}
	else if ( strcmp( argv[a], "pad" ) == 0 && a + 2 < argc )
	{
		int motions = atoi( argv[a + 1] );
		float seconds = (float)atof( argv[a + 2] );
		uint32_t seed = a + 3 < argc ? (uint32_t)atoi( argv[a + 3] ) : 1u;
		pushSeed = seed ^ 0x9e3779b9u;
		float angle = 0.0f;
		bool moving = false;
		for ( int m = 0; m < motions; ++m )
		{
			float t = 0.0f;
			while ( t < seconds && count < 4096 )
			{
				parts[count] = PadPart( &seed, &angle, &moving );
				t += parts[count].seconds;
				count += 1;
			}
		}
	}
	else if ( strcmp( argv[a], "cost" ) == 0 && a + 2 < argc )
	{
		int figures = b3ClampInt( atoi( argv[a + 1] ), 1, 64 );
		float seconds = (float)atof( argv[a + 2] );
		uint32_t seed = a + 3 < argc ? (uint32_t)atoi( argv[a + 3] ) : 1u;
		Scene s;
		if ( CreateScene( &s, figures, 1 ) == 0 )
		{
			return 1;
		}
		int steps = (int)( seconds * RATE );
		Part current[64];
		float left[64] = { 0 };
		double total = 0.0;
		for ( int step = 0; step < steps; ++step )
		{
			for ( int i = 0; i < figures; ++i )
			{
				if ( left[i] <= 0.0f )
				{
					current[i] = RandomPart( &seed );
					left[i] = current[i].seconds;
				}
				left[i] -= 1.0f / RATE;
				nbSteer steer = { current[i].velocity, current[i].heading, current[i].faceVelocity, false };
				nbFigure_Steer( s.figures[i], &steer );
			}
			uint64_t ticks = b3GetTicks();
			nbWorld_Step( s.world, 1.0f / RATE, 4 );
			total += 1.0e-3 * (double)b3GetMilliseconds( ticks );
		}
		printf( "%d figures %s, %.3f ms a step of the world on one thread\n", figures,
				bank != NULL ? "after the bank" : "with the gait",
				1000.0 * total / steps );
		DestroyScene( &s );
		nbDestroyMotionBank( bank );
		return 0;
	}
	else
	{
		printf( "unknown form\n" );
		return 1;
	}

	uint32_t one, again, four;
	if ( Run( parts, count, 1, &one, true ) == 0 || Run( parts, count, 1, &again, false ) == 0 ||
		 Run( parts, count, 4, &four, false ) == 0 )
	{
		printf( "the figure could not be made\n" );
		return 1;
	}
	printf( "bones at the end 0x%08x, again 0x%08x, with four threads 0x%08x: %s\n", one, again, four,
			one == again && one == four ? "the same" : "NOT the same" );
	nbDestroyMotionBank( bank );
	return one == again && one == four ? 0 : 1;
}

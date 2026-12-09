// gait_check.c: the motion of a steered humanoid of the library recorded as files for nebenan_track_check and for the
// training, F99 in the roadmap: whether a network trained by ProtoMotions follows the gait of the library, and motions
// of that gait to train it on.
//   nebenan_gait_check DIR [--match MOTIONS] [--track TRACKER [--falls]] [walk [run]]
//   nebenan_gait_check DIR [--match MOTIONS] [--track TRACKER [--falls]] --corpus COUNT SECONDS [SEED]
//   nebenan_gait_check DIR [--match MOTIONS] [--track TRACKER] --turns
// With --match the figure moves by the recorded motions of the file export_motionbase.py writes instead of the gait of
// the library, see nbFigure_SetMotionBase. With --falls as well it tells for every fall of the tracked figure the
// motion it played and how far into it, the change to it before and how it was steered.
// The first: a steered figure on flat ground stands, walks, runs, stops, walks backward, to the side and round a bend,
// as a program steers it, at the speeds given in meters per second, by default those of the neutral style of 100STYLE
// that the network learned on first: 0.8 m/s walking and 1.4 running, backward three quarters and to the side 0.65 of
// the walk. DIR/gait_all.bin is all of it, and DIR/gait_<part>.bin each part from where it begins to where the next one
// begins.
// The second: COUNT motions of SECONDS each, DIR/library_gait_000.bin and on, in which the figure is steered at random,
// the same for the same SEED: it stands, turns on the spot, walks and runs where it faces, round bends, and goes to
// the side, backward and at a slant with its heading held, from 0.3 m/s up to 3.5, for 1.5 to 5 s each.
// Every bone is recorded at every step of 1/60 s: its place, rotation, the velocity of its origin and its angular
// velocity, in the format export_tracker.py writes (NBMOTION).
// With --track the figure follows its own animation with the network of the file export_tracker.py writes, see
// nbFigure_TrackAnimation: the animation steered as before runs as a ghost one decision ahead of the bones, which the
// network drives. Where it loses them by more than half a meter, where the training ends an episode, the figure falls,
// gets up and follows its animation again, as a game would have it. It tells for every part and every motion how far
// the bones were from where the decision before sent them, at worst and on average, how often the figure fell and when
// first. The files are then those of the tracked bones, DIR/tracked_<part>.bin and DIR/library_tracked_000.bin and on.
// Either way it tells how far the pose of the bones lies past what a body can do, see nbFigure_CheckPose: animated the
// pose of the gait itself, tracked that the network gives the bones.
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

typedef struct Part
{
	const char* name;
	float seconds;
	b3Vec3 velocity;
	float heading;
	bool faceVelocity;

	// how far the velocity turns about up over the part, radians, for a bend
	float turn;
} Part;

// The speeds of a part as shares of the walk and the run given, see main
static Part parts[] = {
	{ "stand", 3.0f, { 0.0f, 0.0f, 0.0f }, 0.0f, true, 0.0f },		{ "walk", 8.0f, { 0.0f, 0.0f, 1.0f }, 0.0f, true, 0.0f },
	{ "run", 6.0f, { 0.0f, 0.0f, 1.0f }, 0.0f, true, 0.0f },		{ "stop", 3.0f, { 0.0f, 0.0f, 0.0f }, 0.0f, true, 0.0f },
	{ "back", 6.0f, { 0.0f, 0.0f, -0.75f }, 0.0f, false, 0.0f },	{ "rest", 2.0f, { 0.0f, 0.0f, 0.0f }, 0.0f, false, 0.0f },
	{ "side", 6.0f, { 0.65f, 0.0f, 0.0f }, 0.0f, false, 0.0f },		{ "pause", 2.0f, { 0.0f, 0.0f, 0.0f }, 0.0f, false, 0.0f },
	{ "bend", 6.0f, { 0.0f, 0.0f, 1.0f }, 0.0f, true, 1.5707963f }, { "end", 3.0f, { 0.0f, 0.0f, 0.0f }, 0.0f, true, 0.0f },
};

#define PART_COUNT ( (int)( sizeof( parts ) / sizeof( parts[0] ) ) )

// The network the figure tracks its animation with, see --track
static nbTracker* tracker = NULL;

// The recorded motions the figure moves by instead of the gait of the library, see --match and nbFigure_SetMotionBase
static nbMotionBase* motionBase = NULL;

// Whether every fall of a tracked figure moving by recorded motions is told with the motion it played and the change
// to it before, see --falls
static bool reportFalls = false;

// How far the bones were from where the decisions sent them over the steps the figure tracked: at worst, all together,
// in how many steps; how often it fell and the first second of the run it fell, negative while it did not. And over
// every step, tracked or animated, the pose of the bones as the physics has it against what a body can do, see
// nbFigure_CheckPose: the joint farthest past its limits, in how many steps a joint lies more than a degree past, and
// the two bones that lie deepest in each other.
typedef struct Watch
{
	float worst, sum;
	int steps;
	int falls;
	float fell;
	float past;
	int pastBone;
	nbJointLimit pastLimit;
	int pastSteps;
	int checked;
	float depth;
	int depthA, depthB;
} Watch;

static void Watch_Reset( Watch* w )
{
	w->worst = 0.0f;
	w->sum = 0.0f;
	w->steps = 0;
	w->falls = 0;
	w->fell = -1.0f;
	w->past = 0.0f;
	w->pastBone = -1;
	w->pastLimit = nb_limitNone;
	w->pastSteps = 0;
	w->checked = 0;
	w->depth = 0.0f;
	w->depthA = -1;
	w->depthB = -1;
}

static void Watch_Check( Watch* w, const nbPoseCheck* check )
{
	w->checked += 1;
	if ( check->bone >= 0 && check->past > w->past )
	{
		w->past = check->past;
		w->pastBone = check->bone;
		w->pastLimit = check->limit;
	}
	w->pastSteps += check->bone >= 0 && check->past > PI / 180.0f;
	if ( check->boneA >= 0 && check->depth > w->depth )
	{
		w->depth = check->depth;
		w->depthA = check->boneA;
		w->depthB = check->boneB;
	}
}

static const char* limitNames[] = { "none",		   "upper swing x", "lower swing x", "upper swing y", "lower swing y",
									"upper angle", "lower angle",	"hinge axis",	 "cone" };

static void Watch_PrintPose( const Watch* w )
{
	if ( w->pastBone >= 0 )
	{
		printf( ", joints: bone %d %.1f deg past its %s, %d of %d steps more than a degree past", w->pastBone,
				(double)( w->past * 180.0f / PI ), limitNames[w->pastLimit], w->pastSteps, w->checked );
	}
	else
	{
		printf( ", joints: none past its limits in %d steps", w->checked );
	}
	if ( w->depthA >= 0 )
	{
		printf( ", bones %d and %d %.1f mm in each other", w->depthA, w->depthB, (double)( w->depth * 1000.0f ) );
	}
}

static void Watch_Add( Watch* w, float error )
{
	w->worst = error > w->worst ? error : w->worst;
	w->sum += error;
	w->steps += 1;
}

static void Watch_Fall( Watch* w, float seconds )
{
	w->falls += 1;
	if ( w->fell < 0.0f )
	{
		w->fell = seconds;
	}
}

static void Watch_Print( const Watch* w )
{
	printf( ", bones off by %.3f m at worst and %.3f on average", (double)w->worst,
			(double)( w->steps > 0 ? w->sum / (float)w->steps : 0.0f ) );
	if ( w->falls > 0 )
	{
		printf( ", fell %d times, first after %.2f s", w->falls, (double)w->fell );
	}
}

typedef struct Scene
{
	b3WorldId physics;
	nbWorldId world;
	nbFigureId figure;
	nbBoneDef bones[BONES];
	nbRigDef rig;

	// With --match and --falls: the recorded motion that plays and how far into it, and the change to it last seen,
	// see nbFigure_GetMotionMatch; motion is negative while none is known
	int motion, changes, fromMotion;
	float into, fromInto, changedAt;

	// With --falls: how far the farthest bone was from its place in every step of the last second tracked, see
	// nbFigure_GetTrackError, the newest at errors[( errorCount - 1 ) % RATE]
	float errors[RATE];
	int errorCount;
} Scene;

// A steered humanoid of 1.8 m and 74 kg, as the training has it, standing at the origin on flat ground facing +z
static int CreateScene( Scene* s )
{
	b3WorldDef worldDef = b3DefaultWorldDef();
	worldDef.enableSleep = false;
	s->physics = b3CreateWorld( &worldDef );
	b3BodyDef bodyDef = b3DefaultBodyDef();
	bodyDef.position = b3ToPos( ( b3Vec3 ){ 0.0f, -1.0f, 0.0f } );
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	shapeDef.baseMaterial.friction = 1.0f;
	b3BoxHull box = b3MakeBoxHull( 2000.0f, 1.0f, 2000.0f );
	b3CreateHullShape( b3CreateBody( s->physics, &bodyDef ), &shapeDef, &box.base );
	nbWorldDef def = nbDefaultWorldDef();
	def.physicsWorld = s->physics;
	s->world = nbCreateWorld( &def );

	float stand = nbMakeHumanoidBones( 1.8f, 74.0f, s->bones, BONES );
	s->motion = -1;
	s->changes = -1;
	s->fromMotion = -1;
	s->into = 0.0f;
	s->fromInto = 0.0f;
	s->changedAt = 0.0f;
	s->errorCount = 0;
	s->rig = nbDefaultRigDef();
	s->rig.bones = s->bones;
	s->rig.boneCount = BONES;
	nbFigureDef figureDef = nbDefaultFigureDef();
	figureDef.rig = &s->rig;
	figureDef.standHeight = stand;
	figureDef.steered = true;
	s->figure = nbCreateFigure( s->world, &figureDef );
	if ( nbFigure_IsValid( s->figure ) == false )
	{
		return 0;
	}
	if ( motionBase != NULL && nbFigure_SetMotionBase( s->figure, motionBase ) == false )
	{
		return 0;
	}
	return tracker == NULL || nbFigure_TrackAnimation( s->figure, tracker );
}

static void DestroyScene( Scene* s )
{
	nbDestroyWorld( s->world );
	b3DestroyWorld( s->physics );
}

// Thirteen numbers of every bone of the figure as it is now, the velocity that of the origin of the bone, where Box3D
// has that of its center of mass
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

static int Write( const char* path, const float* frames, int first, int count )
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
	fwrite( frames + (size_t)first * BONES * BODY, sizeof( float ), (size_t)count * BONES * BODY, file );
	fclose( file );
	printf( "%s: %d frames, %.2f s\n", path, count, (double)( count - 1 ) / RATE );
	return 1;
}

// One step as steered, the given seconds into the run; whether the figure is still in its animation. With --track it
// goes on after a fall: standing animated again it follows its animation again.
static int Step( Scene* s, b3Vec3 velocity, float heading, bool faceVelocity, float* out, Watch* part, Watch* all, float seconds )
{
	if ( tracker != NULL && nbFigure_GetState( s->figure ) == nb_figureAnimated )
	{
		nbFigure_TrackAnimation( s->figure, tracker );
	}
	bool tracked = nbFigure_GetState( s->figure ) == nb_figureTracked;
	nbSteer steer = { velocity, heading, faceVelocity, false };
	nbFigure_Steer( s->figure, &steer );
	nbWorld_Step( s->world, 1.0f / RATE, 4 );
	Record( s->figure, out );
	// a fallen figure is a ragdoll, which the limits of its joints hold as Box3D can; that is not what is measured here
	int state = nbFigure_GetState( s->figure );
	if ( state == nb_figureAnimated || state == nb_figureTracked )
	{
		nbPoseCheck check = nbFigure_CheckPose( s->figure, NULL, 0 );
		Watch_Check( part, &check );
		Watch_Check( all, &check );
	}
	if ( tracker == NULL )
	{
		return nbFigure_GetState( s->figure ) == nb_figureAnimated;
	}
	if ( tracked && nbFigure_GetState( s->figure ) == nb_figureTracked )
	{
		float error = nbFigure_GetTrackError( s->figure );
		Watch_Add( part, error );
		Watch_Add( all, error );
		s->errors[s->errorCount % RATE] = error;
		s->errorCount += 1;
		int motion = 0, searches = 0, changes = 0;
		float into = 0.0f;
		if ( reportFalls && nbFigure_GetMotionMatch( s->figure, &motion, &into, &searches, &changes ) )
		{
			if ( changes != s->changes )
			{
				s->fromMotion = s->motion;
				s->fromInto = s->into;
				s->changes = changes;
				s->changedAt = seconds;
			}
			s->motion = motion;
			s->into = into;
		}
	}
	else if ( tracked )
	{
		Watch_Fall( part, seconds );
		Watch_Fall( all, seconds );
		if ( reportFalls && s->motion >= 0 )
		{
			printf( "fall at %.2f s, %.2f s after the change from %s at %.2f s to %s, there at %.2f s; steered at %.2f m/s, "
					"heading %.2f, %s; farthest bone",
					(double)seconds, (double)( seconds - s->changedAt ),
					s->fromMotion >= 0 ? nbMotionBase_GetMotionName( motionBase, s->fromMotion ) : "-", (double)s->fromInto,
					nbMotionBase_GetMotionName( motionBase, s->motion ), (double)s->into, (double)b3Length( velocity ),
					(double)heading, faceVelocity ? "facing where it goes" : "heading held" );
			static const int back[] = { RATE, RATE / 2, RATE / 4, RATE / 10, 1 };
			for ( int k = 0; k < (int)( sizeof( back ) / sizeof( back[0] ) ); ++k )
			{
				if ( s->errorCount >= back[k] )
				{
					printf( " %.2f s before %.2f m", (double)back[k] / RATE, (double)s->errors[( s->errorCount - back[k] ) % RATE] );
				}
			}
			printf( "\n" );
		}
		// getting up starts the motions anew
		s->motion = -1;
		s->changes = -1;
		s->fromMotion = -1;
		s->errorCount = 0;
	}
	return 1;
}

static int Program( const char* dir, float walk, float run )
{
	for ( int p = 0; p < PART_COUNT; ++p )
	{
		float speed = strcmp( parts[p].name, "run" ) == 0 ? run : walk;
		parts[p].velocity = b3MulSV( speed, parts[p].velocity );
	}
	Scene s;
	if ( CreateScene( &s ) == 0 )
	{
		printf( "no figure\n" );
		return 1;
	}

	int total = 1;
	int starts[PART_COUNT + 1];
	for ( int p = 0; p < PART_COUNT; ++p )
	{
		starts[p] = total - 1;
		total += (int)( parts[p].seconds * RATE + 0.5f );
	}
	starts[PART_COUNT] = total - 1;
	float* frames = malloc( sizeof( float ) * (size_t)total * BONES * BODY );
	Record( s.figure, frames );
	int frame = 1;
	int fallen = 0;
	Watch all;
	Watch_Reset( &all );
	for ( int p = 0; p < PART_COUNT; ++p )
	{
		const Part* part = parts + p;
		int steps = starts[p + 1] - starts[p];
		Watch watch;
		Watch_Reset( &watch );
		for ( int k = 0; k < steps; ++k )
		{
			float along = part->turn * (float)k / (float)steps;
			b3Quat turn = b3MakeQuatFromAxisAngle( ( b3Vec3 ){ 0.0f, 1.0f, 0.0f }, along );
			int animated = Step( &s, b3RotateVector( turn, part->velocity ), part->heading, part->faceVelocity,
								 frames + (size_t)frame * BONES * BODY, &watch, &all, (float)frame / RATE );
			fallen = fallen || animated == 0;
			frame += 1;
		}
		b3Pos root = b3Body_GetPosition( nbFigure_GetBody( s.figure, 0 ) );
		// Tracking, the animation runs as a ghost on the ground under the figure and the figure no longer moves as its capsule
		b3Pos ground = nbFigure_GetFrame( s.figure ).p;
		printf( "part %s ends at %.2f %.2f %.2f, on the ground at %.2f %.2f %.2f", part->name, (double)root.x, (double)root.y,
				(double)root.z, (double)ground.x, (double)ground.y, (double)ground.z );
		if ( tracker == NULL )
		{
			printf( ", moving at %.2f m/s", (double)b3Length( nbFigure_GetInfo( s.figure ).moveVelocity ) );
		}
		else
		{
			Watch_Print( &watch );
		}
		int motion = 0, searches = 0, changes = 0;
		float into = 0.0f;
		if ( nbFigure_GetMotionMatch( s.figure, &motion, &into, &searches, &changes ) )
		{
			printf( ", playing %s at %.2f s, %d changes in %d searches so far", nbMotionBase_GetMotionName( motionBase, motion ),
					(double)into, changes, searches );
		}
		Watch_PrintPose( &watch );
		printf( "\n" );
	}
	if ( fallen )
	{
		printf( "the figure left its animation on the way\n" );
	}
	printf( "all of it" );
	if ( tracker != NULL )
	{
		Watch_Print( &all );
	}
	Watch_PrintPose( &all );
	printf( "\n" );

	const char* name = tracker != NULL ? "tracked" : "gait";
	char path[1024];
	snprintf( path, sizeof( path ), "%s/%s_all.bin", dir, name );
	int fine = Write( path, frames, 0, total );
	for ( int p = 0; p < PART_COUNT && fine; ++p )
	{
		snprintf( path, sizeof( path ), "%s/%s_%s.bin", dir, name, parts[p].name );
		fine = Write( path, frames, starts[p], starts[p + 1] - starts[p] + 1 );
	}

	free( frames );
	DestroyScene( &s );
	return fine && fallen == 0 ? 0 : 1;
}

// A random number from 0 to 1, the same sequence for the same seed
static float Random( uint64_t* state )
{
	*state = *state * 6364136223846793005ull + 1442695040888963407ull;
	return (float)( *state >> 40 ) / (float)( 1u << 24 );
}

static float Between( uint64_t* state, float low, float high )
{
	return low + ( high - low ) * Random( state );
}

// The heading the figure faces now, radians about up, zero facing +z
static float Heading( nbFigureId figure )
{
	b3Quat q = nbFigure_GetFrame( figure ).q;
	return 2.0f * atan2f( q.v.y, q.s );
}

static b3Vec3 Toward( float angle, float speed )
{
	return ( b3Vec3 ){ speed * sinf( angle ), 0.0f, speed * cosf( angle ) };
}

// The kinds of parts of a random program, to tell how each of them does over all motions
enum
{
	kindStand,
	kindTurn,
	kindWalk,
	kindRun,
	kindAside,
	kindCount
};

static const char* kindNames[kindCount] = { "standing", "turning on the spot", "walking", "running",
											"aside with the heading held" };

static int Corpus( const char* dir, int count, float seconds, uint64_t seed )
{
	int steps = (int)( seconds * RATE + 0.5f );
	float* frames = malloc( sizeof( float ) * (size_t)( steps + 1 ) * BONES * BODY );
	uint64_t state = seed * 2654435761ull + 1ull;
	int written = 0;
	int kept = 0;
	Watch everything;
	Watch_Reset( &everything );
	Watch kinds[kindCount];
	for ( int k = 0; k < kindCount; ++k )
	{
		Watch_Reset( kinds + k );
	}
	for ( int m = 0; m < count; ++m )
	{
		Scene s;
		if ( CreateScene( &s ) == 0 )
		{
			printf( "no figure\n" );
			free( frames );
			return 1;
		}
		Record( s.figure, frames );
		int frame = 1;
		int animated = 1;
		Watch watch;
		Watch_Reset( &watch );
		float walked = 0.0f, ran = 0.0f, stood = 0.0f, aside = 0.0f;
		while ( frame <= steps && animated )
		{
			// A part of the program: what the figure is steered to and for how long
			float length = Between( &state, 1.5f, 5.0f );
			float pick = Random( &state );
			float now = Heading( s.figure );
			b3Vec3 velocity = b3Vec3_zero;
			float heading = now, bend = 0.0f;
			bool face = true;
			float* share = &stood;
			int kind = kindStand;
			if ( pick < 0.15f )
			{
				// stand
				face = false;
			}
			else if ( pick < 0.25f )
			{
				// turn on the spot
				heading = now + Between( &state, -PI, PI );
				face = false;
				kind = kindTurn;
			}
			else if ( pick < 0.55f )
			{
				// walk where it faces, now and then round a bend
				float way = now + Between( &state, -0.75f * PI, 0.75f * PI );
				velocity = Toward( way, Between( &state, 0.3f, 1.6f ) );
				bend = Random( &state ) < 0.4f ? Between( &state, -0.5f * PI, 0.5f * PI ) : 0.0f;
				share = &walked;
				kind = kindWalk;
			}
			else if ( pick < 0.75f )
			{
				// run where it faces
				float way = now + Between( &state, -0.5f * PI, 0.5f * PI );
				velocity = Toward( way, Between( &state, 1.6f, 3.5f ) );
				bend = Random( &state ) < 0.4f ? Between( &state, -0.33f * PI, 0.33f * PI ) : 0.0f;
				share = &ran;
				kind = kindRun;
			}
			else
			{
				// to the side, backward or at a slant, its heading held
				face = false;
				velocity = Toward( now + Between( &state, 0.25f * PI, 1.75f * PI ), Between( &state, 0.3f, 1.2f ) );
				share = &aside;
				kind = kindAside;
			}
			int partSteps = (int)( length * RATE + 0.5f );
			for ( int k = 0; k < partSteps && frame <= steps && animated; ++k )
			{
				b3Quat turn = b3MakeQuatFromAxisAngle( ( b3Vec3 ){ 0.0f, 1.0f, 0.0f }, bend * (float)k / (float)partSteps );
				Watch both = watch;
				animated = Step( &s, b3RotateVector( turn, velocity ), heading, face, frames + (size_t)frame * BONES * BODY,
								 &watch, &everything, (float)frame / RATE );
				// what this step added, to the kind of the part
				Watch* into = kinds + kind;
				into->checked += watch.checked - both.checked;
				into->pastSteps += watch.pastSteps - both.pastSteps;
				into->steps += watch.steps - both.steps;
				into->sum += watch.sum - both.sum;
				into->falls += watch.falls - both.falls;
				if ( watch.past > both.past && watch.past > into->past )
				{
					into->past = watch.past;
					into->pastBone = watch.pastBone;
					into->pastLimit = watch.pastLimit;
				}
				if ( watch.depth > both.depth && watch.depth > into->depth )
				{
					into->depth = watch.depth;
					into->depthA = watch.depthA;
					into->depthB = watch.depthB;
				}
				frame += 1;
				*share += 1.0f / RATE;
			}
		}
		// A figure that left its animation is cut off before it did
		int length = animated ? frame : frame - 1;
		char path[1024];
		snprintf( path, sizeof( path ), "%s/library_%s_%03d.bin", dir, tracker != NULL ? "tracked" : "gait", m );
		if ( length > RATE && Write( path, frames, 0, length ) )
		{
			written += 1;
		}
		printf( "  standing and turning %.0f s, walking %.0f s, running %.0f s, aside %.0f s%s", (double)stood, (double)walked,
				(double)ran, (double)aside, animated ? "" : ", left its animation" );
		if ( tracker != NULL )
		{
			Watch_Print( &watch );
			kept += watch.falls == 0;
		}
		Watch_PrintPose( &watch );
		printf( "\n" );
		DestroyScene( &s );
	}
	free( frames );
	if ( tracker != NULL )
	{
		printf( "%d of %d motions without a fall", kept, count );
		Watch_Print( &everything );
	}
	else
	{
		printf( "all %d motions", count );
	}
	Watch_PrintPose( &everything );
	printf( "\n" );
	// The worst of a kind counts only where it was the worst of its motion so far, a lower bound
	for ( int k = 0; k < kindCount; ++k )
	{
		printf( "  %s, %.0f s", kindNames[k], (double)( (float)kinds[k].checked / RATE ) );
		if ( tracker != NULL )
		{
			printf( ", fell %d times", kinds[k].falls );
		}
		printf( ", %d steps with a joint more than a degree past its limits", kinds[k].pastSteps );
		if ( kinds[k].pastBone >= 0 )
		{
			printf( ", at least bone %d %.1f deg past its %s", kinds[k].pastBone, (double)( kinds[k].past * 180.0f / PI ),
					limitNames[kinds[k].pastLimit] );
		}
		printf( "\n" );
	}
	return written == count ? 0 : 1;
}

// The third: the figure stands a second and is steered to turn on the spot by 45, 90, 135 and 170 degrees each way, a
// new figure each time; how long until it faces within 10 degrees of the new heading and how fast its frame turned at
// most, over 4 s. Nothing is written.
static int Turns( void )
{
	static const float degrees[] = { 45.0f, 90.0f, 135.0f, 170.0f, -45.0f, -90.0f, -135.0f, -170.0f };
	float* frame = malloc( sizeof( float ) * BONES * BODY );
	int fallen = 0;
	for ( int d = 0; d < (int)( sizeof( degrees ) / sizeof( degrees[0] ) ); ++d )
	{
		Scene s;
		if ( CreateScene( &s ) == 0 )
		{
			printf( "no figure\n" );
			free( frame );
			return 1;
		}
		Watch watch, all;
		Watch_Reset( &watch );
		Watch_Reset( &all );
		bool animated = true;
		for ( int k = 0; k < RATE && animated; ++k )
		{
			animated = Step( &s, b3Vec3_zero, 0.0f, false, frame, &watch, &all, (float)k / RATE );
		}
		float want = degrees[d] * PI / 180.0f;
		float before = Heading( s.figure ), fastest = 0.0f, reached = -1.0f;
		for ( int k = 0; k < 4 * RATE && animated; ++k )
		{
			animated = Step( &s, b3Vec3_zero, want, false, frame, &watch, &all, 1.0f + (float)k / RATE );
			float now = Heading( s.figure );
			fastest = fmaxf( fastest, fabsf( atan2f( sinf( now - before ), cosf( now - before ) ) ) * RATE );
			before = now;
			if ( reached < 0.0f && fabsf( atan2f( sinf( want - now ), cosf( want - now ) ) ) < 10.0f * PI / 180.0f )
			{
				reached = (float)( k + 1 ) / RATE;
			}
		}
		printf( "%4.0f degrees: within 10 after %.2f s, at most %.0f degrees a second", (double)degrees[d], (double)reached,
				(double)( fastest * 180.0f / PI ) );
		if ( tracker != NULL )
		{
			Watch_Print( &watch );
		}
		printf( "%s\n", animated ? "" : ", left its animation" );
		fallen += watch.falls;
		DestroyScene( &s );
	}
	free( frame );
	return fallen == 0 ? 0 : 1;
}

static unsigned char* ReadFile( const char* path, size_t* size )
{
	FILE* file = fopen( path, "rb" );
	if ( file == NULL )
	{
		return NULL;
	}
	fseek( file, 0, SEEK_END );
	long length = ftell( file );
	fseek( file, 0, SEEK_SET );
	unsigned char* data = length > 0 ? malloc( (size_t)length ) : NULL;
	*size = data != NULL && fread( data, 1, (size_t)length, file ) == (size_t)length ? (size_t)length : 0;
	fclose( file );
	return data;
}

int main( int argc, char** argv )
{
	if ( argc < 2 )
	{
		printf( "nebenan_gait_check DIR [--match MOTIONS] [--track TRACKER [--falls]] [walk [run]] | DIR [--match MOTIONS] "
				"[--track TRACKER [--falls]] --corpus COUNT SECONDS [SEED] | DIR [--match MOTIONS] [--track TRACKER] "
				"--turns: the gait of the library as motions for nebenan_track_check and the training, or followed by the "
				"network of TRACKER; or how fast the figure turns on the spot\n" );
		return 1;
	}
	const char* dir = argv[1];
	char** args = argv + 2;
	int count = argc - 2;
	if ( count > 1 && strcmp( args[0], "--match" ) == 0 )
	{
		size_t size = 0;
		unsigned char* data = ReadFile( args[1], &size );
		motionBase = data != NULL ? nbCreateMotionBase( data, size ) : NULL;
		free( data );
		if ( motionBase == NULL )
		{
			printf( "%s is no file of motions for the humanoid of the library\n", args[1] );
			return 1;
		}
		args += 2;
		count -= 2;
	}
	if ( count > 1 && strcmp( args[0], "--track" ) == 0 )
	{
		size_t size = 0;
		unsigned char* data = ReadFile( args[1], &size );
		tracker = data != NULL ? nbCreateTracker( data, size ) : NULL;
		free( data );
		if ( tracker == NULL )
		{
			printf( "%s is no network for the humanoid of the library\n", args[1] );
			return 1;
		}
		args += 2;
		count -= 2;
	}
	if ( count > 0 && strcmp( args[0], "--falls" ) == 0 )
	{
		reportFalls = true;
		args += 1;
		count -= 1;
	}
	int result;
	if ( count > 2 && strcmp( args[0], "--corpus" ) == 0 )
	{
		result = Corpus( dir, atoi( args[1] ), (float)atof( args[2] ), count > 3 ? (uint64_t)atoll( args[3] ) : 1u );
	}
	else if ( count > 0 && strcmp( args[0], "--turns" ) == 0 )
	{
		result = Turns();
	}
	else
	{
		result = Program( dir, count > 0 ? (float)atof( args[0] ) : 0.8f, count > 1 ? (float)atof( args[1] ) : 1.4f );
	}
	if ( tracker != NULL )
	{
		nbDestroyTracker( tracker );
	}
	nbDestroyMotionBase( motionBase );
	return result;
}

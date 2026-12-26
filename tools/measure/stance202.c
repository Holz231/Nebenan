// stance202.c: a steered humanoid whose idle clip stands in another stance than the gait walks from, as the clip of a
// fighting stance does: a foot back, the feet wider, a foot turned out, the pelvis lower, back and turned. It stands,
// walks and stops, beside a humanoid with the idle clip of the library that is steered the same, and one line of JSON
// says how the two differ. stance202 back:ahead:wide:out:drop:rootBack:yaw:side speed:angle:face [name]
//   back, ahead   how far one foot stands back and the other ahead, meters
//   wide          how much farther from the middle each foot stands, meters
//   out           how far the foot that stands back is turned out, degrees
//   drop          how much lower the pelvis stands, meters; more where the legs would not reach
//   rootBack      how far the pelvis stands back, meters
//   yaw           how far the pelvis is turned toward the foot that stands back, degrees
//   side          0 the left foot stands back, 1 the right
//   speed, angle  how fast it walks, m/s, and where, degrees from ahead toward its left
//   face          1 it faces where it walks, 0 it keeps its heading
// UPPER=1, round 206: trunk, head and arms of the stance are those of the fighting stance of the demo,
// demo/fight_idle.h, and move as it does, its guard up. handOff and headOff say how far hands and head are, while it
// walks, from those of a humanoid that stands in the same stance with the upper body of the library (it lifts the same
// foot first, and so its arms swing in step), handBack how far the hands are from the clip in the end, handJolt how
// much a hand changes its way from one update to the next and handJoltRef the same of that other humanoid, all in the
// frame, in millimeters.
// CLIP=aggro, round 215: the idle clip is the aggressive stance of the demo, demo/aggro_idle.h, as it is; the stance
// given is not used, and the feet and knees in the end are measured against the first keyframe of that clip.
// GAIT=walk, round 215: the figure walks after the clip of demo/normal_walk.h and runs after the gait of the library
// recorded at 4.8 m/s, see nbFigureDef::gaitClips, as the demo has it with "Normaler Gang". GAIT=rec, round 240: it
// walks and runs after the clips of demo/recorded_walk.h and demo/recorded_run.h. CLIP=fight, round 240: the idle clip
// is the fighting stance of the demo, demo/fight_idle.h, as it is.
// GAIT=lib, round 244: it walks and runs after clips the library makes itself, its own gait recorded at 1.6 and 4.8
// m/s, see nbMakeHumanoidGaitClip. GAIT=kick: the same with each knee bent farther in the middle of the swing of its
// foot, by KICK degrees in the faster clip, 30 without it, and a third of that in the slower one, so the heel comes up
// as no gait of the library has it: a clip whose legs differ from the gait, made of nothing but the library.
// GAIT=style, round 245: the same clips changed as style245.h says, with KICK, LIFT and TOE in degrees for the faster
// clip, WALK times as much for the slower one, a third without it, and SHIFT in milliseconds for the marks of both. The
// line then ends with clipKneeRise, how much harder the knee of a changed clip changes its way from one keyframe to the
// next than that of the clip as the library made it, in mm, the most of both clips, and clipUnder, how far the sole of
// a changed clip gets under where it is lowest while the foot stands, in mm.
// PEAK=1, round 231, built with -DPEAK and the headers of src: for a walk with a change of speed, what the leg does
// whose shin jolts hardest in the second after the figure is steered off, one line of JSON instead of the other
// measures. The bones show a pose one update late, so the swing of the pose under the jolt is that of the update
// before.
// HUMAN=1, round 234, built with -DHUMAN: whether the poses of both figures are ones a person can take, update for
// update over the whole run, one line of JSON instead of the other measures, see human234.h: each joint past the
// limits of its bone and the bones in each other, by the pose check of the library, see nbFigure_CheckPose, how fast
// the joints turn, and the zero moment point outside the soles. With HUMANTRACE=1, round 235, it prints for every
// update the joint that lies farthest past and the pair that lies deepest on stderr.
#include "nebenan/nebenan.h"
#ifdef PEAK
#include "figure.h"
#include "world.h"
#endif
#ifdef HUMAN
#include "human234.h"
#endif
#include "style245.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "aggro_idle.h"
#include "fight_idle.h"
#include "normal_walk.h"
#include "recorded_run.h"
#include "recorded_walk.h"
#include "style_run.h"
#include "style_walk.h"

#define N nb_humanoidBoneCount
#define HZ 60
#define STAND 30
#define WALK 240
#define REST 180
#define STEPS ( STAND + WALK + REST )

typedef struct Scene
{
	b3WorldId physics;
	nbWorldId world;
	nbFigureId figure;
} Scene;

typedef struct Track
{
	b3Vec3 pelvis[STEPS], knee[2][STEPS], ankle[2][STEPS], frame[STEPS];
	b3Vec3 corner[2][4][STEPS];
	// Hands and head in the frame
	b3Vec3 hand[2][STEPS], head[STEPS];
	// The rotation of the frame in the end
	b3Quat faces;
#ifdef PEAK
	// Whether each foot swings and how far along its swing it is, in every update
	int swings[2][STEPS];
	float along[2][STEPS];
#endif
#ifdef HUMAN
	// Every bone in every update, and the pose check of the library
	b3Transform bone[STEPS][N];
	nbPoseCheck check[STEPS];
#endif
} Track;

static nbBoneDef bones[N];
// With GAIT=walk, the clips of the gait of the figure that is measured
static nbGaitClipDef gaitClips[2];
static int gaitClipCount;

static b3Quat FromAxes( b3Vec3 x, b3Vec3 y )
{
	b3Matrix3 m = { x, y, b3Cross( x, y ) };
	return b3NormalizeQuat( b3MakeQuatFromMatrix( &m ) );
}

// The bones of a pose in the frame of the figure
static void Pose( const b3Quat* rotations, b3Transform root, b3Transform* out )
{
	out[0] = root;
	for ( int i = 1; i < N; ++i )
	{
		b3Transform local = { bones[i].restTransform.p, b3NormalizeQuat( b3MulQuat( bones[i].restTransform.q, rotations[i] ) ) };
		out[i] = b3MulTransforms( out[bones[i].parent], local );
	}
}

// The bend of a knee of a pose, the angle between thigh and shin, as its cosine: smaller the farther it is bent
static float KneeCosine( const b3Transform* pose, int shin )
{
	b3Vec3 thigh = b3Normalize( b3Sub( pose[shin].p, pose[shin - 1].p ) );
	return b3Dot( thigh, b3Normalize( b3Sub( pose[shin + 1].p, pose[shin].p ) ) );
}

// Bend each knee of a clip of the gait farther by up to kick in the middle of the swing of its foot, about the axis of
// its hinge the way that bends it, see GAIT=kick
static void KickClip( const nbGaitClipDef* gait, b3Quat* rotations, float kick )
{
	const nbKeyframe* keys = gait->clip.keyframes;
	int count = gait->clip.keyframeCount;
	float cycle = keys[count - 1].time - keys[0].time;
	for ( int k = 0; k < 2; ++k )
	{
		int shin = nb_humanoidShinLeft + 3 * k;
		float swing = gait->footDown[k] - gait->footUp[k];
		swing -= cycle * floorf( swing / cycle );
		for ( int i = 0; i < count; ++i )
		{
			float since = keys[i].time - keys[0].time - gait->footUp[k];
			since -= cycle * floorf( since / cycle );
			if ( since > swing )
			{
				continue;
			}
			float s = sinf( B3_PI * since / swing );
			b3Quat* q = rotations + i * N + shin;
			b3Quat kept = *q;
			b3Transform before[N], after[N];
			Pose( keys[i].rotations, keys[i].root, before );
			*q = b3NormalizeQuat( b3MulQuat( kept, b3MakeQuatFromAxisAngle( b3Vec3_axisX, kick * s * s ) ) );
			Pose( keys[i].rotations, keys[i].root, after );
			if ( KneeCosine( after, shin ) > KneeCosine( before, shin ) )
			{
				*q = b3NormalizeQuat( b3MulQuat( kept, b3MakeQuatFromAxisAngle( b3Vec3_axisX, -kick * s * s ) ) );
			}
		}
	}
}

// The legs of a pose reach for two ankles in the frame, the knees toward where the feet point
static void ReachLegs( b3Quat* rotations, b3Transform root, const b3Vec3* ankles, const b3Quat* feet, const float* yaws )
{
	for ( int k = 0; k < 2; ++k )
	{
		int thigh = k == 0 ? nb_humanoidThighLeft : nb_humanoidThighRight;
		float upper = b3Length( bones[thigh + 1].restTransform.p ), lower = b3Length( bones[thigh + 2].restTransform.p );
		b3Vec3 hip = b3TransformPoint( root, bones[thigh].restTransform.p );
		b3Vec3 leg = b3Sub( ankles[k], hip );
		float distance = b3Length( leg );
		b3Vec3 axis = b3MulSV( 1.0f / distance, leg );
		float along = ( upper * upper - lower * lower + distance * distance ) / ( 2.0f * distance );
		float out = sqrtf( fmaxf( upper * upper - along * along, 0.0f ) );
		b3Vec3 side = { sinf( yaws[k] ), 0.0f, cosf( yaws[k] ) };
		b3Vec3 bend = b3Normalize( b3MulSub( side, b3Dot( side, axis ), axis ) );
		b3Vec3 knee = b3Add( hip, b3Add( b3MulSV( along, axis ), b3MulSV( out, bend ) ) );
		b3Vec3 down = b3Normalize( b3Sub( knee, hip ) );
		b3Vec3 hinge = b3Normalize( b3Cross( down, bend ) );
		b3Quat thighQ = FromAxes( hinge, down );
		b3Quat shinQ = FromAxes( hinge, b3Normalize( b3Sub( ankles[k], knee ) ) );
		rotations[thigh] = b3NormalizeQuat( b3InvMulQuat( b3MulQuat( root.q, bones[thigh].restTransform.q ), thighQ ) );
		rotations[thigh + 1] = b3NormalizeQuat( b3InvMulQuat( b3MulQuat( thighQ, bones[thigh + 1].restTransform.q ), shinQ ) );
		rotations[thigh + 2] = b3NormalizeQuat( b3InvMulQuat( b3MulQuat( shinQ, bones[thigh + 2].restTransform.q ), feet[k] ) );
	}
}

static Scene MakeScene( float stand, const nbClipDef* idle )
{
	Scene s;
	b3WorldDef worldDef = b3DefaultWorldDef();
	s.physics = b3CreateWorld( &worldDef );
	b3BodyDef bodyDef = b3DefaultBodyDef();
	bodyDef.position = b3ToPos( ( b3Vec3 ){ 0.0f, -1.0f, 0.0f } );
	b3BodyId ground = b3CreateBody( s.physics, &bodyDef );
	b3BoxHull box = b3MakeBoxHull( 50.0f, 1.0f, 50.0f );
	b3ShapeDef shapeDef = b3DefaultShapeDef();
	b3CreateHullShape( ground, &shapeDef, &box.base );
	nbWorldDef def = nbDefaultWorldDef();
	def.physicsWorld = s.physics;
	s.world = nbCreateWorld( &def );
	static nbRigDef rig;
	rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = N;
	nbFigureDef figureDef = nbDefaultFigureDef();
	figureDef.rig = &rig;
	figureDef.standHeight = stand;
	figureDef.steered = true;
	figureDef.clips[nb_clipIdle] = idle;
	// STANCE=speed, round 223: it walks in its own stance up to that speed, see nbFigureSteering::stanceWalkSpeed
	if ( getenv( "STANCE" ) != NULL )
	{
		figureDef.steering.stanceWalkSpeed = (float)atof( getenv( "STANCE" ) );
	}
	if ( idle != NULL )
	{
		figureDef.gaitClips = gaitClipCount > 0 ? gaitClips : NULL;
		figureDef.gaitClipCount = gaitClipCount;
	}
	s.figure = nbCreateFigure( s.world, &figureDef );
	return s;
}

static b3Vec3 Flat( b3WorldTransform t )
{
	return ( b3Vec3 ){ (float)t.p.x, (float)t.p.y, (float)t.p.z };
}

// CHANGE=speed:from:to, round 224, or a walk speed:angle:face:speed:from:to: from and up to those seconds after it
// starts to walk it is steered at that speed
static bool changes = false;
static float changeSpeed = 0.0f, changeFrom = 1.0e9f, changeTo = 1.0e9f;

// The track of the figure in its stance, for FOOTDUMP
static const Track* dumpFirst = NULL;

static void Run( Scene* s, float speed, float angle, bool face, Track* track )
{
	float change = changeSpeed, from = changeFrom, to = changeTo;
	float base = speed;
	for ( int step = 0; step < STEPS; ++step )
	{
		bool goes = step >= STAND && step < STAND + WALK;
		float at = (float)( step - STAND ) / HZ;
		speed = at >= from && at < to ? change : base;
		nbSteer steer = { { goes ? speed * sinf( angle ) : 0.0f, 0.0f, goes ? speed * cosf( angle ) : 0.0f }, 0.0f, face };
		nbFigure_Steer( s->figure, &steer );
		nbWorld_Step( s->world, 1.0f / HZ, nbGetSubStepCount( 60.0f ) );
		b3WorldTransform tf[N];
		nbFigure_GetBoneTransforms( s->figure, tf, N );
		track->pelvis[step] = Flat( tf[0] );
		// FOOTDUMP=1, round 236: where the joints of the figure are in every update of the walk, on stderr, for
		// footwork235.py, which measures a recording of a person the same way: the origins of pelvis, thighs, shins and
		// feet, a point 20 cm along each foot, the shoulders, the chest, the neck and the head, and for each foot
		// whether its sole is within 5 mm of the ground. One line an update, F for the figure in its stance and R for
		// the other; FOOTDUMP=2 also while it stands before and after.
		if ( getenv( "FOOTDUMP" ) != NULL && ( goes || getenv( "FOOTDUMP" )[0] == '2' ) )
		{
			static const int joints[12] = { nb_humanoidPelvis,	  nb_humanoidThighLeft,	   nb_humanoidThighRight,
											nb_humanoidShinLeft,  nb_humanoidShinRight,	   nb_humanoidFootLeft,
											nb_humanoidFootRight, nb_humanoidUpperArmLeft, nb_humanoidUpperArmRight,
											nb_humanoidChest,	  nb_humanoidNeck,		   nb_humanoidHead };
			fprintf( stderr, "FD %c %d", track == dumpFirst ? 'F' : 'R', step - STAND );
			for ( int i = 0; i < 12; ++i )
			{
				b3Vec3 p = Flat( tf[joints[i]] );
				fprintf( stderr, " %.4f %.4f %.4f", p.x, p.y, p.z );
			}
			for ( int k = 0; k < 2; ++k )
			{
				int foot = k == 0 ? nb_humanoidFootLeft : nb_humanoidFootRight;
				b3Vec3 toes = b3Add( Flat( tf[foot] ), b3RotateVector( tf[foot].q, ( b3Vec3 ){ 0.0f, 0.2f, 0.0f } ) );
				fprintf( stderr, " %.4f %.4f %.4f", toes.x, toes.y, toes.z );
			}
			for ( int k = 0; k < 2; ++k )
			{
				int foot = k == 0 ? nb_humanoidFootLeft : nb_humanoidFootRight;
				float low = 1.0e9f;
				for ( int corner = 0; corner < 4; ++corner )
				{
					b3Vec3 h = bones[foot].halfExtents, c = bones[foot].center;
					b3Vec3 local = { c.x + ( corner & 1 ? h.x : -h.x ), c.y + ( corner & 2 ? h.y : -h.y ), c.z - h.z };
					low = fminf( low, (float)tf[foot].p.y + b3RotateVector( tf[foot].q, local ).y );
				}
				fprintf( stderr, " %d", low < 0.005f ? 1 : 0 );
			}
			fprintf( stderr, "\n" );
		}
#ifdef HUMAN
		for ( int i = 0; i < N; ++i )
		{
			track->bone[step][i] = ( b3Transform ){ Flat( tf[i] ), tf[i].q };
		}
		track->check[step] = nbFigure_CheckPose( s->figure, NULL, 0 );
		// HUMANTRACE=1: every update of both figures on stderr, the worst joint and how far past, the deepest pair
		if ( getenv( "HUMANTRACE" ) != NULL )
		{
			nbPoseCheck c = track->check[step];
			fprintf( stderr, "HT %d bone %d past %.1f limit %d pair %d %d deep %.0f\n", step - STAND, c.bone,
					 c.past * 180.0f / B3_PI, c.limit, c.boneA, c.boneB, 1000.0f * c.depth );
		}
#endif
#ifdef PEAK
		const nbFigure* internal = nbGetWorldFromId( s->world )->figures.data + ( s->figure.index1 - 1 );
		for ( int k = 0; k < 2; ++k )
		{
			track->swings[k][step] = internal->footSwings[k];
			track->along[k][step] = internal->swingAlong[k];
		}
#endif
		track->frame[step] = Flat( nbFigure_GetFrame( s->figure ) );
		track->faces = nbFigure_GetFrame( s->figure ).q;
		for ( int k = 0; k < 2; ++k )
		{
			b3Vec3 hand = b3Sub( Flat( tf[k == 0 ? nb_humanoidHandLeft : nb_humanoidHandRight] ), track->frame[step] );
			track->hand[k][step] = b3InvRotateVector( track->faces, hand );
		}
		track->head[step] = b3InvRotateVector( track->faces, b3Sub( Flat( tf[nb_humanoidHead] ), track->frame[step] ) );
		for ( int k = 0; k < 2; ++k )
		{
			int foot = k == 0 ? nb_humanoidFootLeft : nb_humanoidFootRight;
			track->knee[k][step] = Flat( tf[foot - 1] );
			track->ankle[k][step] = Flat( tf[foot] );
			for ( int c = 0; c < 4; ++c )
			{
				b3Vec3 h = bones[foot].halfExtents;
				b3Vec3 corner = { bones[foot].center.x + ( c & 1 ? h.x : -h.x ), bones[foot].center.y + ( c & 2 ? h.y : -h.y ),
								  bones[foot].center.z - h.z };
				track->corner[k][c][step] = b3Add( track->ankle[k][step], b3RotateVector( tf[foot].q, corner ) );
			}
		}
	}
}

// Round 225: how long after the change of speed out of the stance the frame first goes 95 % as fast as it is steered,
// searched up to the change back, in seconds
static float Reach( const Track* t, int from, int to, float speed )
{
	for ( int i = from + 1; i <= to && i < STEPS; ++i )
	{
		float dx = t->frame[i].x - t->frame[i - 1].x, dz = t->frame[i].z - t->frame[i - 1].z;
		if ( sqrtf( dx * dx + dz * dz ) * HZ >= 0.95f * speed )
		{
			return (float)( i - from ) / HZ;
		}
	}
	return (float)( to - from ) / HZ;
}

static float Lowest( const b3Vec3* p, int from, int to )
{
	float low = 1.0e9f;
	for ( int i = from; i < to; ++i )
	{
		low = fminf( low, p[i].y );
	}
	return low;
}

// The hardest change of how a point moves from one update to the next, in meters
static float Jolt( const b3Vec3* p, int from, int to, int* at )
{
	float most = 0.0f;
	for ( int i = from + 1; i + 1 < to; ++i )
	{
		float jolt = b3Length( b3Add( b3Sub( p[i + 1], p[i] ), b3Sub( p[i - 1], p[i] ) ) );
		if ( jolt > most )
		{
			most = jolt;
			*at = i;
		}
	}
	return most;
}

// How far the feet move over the ground while they stand on it, in meters: of the corners of a sole that lie on the
// ground from the update before to the one after, the one that moved least, so a foot that rolls over its toes or
// turns on its heel does not count
static float Slide( const Track* t, int from, int to )
{
	float sum = 0.0f;
	for ( int k = 0; k < 2; ++k )
	{
		for ( int i = from + 2; i + 1 < to; ++i )
		{
			float least = 1.0e9f;
			for ( int c = 0; c < 4; ++c )
			{
				b3Vec3 now = t->corner[k][c][i], was = t->corner[k][c][i - 1];
				if ( now.y < 0.004f && was.y < 0.004f && t->corner[k][c][i - 2].y < 0.004f && t->corner[k][c][i + 1].y < 0.004f )
				{
					least =
						fminf( least, sqrtf( ( now.x - was.x ) * ( now.x - was.x ) + ( now.z - was.z ) * ( now.z - was.z ) ) );
				}
			}
			sum += least < 1.0e9f ? least : 0.0f;
			if ( getenv( "SLIDES" ) != NULL && getenv( "SLIDES" )[0] == '2' && least < 1.0e9f && least > 0.002f )
			{
				printf( "  slides %.1f mm, foot %d at %d, ankle height %.3f\n", 1000.0f * least, k, i, t->ankle[k][i].y );
			}
		}
	}
	return sum;
}

// How far the lowest corner of a sole gets below the ground at most, in meters, and when
static float Under( const Track* t, int from, int to, int* at )
{
	float most = 0.0f;
	for ( int k = 0; k < 2; ++k )
	{
		for ( int c = 0; c < 4; ++c )
		{
			for ( int i = from; i < to; ++i )
			{
				if ( -t->corner[k][c][i].y > most )
				{
					most = -t->corner[k][c][i].y;
					*at = i;
				}
			}
		}
	}
	return most;
}

// The middle of how far ahead and how far behind a foot gets of the frame along a way
static float Middle( const Track* t, int k, b3Vec3 way, int from, int to )
{
	float least = 1.0e9f, most = -1.0e9f;
	for ( int i = from; i < to; ++i )
	{
		float along = b3Dot( b3Sub( t->ankle[k][i], t->frame[i] ), way );
		least = fminf( least, along );
		most = fmaxf( most, along );
	}
	return 0.5f * ( least + most );
}

int main( int argc, char** argv )
{
	if ( argc < 3 )
	{
		fprintf( stderr, "stance202 back:ahead:wide:out:drop:rootBack:yaw:side speed:angle:face [name]\n" );
		return 1;
	}
	float back = 0.0f, ahead = 0.0f, wide = 0.0f, out = 0.0f, drop = 0.0f, rootBack = 0.0f, yaw = 0.0f, speed = 1.4f,
		  angle = 0.0f;
	int side = 0, face = 0;
	sscanf( argv[1], "%f:%f:%f:%f:%f:%f:%f:%d", &back, &ahead, &wide, &out, &drop, &rootBack, &yaw, &side );
	float walkChange[3];
	if ( sscanf( argv[2], "%f:%f:%d:%f:%f:%f", &speed, &angle, &face, walkChange, walkChange + 1, walkChange + 2 ) == 6 )
	{
		changes = true;
		changeSpeed = walkChange[0];
		changeFrom = walkChange[1];
		changeTo = walkChange[2];
	}
	else if ( getenv( "CHANGE" ) != NULL )
	{
		changes = true;
		sscanf( getenv( "CHANGE" ), "%f:%f:%f", &changeSpeed, &changeFrom, &changeTo );
	}
	const float degrees = 0.01745329f;
	float sign = side == 0 ? 1.0f : -1.0f;

	// The stance: the idle pose of the library with its feet and its pelvis moved
	float stand = nbMakeHumanoidBones( 1.8f, 74.0f, bones, N );
	static nbKeyframe libraryKeys[NB_HUMANOID_CLIP_KEYFRAMES];
	static b3Quat libraryRotations[NB_HUMANOID_CLIP_KEYFRAMES * N];
	nbClipDef library;
	nbMakeHumanoidClip( nb_clipIdle, 1.8f, libraryKeys, libraryRotations, NB_HUMANOID_CLIP_KEYFRAMES, &library );
	b3Quat rotations[N];
	b3Transform root, pose[N];
	nbSampleClip( &library, 0.0f, rotations, &root, N );
	Pose( rotations, root, pose );
	b3Vec3 ankles[2];
	b3Quat feet[2];
	float yaws[2];
	for ( int k = 0; k < 2; ++k )
	{
		int foot = k == 0 ? nb_humanoidFootLeft : nb_humanoidFootRight;
		bool isBack = k == side;
		ankles[k] = pose[foot].p;
		ankles[k].x += k == 0 ? wide : -wide;
		ankles[k].z += isBack ? -back : ahead;
		yaws[k] = isBack ? sign * out * degrees : 0.0f;
		feet[k] = b3MulQuat( b3MakeQuatFromAxisAngle( b3Vec3_axisY, yaws[k] ), pose[foot].q );
	}
	root.p.z -= rootBack;
	root.p.y -= drop;
	root.q = b3MakeQuatFromAxisAngle( b3Vec3_axisY, sign * yaw * degrees );
	// as low as its legs reach both ankles
	for ( int k = 0; k < 2; ++k )
	{
		int thigh = k == 0 ? nb_humanoidThighLeft : nb_humanoidThighRight;
		float reach = 0.995f * ( b3Length( bones[thigh + 1].restTransform.p ) + b3Length( bones[thigh + 2].restTransform.p ) );
		b3Vec3 hip = b3TransformPoint( root, bones[thigh].restTransform.p );
		b3Vec3 leg = b3Sub( ankles[k], hip );
		float across = leg.x * leg.x + leg.z * leg.z;
		float most = sqrtf( fmaxf( reach * reach - across, 0.0f ) );
		if ( -leg.y > most )
		{
			root.p.y -= -leg.y - most;
		}
	}
	ReachLegs( rotations, root, ankles, feet, yaws );
	nbKeyframe keys[2] = { { 0.0f, rotations, root }, { 2.0f, rotations, root } };
	nbClipDef clip = { keys, 2, N, true, true };
	nbClipDef plainClip = clip;
	bool upper = getenv( "UPPER" ) != NULL || getenv( "CLIP" ) != NULL;
	static nbKeyframe upperKeys[FIGHTIDLE_KEYFRAMES];
	static b3Quat upperRotations[FIGHTIDLE_KEYFRAMES][N];
	if ( upper )
	{
		for ( int i = 0; i < FIGHTIDLE_KEYFRAMES; ++i )
		{
			memcpy( upperRotations[i], rotations, sizeof( rotations ) );
			memcpy( upperRotations[i] + 1, fightIdleRotations[i] + 1, ( nb_humanoidThighLeft - 1 ) * sizeof( b3Quat ) );
			upperKeys[i] = ( nbKeyframe ){ fightIdleKeyframes[i].time, upperRotations[i], root };
		}
		clip = ( nbClipDef ){ upperKeys, FIGHTIDLE_KEYFRAMES, N, true, true };
	}
	static const nbClipDef aggro = { aggroIdleKeyframes, AGGROIDLE_KEYFRAMES, N, true, true };
	static const nbClipDef fight = { fightIdleKeyframes, FIGHTIDLE_KEYFRAMES, N, true, true };
	if ( getenv( "CLIP" ) != NULL )
	{
		clip = strcmp( getenv( "CLIP" ), "fight" ) == 0 ? fight : aggro;
		nbSampleClip( &clip, 0.0f, rotations, &root, N );
	}
	bool styled = false;
	float styleKneeRise = 0.0f, styleUnder = 0.0f;
	static nbKeyframe runKeys[128];
	static b3Quat runRotations[128 * N];
	if ( getenv( "GAIT" ) != NULL && strcmp( getenv( "GAIT" ), "rec" ) == 0 )
	{
		gaitClips[0] = recordedWalkGait;
		gaitClips[1] = recordedRunGait;
		gaitClipCount = 2;
		// ROOT=0: without the root of the clips, the gait of the library moves the pelvis
		if ( getenv( "ROOT" ) != NULL && atoi( getenv( "ROOT" ) ) == 0 )
		{
			gaitClips[0].clip.moveRoot = false;
			gaitClips[1].clip.moveRoot = false;
		}
	}
	else if ( getenv( "GAIT" ) != NULL && ( strcmp( getenv( "GAIT" ), "lib" ) == 0 || strcmp( getenv( "GAIT" ), "kick" ) == 0 ||
											strcmp( getenv( "GAIT" ), "style" ) == 0 ) )
	{
		static nbKeyframe walkKeys[128];
		static b3Quat walkRotations[128 * N];
		nbMakeHumanoidGaitClip( 1.6f, 1.8f, walkKeys, walkRotations, 128, gaitClips );
		nbMakeHumanoidGaitClip( 4.8f, 1.8f, runKeys, runRotations, 128, gaitClips + 1 );
		gaitClipCount = 2;
		if ( strcmp( getenv( "GAIT" ), "kick" ) == 0 )
		{
			float kick = ( getenv( "KICK" ) != NULL ? (float)atof( getenv( "KICK" ) ) : 30.0f ) * degrees;
			KickClip( gaitClips, walkRotations, kick / 3.0f );
			KickClip( gaitClips + 1, runRotations, kick );
		}
		if ( strcmp( getenv( "GAIT" ), "style" ) == 0 )
		{
			float angles[3];
			const char* names[3] = { "KICK", "LIFT", "TOE" };
			for ( int i = 0; i < 3; ++i )
			{
				angles[i] = ( getenv( names[i] ) != NULL ? (float)atof( getenv( names[i] ) ) : 0.0f ) * degrees;
			}
			float walk = getenv( "WALK" ) != NULL ? (float)atof( getenv( "WALK" ) ) : 1.0f / 3.0f;
			float late = getenv( "SHIFT" ) != NULL ? 0.001f * (float)atof( getenv( "SHIFT" ) ) : 0.0f;
			for ( int c = 0; c < 2; ++c )
			{
				float share = c == 0 ? walk : 1.0f;
				StyleOwn245 plain = StyleMeasure245( gaitClips + c, bones );
				StyleClip245( gaitClips + c, c == 0 ? walkRotations : runRotations, bones,
							  (Style245){ share * angles[0], share * angles[1], share * angles[2], 0.0f } );
				StyleOwn245 own = StyleMeasure245( gaitClips + c, bones );
				styleKneeRise = fmaxf( styleKneeRise, own.kneeJoltMost - plain.kneeJoltMost );
				styleUnder = fmaxf( styleUnder, own.under );
				StyleClip245( gaitClips + c, c == 0 ? walkRotations : runRotations, bones, (Style245){ 0.0f, 0.0f, 0.0f, late } );
			}
			styled = true;
		}
		// ROOT=0: without the root of the clips, the gait of the library moves the pelvis
		if ( getenv( "ROOT" ) != NULL && atoi( getenv( "ROOT" ) ) == 0 )
		{
			gaitClips[0].clip.moveRoot = false;
			gaitClips[1].clip.moveRoot = false;
		}
	}
	else if ( getenv( "GAIT" ) != NULL && strncmp( getenv( "GAIT" ), "100", 3 ) == 0 )
	{
		// Round 246: the walk of 100STYLE, demo/style_walk.h, with the run of the library recorded, as the demo has it,
		// or with GAIT=100r with the run of 100STYLE, demo/style_run.h
		gaitClips[0] = styleWalkGait;
		gaitClips[1] = styleRunGait;
		if ( strcmp( getenv( "GAIT" ), "100r" ) != 0 )
		{
			nbMakeHumanoidGaitClip( 4.8f, 1.8f, runKeys, runRotations, 128, gaitClips + 1 );
		}
		gaitClipCount = 2;
		if ( getenv( "ROOT" ) != NULL && atoi( getenv( "ROOT" ) ) == 0 )
		{
			gaitClips[0].clip.moveRoot = false;
			gaitClips[1].clip.moveRoot = false;
		}
	}
	else if ( getenv( "GAIT" ) != NULL )
	{
		gaitClips[0] = normalWalkGait;
		nbMakeHumanoidGaitClip( 4.8f, 1.8f, runKeys, runRotations, 128, gaitClips + 1 );
		gaitClipCount = 2;
	}
	b3Transform clipPose[N];
	Pose( rotations, root, clipPose );

	static Track test, reference, plain;
	Scene a = MakeScene( stand, &clip );
	Scene b = MakeScene( stand, NULL );
	dumpFirst = &test;
	Run( &a, speed, angle * degrees, face != 0, &test );
	Run( &b, speed, angle * degrees, face != 0, &reference );
#ifdef HUMAN
	if ( getenv( "HUMAN" ) != NULL )
	{
		// fig: the figure in its stance, lib: the one with the idle clip of the library; the updates count from the
		// one in which they are first steered
		static Human human[2];
		Humanly( bones, test.bone, test.check, 0, STEPS, STAND, HZ, human );
		Humanly( bones, reference.bone, reference.check, 0, STEPS, STAND, HZ, human + 1 );
		printf( "{\"name\": \"%s\", \"stance\": \"%s\", \"walk\": \"%s\", ", argc > 3 ? argv[3] : "", argv[1], argv[2] );
		HumanPrint( "fig", human, STAND );
		printf( ", " );
		HumanPrint( "lib", human + 1, STAND );
		printf( "}\n" );
		return 0;
	}
#endif
	if ( getenv( "SPEED" ) != NULL )
	{
		// SPEED=1, round 229: how fast both go over the last two seconds of the walk, along and across the way they are
		// steered, in meters per second, one line of JSON instead of the other measures
		Track* tracks[2] = { &test, &reference };
		float along[2], across[2];
		for ( int t = 0; t < 2; ++t )
		{
			b3Vec3 d = b3Sub( tracks[t]->frame[STAND + WALK - 1], tracks[t]->frame[STAND + WALK - 121] );
			along[t] = 0.5f * ( d.x * sinf( angle * degrees ) + d.z * cosf( angle * degrees ) );
			across[t] = 0.5f * ( d.x * cosf( angle * degrees ) - d.z * sinf( angle * degrees ) );
		}
		printf( "{\"name\": \"%s\", \"stance\": \"%s\", \"walk\": \"%s\", \"along\": %.3f, \"across\": %.3f, "
				"\"alongRef\": %.3f, \"acrossRef\": %.3f}\n",
				argc > 3 ? argv[3] : "", argv[1], argv[2], along[0], across[0], along[1], across[1] );
		return 0;
	}
	if ( upper )
	{
		Scene c = MakeScene( stand, &plainClip );
		Run( &c, speed, angle * degrees, face != 0, &plain );
	}

	// At rest in the end, how far the knees are from where the clip has them, in meters
	float knee = 0.0f;
	for ( int k = 0; k < 2; ++k )
	{
		int shin = k == 0 ? nb_humanoidShinLeft : nb_humanoidShinRight;
		b3Vec3 at = b3InvRotateVector( test.faces, b3Sub( test.knee[k][STEPS - 1], test.frame[STEPS - 1] ) );
		knee = fmaxf( knee, b3Length( b3Sub( at, clipPose[shin].p ) ) );
	}
	int go = STAND, mid = STAND + WALK / 2, stop = STAND + WALK;
#ifdef PEAK
	if ( getenv( "PEAK" ) != NULL )
	{
		if ( changes == false )
		{
			return 0;
		}
		// leg: the leg whose shin jolts hardest, 0 the left one; at: how many updates after the change; swings: whether
		// its foot swings in the update before, in that one and in the next; age: how many updates it has swung then, of
		// swing in all; along: how far along its swing it is in those three updates
		int from = go + (int)( changeFrom * HZ + 0.5f ), when[2] = { 0, 0 };
		float jolt[2] = { Jolt( test.knee[0], from - 1, from + HZ + 1, when ),
						  Jolt( test.knee[1], from - 1, from + HZ + 1, when + 1 ) };
		int k = jolt[0] > jolt[1] ? 0 : 1, i = when[k], lift = i + 1, land = i + 1;
		while ( lift > 0 && test.swings[k][lift] )
		{
			--lift;
		}
		while ( land < STEPS - 1 && test.swings[k][land] )
		{
			++land;
		}
		printf( "{\"name\": \"%s\", \"stance\": \"%s\", \"walk\": \"%s\", \"leg\": %d, \"at\": %d, \"jolt\": %.1f, "
				"\"swings\": [%d, %d, %d], \"age\": %d, \"swing\": %d, \"along\": [%.3f, %.3f, %.3f]}\n",
				argc > 3 ? argv[3] : "", argv[1], argv[2], k, i - from, 1000.0f * jolt[k], test.swings[k][i - 1],
				test.swings[k][i], test.swings[k][i + 1], i + 1 - lift, land - lift, test.along[k][i - 1], test.along[k][i],
				test.along[k][i + 1] );
		return 0;
	}
#endif
	// Hands and head against those of the library walking, the hands against the clip in the end, and their jolts
	float handOff = 0.0f, headOff = 0.0f, handBack = 0.0f, handJolt = 0.0f, handJoltReference = 0.0f;
	for ( int step = go + 90; upper && step < stop; ++step )
	{
		for ( int k = 0; k < 2; ++k )
		{
			handOff = fmaxf( handOff, b3Length( b3Sub( test.hand[k][step], plain.hand[k][step] ) ) );
		}
		headOff = fmaxf( headOff, b3Length( b3Sub( test.head[step], plain.head[step] ) ) );
	}
	if ( upper )
	{
		b3Quat endRotations[N];
		b3Transform endRoot, endPose[N];
		nbSampleClip( &clip, fmodf( (float)STEPS / HZ, clip.keyframes[clip.keyframeCount - 1].time ), endRotations, &endRoot, N );
		Pose( endRotations, endRoot, endPose );
		for ( int k = 0; k < 2; ++k )
		{
			int hand = k == 0 ? nb_humanoidHandLeft : nb_humanoidHandRight;
			handBack = fmaxf( handBack, b3Length( b3Sub( test.hand[k][STEPS - 1], endPose[hand].p ) ) );
			for ( int step = 1; step + 1 < STEPS; ++step )
			{
				b3Vec3 a = b3Sub( b3Add( test.hand[k][step + 1], test.hand[k][step - 1] ), b3MulSV( 2.0f, test.hand[k][step] ) );
				b3Vec3 b =
					b3Sub( b3Add( plain.hand[k][step + 1], plain.hand[k][step - 1] ), b3MulSV( 2.0f, plain.hand[k][step] ) );
				handJolt = fmaxf( handJolt, b3Length( a ) );
				handJoltReference = fmaxf( handJoltReference, b3Length( b ) );
			}
		}
	}
	// How much lower the pelvis gets than that of the library and than the clip stands itself
	float startDip = fminf( Lowest( reference.pelvis, go, mid ), root.p.y ) - Lowest( test.pelvis, go, mid );
	float walkDip = Lowest( reference.pelvis, mid, stop ) - Lowest( test.pelvis, mid, stop );
	// Walking on, how much farther ahead one foot steps than the other, against the figure of the library
	b3Vec3 way = { sinf( angle * degrees ), 0.0f, cosf( angle * degrees ) };
	float stride = 0.0f, strideReference = 0.0f;
	float skewTest = Middle( &test, 0, way, mid, stop ) - Middle( &test, 1, way, mid, stop );
	float skewReference = Middle( &reference, 0, way, mid, stop ) - Middle( &reference, 1, way, mid, stop );
	float skew = skewTest - skewReference;
	for ( int i = go; i < mid; ++i )
	{
		stride = fmaxf( stride, fabsf( b3Dot( b3Sub( test.ankle[0][i], test.ankle[1][i] ), way ) ) );
		strideReference = fmaxf( strideReference, fabsf( b3Dot( b3Sub( reference.ankle[0][i], reference.ankle[1][i] ), way ) ) );
	}
	// At rest in the end, how far its feet stand from where the clip has them and are turned from it, and how long
	// they took
	float rest = 0.0f, turn = 0.0f;
	int last = stop, lastReference = stop;
	for ( int k = 0; k < 2; ++k )
	{
		int foot = k == 0 ? nb_humanoidFootLeft : nb_humanoidFootRight;
		b3Vec3 at = b3InvRotateVector( test.faces, b3Sub( test.ankle[k][STEPS - 1], test.frame[STEPS - 1] ) );
		rest = fmaxf( rest, b3Length( b3Sub( at, clipPose[foot].p ) ) );
		b3Vec3 toes = b3InvRotateVector( test.faces, b3Sub( test.corner[k][2][STEPS - 1], test.corner[k][0][STEPS - 1] ) );
		b3Vec3 clipToes = b3RotateVector( clipPose[foot].q, b3Vec3_axisY );
		float off = ( atan2f( toes.x, toes.z ) - atan2f( clipToes.x, clipToes.z ) ) / degrees;
		off -= 360.0f * roundf( off / 360.0f );
		turn = fmaxf( turn, fabsf( off ) );
		for ( int i = stop + 1; i < STEPS; ++i )
		{
			if ( b3Length( b3Sub( test.ankle[k][i], test.ankle[k][i - 1] ) ) > 0.0005f )
			{
				last = i > last ? i : last;
			}
			if ( b3Length( b3Sub( reference.ankle[k][i], reference.ankle[k][i - 1] ) ) > 0.0005f )
			{
				lastReference = i > lastReference ? i : lastReference;
			}
		}
	}
	// Walking, how far the foot the clip has ahead stays ahead of the other along the way the figure faces in the end, the
	// least over the walk after its first second, in millimeters, and in how many updates it is behind
	int front = clipPose[nb_humanoidFootLeft].p.z >= clipPose[nb_humanoidFootRight].p.z ? 0 : 1;
	b3Vec3 facing = b3RotateVector( test.faces, b3Vec3_axisZ );
	float lead = 1.0e9f;
	int behind = 0;
	for ( int i = go + HZ; i < stop; ++i )
	{
		float ahead = b3Dot( b3Sub( test.ankle[front][i], test.ankle[1 - front][i] ), facing );
		lead = fminf( lead, ahead );
		behind += ahead < 0.0f ? 1 : 0;
	}
	int underAt = 0, underAtReference = 0;
	float under = Under( &test, 0, STEPS, &underAt );
	float underReference = Under( &reference, 0, STEPS, &underAtReference );
	int at[6] = { 0 };
	float pelvisJolt = Jolt( test.pelvis, go, STEPS, at ), pelvisJoltReference = Jolt( reference.pelvis, go, STEPS, at + 1 );
	float shinJolt[2] = { Jolt( test.knee[0], go, STEPS, at + 2 ), Jolt( test.knee[1], go, STEPS, at + 3 ) };
	float shinJoltReference = fmaxf( Jolt( reference.knee[0], go, STEPS, at + 4 ), Jolt( reference.knee[1], go, STEPS, at + 5 ) );
	// With CHANGE, in the second after each change of the speed: the hardest jolt of a shin and of the pelvis, of the
	// figure and of the one of the library, and how far a sole gets below the ground
	char shift[640] = "";
	if ( changes )
	{
		float from = changeFrom, to = changeTo;
		float most[5] = { 0.0f };
		int when[2] = { go + (int)( from * HZ + 0.5f ), go + (int)( to * HZ + 0.5f ) };
		for ( int w = 0; w < 2; ++w )
		{
			int a = when[w] - 1, b = when[w] + HZ + 1, i = 0;
			most[0] = fmaxf( most[0], fmaxf( Jolt( test.knee[0], a, b, &i ), Jolt( test.knee[1], a, b, &i ) ) );
			most[1] = fmaxf( most[1], fmaxf( Jolt( reference.knee[0], a, b, &i ), Jolt( reference.knee[1], a, b, &i ) ) );
			most[2] = fmaxf( most[2], Jolt( test.pelvis, a, b, &i ) );
			most[3] = fmaxf( most[3], Jolt( reference.pelvis, a, b, &i ) );
			most[4] = fmaxf( most[4], Under( &test, a + 1, b - 1, &i ) );
		}
		// Round 224b: each window apart, out of the stance and into it again, when in it a shin jolts hardest, and how hard
		// a shin and the pelvis jolt walking steadily in the stance in the second before the first change
		float window[2][4] = { { 0.0f } };
		int hardest[2] = { 0, 0 };
		for ( int w = 0; w < 2; ++w )
		{
			int a = when[w] - 1, b = when[w] + HZ + 1, i = 0, j = 0;
			float left = Jolt( test.knee[0], a, b, &i ), right = Jolt( test.knee[1], a, b, &j );
			window[w][0] = fmaxf( left, right );
			hardest[w] = ( left > right ? i : j ) - when[w];
			window[w][1] = fmaxf( Jolt( reference.knee[0], a, b, &i ), Jolt( reference.knee[1], a, b, &i ) );
			window[w][2] = Jolt( test.pelvis, a, b, &i );
			window[w][3] = Under( &test, a + 1, b - 1, &i );
		}
		int steadyFrom = when[0] - HZ > go + HZ / 2 ? when[0] - HZ : go + HZ / 2, k = 0;
		float steadyShin =
			fmaxf( Jolt( test.knee[0], steadyFrom, when[0] + 1, &k ), Jolt( test.knee[1], steadyFrom, when[0] + 1, &k ) );
		float steadyPelvis = Jolt( test.pelvis, steadyFrom, when[0] + 1, &k );
		// Round 225: how soon it goes as fast as it is steered out of the stance, see Reach
		float reach = Reach( &test, when[0], when[1], changeSpeed );
		float reachReference = Reach( &reference, when[0], when[1], changeSpeed );
		snprintf( shift, sizeof( shift ),
				  ", \"shiftShin\": %.1f, \"shiftShinRef\": %.1f, \"shiftPelvis\": %.1f, \"shiftPelvisRef\": %.1f, "
				  "\"shiftUnder\": %.1f, \"outShin\": %.1f, \"outShinRef\": %.1f, \"outPelvis\": %.1f, \"outUnder\": %.1f, "
				  "\"outAt\": %.2f, \"inShin\": %.1f, \"inShinRef\": %.1f, \"inPelvis\": %.1f, \"inUnder\": %.1f, "
				  "\"inAt\": %.2f, \"steadyShin\": %.1f, \"steadyPelvis\": %.1f, \"outReach\": %.3f, \"outReachRef\": %.3f",
				  1000.0f * most[0], 1000.0f * most[1], 1000.0f * most[2], 1000.0f * most[3], 1000.0f * most[4],
				  1000.0f * window[0][0], 1000.0f * window[0][1], 1000.0f * window[0][2], 1000.0f * window[0][3],
				  (float)hardest[0] / HZ, 1000.0f * window[1][0], 1000.0f * window[1][1], 1000.0f * window[1][2],
				  1000.0f * window[1][3], (float)hardest[1] / HZ, 1000.0f * steadyShin, 1000.0f * steadyPelvis, reach,
				  reachReference );
	}
	char style[96] = "";
	if ( styled )
	{
		snprintf( style, sizeof( style ), ", \"clipKneeRise\": %.2f, \"clipUnder\": %.2f", 1000.0f * styleKneeRise,
				  1000.0f * styleUnder );
	}
	printf(
		"{\"name\": \"%s\", \"stance\": \"%s\", \"walk\": \"%s\", \"knee\": %.2f, \"startDip\": %.1f, \"walkDip\": %.1f, "
		"\"skew\": %.1f, "
		"\"stride\": %.3f, \"strideRef\": %.3f, \"pelvisJolt\": %.1f, \"pelvisJoltRef\": %.1f, \"shinJolt\": %.1f, "
		"\"shinJoltRef\": %.1f, "
		"\"slide\": %.1f, \"slideRef\": %.1f, \"rest\": %.1f, \"turn\": %.1f, \"restTime\": %.2f, \"restTimeRef\": %.2f, "
		"\"rootDrop\": %.1f, \"skewOwn\": %.1f, \"skewRef\": %.1f, \"under\": %.1f, \"underRef\": %.1f, \"underAt\": %.2f, "
		"\"pelvisAt\": %.2f, \"shinAt\": %.2f, \"handOff\": %.1f, \"headOff\": %.1f, \"handBack\": %.1f, \"handJolt\": %.1f, "
		"\"handJoltRef\": %.1f, \"lead\": %.1f, \"behind\": %d%s%s}\n",
		argc > 3 ? argv[3] : "", argv[1], argv[2], 1000.0f * knee, 1000.0f * startDip, 1000.0f * walkDip, 1000.0f * skew, stride,
		strideReference, 1000.0f * pelvisJolt, 1000.0f * pelvisJoltReference, 1000.0f * fmaxf( shinJolt[0], shinJolt[1] ),
		1000.0f * shinJoltReference, 1000.0f * Slide( &test, 0, STEPS ), 1000.0f * Slide( &reference, 0, STEPS ), 1000.0f * rest,
		turn, (float)( last - stop ) / HZ, (float)( lastReference - stop ) / HZ, 1000.0f * ( stand + 0.018f - root.p.y ),
		1000.0f * skewTest, 1000.0f * skewReference, 1000.0f * under, 1000.0f * underReference, (float)( underAt - go ) / HZ,
		(float)( at[0] - go ) / HZ, (float)( ( shinJolt[0] > shinJolt[1] ? at[2] : at[3] ) - go ) / HZ, 1000.0f * handOff,
		1000.0f * headOff, 1000.0f * handBack, 1000.0f * handJolt, 1000.0f * handJoltReference, 1000.0f * lead, behind, shift,
		style );
	if ( getenv( "SLIDES" ) != NULL )
	{
		printf( "slide standing %.1f %.1f  first second %.1f %.1f  walking %.1f %.1f  stopping %.1f %.1f mm (test, reference)\n",
				1000.0f * Slide( &test, 0, go ), 1000.0f * Slide( &reference, 0, go ), 1000.0f * Slide( &test, go, go + HZ ),
				1000.0f * Slide( &reference, go, go + HZ ), 1000.0f * Slide( &test, go + HZ, stop ),
				1000.0f * Slide( &reference, go + HZ, stop ), 1000.0f * Slide( &test, stop, STEPS ),
				1000.0f * Slide( &reference, stop, STEPS ) );
	}
	// TRACE=from:to writes the updates from and up to those after it starts to walk: the pelvis, the knees and the ankles
	if ( getenv( "TRACE" ) != NULL )
	{
		int from = 0, to = 0;
		sscanf( getenv( "TRACE" ), "%d:%d", &from, &to );
		for ( int i = go + from; i < go + to && i < STEPS; ++i )
		{
			b3Vec3 f = test.frame[i];
			for ( int k = 0; k < 2; ++k )
			{
				b3Vec3 toes = b3Sub( test.corner[k][2][i], test.corner[k][0][i] );
				printf( "%4d foot %d heading %6.1f heel %.3f %.3f %.3f | %.3f %.3f %.3f toes %.3f %.3f %.3f | %.3f %.3f %.3f\n",
						i - go, k, atan2f( toes.x, toes.z ) / degrees, test.corner[k][0][i].x, test.corner[k][0][i].y,
						test.corner[k][0][i].z, test.corner[k][1][i].x, test.corner[k][1][i].y, test.corner[k][1][i].z,
						test.corner[k][2][i].x, test.corner[k][2][i].y, test.corner[k][2][i].z, test.corner[k][3][i].x,
						test.corner[k][3][i].y, test.corner[k][3][i].z );
			}
			printf( "%4d pelvis %6.3f %6.3f %6.3f  knee %6.3f %6.3f %6.3f | %6.3f %6.3f %6.3f  ankle %6.3f %6.3f %6.3f | %6.3f "
					"%6.3f %6.3f\n",
					i - go, test.pelvis[i].x - f.x, test.pelvis[i].y, test.pelvis[i].z - f.z, test.knee[0][i].x - f.x,
					test.knee[0][i].y, test.knee[0][i].z - f.z, test.knee[1][i].x - f.x, test.knee[1][i].y,
					test.knee[1][i].z - f.z, test.ankle[0][i].x - f.x, test.ankle[0][i].y, test.ankle[0][i].z - f.z,
					test.ankle[1][i].x - f.x, test.ankle[1][i].y, test.ankle[1][i].z - f.z );
		}
	}
	nbDestroyWorld( a.world );
	b3DestroyWorld( a.physics );
	nbDestroyWorld( b.world );
	b3DestroyWorld( b.physics );
	return 0;
}

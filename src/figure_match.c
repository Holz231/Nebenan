// SPDX-License-Identifier: MIT

// A steered humanoid that walks after a bank of recorded motions instead of its gait, F101 in the roadmap, round 257:
// no IK and no learned network yet. Every NB_MATCH_PERIOD it looks in the bank for the frame whose next second fits
// best where the game steers it and whose pose fits the one it has, and plays on from there: the idea of motion
// matching in games, taken as an idea only. Steered clearly elsewhere it looks sooner, NB_MATCH_STEERED. The way ahead
// it looks for turns toward the steering no faster than a runner can, NB_MATCH_ACCEL. It goes over the ground as the
// root goes in the recording, its capsule meeting walls, ground and other figures as that of a steered figure does, see
// nbMoveSteered, and its heading turns toward the one it wants by at most NB_MATCH_STEER on top of how the recording
// turns, about its standing foot, see nbMatchPivot. Going over to another frame its pose, root and velocity keep how
// far they were from the new frame and how fast they went, and that fades over NB_MATCH_FADE as a polynomial that ends
// at rest, so nothing jumps. Where it starts, or is back after it did not walk after the bank, it looks from the feet
// and the velocity its body has, see nbMatchOwnFeatures. Followed by a network that lost hold of the body, after a hit
// say, the animation catches it: it takes the pose of the bodies and looks from there for a frame that goes where the
// body goes, NB_MATCH_CATCH_GAP.
//
// Deterministic as the rest of the library: the search in a fixed order, no threads within it, no function of the libm.

#include "figure.h"
#include "motion_bank.h"
#include "world.h"

#include "nebenan/nebenan.h"

#include <float.h>
#include <stdlib.h>
#include <string.h>

// How often the figure looks for a frame to go on from, in seconds
#define NB_MATCH_PERIOD 0.15f

// Steered clearly elsewhere than when it last looked, the figure looks again within NB_MATCH_SOON seconds instead of
// when its period is over: where the velocity the game steers changed by more than NB_MATCH_STEERED, in meters a second
// of the humanoid of 1.8 m, or, where it is to hold a heading, that heading by more than NB_MATCH_STEERED_TURN radians.
// F103 F3, 13 December 2026. Before, steered elsewhere just after it had looked, it went on as it was for the rest of
// the period. Twelve banks, runs of six minutes steered as by a gamepad and at random, see
// tools/protomotions/README.md. The animation alone, 24 runs each: the velocity of its pelvis came a quarter of the way
// to the one steered after 0.31 and 0.30 s in the mean where it took 0.34 and 0.33 s, and it first went over to another
// frame after 0.03 s in the median where it took 0.08 s; its standing feet slid as before, its joints were past their
// limits as often, and it looked 1 to 2 percent more often. Looking in the update the steering changed in answered
// after 0.29 and 0.27 s, but where the steered velocity travels at 50 m/s squared, as that of a stick does, no sooner
// than looking within NB_MATCH_SOON, 0.31 and 0.30 s where it took 0.36 and 0.34 s, and looked 6 to 7 percent more
// often; followed by the network of training 6 the figure fell 6 times in 29 hours with it, where it fell 2 times and
// looking within NB_MATCH_SOON once. Bounds of 0.15 to 1 m/s answered within 0.01 s of each other, looking at once. A
// period of 0.1 or 0.075 s answered after 0.31 to 0.32 and 0.30 to 0.32 s and went over 3 to 9 percent more often.
// Followed by that network, 288 runs steered as by a gamepad and 192 at random, 48 hours: it answered after 0.45 and
// 0.40 s where it took 0.48 and 0.44 s, fell 4 times where it fell 5 times, the animation caught its body 118 times
// where it did 135 times, and the bones were as far from where they were sent, 0.15 and 0.14 m.
#define NB_MATCH_STEERED 0.3f
#define NB_MATCH_STEERED_TURN 0.35f
#define NB_MATCH_SOON 0.05f

// How long the offset of the pose fades after it went over to another frame, in seconds
#define NB_MATCH_FADE 0.25f

// A lying figure gets up from the frame that costs least, see nbMatchFindLying: how far it lies from the pose, see
// nbBankFindLying, NB_LYING_SINK for every meter the body would sink into the ground at worst on its way there, for the
// humanoid of 1.8 m, and NB_LYING_TWIST for every radian an upper arm would twist past the limits of its shoulder.
// NB_LYING_LOOKS of the nearest frames are looked at, at NB_LYING_STEPS times over the first NB_LYING_PART of the fade.
//
// 25 December 2026, 1200 falls out of thirty styles, up after 20 recordings of CMU without a network. Before, the
// figure took the nearest frame, whatever lay between: in the first 0.6 s its body reached more than 5 cm into the
// ground in 43 percent of the falls and more than 20 cm in 14, a hand or a foot that swung through it. Now it does so
// in 3 of the 1200, 6.7 cm at most, with what nbMatchPlanLift adds; choosing the frame alone left 16 percent of 600.
// The arm: a shoulder that lies turned the other way fades past its limits, and where nbMatchHoldJoints lets it over to
// the other side it goes round in one update. Some bone turned more than 26 degrees in one update in 12 falls, and in
// 32 with NB_LYING_TWIST at 0. Looking at every frame instead of 128 changed nothing that shows. A figure takes 0.45 ms
// for it once, 1.2 ms at most; the first copy of this, which looked at every frame, took 11 ms.
//
// 26 December 2026: the figure turns to face as it lies nearest the frame, see nbLyingTurn. Until then it faced where
// the z axis of its pelvis points over the ground, which on the belly points into it, 7 degrees off the vertical in the
// median: in 37 percent of the falls the figure spun by more than 60 degrees over the ground within the fade, and a
// network that learnt to get up kept 2 percent of those and 84 of those that hardly turned. With six looks on the way
// instead of nine, a foot was in the ground before the first: 5 cm deep in 44 of 1200 falls, with nine in 8, before in
// 9. A figure takes 0.50 ms for it once instead of 0.35, 3.1 ms at most.
#define NB_LYING_SINK 60.0f
#define NB_LYING_TWIST 5.0f
#define NB_LYING_LOOKS 128
#define NB_LYING_STEPS 9
#define NB_LYING_PART 0.6f

// What the body still sinks lifts its root, evened out over this many parts of the fade to both sides, see
// nbMatchPlanLift. With 4 the pelvis went faster than 2 m/s in 58 of those 1200 falls, with 6 in 28, with 8 in 14,
// but then the body was deeper than 5 cm in 33 instead of 23, before its bones rested in the first step.
#define NB_MATCH_LIFT_REACH 6

// How fast the offset of an arm fades at most after the bank went over to another frame, in radians a second, see
// nbMatchFadeRotation: from rest it fades over a span long enough for that, but one that still grows over no more than
// NB_MATCH_ARM_GROW times the time it would take to grow by itself, since the fade keeps how fast it goes and turns
// back within the span. 16 December 2026: the search compares no arm. Hands went faster than 0.3 m in 1/30 s against
// the pelvis 195 times in the 360 motions of 60 s training 8d plays after its banks, 167 times in Elated, there every
// time within NB_MATCH_FADE of the bank going over to a frame whose arms lay 48 to 108 degrees from those it played; of
// the arm offsets over 30 degrees at a jump, in all styles, 57 percent still grew, at 84 degrees a second in the
// median. With this the hands went that fast 8 times, 0.325 m at the most where they went 0.425; upper arms turned more
// than 15 degrees in 1/30 s in 0.51 percent of the frames where they did in 0.67 and the banks themselves in 0.45; the
// arms lay up to 38 degrees from the bank in 99 percent of the frames where they did 28, and 152 at the most where they
// did 137; trunk and legs the same to the bit. At 300 degrees a second and without the bound for growing offsets the
// hands never went that fast, but an arm went 261 degrees from the bank; bounding only the offsets that shrink left 139
// to 148 of the 195; at 200 degrees a second and NB_MATCH_ARM_GROW 2 an arm of Punch went 557 degrees from it. 250 to
// 350 degrees a second and a bound of 2 or 3 gave 4 to 14. Followed by the network of training 6, six styles, 336 runs
// of 3 minutes, steered as by a gamepad and at random: the figure fell 2 times where it fell 5, the animation caught
// its body 45 times where it did 51, its bones as far from where they were sent within a millimeter.
#define NB_MATCH_ARM_RATE ( 350.0f * B3_PI / 180.0f )
#define NB_MATCH_ARM_GROW 3.0f

// How far past a limit of its hinge a pose with its offset lies before it is held, see nbMatchHoldHinges, in radians:
// 0.0006 degrees, more than rounding makes of a frame that lies at its limit. Held, it lies this far within.
#define NB_MATCH_HINGE_SLACK 1.0e-5f

// How far past what nbMatchHoldJoints lets it a ball joint of a pose with its offset may lie before it is held there, in
// radians, as NB_MATCH_HINGE_SLACK. Held, it lies this far within that, and the twist or the swing that lies within
// stays as it is.
#define NB_MATCH_JOINT_SLACK 1.0e-5f

// Steps of the search for the share of its twist or its swing a held ball joint keeps, each halving what is left
#define NB_MATCH_JOINT_STEPS 24

// The fastest an offset that fades from rest goes, see nbMatchFade, against the offset over the span: 135/64, a quarter
// of the way through the span
#define NB_MATCH_FADE_PEAK 2.109375f

// Back from a network, see nbMatchFromBody: how long the offsets fade, in seconds, and how far back the pose the bodies
// had a moment before is taken from how fast they go. F103 E4, 13 December 2026: as the other offsets, along the axis
// of the offset only and over NB_MATCH_FADE, a foot jolted 2 m/s in the second update; every component on its own and
// over 0.6 s, the most a bone changed its velocity within 0.67 s of the switch was at its 95th percentile what it is
// anywhere else under the network, and a fifth more in the median, on twelve styles.
#define NB_MATCH_STOP_FADE 0.6f
#define NB_MATCH_STOP_LOOK ( 1.0f / 60.0f )

// How fast the heading turns toward the one the game wants on top of the turn of the recording, in radians a second
#define NB_MATCH_STEER 0.5f

// The way ahead the query lays out: the velocity gets to the one the game wants with this time constant, and the
// heading at this turn rate, in seconds and radians a second
#define NB_MATCH_EASE 0.1f
#define NB_MATCH_TURN 4.0f

// No faster than this does the velocity of the way ahead change, in meters a second squared of the humanoid of 1.8 m,
// see nbMatchEaseVelocity. With the time constant alone a figure running at 2.5 m/s that the game turned around asked
// the bank for about 50 m/s2: the search went over to a recording already running the other way, the pelvis of the
// animation got up to 17 m/s2 and its standing feet slid at up to 7 m/s, where in 100STYLE running pelvises stay below
// 7.7 m/s2 in 99 of 100 frames. A network following that animation fell within 0.6 s of 14 of 24 such turns. On 144
// random motions of 30 s after 12 banks the network of training 5 fell 56 times with this bound instead of 102, with
// 8 m/s2 77 times, with 3 m/s2 46 times with standing feet at the bound of R3; a time constant of 0.25 s instead fell
// 78 times and reached its speed too slowly for R3. Since training 6 the bound is 3 m/s2: the falls left came half a
// second to a second and a half after the steering changed, mostly at a run. On eight seeds of 144 motions of 30 s
// after 12 banks, with the fresh start of nbMatchOwnFeatures, the network of training 6 fell 16 times steered as by a
// gamepad and 22 times steered at random, where it fell 53 and 33 times with 5 and the start it had; 3.5 fell as
// often, 17 and 22 times, but with the ghost of nbTrackPullWeight and the hold of NB_TRACK_HOLD 6 and 12 times where 3
// fell 5 and 5 times, and 4 fell twice as often as 3.5 on four other seeds. Speed, way and how far the bones are off
// stayed. The animation alone starts, speeds up and corrects as fast as before; it takes about 0.15 s longer to turn
// around at a run and 0.07 to 0.1 s longer to stop, and turned around at a run the way ahead now takes about a second
// and a half. Small changes still ease at the time constant. The standing feet stay within R3.
#define NB_MATCH_ACCEL 3.0f

// A figure that follows its animation with a network catches its body where a bone was more than NB_TRACK_LOST from
// where the network sent it at the last decision, the arms of the humanoid not counted since 17 December 2026, see
// nbTrackStraying: the animation takes the pose the bodies have, see nbTakeBodyPose, looks in the bank as from the body
// with the velocity of its center of mass, see nbMatchCatchFeatures, and fades from that pose into the frame it found
// as where it starts; the network goes for the new pose from its next decision on, see nbTrackCaught. It catches again
// no sooner than NB_MATCH_CATCH_GAP seconds later, and not where the pelvis is less than NB_MATCH_CATCH_LOW above the
// frame of a humanoid of 1.8 m. Before, the animation went on as steered, the bones a step away from it, and the figure
// fell after the rule of nbTrackLost.
// December 2026, F103 E2 of the roadmap, the network of training 6 after 12 banks, a hit of 80 N s on the chest bone alone,
// at its center of mass, every 3 s: on four seeds of 288 minutes the figure fell after 73 % of the hits steered as by a gamepad and stood upright
// again 2 s after 22 %; catching, it fell after 36 % and stood upright again after 53 %, on four other seeds alike,
// steered at random 30 instead of 73 %; after hits of 60 N s 7 and 4 % instead of 14 and 12 %. The pose of the ghost
// from the body gave the most: the search from the body alone fell after 70 %; every 0.5 s 58 %, every 0.2 s 47 %,
// from 0.35 m 38 % where 0.45 and 0.5 m gave 35 and 36 %, without the new pose at once 39 %, without the velocity of
// the body 36 % with fewer upright, no catch where the head leans more than 40 degrees 50 %. Without hits, on eight
// seeds of 576 minutes, it caught every 17 to 34 minutes, fell 1 and 1 times where it fell 2 and 1 times and followed
// as close as before. Through nbFigure_ApplyHit, spread over the bones as a game hit until then, it fell after 20 and
// 17 % of the hits catching and after 43 and 45 % without, 14 December 2026; since that day a hit acts where it hits,
// see nbPressHit, and it fell after 34 and 30 % of hits of 80 N s on the chest. The decision after a catch measured
// the bones against the aim from before it and dropped many a figure just caught; since that day against the pose
// caught, see nbTrackTakeCatch, and it fell after 28 and 24 % of them. See tools/protomotions/README.md.
#define NB_MATCH_CATCH_GAP 0.1f
#define NB_MATCH_CATCH_LOW 0.6f

// Going over to another frame only where it costs this share of going on or less, and lies more than this many frames
// away from where the figure plays in the same motion
#define NB_MATCH_BETTER 0.4f
#define NB_MATCH_NEAR 6

// Nor back in the motion it plays by this many frames or fewer: one frame of a recording that fits the start of a walk
// better than the frames after it held TogetherStep there, going back to it every third of a second, the first slow
// step again and again, and the figure never got to speed backward or to the side. Round 261.
#define NB_MATCH_REWIND 15

// Getting under way: where the game steers a figure to move and the frame it plays goes at less than this share of that
// speed, it goes over to a frame that costs NB_MATCH_START of going on or less, where that frame costs less than
// NB_MATCH_START_COST. With NB_MATCH_BETTER alone LegsApart stood: the frame that went backward cost 0.46 of standing
// on, to the side the search found a standing frame, its way worse but its speed nearer the standing one. The bound on
// the cost keeps it from frames that fit badly: without it WideLegs went from standing into running sideways at a cost
// of 47, a jolt of 66 m/s2 instead of 36. Round 261.
#define NB_MATCH_START_SHARE 0.3f
#define NB_MATCH_START 0.6f
#define NB_MATCH_START_COST 8.0f

// How far the velocity of the root of the frame a figure goes over to may lie from that of its body where a network
// keeps it after its bank, now and in the mean over the third of a second ahead, in meters a second of the humanoid of
// 1.8 m: what the body gains at NB_MATCH_ACCEL in NB_MATCH_FADE, the time the velocity of a new frame fades in over.
// Where the frame the search finds goes farther, the figure goes over to the one that fits best within it, or to that
// one where none does. The query asks from the frame the figure plays and knows nothing of the body: a jump to a frame
// that went 1.5 m/s or more from the body was followed by a catch within 0.6 s 24 times in 1000 jumps, one below 0.5
// m/s once in 126 000. Followed by the network of training 6 on six styles, 536 runs of 3 minutes, the animation caught
// its body 4 times where it did 13, the bones went 0.4 m from where they were sent 40 times where they did 190, and the
// figure answered the steering 10 to 20 ms later. With the velocity now alone it fell once, after a frame that stood
// and ran off at once. See "Auffangen nach Sprüngen der Bank" in docs/Roadmap.md.
#define NB_MATCH_REACH ( NB_MATCH_ACCEL * NB_MATCH_FADE )

// The weights of the groups of features, see NB_BANK_GROUPS: way ahead, facing, feet, speed of the feet, speed of the
// root
static const float nbMatchWeights[NB_BANK_GROUPS] = { 3.0f, 1.5f, 0.5f, 0.5f, 0.5f };

// How many times as large the figure is as the humanoid of 1.8 m the bank is made for
static float nbMatchScale( const nbFigure* f )
{
	return f->def.standHeight / NB_HUMANOID_STAND;
}

// The heading the game wants and the velocity, in the frame of the figure, x to its left and z ahead, in meters a
// second
// of the humanoid of 1.8 m the bank is made for
static void nbMatchWish( const nbFigure* f, float scale, float* turn, float* vx, float* vz )
{
	b3Vec3 v = f->steer.velocity;
	b3CosSin cs = b3ComputeCosSin( f->heading );
	// x to the left: (cos h, 0, -sin h), z ahead: (sin h, 0, cos h)
	*vx = ( cs.cosine * v.x - cs.sine * v.z ) / scale;
	*vz = ( cs.sine * v.x + cs.cosine * v.z ) / scale;
	float want = f->steer.heading;
	if ( f->steer.faceVelocity )
	{
		bool moving = v.x * v.x + v.z * v.z > 0.01f * scale * scale;
		want = moving ? b3Atan2( v.x, v.z ) : f->heading;
	}
	*turn = nbWrapAngle( want - f->heading );
}

void nbMatchEaseVelocity( float* vx, float* vz, float wantX, float wantZ, float dt )
{
	float ease = dt / NB_MATCH_EASE;
	float dx = ( wantX - *vx ) * ease, dz = ( wantZ - *vz ) * ease;
	float change = b3Length( ( b3Vec3 ){ dx, 0.0f, dz } ), most = NB_MATCH_ACCEL * dt;
	if ( change > most )
	{
		dx *= most / change;
		dz *= most / change;
	}
	*vx += dx;
	*vz += dz;
}

// The query of a search: the way ahead as the figure would go it toward what the game wants, from the velocity of the
// frame it plays, and its pose as that frame has it
static void nbMatchQuery( const nbFigure* f, const float* now, float scale, float* query )
{
	float turn, wantX, wantZ;
	nbMatchWish( f, scale, &turn, &wantX, &wantZ );
	float vx = now[24], vz = now[26];
	float x = 0.0f, z = 0.0f, h = 0.0f;
	const float dt = 1.0f / 30.0f;
	for ( int step = 1; step <= 30; ++step )
	{
		// The velocity the game wants stays where it is in the frame of the heading the figure has now
		nbMatchEaseVelocity( &vx, &vz, wantX, wantZ, dt );
		x += vx * dt;
		z += vz * dt;
		h += b3ClampFloat( turn - h, -NB_MATCH_TURN * dt, NB_MATCH_TURN * dt );
		if ( step % 10 == 0 )
		{
			int a = step / 10 - 1;
			b3CosSin cs = b3ComputeCosSin( h );
			query[4 * a + 0] = x;
			query[4 * a + 1] = z;
			query[4 * a + 2] = cs.sine;
			query[4 * a + 3] = cs.cosine;
		}
	}
	memcpy( query + 12, now + 12, sizeof( float ) * ( NB_BANK_FEATURES - 12 ) );
}

// The rotation vector of a quaternion, its axis times its angle, the short way round
static b3Vec3 nbMatchLog( b3Quat q )
{
	if ( q.s < 0.0f )
	{
		q = (b3Quat){ { -q.v.x, -q.v.y, -q.v.z }, -q.s };
	}
	float length = b3Length( q.v );
	if ( length < 1.0e-7f )
	{
		return b3MulSV( 2.0f, q.v );
	}
	return b3MulSV( 2.0f * b3Atan2( length, q.s ) / length, q.v );
}

// The quaternion of a rotation vector
static b3Quat nbMatchExp( b3Vec3 r )
{
	float angle = b3Length( r );
	if ( angle < 1.0e-7f )
	{
		return b3NormalizeQuat( (b3Quat){ b3MulSV( 0.5f, r ), 1.0f } );
	}
	b3CosSin cs = b3ComputeCosSin( 0.5f * angle );
	return (b3Quat){ b3MulSV( cs.sine / angle, r ), cs.cosine };
}

// An offset that fades from x0 going at v0 to zero at span, there at rest and without acceleration: the polynomial of
// inertialization as games use it, taken as an idea. One that heads for zero so fast that it would overshoot fades
// sooner. One that still grows keeps how fast it goes and turns back within the span: set at rest, the pelvis of a
// figure that stopped out of a run while it came down went from falling at 0.78 m/s to rising at 0.54 in one update,
// 79 m/s squared, round 257.
static void nbMatchFadeStart( float x0, float* v0, float* span )
{
	if ( x0 * *v0 > 0.0f )
	{
		return;
	}
	if ( *v0 != 0.0f )
	{
		float soon = -5.0f * x0 / *v0;
		if ( soon > 0.0f && soon < *span )
		{
			*span = soon;
		}
	}
}

static float nbMatchFade( float x0, float v0, float span, float t )
{
	if ( t >= span || span <= 0.0f )
	{
		return 0.0f;
	}
	float t2 = span * span;
	float a0 = ( -8.0f * v0 * span - 20.0f * x0 ) / t2;
	float a = -( a0 * t2 + 6.0f * v0 * span + 12.0f * x0 ) / ( 2.0f * t2 * t2 * span );
	float b = ( 3.0f * a0 * t2 + 16.0f * v0 * span + 30.0f * x0 ) / ( 2.0f * t2 * t2 );
	float c = -( 3.0f * a0 * t2 + 12.0f * v0 * span + 20.0f * x0 ) / ( 2.0f * t2 * span );
	return ( ( ( ( a * t + b ) * t + c ) * t + 0.5f * a0 ) * t + v0 ) * t + x0;
}

// One rotation that fades: how far the pose it had lies from the new one, and how fast that changed from the update
// before the last, which it had where it was not fresh. Where rate is not zero the offset fades no faster than that from
// rest, over a longer span, but one that still grows over no more than NB_MATCH_ARM_GROW times the time it would take
// to grow by itself at the speed it goes, see NB_MATCH_ARM_RATE.
static void nbMatchFadeRotation( nbFigure* f, int slot, b3Quat had, b3Quat before, b3Quat now, b3Quat nowBefore, bool fresh,
								 float timeStep, float fade, float rate )
{
	b3Vec3 offset = nbMatchLog( b3NormalizeQuat( b3MulQuat( had, b3Conjugate( now ) ) ) );
	b3Vec3 earlier = fresh ? offset : nbMatchLog( b3NormalizeQuat( b3MulQuat( before, b3Conjugate( nowBefore ) ) ) );
	float x0 = b3Length( offset );
	b3Vec3 axis = x0 > 1.0e-7f ? b3MulSV( 1.0f / x0, offset ) : b3Vec3_zero;
	float v0 = timeStep > 0.0f ? b3Dot( b3Sub( offset, earlier ), axis ) / timeStep : 0.0f;
	float span = fade;
	if ( rate > 0.0f )
	{
		span = b3MaxFloat( fade, NB_MATCH_FADE_PEAK * x0 / rate );
		if ( x0 * v0 > 0.0f )
		{
			span = b3MinFloat( span, b3MaxFloat( fade, NB_MATCH_ARM_GROW * x0 / v0 ) );
		}
	}
	nbMatchFadeStart( x0, &v0, &span );
	f->matchAxis[slot] = axis;
	f->matchFrom[slot] = x0;
	f->matchRate[slot] = v0;
	f->matchSpan[slot] = span;
}

// How far each ball joint lies past its limits in the pose its offset starts from, see nbMatchHoldJoints
static void nbMatchKeepJumpPast( nbFigure* f );

// Go over to a frame: the offsets of the pose, root and height from the bank as they are now and how fast they went,
// which fade from here, see nbMatchFade; that of the velocity of the capsule follows in the next update. Those of the
// arms fade no faster than armRate where it is not zero, see NB_MATCH_ARM_RATE.
static void nbMatchJump( nbFigure* f, const nbMotionBank* bank, float time, bool fresh, float timeStep, float fade,
						 float armRate )
{
	float rate = nbMotionBank_GetInfo( bank ).frameRate;
	b3Quat pose[nb_humanoidBoneCount], poseBefore[nb_humanoidBoneCount];
	b3Transform root, rootBefore;
	b3Vec3 ground, groundBefore;
	float heading, headingBefore;
	nbBankSample( bank, time, pose, &root, &ground, &heading );
	int first = nbMotionBank_GetMotionStart( bank, nbBankMotionOf( bank, (int)time ) );
	nbBankSample( bank, b3MaxFloat( time - rate * timeStep, (float)first ), poseBefore, &rootBefore, &groundBefore,
				  &headingBefore );
	float scale = nbMatchScale( f );
	for ( int i = 1; i < nb_humanoidBoneCount; ++i )
	{
		bool arm = i >= nb_humanoidUpperArmLeft && i <= nb_humanoidHandRight;
		nbMatchFadeRotation( f, i, f->pose[i], f->matchBefore[i], pose[i], poseBefore[i], fresh, timeStep, fade,
							 arm ? armRate : 0.0f );
	}
	nbMatchFadeRotation( f, 0, f->root.q, f->matchBefore[0], root.q, rootBefore.q, fresh, timeStep, fade, 0.0f );
	float x0 = f->root.p.y - root.p.y * scale;
	float earlier = fresh ? x0 : f->matchHeightBefore - rootBefore.p.y * scale;
	float v0 = timeStep > 0.0f ? ( x0 - earlier ) / timeStep : 0.0f;
	float span = fade;
	nbMatchFadeStart( x0, &v0, &span );
	f->matchHeightFrom = x0;
	f->matchHeightRate = v0;
	f->matchHeightSpan = span;
	f->matchVelocityDue = fresh == false;
	f->matchVelocityFrom = b3Vec3_zero;
	f->matchVector = false;
	f->matchTime = time;
	f->matchGround = ground;
	f->matchGroundHeading = heading;
	f->matchSince = 0.0f;
	nbMatchKeepJumpPast( f );
}

// A figure that followed its animation with a network goes back to it, see nbFigure_StopTracking: its pose and root
// are those of the bodies, see nbTakeBodyPose, and the offsets from the frame of the bank it plays fade from there and
// from how fast the bodies went against the bank, over NB_MATCH_STOP_FADE. The pose a moment before comes from the
// velocities of the bodies; the capsule goes on from the velocity of the pelvis over the ground. Every component of the
// offset of a rotation fades on its own, without the shorter fade of nbMatchFadeStart, so that the velocity of the body
// carries over also across the offset: along it only, as the other offsets fade, little of it carries over where the
// body is near the bank.
void nbMatchFromBody( nbFigure* f )
{
	const nbMotionBank* bank = f->bank;
	if ( bank == NULL )
	{
		return;
	}
	const float dt = NB_MATCH_STOP_LOOK;
	b3Quat world[nb_humanoidBoneCount];
	for ( int i = 0; i < nb_humanoidBoneCount; ++i )
	{
		b3BodyId body = f->bones[i].bodyId;
		b3Vec3 spin = b3Body_GetAngularVelocity( body );
		world[i] = b3NormalizeQuat( b3MulQuat( nbMatchExp( b3MulSV( -dt, spin ) ), b3Body_GetRotation( body ) ) );
	}
	for ( int i = 1; i < nb_humanoidBoneCount; ++i )
	{
		const nbBone* bone = f->bones + i;
		f->matchBefore[i] = b3NormalizeQuat( b3InvMulQuat( b3MulQuat( world[bone->parent], bone->rest.q ), world[i] ) );
	}
	f->matchBefore[0] = b3NormalizeQuat( b3InvMulQuat( f->frame.q, world[0] ) );
	b3Vec3 velocity = b3Body_GetLinearVelocity( f->bones[0].bodyId );
	b3Vec3 up = b3RotateVector( f->frame.q, b3Vec3_axisY );
	f->matchHeightBefore = f->root.p.y - dt * b3Dot( velocity, up );
	f->matchVelocity = b3MulSub( velocity, b3Dot( velocity, up ), up );
	nbMatchJump( f, bank, f->matchTime, false, dt, NB_MATCH_STOP_FADE, 0.0f );

	// The rotations again, every component on its own
	float rate = nbMotionBank_GetInfo( bank ).frameRate;
	b3Quat pose[nb_humanoidBoneCount], poseBefore[nb_humanoidBoneCount];
	b3Transform root, rootBefore;
	b3Vec3 ground;
	float heading;
	nbBankSample( bank, f->matchTime, pose, &root, &ground, &heading );
	int first = nbMotionBank_GetMotionStart( bank, nbBankMotionOf( bank, (int)f->matchTime ) );
	nbBankSample( bank, b3MaxFloat( f->matchTime - rate * dt, (float)first ), poseBefore, &rootBefore, &ground, &heading );
	pose[0] = root.q;
	poseBefore[0] = rootBefore.q;
	for ( int i = 0; i < nb_humanoidBoneCount; ++i )
	{
		b3Quat had = i == 0 ? f->root.q : f->pose[i];
		b3Vec3 offset = nbMatchLog( b3NormalizeQuat( b3MulQuat( had, b3Conjugate( pose[i] ) ) ) );
		b3Vec3 earlier = nbMatchLog( b3NormalizeQuat( b3MulQuat( f->matchBefore[i], b3Conjugate( poseBefore[i] ) ) ) );
		f->matchFrom3[i] = offset;
		f->matchRate3[i] = b3MulSV( 1.0f / dt, b3Sub( offset, earlier ) );
	}
	f->matchVector = true;
}

static void nbMatchPlanLift( nbFigure* f, const nbMotionBank* bank, float time, float fade );

void nbMatchStartThrough( const nbWorld* world, nbFigure* f, const nbMotionBank* bank, float time, float fade )
{
	nbMatchPlanLift( f, bank, time, fade );
	if ( f->matchThrough == false )
	{
		f->walkBank = f->bank;
	}
	f->bank = bank;
	f->matchThrough = true;
	f->matchVelocity = b3Vec3_zero;
	f->matchCaught = 0.0f;
	f->matchClock = 0.0f;
	// From the pose and root it has, at rest
	nbMatchJump( f, bank, time, true, 0.0f, fade, 0.0f );
	// Not fresh in the update it starts in or the next, so it does not look for a frame of its own, see nbMatchAdvance
	f->matchUpdate = world->figureUpdates;
}

// The offset of a rotation as it fades, see nbMatchJump and nbMatchFromBody
static b3Vec3 nbMatchOffset( const nbFigure* f, int slot )
{
	if ( f->matchVector )
	{
		b3Vec3 x0 = f->matchFrom3[slot], v0 = f->matchRate3[slot];
		float t = f->matchSince, span = NB_MATCH_STOP_FADE;
		return (b3Vec3){ nbMatchFade( x0.x, v0.x, span, t ), nbMatchFade( x0.y, v0.y, span, t ),
						 nbMatchFade( x0.z, v0.z, span, t ) };
	}
	return b3MulSV( nbMatchFade( f->matchFrom[slot], f->matchRate[slot], f->matchSpan[slot], f->matchSince ),
					f->matchAxis[slot] );
}

float nbMatchOffsetLength( const nbFigure* f, int slot )
{
	return b3Length( nbMatchOffset( f, slot ) );
}

// The rotation of a joint as Box3D sees it for a bone rotated against its rest pose, see nbJointRotation in figure.c,
// with its scalar not below zero
static b3Quat nbMatchJointOf( const nbBone* bone, b3Quat rotation )
{
	b3Quat q = b3NormalizeQuat( b3MulQuat( b3MulQuat( b3Conjugate( bone->jointFrame ), rotation ), bone->jointFrame ) );
	return q.s < 0.0f ? b3NegateQuat( q ) : q;
}

// The twist of such a rotation about the z axis of the joint frame, the axis of a hinge: the direction (s, z) of the
// rotation, at half the angle of the hinge. False for a swing of half a turn, which has none.
static bool nbMatchTwistOf( b3Quat q, b3Quat* twist )
{
	if ( q.s * q.s + q.v.z * q.v.z < 1.0e-12f )
	{
		return false;
	}
	*twist = b3NormalizeQuat( (b3Quat){ { 0.0f, 0.0f, q.v.z }, q.s } );
	return true;
}

// The twist of a hinge that Box3D reads as an angle, see b3GetTwistAngle: by that reading its joint holds its limits
// and nbCheckPoseJoint tells whether a pose lies within them. The sine and cosine of Box3D are close, not exact, see
// nbBone::lowerAngle, so the angle they are asked for is corrected by what the twist they give reads, twice.
static b3Quat nbMatchTwistAt( float angle )
{
	float ask = angle;
	b3Quat twist = b3Quat_identity;
	for ( int i = 0; i < 3; ++i )
	{
		b3CosSin half = b3ComputeCosSin( 0.5f * ask );
		twist = (b3Quat){ { 0.0f, 0.0f, half.sine }, half.cosine };
		ask += angle - b3GetTwistAngle( twist );
	}
	return twist;
}

// A hinge follows the offset that fades after its bank went over to another frame only as far as its limits, an elbow
// and a knee. The offset is how far the pose it had lay from the frame it went to, and it is laid on the frames that
// follow while it fades, see nbMatchJump; one that still grows keeps how fast it goes. Where those frames turn the hinge
// toward a limit, or the offset grows toward it, the sum lies past the limit although the pose before and every frame
// lie within. Held here, the hinge stays at its limit until frame and offset together come back within: at the limit
// as the joint of Box3D reads it, by the angle of its twist, see nbMatchTwistAt.
// A frame that lies past that limit itself stays as it is recorded, as an elbow a recording bends farther than the
// figure does: the hinge then goes as far as its frame. The swing of the joint stays as it is.
// 21 December 2026, the 360 motions of 60 s Training 8d plays after its banks, 1 296 000 updates: the offset pushed a
// forearm farther past a limit than its frame in 12 508 updates of the two, by more than 5 degrees in 4165, 20 in 1539
// and 77 at the most, a shin in 2, and in every one of them an offset was fading within its span: the frames went on
// toward the limit under it, by 85 degrees in the mean where it was more than 20, see tools/measure/elbow_jumps.py. The
// frames of the banks stretch no elbow past its limit. Of the 648 360 frames those motions give the training, at 30 a second, an
// elbow lay stretched past its range in 6290, the left by more than 20 degrees in 304 and the right in 371. Held, in
// none; an elbow lies bent past its range only as its frames do, the right in 6687 frames by up to 3.9 degrees. The
// wrists lie elsewhere in 1.3 percent of the frames, by 4 mm in the median and 0.34 m at the most, an ankle in one
// frame by 6 mm, all else to the bit. Followed by the network of Training 6 under strong pushes, twelve styles, 336
// runs, steered as by a gamepad and at random: it fell after a push 283 times in 22 811 where it fell 298 times in
// 22 750, in more runs 73 times and in fewer 81, and the animation caught its body 6133 times where it did 6136.
// Getting up after a bank, 96 falls, took as long as before to the frame.
// A first version held a hinge at the cosine and sine of half its limit as nbBone keeps them: 0.08 degrees past the
// limit to stretch as the joint and the model of the training read it, in 6157 of those frames, see
// tools/measure/hinge_npz.py.
// The ball joints are held after this, see nbMatchHoldJoints.
static void nbMatchHoldHinges( nbFigure* f, const b3Quat* frame )
{
	for ( int i = 1; i < nb_humanoidBoneCount; ++i )
	{
		const nbBone* bone = f->bones + i;
		if ( bone->joint != nb_hingeJoint )
		{
			continue;
		}
		b3Quat q = nbMatchJointOf( bone, f->pose[i] );
		float angle = b3GetTwistAngle( q );
		if ( angle >= bone->lowerAngle - NB_MATCH_HINGE_SLACK && angle <= bone->upperAngle + NB_MATCH_HINGE_SLACK )
		{
			continue;
		}
		b3Quat twist, frameTwist;
		if ( nbMatchTwistOf( q, &twist ) == false || nbMatchTwistOf( nbMatchJointOf( bone, frame[i] ), &frameTwist ) == false )
		{
			continue;
		}

		// Through which limit it went: an elbow that was bent, over frames that bend it again while its offset fades,
		// comes past half a turn and reads as stretched, so the angle it has does not tell. The angle of the frame and what the
		// offset turns about the hinge, together; where that sum lies within, as an offset about another axis leaves
		// it, the angle it has.
		b3Quat offset = nbMatchExp( nbMatchOffset( f, i ) );
		float turn = b3InvRotateVector( bone->jointFrame, offset.v ).z;
		float frameAngle = b3GetTwistAngle( frameTwist );
		float sum = frameAngle + 2.0f * b3Atan2( turn, offset.s );
		bool above = sum > bone->upperAngle || ( sum >= bone->lowerAngle && angle > bone->upperAngle );
		float limit = above ? bone->upperAngle : bone->lowerAngle;
		float side = above ? 1.0f : -1.0f;
		b3Quat to;
		if ( side * ( frameAngle - limit ) > 0.0f )
		{
			// The frame lies past that limit: no farther than the frame, and as it is where the offset turns it back
			if ( side * turn <= 0.5f * NB_MATCH_HINGE_SLACK )
			{
				continue;
			}
			to = frameTwist;
		}
		else
		{
			to = nbMatchTwistAt( limit - side * NB_MATCH_HINGE_SLACK );
		}
		b3Quat held = b3MulQuat( b3MulQuat( q, b3Conjugate( twist ) ), to );
		f->pose[i] = b3NormalizeQuat( b3MulQuat( b3MulQuat( bone->jointFrame, held ), b3Conjugate( bone->jointFrame ) ) );
	}
}

static void nbMatchKeepJumpPast( nbFigure* f )
{
	nbFigureReadLimits( f );
	for ( int i = 1; i < nb_humanoidBoneCount; ++i )
	{
		const nbBone* bone = f->bones + i;
		if ( bone->joint != nb_ballJoint )
		{
			continue;
		}
		nbCheckBone check = nbFigureCheckBone( f, i, f->pose );
		f->matchJumpPast[i] = nbCheckJointRotation( &check, nbMatchJointOf( bone, f->pose[i] ) );
		f->matchJumpOffset[i] = f->matchFrom[i];
	}
}

// The twist about z and the swing of a ball joint about the center of its limits, as nbCheckJointRotation takes them
// apart, for a bone rotated against its rest pose. False for a swing of half a turn, which has no twist to take apart.
static bool nbMatchJointApart( const nbBone* bone, const nbCheckBone* check, b3Quat rotation, b3Quat* twist, b3Quat* swing )
{
	b3Quat q = nbMatchJointOf( bone, rotation );
	if ( check->hasLimitCenter )
	{
		q = b3NormalizeQuat( b3InvMulQuat( check->limitCenter, q ) );
		q = q.s < 0.0f ? b3NegateQuat( q ) : q;
	}
	float w = sqrtf( q.v.z * q.v.z + q.s * q.s );
	if ( w < FLT_EPSILON )
	{
		return false;
	}
	*twist = (b3Quat){ { 0.0f, 0.0f, q.v.z / w }, q.s / w };
	*swing = check->swingAfterTwist ? b3MulQuat( b3Conjugate( *twist ), q ) : b3MulQuat( q, b3Conjugate( *twist ) );
	return true;
}

// The rotation of a bone against its rest pose whose ball joint has shares[0] of a twist and shares[1] of a swing, see
// nbMatchJointApart
static b3Quat nbMatchJointTogether( const nbBone* bone, const nbCheckBone* check, b3Quat twist, b3Quat swing,
									const float* shares )
{
	swing = nbWithinShare( swing, shares[1] );
	twist = nbWithinShare( twist, shares[0] );
	b3Quat q = check->swingAfterTwist ? b3MulQuat( twist, swing ) : b3MulQuat( swing, twist );
	if ( check->hasLimitCenter )
	{
		q = b3MulQuat( check->limitCenter, q );
	}
	return b3NormalizeQuat( b3MulQuat( b3MulQuat( bone->jointFrame, q ), b3Conjugate( bone->jointFrame ) ) );
}

// A ball joint that lies more than NB_MATCH_JOINT_SLACK past most[0] in its twist or most[1] in its swing, as now tells:
// the largest share of that twist or swing with which it lies that far within them, turned back about its own axis
static b3Quat nbMatchJointWithin( const nbBone* bone, const nbCheckBone* check, b3Quat rotation, nbJointCheck now,
								  const float* most )
{
	b3Quat twist, swing;
	if ( nbMatchJointApart( bone, check, rotation, &twist, &swing ) == false )
	{
		return rotation;
	}
	float shares[2] = { 1.0f, 1.0f };
	for ( int part = 0; part < 2; ++part )
	{
		if ( ( part == 0 ? now.twist : now.swing ) <= most[part] + NB_MATCH_JOINT_SLACK )
		{
			continue;
		}
		float low = 0.0f, high = 1.0f;
		for ( int k = 0; k < NB_MATCH_JOINT_STEPS; ++k )
		{
			shares[part] = 0.5f * ( low + high );
			b3Quat q = nbMatchJointOf( bone, nbMatchJointTogether( bone, check, twist, swing, shares ) );
			nbJointCheck there = nbCheckJointRotation( check, q );
			if ( ( part == 0 ? there.twist : there.swing ) > most[part] - NB_MATCH_JOINT_SLACK )
			{
				high = shares[part];
			}
			else
			{
				low = shares[part];
			}
		}
		shares[part] = low;
	}
	return nbMatchJointTogether( bone, check, twist, swing, shares );
}

// A ball joint follows the offset that fades after its bank went over to another frame only as far past its limits as
// it may, as nbMatchHoldHinges holds a hinge: as far as its frame lies past them, a twist through the same limit, or as
// far as the fading rest of what it had in the pose the offset started from, that times the length of its offset now
// over its length then, whichever is more. Held, it keeps the largest share of its twist and the largest of its swing
// with which it lies NB_MATCH_JOINT_SLACK within that, each turned back about its own axis as nbHumanoidFeetWithin
// turns a foot: trunk, neck, head, shoulders, wrists, hips and ankles alike. The rest of the pose before the jump may
// stay: cut off at the jump, a pose that lay past its limits already jumps, as LeanBack records its thighs up to 18
// degrees past the hip, and ankles went up to 0.27 m elsewhere.
// 21 December 2026, the 360 motions of 60 s Training 8d plays after its banks, 1 296 000 updates: the offsets pushed a
// ball joint farther past its limits than its frame and the rest of the jump in 14 716 updates of a joint, by more than
// 5 degrees in 298 and 20 in 10, the left upper arm of Punch 48 degrees in its swing with an offset that still grew at
// 329 degrees a second. Held, in none. Where a thigh is turned otherwise, by 0.28 degrees in the median and 5.6 at the
// most, its ankle lies 3.4 mm elsewhere in the median and 87 mm at the most; in 242 of the 648 360 frames those motions
// give the training an ankle lies more than 20 mm elsewhere, and of the 352 919 steps in which an ankle stands it goes
// more than 5 mm in 32. Followed by the network of Training 6 under strong pushes, twelve styles, 1344 runs: it fell
// after a push 1277 times in 91 329 where it fell 1227 times in 91 462, in more runs 328 and in fewer 301 (p = 0.30),
// and caught its body 24 744 times where it did 25 119 (p = 0.027); getting up after a bank, 96 falls, took as long as
// before to the frame.
// No way holds a thigh at the limit of the hip and leaves its ankle where it is: with hip and ankle fixed a leg turns
// only about the line between them. Turning it so left 2393 of those updates past and kinked the thighs by more than
// 20 degrees in 1/30 s 31 times where they did once; holding all but the thighs left the feet to the bit and thighs up
// to 5.6 degrees past. See tools/measure/joints_hold.patch.
static void nbMatchHoldJoints( nbFigure* f, const b3Quat* frame )
{
	nbFigureReadLimits( f );
	for ( int i = 1; i < nb_humanoidBoneCount; ++i )
	{
		const nbBone* bone = f->bones + i;
		if ( bone->joint != nb_ballJoint )
		{
			continue;
		}
		// A foot with the limits for the angle of its knee by now
		nbCheckBone check = nbFigureCheckBone( f, i, f->pose );
		nbJointCheck now = nbCheckJointRotation( &check, nbMatchJointOf( bone, f->pose[i] ) );
		if ( now.twist <= NB_MATCH_JOINT_SLACK && now.swing <= NB_MATCH_JOINT_SLACK )
		{
			continue;
		}

		// As far past as its frame, a twist through the same limit, or as the fading rest of what it had at the jump
		nbCheckBone ofFrame = nbFigureCheckBone( f, i, frame );
		nbJointCheck inFrame = nbCheckJointRotation( &ofFrame, nbMatchJointOf( bone, frame[i] ) );
		nbJointCheck jump = f->matchJumpPast[i];
		float had = f->matchJumpOffset[i];
		float rest = had > 1.0e-6f ? b3MinFloat( b3Length( nbMatchOffset( f, i ) ) / had, 1.0f ) : 0.0f;
		float most[2] = { 0.0f, 0.0f };
		if ( inFrame.twist > 0.0f && inFrame.twistLimit == now.twistLimit )
		{
			most[0] = inFrame.twist;
		}
		if ( inFrame.swing > 0.0f )
		{
			most[1] = inFrame.swing;
		}
		if ( jump.twist > 0.0f && jump.twistLimit == now.twistLimit )
		{
			most[0] = b3MaxFloat( most[0], rest * jump.twist );
		}
		if ( jump.swing > 0.0f )
		{
			most[1] = b3MaxFloat( most[1], rest * jump.swing );
		}
		if ( now.twist <= most[0] + NB_MATCH_JOINT_SLACK && now.swing <= most[1] + NB_MATCH_JOINT_SLACK )
		{
			continue;
		}
		f->pose[i] = nbMatchJointWithin( bone, &check, f->pose[i], now, most );
	}
}

// The way of a lying figure into a frame of the bank it gets up after: the offsets of its pose and root from the frame
// as rotation vectors, slot 0 the root, that of its height, and how low the pose it lies in reaches into the ground
typedef struct nbLyingWay
{
	const nbMotionBank* bank;
	float time;
	float fade;
	b3Vec3 offsets[nb_humanoidBoneCount];
	float height;
	float low;
} nbLyingWay;

// How high the lowest point of the body is in a pose, in the frame of its root, a box with its edges rounded
static float nbMatchLowest( const nbFigure* f, const b3Quat* pose, b3Transform root )
{
	b3Transform at[nb_humanoidBoneCount];
	float lowest = FLT_MAX;
	for ( int i = 0; i < nb_humanoidBoneCount; ++i )
	{
		const nbBone* bone = f->bones + i;
		b3Transform local = { bone->rest.p, b3MulQuat( bone->rest.q, pose[i] ) };
		at[i] = i == 0 ? root : b3MulTransforms( at[bone->parent], local );
		float low;
		if ( bone->shape == nb_capsuleBone )
		{
			low = b3MinFloat( b3TransformPoint( at[i], bone->start ).y, b3TransformPoint( at[i], bone->end ).y ) - bone->radius;
		}
		else
		{
			b3Vec3 h = bone->halfExtents;
			float round = bone->shape == nb_roundedBoxBone
							  ? b3ClampFloat( bone->radius, 0.0f, 0.95f * b3MinFloat( h.x, b3MinFloat( h.y, h.z ) ) )
							  : 0.0f;
			low = b3TransformPoint( at[i], bone->center ).y - round -
				  b3AbsFloat( b3RotateVector( at[i].q, b3Vec3_axisX ).y ) * ( h.x - round ) -
				  b3AbsFloat( b3RotateVector( at[i].q, b3Vec3_axisY ).y ) * ( h.y - round ) -
				  b3AbsFloat( b3RotateVector( at[i].q, b3Vec3_axisZ ).y ) * ( h.z - round );
		}
		lowest = b3MinFloat( lowest, low );
	}
	return lowest;
}

static nbLyingWay nbMatchLyingWay( const nbFigure* f, const nbMotionBank* bank, float time, float fade, float low )
{
	nbLyingWay way;
	b3Quat pose[nb_humanoidBoneCount];
	b3Transform root;
	b3Vec3 ground;
	float heading;
	nbBankSample( bank, time, pose, &root, &ground, &heading );
	way.bank = bank;
	way.time = time;
	way.fade = fade;
	way.offsets[0] = nbMatchLog( b3NormalizeQuat( b3MulQuat( f->root.q, b3Conjugate( root.q ) ) ) );
	for ( int i = 1; i < nb_humanoidBoneCount; ++i )
	{
		way.offsets[i] = nbMatchLog( b3NormalizeQuat( b3MulQuat( f->pose[i], b3Conjugate( pose[i] ) ) ) );
	}
	way.height = f->root.p.y - root.p.y * nbMatchScale( f );
	way.low = low;
	return way;
}

// How far the body reaches into the ground on that way after a time, deeper than the pose it lies in and the recording
// do themselves there, which fade over as the pose does; and by how much an upper arm twists past the limits of its
// shoulder there, in radians. The joints are taken without their limits, see nbMatchHoldJoints.
static float nbMatchSinks( const nbFigure* f, const nbLyingWay* way, float t, float* twists )
{
	float share = nbMatchFade( 1.0f, 0.0f, way->fade, t );
	float scale = nbMatchScale( f );
	b3Quat pose[nb_humanoidBoneCount];
	b3Transform root;
	b3Vec3 ground;
	float heading;
	float last = (float)nbBankLastFrame( way->bank, (int)way->time );
	float time = b3MinFloat( way->time + nbMotionBank_GetInfo( way->bank ).frameRate * t, last );
	nbBankSample( way->bank, time, pose, &root, &ground, &heading );
	root.p.y *= scale;
	float recorded = b3MinFloat( nbMatchLowest( f, pose, root ), 0.0f );
	root.p.y += share * way->height;
	root.q = b3NormalizeQuat( b3MulQuat( nbMatchExp( b3MulSV( share, way->offsets[0] ) ), root.q ) );
	for ( int i = 1; i < nb_humanoidBoneCount; ++i )
	{
		pose[i] = b3NormalizeQuat( b3MulQuat( nbMatchExp( b3MulSV( share, way->offsets[i] ) ), pose[i] ) );
	}
	*twists = 0.0f;
	for ( int side = 0; side < 2; ++side )
	{
		int i = side == 0 ? nb_humanoidUpperArmLeft : nb_humanoidUpperArmRight;
		nbCheckBone check = nbFigureCheckBone( f, i, pose );
		*twists = b3MaxFloat( *twists, nbCheckJointRotation( &check, nbMatchJointOf( f->bones + i, pose[i] ) ).twist );
	}
	return b3MaxFloat( recorded + share * ( way->low - recorded ) - nbMatchLowest( f, pose, root ), 0.0f );
}

// The part about up of the rotation from the root of a frame to that of a lying figure, both in their frames on the
// ground: turned back by it, the root of the figure is nearest the one of the frame, without spinning over the ground.
// On the belly the pelvis faces down, and which way it faces over the ground is next to chance.
static b3Quat nbLyingTurn( const nbMotionBank* bank, int frame, b3Quat root )
{
	b3Quat pose[nb_humanoidBoneCount];
	b3Transform at;
	b3Vec3 ground;
	float heading;
	nbBankSample( bank, (float)frame, pose, &at, &ground, &heading );
	b3Quat between = b3MulQuat( root, b3Conjugate( at.q ) );
	float length = sqrtf( between.s * between.s + between.v.y * between.v.y );
	if ( length < 1.0e-3f )
	{
		return b3Quat_identity;
	}
	float sign = between.s < 0.0f ? -1.0f : 1.0f;
	return (b3Quat){ { 0.0f, sign * between.v.y / length, 0.0f }, sign * between.s / length };
}

int nbMatchFindLying( nbFigure* f, const nbMotionBank* bank, float stands, float fade, float* turn )
{
	b3Quat lies = f->root.q;
	b3Quat bestTurn = b3Quat_identity;
	nbFigureReadLimits( f );
	nbLyingFrame frames[NB_LYING_LOOKS];
	float scale = nbMatchScale( f );
	int count = nbBankFindLying( bank, f->pose, f->root, scale, stands, frames, NB_LYING_LOOKS );
	float low = b3MinFloat( nbMatchLowest( f, f->pose, f->root ), 0.0f );
	int best = -1;
	float least = FLT_MAX;
	for ( int i = 0; i < count && frames[i].cost < least; ++i )
	{
		b3Quat about = nbLyingTurn( bank, frames[i].frame, lies );
		f->root.q = b3NormalizeQuat( b3InvMulQuat( about, lies ) );
		nbLyingWay way = nbMatchLyingWay( f, bank, (float)frames[i].frame, fade, low );
		float cost = frames[i].cost;
		for ( int k = 1; k <= NB_LYING_STEPS && cost < least; ++k )
		{
			float twists;
			float sinks = nbMatchSinks( f, &way, NB_LYING_PART * fade * (float)k / (float)NB_LYING_STEPS, &twists );
			cost = b3MaxFloat( cost, frames[i].cost + NB_LYING_SINK * sinks / scale + NB_LYING_TWIST * twists );
		}
		if ( cost < least )
		{
			least = cost;
			best = frames[i].frame;
			bestTurn = about;
		}
	}
	f->root.q = lies;
	*turn = 2.0f * b3Atan2( bestTurn.v.y, bestTurn.s );
	return best;
}

// How far the root rises on the way so that the body stays on the ground: at every part of the fade the most it sinks
// within NB_MATCH_LIFT_REACH parts, evened out over as many, from zero and back to zero. Risen by just what it sinks,
// the pelvis jerked, at up to 13 m/s. The ground is the plane of its frame: on steps and slopes that is not the ground
// under every limb.
static void nbMatchPlanLift( nbFigure* f, const nbMotionBank* bank, float time, float fade )
{
	nbLyingWay way = nbMatchLyingWay( f, bank, time, fade, b3MinFloat( nbMatchLowest( f, f->pose, f->root ), 0.0f ) );
	float sinks[NB_MATCH_LIFTS + 1], most[NB_MATCH_LIFTS + 1];
	for ( int k = 0; k <= NB_MATCH_LIFTS; ++k )
	{
		float twists;
		sinks[k] = nbMatchSinks( f, &way, fade * (float)k / (float)NB_MATCH_LIFTS, &twists );
	}
	const int reach = NB_MATCH_LIFT_REACH;
	for ( int k = 0; k <= NB_MATCH_LIFTS; ++k )
	{
		most[k] = 0.0f;
		for ( int j = b3MaxInt( k - reach, 0 ); j <= b3MinInt( k + reach, NB_MATCH_LIFTS ); ++j )
		{
			most[k] = b3MaxFloat( most[k], sinks[j] );
		}
	}
	for ( int k = 0; k <= NB_MATCH_LIFTS; ++k )
	{
		float sum = 0.0f;
		for ( int j = b3MaxInt( k - reach, 0 ); j <= b3MinInt( k + reach, NB_MATCH_LIFTS ); ++j )
		{
			sum += most[j];
		}
		float ease = b3MinFloat( (float)b3MinInt( k, NB_MATCH_LIFTS - k ) / (float)reach, 1.0f );
		f->matchLift[k] = sum / (float)( 2 * reach + 1 ) * ease * ease * ( 3.0f - 2.0f * ease );
	}
}

// How far the root is risen by now, see nbMatchPlanLift
static float nbMatchLiftNow( const nbFigure* f )
{
	if ( f->matchThrough == false || f->matchSince >= f->matchHeightSpan )
	{
		return 0.0f;
	}
	float at = f->matchSince / f->matchHeightSpan * (float)NB_MATCH_LIFTS;
	int k = b3ClampInt( (int)at, 0, NB_MATCH_LIFTS - 1 );
	return f->matchLift[k] + ( at - (float)k ) * ( f->matchLift[k + 1] - f->matchLift[k] );
}

// How far the root goes so that a foot on the ground stays where it stood while the heading turns by steer on top of
// the recording: the figure turns about its standing foot, where both stand about the one that moves less, and about
// its root in the air. Turned about the root, a foot 0.2 m from it slides at 0.1 m/s while the steering turns at its
// most, and the steering turns most of the time, the recordings going in curves. Round 260: on twelve styles the
// standing feet slid 0.036 m/s more than in the recordings in the median, CrossOver 0.053 and DuckFoot 0.073 more,
// without the steering 0.007 and 0.015; turned about the standing foot 0.019 in the median and no style 0.05 more, on
// eighteen other styles 0.011 instead of 0.030. About the middle of both feet where both stand gave 0.023.
static b3Vec3 nbMatchPivot( const nbMotionBank* bank, float time, float heading, float steer, float scale )
{
	bool feet[2];
	nbBankFeet( bank, time, feet );
	const float* features = nbBankFeaturesAt( bank, time );
	if ( ( feet[0] == false && feet[1] == false ) || steer == 0.0f )
	{
		return b3Vec3_zero;
	}
	int k = feet[0] ? 0 : 1;
	if ( feet[0] && feet[1] )
	{
		float s0 = features[18] * features[18] + features[20] * features[20];
		float s1 = features[21] * features[21] + features[23] * features[23];
		k = s1 < s0 ? 1 : 0;
	}
	float x = features[12 + 3 * k] * scale, z = features[12 + 3 * k + 2] * scale;
	// In the world a point of the figure at x to its left and z ahead lies at x (cos h, 0, -sin h) + z (sin h, 0, cos h)
	b3CosSin was = b3ComputeCosSin( heading );
	b3CosSin will = b3ComputeCosSin( heading + steer );
	return (b3Vec3){ ( was.cosine - will.cosine ) * x + ( was.sine - will.sine ) * z, 0.0f,
					 ( will.sine - was.sine ) * x + ( was.cosine - will.cosine ) * z };
}

// The features of a frame as the figure is now, for a search that starts fresh: its feet where its bones have them,
// seen from its root over the ground in the heading it has, at rest, and its root going as its capsule goes. The way
// ahead stays empty, nbMatchQuery lays it out. Before, a fresh search asked from the frame the figure had last played:
// back on its feet after a fall that was a frame at a run, the animation ran off at 1.2 m/s on average while the body
// only just stood, and a network following it lost the body again within 0.4 s, 14 of 53 falls steered as by a gamepad.
// With this start one of 16 is left. The feet are taken at rest also where the figure walks with its gait.
void nbMatchOwnFeatures( const nbFigure* f, float scale, float* out )
{
	memset( out, 0, sizeof( float ) * NB_BANK_FEATURES );
	b3CosSin cs = b3ComputeCosSin( f->heading );
	b3WorldTransform rootNow = b3Body_GetTransform( f->bones[0].bodyId );
	for ( int k = 0; k < 2; ++k )
	{
		int foot = k == 0 ? nb_humanoidFootLeft : nb_humanoidFootRight;
		b3WorldTransform t = b3Body_GetTransform( f->bones[foot].bodyId );
		b3Vec3 v = b3Add( b3SubPos( t.p, rootNow.p ), b3RotateVector( t.q, f->bones[foot].center ) );
		float height = (float)( t.p.y - f->frame.p.y ) + b3RotateVector( t.q, f->bones[foot].center ).y;
		out[12 + 3 * k + 0] = ( cs.cosine * v.x - cs.sine * v.z ) / scale;
		out[12 + 3 * k + 1] = height / scale;
		out[12 + 3 * k + 2] = ( cs.sine * v.x + cs.cosine * v.z ) / scale;
	}
	b3Vec3 v = f->moveVelocity;
	out[24] = ( cs.cosine * v.x - cs.sine * v.z ) / scale;
	out[26] = ( cs.sine * v.x + cs.cosine * v.z ) / scale;
}

// The features of a search from the body, as nbMatchOwnFeatures, with the velocity of the center of mass of the bodies
// for that of the frame: a figure that catches its body looks for a frame that goes where the body goes, a step after a
// hit. With the velocity of the frame 2 of 100 fewer hits ended upright again.
static void nbMatchCatchFeatures( const nbFigure* f, float scale, float* out )
{
	nbMatchOwnFeatures( f, scale, out );
	b3Vec3 sum = b3Vec3_zero;
	float mass = 0.0f;
	for ( int i = 0; i < f->boneCount; ++i )
	{
		sum = b3MulAdd( sum, f->bones[i].mass, b3Body_GetLinearVelocity( f->bones[i].bodyId ) );
		mass += f->bones[i].mass;
	}
	if ( mass <= 0.0f )
	{
		return;
	}
	b3Vec3 v = b3MulSV( 1.0f / mass, sum );
	b3CosSin cs = b3ComputeCosSin( f->heading );
	out[24] = ( cs.cosine * v.x - cs.sine * v.z ) / scale;
	out[26] = ( cs.sine * v.x + cs.cosine * v.z ) / scale;
}

// Whether the game steers the figure clearly elsewhere than when it last looked, see NB_MATCH_STEERED
static bool nbMatchSteered( const nbFigure* f, float scale )
{
	const nbSteer* now = &f->steer;
	const nbSteer* then = &f->matchSteered;
	float dx = now->velocity.x - then->velocity.x, dz = now->velocity.z - then->velocity.z;
	float most = NB_MATCH_STEERED * scale;
	if ( dx * dx + dz * dz > most * most )
	{
		return true;
	}
	return now->faceVelocity == false && b3AbsFloat( nbWrapAngle( now->heading - then->heading ) ) > NB_MATCH_STEERED_TURN;
}

void nbMatchAdvance( const nbWorld* world, nbFigure* f, float timeStep )
{
	// A motion played through, see nbMatchStartThrough, ends: the figure walks after its bank again, from the frame
	// that fits the body it has, as a figure given its bank does
	if ( f->matchThrough )
	{
		const nbMotionBank* through = f->bank;
		float throughRate = nbMotionBank_GetInfo( through ).frameRate;
		if ( f->matchTime + throughRate * timeStep >= (float)nbBankLastFrame( through, (int)f->matchTime ) )
		{
			f->matchThrough = false;
			f->getUpCount += 1;
			f->bank = f->walkBank;
			f->walkBank = NULL;
			f->matchUpdate = -2;
		}
	}
	const nbMotionBank* bank = f->bank;
	float scale = nbMatchScale( f );
	nbMotionBankInfo info = nbMotionBank_GetInfo( bank );
	float rate = info.frameRate;
	// Fresh where it walked after the bank neither in the update before nor already in this one: a figure that walks
	// after its bank and is given to a network runs its animation a second time in that update, see
	// nbFigure_TrackAnimation, and goes on from where it plays
	bool fresh = f->matchUpdate != world->figureUpdates - 1 && f->matchUpdate != world->figureUpdates;
	f->matchUpdate = world->figureUpdates;
	b3Vec3 velocityBefore = f->matchVelocity;

	// Steered clearly elsewhere than when it last looked: it looks again soon, see NB_MATCH_STEERED
	if ( fresh == false && nbMatchSteered( f, scale ) )
	{
		f->matchClock = b3MinFloat( f->matchClock, NB_MATCH_SOON );
		f->matchSteered = f->steer;
	}

	// Started, or back after it did not walk after the bank: from the frame that fits its body best, the pose it has
	// fading into it
	f->matchClock -= timeStep;
	int last = nbBankLastFrame( bank, (int)f->matchTime );
	bool end = f->matchTime + rate * timeStep >= (float)last;

	// Followed by a network that lost hold of the body: the animation catches it, see NB_MATCH_CATCH_GAP
	f->matchCaught += timeStep;
	bool caught = fresh == false && f->matchCaught >= NB_MATCH_CATCH_GAP && nbTrackStraying( f ) &&
				  (float)( b3Body_GetPosition( f->bones[0].bodyId ).y - f->frame.p.y ) >= NB_MATCH_CATCH_LOW * scale;
	// A motion played through looks for nothing until its end
	if ( f->matchThrough == false && ( fresh || caught || f->matchClock <= 0.0f || end ) )
	{
		f->matchSteered = f->steer;
		float query[NB_BANK_FEATURES], own[NB_BANK_FEATURES];
		const float* from = nbBankFeaturesAt( bank, f->matchTime );
		if ( caught )
		{
			nbTakeBodyPose( f );
			nbMatchCatchFeatures( f, scale, own );
			from = own;
		}
		else if ( fresh )
		{
			nbMatchOwnFeatures( f, scale, own );
			from = own;
		}
		nbMatchQuery( f, from, scale, query );
		float cost;
		int best = nbBankSearch( bank, query, nbMatchWeights, &cost );
		// Kept by a network, within the reach of its body, see NB_MATCH_REACH
		if ( best >= 0 && fresh == false && caught == false && nbTracksAnimation( f ) )
		{
			float body[NB_BANK_FEATURES];
			nbMatchCatchFeatures( f, scale, body );
			if ( nbBankWithin( nbBankFeaturesAt( bank, (float)best ), body[24], body[26], NB_MATCH_REACH ) == false )
			{
				float withinCost;
				int within = nbBankSearchWithin( bank, query, nbMatchWeights, body[24], body[26], NB_MATCH_REACH, &withinCost );
				if ( within >= 0 )
				{
					best = within;
					cost = withinCost;
				}
			}
		}
		int here = (int)f->matchTime;
		bool stay = false;
		if ( fresh == false && caught == false && end == false )
		{
			bool inMotion = nbBankMotionOf( bank, best ) == nbBankMotionOf( bank, here );
			bool same = inMotion && ( abs( best - here ) <= NB_MATCH_NEAR || ( best < here && here - best <= NB_MATCH_REWIND ) );
			const float* now = nbBankFeaturesAt( bank, f->matchTime );
			float wish, wantX, wantZ;
			nbMatchWish( f, scale, &wish, &wantX, &wantZ );
			float want = wantX * wantX + wantZ * wantZ, have = now[24] * now[24] + now[26] * now[26];
			bool start = want > 0.04f && have < NB_MATCH_START_SHARE * NB_MATCH_START_SHARE * want && cost < NB_MATCH_START_COST;
			float better = start ? NB_MATCH_START : NB_MATCH_BETTER;
			stay = same || cost >= better * nbBankCost( bank, here, query, nbMatchWeights );
		}
		if ( best >= 0 && stay == false )
		{
			// Caught, the pose fades from that of the body as where it starts
			nbMatchJump( f, bank, (float)best, fresh || caught, timeStep, NB_MATCH_FADE, NB_MATCH_ARM_RATE );
			f->matchSwitches += fresh || caught ? 0 : 1;
		}
		if ( caught )
		{
			f->matchCaught = 0.0f;
			f->matchCatches += 1;
			nbTrackCaught( f );
		}
		f->matchClock = NB_MATCH_PERIOD;
	}

	// The pose of this update becomes the one before the last
	memcpy( f->matchBefore, f->pose, sizeof( f->matchBefore ) );
	f->matchBefore[0] = f->root.q;
	f->matchHeightBefore = f->root.p.y;

	// On through the recording
	f->matchTime = b3MinFloat( f->matchTime + rate * timeStep, (float)nbBankLastFrame( bank, (int)f->matchTime ) );
	f->matchSince += timeStep;

	b3Quat pose[nb_humanoidBoneCount];
	b3Transform root;
	b3Vec3 ground;
	float heading;
	nbBankSample( bank, f->matchTime, pose, &root, &ground, &heading );

	// How the root went over the ground of the recording in this update, in the frame it faced before, and how it turned
	b3Vec3 moved = b3Sub( ground, f->matchGround );
	b3CosSin was = b3ComputeCosSin( f->matchGroundHeading );
	float left = was.cosine * moved.x - was.sine * moved.z;
	float ahead = was.sine * moved.x + was.cosine * moved.z;
	float turned = nbWrapAngle( heading - f->matchGroundHeading );
	f->matchGround = ground;
	f->matchGroundHeading = heading;

	// The same over the ground of the world, from the heading of the figure, and its heading turned as the recording
	// turns and a little toward the one the game wants
	b3CosSin now = b3ComputeCosSin( f->heading );
	float inverse = timeStep > 0.0f ? scale / timeStep : 0.0f;
	f->matchVelocity = (b3Vec3){ ( now.cosine * left + now.sine * ahead ) * inverse, 0.0f,
								 ( -now.sine * left + now.cosine * ahead ) * inverse };
	// The velocity of the capsule fades from the one it had into that of the new frame, eased out over NB_MATCH_FADE
	if ( f->matchVelocityDue )
	{
		f->matchVelocityFrom = b3Sub( velocityBefore, f->matchVelocity );
		f->matchVelocityDue = false;
	}
	float t = b3ClampFloat( f->matchSince / NB_MATCH_FADE, 0.0f, 1.0f );
	f->matchVelocity = b3MulAdd( f->matchVelocity, 1.0f - t * t * ( 3.0f - 2.0f * t ), f->matchVelocityFrom );
	float wish, wishX, wishZ;
	nbMatchWish( f, scale, &wish, &wishX, &wishZ );
	float steer = b3ClampFloat( nbWrapAngle( wish - turned ), -NB_MATCH_STEER * timeStep, NB_MATCH_STEER * timeStep );
	if ( f->matchThrough )
	{
		// Getting up it turns as the recording does, not toward the way it is steered
		steer = 0.0f;
	}
	f->matchHeading = nbWrapAngle( f->heading + turned + steer );
	if ( timeStep > 0.0f )
	{
		b3Vec3 pivot = nbMatchPivot( bank, f->matchTime, nbWrapAngle( f->heading + turned ), steer, scale );
		f->matchVelocity = b3MulAdd( f->matchVelocity, 1.0f / timeStep, pivot );
	}

	// The pose of the bank with the offsets that fade
	f->pose[0] = b3Quat_identity;
	for ( int i = 1; i < nb_humanoidBoneCount; ++i )
	{
		f->pose[i] = b3NormalizeQuat( b3MulQuat( nbMatchExp( nbMatchOffset( f, i ) ), pose[i] ) );
	}
	nbMatchHoldHinges( f, pose );
	nbMatchHoldJoints( f, pose );
	f->root.q = b3NormalizeQuat( b3MulQuat( nbMatchExp( nbMatchOffset( f, 0 ) ), root.q ) );
	float height = nbMatchFade( f->matchHeightFrom, f->matchHeightRate, f->matchHeightSpan, f->matchSince );
	f->root.p = (b3Vec3){ 0.0f, root.p.y * scale + height + nbMatchLiftNow( f ), 0.0f };
}

// SPDX-License-Identifier: MIT

#pragma once

#include "core.h"

#include "nebenan/types.h"

typedef struct nbWorld nbWorld;

// The last hits a figure remembers, so a hit that several events report lands once, see nbHitDef::id
#define NB_HIT_MEMORY 16

// The height of the pelvis origin over the soles of the humanoid of 1.8 m in the stance of its gait, a little in the
// knees, see nbMakeHumanoidBones: the stand height, which everything scales with and the gait walks from. With straight
// legs it would stand 2 cm higher.
#define NB_HUMANOID_STAND 0.96f

// Standing still the humanoid stands this much higher, in meters for the humanoid of 1.8 m: upright as a person stands,
// its knees bent 6 instead of 24 degrees. The idle clip of the library stands there and moves the root, see
// nbClipDef::moveRoot, and the clips that get up end there. A steered figure comes down to the stance of its gait as
// its gait goes on, its knees bent as far, and up again as it stands, each eased over this many seconds, see
// nbComeDownForGait: the gait is the one it was. Over 0.25 s a shin jumped 37.8 instead of 28.3 mm starting to run at
// 4.8 m/s, over 0.12 s 42.5 instead of 37.1 mm starting to run backward. Round 114, asked for by the user: the posture
// of a person, and the balance adapted to it, see NB_KNEE_BEND in figure_balance.c.
#define NB_STAND_RISE 0.018f
#define NB_STAND_RISE_TIME 0.15f

// A standing figure falls from ground that moves faster than this, in meters per second
#define NB_GROUND_SPEED 1.5f

// A steered figure faces where it moves only while it moves faster than this, in meters per second
#define NB_STEER_FACE_SPEED 0.1f

// Walking in its stance, see nbFigureSteering::stanceWalkSpeed, a steered humanoid goes across its legs up to this, in
// meters per second for the humanoid of 1.8 m, see nbLegCapAcross in figure_steer.c. Steered or going faster across
// where it faces, it walks from the stance of its gait, see nbStanceWalkWanted in figure.c. Up to 1.1 m/s in its
// stance, it left it harder from there: of 320 runs that ran or walked off, 25 instead of 13 jolted a shin more than 45
// mm. Now leaving its stance out of side steps faster than 0.3 m/s across, a shin jolts 28.22 instead of 29.71 mm in
// the mean of 512 runs at speeds that had not run, and leaving it to the side 21.98 mm, walking off out of the same
// walks before 28.28, see docs/Regeln/RULE229c.txt.
#define NB_STANCE_SIDE_SPEED 0.6f

// The spine of the humanoid: its bones from the belly up to the chest, one after the other in nbHumanoidBone, which
// share the flinch of the trunk
#define NB_SPINE_COUNT ( nb_humanoidChest - nb_humanoidBelly + 1 )

// A clip as a figure keeps it, copied: the time of every keyframe, the rotations keyframe by keyframe, bone by bone, and
// the root of every keyframe in the frame of the figure
typedef struct nbClip
{
	float* times;
	b3Quat* rotations;
	b3Transform* roots;
	int keyframeCount;
	int boneCount;
	bool loop;
	bool moveRoot;
} nbClip;

// A clip of the gait of a steered humanoid as the figure keeps it, see nbGaitClipDef: the keyframes, looping, the speed
// it was made at, the time of its first keyframe and how long its cycle is, when each foot touches down in it from its
// first keyframe on, the share of its cycle a foot stands, how far its root goes over the ground in a second, which the
// figure takes out, and how high its root is on average over the cycle
// and, since round 245, what the clip turns the legs other than the gait of the library does, see legsMore. A swing is
// kept at this many even shares of it.
#define NB_GAIT_LEG_SAMPLES 17
typedef struct nbGaitClip
{
	nbClip clip;
	float speed;
	float start;
	float cycle;
	float down[2];
	float stance;
	b3Vec3 drift;
	float level;
	// What the clip turns thigh, shin and foot of each leg other than the gait of the library does at the speed of the
	// clip, at even shares of the swing of its foot, see nbMeasureGaitLegs: the thigh in the frame of the figure, shin
	// and foot each against its parent. And whether any of that is a turn at all.
	b3Quat legsMore[2][NB_GAIT_LEG_SAMPLES][3];
	bool legsOther;
} nbGaitClip;

// The legs of the gait of the library at a speed, of a humanoid that stands so high, see nbGaitLegsAt: at even shares
// of the swing of each foot the phase of the gait and thigh, shin and foot of its leg, each against its parent, the
// thigh against the pelvis
typedef struct nbGaitLegs
{
	float speed;
	float standHeight;
	bool made;
	float phase[2][NB_GAIT_LEG_SAMPLES];
	b3Quat legs[2][NB_GAIT_LEG_SAMPLES][3];
	// and how the pelvis is turned in the frame of the figure
	b3Quat root[2][NB_GAIT_LEG_SAMPLES];
} nbGaitLegs;

// A world keeps them for this many speeds and heights
#define NB_GAIT_LEGS_KEPT 4

// nbMakeHumanoidGaitClip, and how far each foot is along its swing in every keyframe, see figure_gait.c
int nbRecordHumanoidGait( float speed, float height, nbKeyframe* keyframes, b3Quat* rotations, int capacity, nbGaitClipDef* clip,
						  float* swings );

// The parts of a fade nbFigure::matchLift goes by
#define NB_MATCH_LIFTS 32

// A bone of a figure: its body, the joint to its parent and what the figure needs of its definition
typedef struct nbBone
{
	b3BodyId bodyId;

	// The joint to the parent, null for the root
	b3JointId jointId;
	int parent;
	nbJointType joint;

	// The pose of the bone in the frame of its parent at rest, and the joint frame in the frame of the bone, see nbBoneDef
	b3Transform rest;
	b3Quat jointFrame;

	// The limits of the joint as Box3D keeps them, as the cosine and sine of half of each angle: the twist about the z
	// axis of the joint frame below and above, and for a ball joint how far that axis swings, see nbLimitJointRotation
	b3CosSin lowerHalf;
	b3CosSin upperHalf;
	b3CosSin coneHalf;

	// The limits of the twist as the angles Box3D keeps, which its joint compares with b3GetTwistAngle, see
	// nbMatchHoldHinges in figure_match.c. The halves above come from b3ComputeCosSin, which is close, not exact: the
	// half of the 5 degrees an elbow stretches past straight is the twist of an elbow 0.08 degrees past that limit.
	float lowerAngle;
	float upperAngle;

	// A ball joint with a limit in each of four directions in place of the cone, see nbBoneDef::lowerSwingX: one over the
	// tangent of a quarter of the limits about +x, -x, +y and -y of the joint frame as Box3D keeps them, and the square of
	// the sine of half the least of them, within which every swing lies inside
	bool swingLimits;
	float swingInverseTans[4];
	float swingInside;

	// Those limits hold the swing after the twist, see nbBoneDef::swingAfterTwist
	bool swingAfterTwist;

	// The swing limits about y follow the hinge of the parent, see nbBoneDef::lowerSwingYBent: those with it at bendFrom
	// and at bendTo, lower and upper, and those Box3D has now, see nbFollowBends
	bool followsBend;
	float swingY[2];
	float swingYBent[2];
	float bendFrom;
	float bendTo;
	float swingYNow[2];

	// The rotation of the joint its limits lie about, see nbBoneDef::limitCenter, and whether there is one: the limits as
	// Box3D keeps them above hold the rotation turned back by it, see nbLimitJointRotation
	b3Quat limitCenter;
	bool hasLimitCenter;

	// For the gait, which turns joints from rest: one over the tangent of a quarter of how far the bone swings from rest
	// straight about +x, -x, +y and -y of its joint frame until its limits stop it. Without a center of the limits the
	// same as swingInverseTans, else where the cone about the center crosses those axes, see nbAxisSwing.
	float axisInverseTans[4];

	// Scales the torque limit, the stiffness and the damping ratio of the motors for this joint, the damping ratio once
	// more while the figure catches itself, see nbBoneDef::catchDamping, the share of the stiffness the joint keeps after
	// a hit, see nbBoneDef::hitStiffness, and the rotational inertia added to the turn of its bone against its parent, see
	// nbBoneDef::armature
	float strength;
	float stiffness;
	float damping;
	float catchDamping;
	float hitStiffness;
	float armature;
	float mass;

	// Scales the torque limit of the joint on top of its strength while the figure braces it, one otherwise, see
	// NB_KNEE_BRACE
	float brace;

	// The spring of the joint at strength 1 in cycles per second, from the inertia of the two bones when the figure fell
	float hertz;

	// The muscles of the joint, see nbUpdateMuscles: how fast they can turn it, the strength the figure asks of them, how
	// far they are activated, whether the spring of the joint is on, the stiffness, damping ratio and torque limit it was
	// last given, none at first, and the angle of a hinge in the update before
	float maxSpeed;
	float drive;
	float activation;
	bool springOn;
	float springHertz;
	float springDamping;
	float springTorque;
	float hingeAngle;

	// The collision shape in the frame of the bone, see nbBoneDef
	nbBoneShape shape;
	b3Vec3 center;
	b3Vec3 halfExtents;
	b3Vec3 start;
	b3Vec3 end;
	float radius;

	// The velocity of a bone of a ragdoll when the next step begins: read at the end of every update and after every hit,
	// fall and blast, zero while the ragdoll sleeps, see nbPassFigureThrough
	b3Vec3 stepVelocity;

	// The hits on the bone that the next step lays on as forces, see nbPressHit: their impulse and their angular impulse
	// about the center of mass of the bone, both in the world
	b3Vec3 pressImpulse;
	b3Vec3 pressTurn;

	// The spring that swings the bone from a hit while the figure stands, see nbBoneDef::flinch: how fast a hit turns it
	// against how fast it would turn what the bone carries, the angular frequency of the spring, zero for none, and its
	// damping ratio, and whether what it carries hangs beside the body at rest, see nbLagCarried. Its swing about its joint
	// as a rotation vector in the frame of the figure and the rate of that, how fast the bone turns and its joint moves in
	// all from hits, and how fast its parent turned and its joint moved when the update before ended, see nbSwingBones.
	float flinch;
	float flinchOmega;
	float flinchDamping;
	bool hangs;
	b3Vec3 swing;
	b3Vec3 swingRate;
	b3Vec3 turnRate;
	b3Vec3 pivotVelocity;
	b3Vec3 carried;
	b3Vec3 carriedVelocity;

	// The rotation of the bone in the frame of the figure while the update turns the bones, see nbTurnBones
	b3Quat turned;
} nbBone;

// A foot of a humanoid: where its ankle stands while it is down and how the ground there tilts its sole, where a step to
// catch a hit takes it, and while the figure stands how far the ground under its sole lifts it over where the clip
// puts it, how the ground tilts it, and how far the clip holds it down, see nbPlaceFeet. The tilts are rotations in the
// frame of the figure. The ground it found last is a plane in the world, found under its sole where it stood then.
typedef struct nbFoot
{
	b3Pos plant;
	b3Quat tilt;
	b3Pos from;
	b3Quat fromTilt;
	b3Pos target;
	b3Quat targetTilt;
	float lift;
	b3Quat lean;
	float down;
	b3Pos groundPoint;
	b3Vec3 groundNormal;
	b3Pos castAt;
	bool hasGround;
	bool cast;
} nbFoot;

// Where an upper arm is in its swing against a fall, see nbRowArms
typedef enum nbArmSwing
{
	nb_armHangs,
	nb_armSwingsOut,
	nb_armSwingsBack,
} nbArmSwing;

// A figure that catches itself after a hard hit, see figure_balance.c: the legs at rest, what it measures in every update,
// its steps and its upright hold
typedef struct nbBalancer
{
	// The legs at rest: hip pivots in the frame of the pelvis, lengths of thigh and shin, the rotation of the foot in the
	// frame of the pelvis, the corners and the middle of the sole in the frame of the foot, and how far the ankle lies
	// above the sole. Standing: the pelvis origin above the soles with straight legs, the center of mass above them in
	// the first pose of the idle clip, the least gap between the ankles sideways, and the size of the figure against the
	// humanoid of 1.8 m.
	b3Vec3 hip[2];
	float thighLength[2];
	float shinLength[2];
	b3Quat footRest[2];
	b3Vec3 sole[2][4];
	b3Vec3 soleCenter[2];
	float soleHeight[2];
	float standHeight;
	float standCenter;
	float footGap;
	float scale;

	// Measured in every update: up, gravity, the height of the ground under the feet along up and under each foot on
	// the ground, which feet stand, where each foot faces and where the figure faces after its feet, how far the pelvis
	// tilts, the speed of the bones on average by their mass, the center of mass, its velocity and the angular momentum
	// of the figure about it, the capture point, how far it lies outside the support and the middle of the support
	b3Vec3 up;
	float gravity;
	float groundHeight;
	float footGround[2];
	bool footContact[2];
	b3Vec3 footFacing[2];
	b3Vec3 forward;
	float tilt;
	float meanSpeed;
	b3Vec3 center;
	b3Vec3 velocity;
	b3Vec3 spin;
	b3Vec3 capture;
	float captureMargin;
	int supportCount;
	b3Vec3 supportMiddle;

	// A step: whether one swings, how long since it began or the figure stood, the foot, the steps in a row and the foot
	// that stepped last, where the ankles are planted, where the swinging one started, how fast it moved over the ground
	// then and where it lands, and how far the capture point at its landing lies outside the support of both soles,
	// negative inside. Updates in a row with the capture point outside, seconds without a foot on the ground, seconds
	// with one foot alone on the ground, seconds calm and seconds without rest and without a push.
	bool stepping;
	float stateTime;
	int stepFoot;
	int stepCount;
	int lastFoot;
	b3Vec3 plant[2];
	b3Vec3 swingStart;
	b3Vec3 swingVelocity;
	b3Vec3 stepAnkle;
	float stepResidual;
	int dangerUpdates;
	float airborneTime;
	float oneFootTime;
	float calmTime;
	float restlessTime;

	// How high over the ground the pelvis stood when the balance began, 0 until its first update, see NB_KNEE_BEND
	float startHeight;

	// How much of its turn after the feet the pelvis takes and the upper body against it, see nbPelvisTurn: all of it
	// while a foot swings, falling off while the figure stands
	float turnScale;

	// How much of that turn the pelvis itself takes, see nbStepShare: going over each step from the share it had when
	// the step began to the share of the step, kept while the figure stands
	float pelvisShare;
	float pelvisShareFrom;

	// The arms row against a fall, see nbRowArms: where each upper arm is in its swing, the seconds into the swing out or
	// the way back, the seconds since it came out, the rotation against its rest pose it swings from, out from where it
	// started or back from where it came out, the axis of the swing in the frame of the shoulder and its angle
	nbArmSwing armSwing[2];
	float armTime[2];
	float armHold[2];
	b3Quat armFrom[2];
	b3Vec3 armAxis[2];
	float armAngle[2];

	// An arm that something holds or pushes goes slack, see nbHoldArms: the seconds it stays held after the last check
	// that found the push, and how slack it is, from 0 to 1
	float armHeld[2];
	float armSlack[2];

	// The hold that keeps the pelvis upright, see nbFigureMotors::uprightTorque: against the world, or between the pelvis
	// and each thigh, shared by the legs that carry the figure. Without the hold against the world the figure catches
	// itself with its own strength, see NB_OWN_MAX_STEPS.
	b3JointId upright;
	b3JointId uprightLegs[2];
	bool ownStrength;
} nbBalancer;

// What balance found in an update, see nbUpdateBalance
typedef enum nbBalanceResult
{
	nb_balanceGoesOn,
	nb_balanceFell,
	nb_balanceSettled,
} nbBalanceResult;

// What the check of a pose needs of a bone, see figure_check.c: its parent, its joint with the limits as Box3D keeps
// them, the tangents of a quarter of the four swing limits about +x, -x, +y and -y where it has them, where those about
// y follow the hinge of its parent their angles at either end of it, see nbBoneDef::lowerSwingYBent, and its shape in
// its frame, a hull or else a capsule
typedef struct nbCheckBone
{
	int parent;
	nbJointType joint;
	float lowerAngle;
	float upperAngle;
	float coneAngle;
	bool swingLimits;
	float swingTans[4];
	bool swingAfterTwist;
	b3Quat limitCenter;
	bool hasLimitCenter;
	bool followsBend;
	float swingY[2];
	float swingYBent[2];
	float bendFrom;
	float bendTo;
	const b3HullData* hull;
	b3Capsule capsule;
} nbCheckBone;

// A figure, see nbCreateFigure
// As a steered figure turns, a planted foot turns on the ground with the body once the heading is more than
// NB_FOOT_TWIST in radians from it, see nbSteerFeet, and in one stance no farther than NB_FOOT_PIVOT, as people turn on
// the ball of a foot: then the heading waits for the feet to step round, see nbMoveSteered. Until round 156 it turned
// without a limit: turning about at a walk, a foot stood in one place for 0.8 s and turned 143 degrees, as the other
// foot swung nearly all that time.
#define NB_FOOT_TWIST ( 35.0f * ( B3_PI / 180.0f ) )
#define NB_FOOT_PIVOT ( 45.0f * ( B3_PI / 180.0f ) )

// How many other steered figures a figure keeps to meet in an update, see nbFindMeetings, and the count that stands
// for all of them where they are more
#define NB_MEET_MOST 12
#define NB_MEET_ALL -1

// The most bodies a figure remembers that lie on it, see nbFigure::loads
#define NB_LOADS 16

typedef struct nbFigure
{
	nbBone* bones;
	int boneCount;

	// The collision group of its bones, of this figure alone: negative without self collision, positive with it. The
	// queries of the figure leave it out, so Box3D does not compute its own bones, see nbFigureQueryFilter.
	int groupIndex;

	// The definition without the rig and the clips, which the figure copied
	nbFigureDef def;

	nbFigureState state;
	float stateTime;

	// Where the figure stands, the point on the ground and its heading, and the heading as an angle
	b3WorldTransform frame;
	float heading;

	// The clips: the ones of the program copied, the library's shared by the figures of a world, see nbClipSet, and the
	// clip of the program that plays instead of idle while the figure stands
	nbClip ownClips[nb_figureClipCount];
	const nbClip* clips[nb_figureClipCount];
	nbClip playClip;
	bool playing;
	float clipTime;
	float clipSpeed;

	// The clips of the gait of a steered humanoid, see nbFigureDef::gaitClips, the slower first, whether all of them move
	// the root, how far they move the root in this update from where the idle clip has it, which the gait applies, how far
	// they come in over the idle clip and the faster over the slower in this update and how far they have the root up on
	// average, see nbGaitClipPose, and how much lower they have the root than the gait of the library would, see
	// nbSteerFeet
	nbGaitClip gaitClips[NB_MAX_GAIT_CLIPS];
	int gaitClipCount;
	bool gaitClipRoot;
	b3Transform gaitRoot;
	float gaitClipEase;
	// How far the leg of each swinging foot goes as the clips have it, see nbShareClipLegs: as far as the body followed
	// the clips as the foot lifted, how far in this update, and how far along its swing the foot is
	float clipLegLatch[2];
	float clipLegShare[2];
	float clipLegAlong[2];
	float gaitClipFast;
	float gaitClipLevel;
	float gaitClipCrouch;

	// How far the gait of the library moves the body, from 0 to 1: as the clips of the gait are taken away while the
	// figure walks, its own motion comes in as the body blends from the clips, see nbFigure_SetGaitClips
	float gaitBlend;
	bool fadeFromClips;

	// The pose the figure goes for: the rotation of every bone against its rest pose, and the root in the frame. While a
	// new clip blends in, the pose it blends from.
	b3Quat* pose;
	b3Transform root;
	b3Quat* fadePose;
	b3Transform fadeRoot;
	float fadeTime;
	float fadeDuration;

	// The legs blend in from the fade pose too, after the feet set them: a ragdoll that wakes up standing has its knees
	// where they lay, see nbStandWhereItIs
	bool fadeLegs;

	// The world transforms of the bones in that pose, where an animated figure moves them in the next step
	b3WorldTransform* targets;

	// The flinch of the trunk as a rotation vector and its rate, a damped spring. Whether a bone has a spring of its own,
	// see nbBone::flinchOmega, and whether one swings or the trunk flinches.
	b3Vec3 flinch;
	b3Vec3 flinchRate;
	bool hasSwings;

	// The upper body of the humanoid turns about the axis up its spine more easily than it tilts: a flinch turns it
	// twistGain times as far about that axis and as much faster back, up to twistLimit, the twist its spine allows, and
	// the joints of its spine share the twist after their twist ranges, spineTwist, and the tilt forward and back and to
	// the side after their swing ranges, spineBend and spineSide, see nbComputeTwist
	float twistGain;
	float twistLimit;
	float spineTwist[NB_SPINE_COUNT];
	float spineBend[NB_SPINE_COUNT];
	float spineSide[NB_SPINE_COUNT];
	bool swinging;

	// The feet on the ground and the steps to catch a hit, see nbPush: the feet, the foot in the air or -1 and how far
	// into its step, how far the body moves on the ground in all, how long it takes and how far along it is, and how far
	// the feet stand where they planted instead of where the clip puts them
	nbFoot feet[2];
	int swingFoot;
	float swingTime;
	bool balancing;
	b3Vec3 swayOffset;
	float swayTime;
	float swayDuration;
	float footWeight;
	int stepCount;

	// The feet stood on ground as flat and high as the clip has it in the last update that looked at them
	bool feetFlat;

	// Ragdoll: the strength of the joints, the slack after a hard hit, how far the figure curls up and braces, the
	// average speed of its bones, how long it lies still, the damping of its bones and whether the springs are on
	float strength;
	float stun;
	float protect;
	float brace;
	float speed;
	float restTime;
	float damping;
	bool springs;
	float fallTime;
	// Whether the figure fell while it followed its animation or a motion with a network, see NB_FALL_AWARE
	bool fellTracked;
	// Whether the game asked a figure that follows its animation to go back to it at its next update, see
	// nbFigure_StopTracking
	bool stopAsked;

	// Getting up: the pose and the root the ragdoll lay in, the clip and how far into it, and why it waits. A figure that
	// moves where it has room to get up, see nbFindRoom, moves its root from where it lay and turns it about up, over a
	// time, and lies where it gets up at the end.
	b3Quat* lyingPose;
	b3WorldTransform lyingRoot;
	int getUpClip;
	float getUpTime;
	bool onBack;
	nbFigureWait wait;
	b3WorldTransform shiftFrom;
	float shiftTurn;
	float shiftTime;
	float shiftLeft;
	int shiftCount;

	// The bones of a ragdoll damage the destructibles they hit, see nbRigDef::enableCollisionDamage
	bool collisionDamage;

	// Catching itself after a hard hit, see figure_balance.c, for the humanoid. How often it caught itself and stood again.
	bool canBalance;
	nbBalancer balancer;
	int catchCount;
	int pushCount;

	// The joints that give way after a hit, see nbSoftenJoints: the share of the hit that softens them, how soft they still
	// are, from 1 right after it to 0, and how many seconds until they hold as stiff as before
	float softShare;
	float softness;
	float softTime;

	// The ids of the last hits, see NB_HIT_MEMORY, and what the figure went through
	uint32_t hitIds[NB_HIT_MEMORY];
	int hitNext;
	int hitMemoryCount;
	int hitCount;
	// Whether a bone holds a hit the next step lays on, see nbPressHit
	bool pressed;
	// Whether a bone has swing limits that follow the hinge of its parent, see nbFollowBends
	bool followsBends;
	int knockdownCount;
	int getUpCount;
	int abortCount;

	// The strongest hit of debris on a standing figure in the last step, read from the hit events of Box3D
	float debrisImpulse;
	b3Vec3 debrisDirection;
	b3Pos debrisPoint;
	int debrisBone;

	// The body of that hit, its place among the hits of the step, and whether it had more momentum than the figure
	// took, see nbKeepMomentum
	b3BodyId debrisBody;
	int debrisHit;
	bool debrisGoesOn;

	// Whether anything was near a bone of the kinematic figure when it moved them last, see nbCollectShoves
	bool touched;

	// Whether bodies of others pushed a bone of the figure sideways at the last check, see nbFigureDef::pushForce, and
	// the strongest push on a bone of each arm of a humanoid then, in newtons
	bool pushed;
	float armPush[2];

	// Following its clip with dynamic bones near another figure, see nbFigureDef::engageRadius and nbBeginFollowing:
	// whether it follows, a motor joint per bone from the static anchor of the world that drives it, where the clip put
	// the bones for the end of the last step, how fast it moved them in it and the rotations of their joints, see
	// nbFollowClip and nbFollowJoints, whether another
	// figure was near at the start of the update, how long none was, how long a bone was stuck far from the clip, see
	// NB_FOLLOW_STUCK, whether other figures overpowered it at the last check, see NB_FOLLOW_OVERPOWER, and how often it
	// was pushed off its clip
	bool following;
	b3JointId* followJoints;
	b3WorldTransform* followTargets;
	b3Vec3* followVelocities;
	b3Quat* followRelative;
	bool engaged;
	float apartTime;
	float stuckTime;
	bool overpowered;
	int letGoCount;

	// The strike of the clip that plays, see nbFigure_Strike: whether one is set, whether it has landed, where the bone
	// was in the update before and whether that is known, and how often a strike of this figure landed
	nbStrikeDef strike;
	bool striking;
	bool struck;
	bool strikeSeen;
	b3Pos strikeWas;
	int strikeCount;

	// A steered figure brakes this hard while a clip the game plays blends in, in m/s^2, and whether the clip came in
	// while its gait was on, see nbFigure_PlayClip
	float playBrake;
	bool playFromGait;

	// Steered by a program, see nbFigure_Steer and figure_steer.c: what it wants, the capsule it moves as over the point
	// of its frame, its radius and the heights of its lower and upper center, the velocity it moves with and the one it
	// goes for, facing where it moves no faster across its heading than NB_STEER_SIDE_SPEED, and the one it goes for
	// before the legs of a humanoid that does not face where it moves cap it, see nbMoveSteered, whether the
	// probe under the capsule finds ground, the rate of the spring that holds it over the ground, how long it is in the
	// air, the slope of its way and how fast its heading turns. The gait: whether the feet step after the capsule, how far
	// into its cycle of two steps, how far the cycle is behind the feet and how fast it catches up, see NB_GAIT_KEEP, the
	// speed it steps for, the velocity its feet aim with and how fast that changes, whether each foot swings, may lift
	// again, how far into its swing it is and from where it swung, how high it lifts at most, and so far in this swing,
	// and how close under the body it lands, the heading each foot has, lifted with and lands with, how far each rolls
	// over its toes, or with its toes up over its heel, and lifted rolled, how far it landed rolled over its heel and how
	// long it stands since, how far it rolls over its toes at least before it lifts and how far of the way the hip went
	// past it the push came in with, see NB_GAIT_PUSH_SPEED, the push it rolled with when it last trailed going forward
	// and how long it goes backward since, see NB_FOOT_PUSH_GONE, how fast it rolled over its toes in the last update, how
	// long from the last update on its leg reaches it as the capsule goes on and whether it was behind the hip, see
	// nbLowerSteered, how many times as fast as its gait it swings, and where a swinging foot is on its way without its
	// lift, how fast it moves there and how fast it turns, see nbSwingPath. Then how far the legs stretch in parts of
	// their length, how far the pelvis turns and sways over the feet, how far the gait lowers the root, and how far the
	// root went down in all in the last update, how fast that changed and how far of it the gait lowered it.
	bool steered;
	nbSteer steer;
	// The bank of recorded motions a steered humanoid walks after instead of its gait, see nbFigure_SetMotionBank and
	// figure_match.c, F101: where it plays in the bank, in frames over the whole bank, how long until it looks for a
	// frame to go on from again, how long ago it went over to another one, the offset of its pose and root from the bank
	// then, which fades, the frame of the recording on the ground where it plays, the velocity and heading its capsule
	// goes with in this update, the update it last walked after the bank in, and how often it went over; and what the
	// game steered when it last looked or last found the steering clearly elsewhere, see NB_MATCH_STEERED
	const nbMotionBank* bank;
	float matchTime;
	float matchClock;
	float matchSince;
	nbSteer matchSteered;
	// The offsets that fade after it went over to another frame, see nbMatchJump: for the root in its frame, slot 0, and
	// every other bone the axis of the offset, how far it was turned and how fast it turned back then, and over how
	// long it fades; the same for the height of the root and the velocity of the capsule; and the pose, root and height
	// of the update before the last, from which it knows how fast the pose went then
	b3Vec3 matchAxis[nb_humanoidBoneCount];
	float matchFrom[nb_humanoidBoneCount];
	float matchRate[nb_humanoidBoneCount];
	float matchSpan[nb_humanoidBoneCount];
	// Back from a network, see nbMatchFromBody: the offsets as rotation vectors, every component fading on its own from
	// how fast it went, over NB_MATCH_STOP_FADE
	b3Vec3 matchFrom3[nb_humanoidBoneCount];
	b3Vec3 matchRate3[nb_humanoidBoneCount];
	bool matchVector;
	// How far each ball joint lay past its limits in the pose its offset started from at the last jump, and how long
	// that offset was then, see nbMatchHoldJoints
	nbJointCheck matchJumpPast[nb_humanoidBoneCount];
	float matchJumpOffset[nb_humanoidBoneCount];
	// The limits of the joints of its bones as Box3D keeps them, read once by nbFigureReadLimits for the hold after a
	// jump of the bank, and whether they are read
	nbCheckBone checkLimits[nb_humanoidBoneCount];
	bool checkLimitsRead;
	float matchHeightFrom;
	float matchHeightRate;
	float matchHeightSpan;
	// How far the root rises while the pose of a lying figure fades into the motion it gets up after, at every part of
	// the fade, so that no limb goes through the ground on its way, see nbMatchPlanLift
	float matchLift[NB_MATCH_LIFTS + 1];
	b3Vec3 matchVelocityFrom;
	bool matchVelocityDue;
	b3Quat matchBefore[nb_humanoidBoneCount];
	float matchHeightBefore;
	b3Vec3 matchGround;
	float matchGroundHeading;
	b3Vec3 matchVelocity;
	float matchHeading;
	int matchUpdate;
	int matchSwitches;
	// How often a figure that follows its animation after the bank caught its body, and the seconds since it last did,
	// see NB_MATCH_CATCH_GAP in figure_match.c
	int matchCatches;
	float matchCaught;
	// The bank a fallen figure gets up after and the network that drives it meanwhile, see nbFigure_SetGetUp, E11 in
	// the roadmap; while it plays a motion of that bank through to its end, without looking for another frame, the bank
	// it walks after again then
	// Whether the follow turn and the reach of the targets behind the network are left out, see
	// nbFigure_SetTrackCorrections: both on by default
	bool trackFollowOff;
	bool trackReachOff;
	const nbMotionBank* getUpBank;
	const nbTracker* getUpTracker;
	const nbMotionBank* walkBank;
	bool matchThrough;
	// What lies on a figure that lies on the ground, and on that, as it last asked whether it can get up, see
	// nbFindLoads: getting up it pushes that off, so it is no wall and no ground for it. Whether too much pressed on it
	// at the last check as it got up under a load, and how often in a row it gave up getting up, see nbGiveUpRising.
	b3BodyId loads[NB_LOADS];
	int loadCount;
	bool loadCrushes;
	int riseTries;
	float moverRadius;
	float moverLow;
	float moverHigh;
	// The other steered figures its capsule can meet in this update, in the order of the figures, or NB_MEET_ALL for a
	// count where they are more than NB_MEET_MOST, see nbFindMeetings
	int meetOthers[NB_MEET_MOST];
	int meetCount;
	b3Vec3 moveVelocity;
	b3Vec3 wishVelocity;
	b3Vec3 askedVelocity;
	// How fast the game steers it over the ground, see nbSteer::velocity: its gait takes the steps of walking only as far
	// as it is steered to walk, see NB_GAIT_CADENCE_WALK
	float steeredSpeed;
	bool onGround;
	float probeRate;
	float airTime;
	float slope;
	float headingRate;
	// How fast the direction the program steers it in turns, in rad/s, see NB_STEER_TURN_SMOOTH in figure_steer.c, that
	// direction an update ago, and whether it was steered anywhere then
	float steerTurnRate;
	float steerTurnWas;
	bool steerTurnSet;
	bool gaitOn;
	bool gaitStarting;
	float gaitPhase;
	float gaitLag;
	float gaitLagRate;
	float gaitSpeed;
	b3Vec3 gaitVelocity;
	b3Vec3 gaitAcceleration;
	b3Vec3 leanVelocity;
	b3Vec3 leanAcceleration;
	float runTurn;
	float runTurnRate;
	float gaitRun;
	bool footSwings[2];
	bool canLift[2];
	float swingAlong[2];
	float swingStart[2];
	float swingHeight[2];
	float swingTop[2];
	float swingRun[2];
	float swingShare[2];
	// How long the gait swung when each swinging foot lifted, in seconds, see nbSwingTime
	float swingLift[2];
	float swingNarrow[2];
	float footHeading[2];
	float liftHeading[2];
	float landHeading[2];
	float footRoll[2];
	float footRolled[2];
	float footRollGain[2];
	// The share of its heel roll a swinging foot lands with, see NB_GAIT_HEEL_AHEAD
	float heelPart[2];
	// How far the ankle of a swinging foot was bent up beyond what it bends softly as it lifted, as a sine, and negative
	// for a foot that does not swing, see NB_SWING_ANKLE_SOFT
	float ankleHeld[2];
	// How far the thigh of a swinging leg was beyond the soft limit of its hip as its foot lifted, as a sine, see
	// NB_HIP_SOFT. For a foot on the ground that rolls for its hip, minus one less how far back its thigh is, as a sine,
	// see nbRollForHip, and zero for any other foot on the ground.
	float hipHeld[2];
	// How far a foot on the ground is rolled farther over its toes for its ankle than for its leg and its hip, in
	// radians, see nbRollForAnkle and NB_ANKLE_ROLL_FADE. Zero for any other foot.
	float ankleRolled[2];
	// How long the leg of a swinging foot was in the last update, hip to ankle, and how far a foot that landed still is
	// from where it stands, along its leg, see NB_LEG_BRAKE. Zero for a foot that stands.
	float legLong[2];
	float legGap[2];
	// How much longer the leg of a swinging foot got in the last update, and whether it was held at a length in this
	// swing, see NB_LEG_LET_GO
	float legRate[2];
	bool legKept[2];
	// How far each leg reached in the last update, see NB_STANCE_REACH_GROW; how long the leg of a standing foot was in
	// the last update, hip to ankle, and how much longer than in the update before, zero for a foot that swings; whether
	// the knee of a swing that began as the figure left walking in its own stance still follows its path, and how much
	// farther that path asked it to stand off in the last update than it stood, see NB_KNEE_FOLLOW_UNTIL in figure.c
	float reachHeld[2];
	float legStood[2];
	float legStoodRate[2];
	bool kneeFollows[2];
	float kneeLate[2];
	// The heel roll of the gait in the last update of the swing, see nbSteerFeet
	float swingHeel[2];
	float swingRoll[2];
	float landRoll[2];
	float stanceTime[2];
	// How far a planted foot turned on the ground with the body since it landed, in radians, see NB_FOOT_PIVOT, whether
	// it holds the heading back by that in this update, see nbMoveSteered, and the heading the figure turns to
	float footPivot[2];
	// How far the heel of a planted foot is up because it turns on the ball of the foot, in radians, see
	// NB_FOOT_BALL_HEEL in figure.c, how far its toes are up because it turns on its heel, see NB_FOOT_BALL_TOES, and
	// for how long its gait has had no part of a run, in seconds, standing too, counted up to a minute
	float ballHeel[2];
	// Whether a foot rested in the last update, near its place under a capsule that stopped out of a walk, and whether
	// the figure stands on feet that stayed off their places, see NB_HALT_NEAR in figure.c
	bool footRests[2];
	bool standsOff;
	// How far the phase the trunk and the arms go by is behind the phase of the gait, in cycles, where the feet changed
	// their turns, see NB_POSE_CATCH in figure.c, and whether the heading waited for the feet to stay uncrossed in this
	// update, see NB_FACE_KEEP in figure_steer.c
	float poseShift;
	bool faceWaits;
	// How fast the heel of a foot that turns on its ball comes up, in rad/s, see NB_FOOT_BALL_GAIN in figure.c
	float ballHeelRate[2];
	// Whether a foot landed with little of its stance left by the clock of the gait and waits for its phase to come round
	// before it lifts as the phase says, see NB_GAIT_LAND_LATE in figure.c
	bool landedLate[2];
	// How much farther from the other foot a swinging foot lands across its own way while the figure turns about, in
	// meters for the humanoid of 1.8 m, and whether that is set for this swing, see NB_GAIT_SIDE_GAP_TURN in figure.c
	float sideGapWide[2];
	bool sideGapSet[2];
	// Which way it turns about, to its left 1 and to its right -1, 0 the shorter way, whether that is chosen for this
	// turn-about and the way it was steered then, see NB_ABOUT_WAY in figure_steer.c; and where on its sole a planted
	// foot turned in the last update, from the middle of the sole in meters, and whether it turned, see
	// NB_FOOT_BALL_SLEW in figure.c
	float aboutWay;
	float aboutFor;
	bool aboutChosen;
	float ballAt[2];
	bool ballWas[2];
	float ballToe[2];
	float sinceRun;
	// For how long its gait has been a walk without a part of a run, in seconds, see NB_STOP_WALKED in figure_steer.c
	float walkTime;
	// From standing until it goes as fast as it wants, see nbFigureSteering::startAcceleration
	bool starting;
	// Whether its velocity was capped for its heading in the last update, facing where it moves, and whether it walks
	// a bend through this turn, decided as the turn began, see nbFigureSteering::walkBend
	bool turnCapped;
	bool turnBends;
	// The velocity it was steered at in the last update of this turn: a new turn begins where it jumps, see
	// NB_WALK_TURN_NEW in figure_steer.c. Whether it turns about in this turn, see NB_WALK_ABOUT, and for how long no
	// turn it bent through or turned about in has been going on, in seconds, see NB_TURN_HOLD_AFTER
	b3Vec3 turnAsked;
	bool turnAbout;
	float turnSince;
	bool footHolds[2];
	float headingWant;
	float footPush[2];
	float pushPast[2];
	float pushKept[2];
	float pushKeptTime[2];
	float footRollRate[2];
	float footOut[2];
	bool footWaited[2];
	bool outBehind[2];
	bool outToes[2];
	// Whether the side rule of nbLowerSteered held a foot on its toes in the last update: it stays so until it lifts, see
	// NB_STANCE_SIDE_FROM in figure.c
	bool sideTips[2];
	float swingHurry[2];
	float swingCalm[2];
	float swingBump[2];
	float swingBumpWas[2];
	b3Pos swingBase[2];
	b3Vec3 swingVelocity[2];
	float swingSoft[2];
	float swingTurnRate[2];
	float legReach;
	// How much less far the legs stretch while the figure is faster than its gait, see NB_LEG_REACH_FAST
	float legReachFast;
	// How much faster the figure is than its gait, from 0 at NB_SWING_SLOW_FROM to 1 at NB_SWING_SLOW_TO, and 0 while it
	// stands, see nbSteerFeet
	float gaitFaster;
	float gaitTurn;
	float gaitTurnSize;
	float gaitSway;
	float gaitCrouch;
	// How far below the ground under the figure the lower of the two places of its feet lies, see nbSteerFeet
	float gaitBelow;
	// How far each foot swings out round the other one in this swing, fixed as it lifts, see NB_SWING_CLEAR in figure.c
	b3Vec3 swingAside[2];
	bool swingAsideSet[2];

	// What the clearance of a swinging foot grows by on its way, see NB_SWING_GROW_TIME: how far it is out by now, how
	// fast it gets there, and how far it is to get, in meters toward its own side, and by how much that moved the foot
	// in its last update, in the world
	float swingGrow[2];
	float swingGrowRate[2];
	float swingGrowWant[2];
	b3Vec3 swingGrown[2];
	// Stopping out of a walk, see nbFigureSteering::stopBraking: how long it had walked when it last wanted to move,
	// whether the capsule stops that way and whether the gait does, how hard the capsule brakes for the foot ahead, in
	// meters per second squared and zero while it does not, and the swings that lifted while it stopped
	float walkedTo;
	bool stops;
	bool halts;
	float haltRate;
	bool swingHalts[2];
	// For how long the heading has waited for the feet in a row, in seconds, see NB_FACE_KEEP in figure_steer.c
	float faceHeld;
	// The velocity it was steered at in the last update, and for how long the root still goes down gently after that
	// velocity jumped, in seconds, see NB_CROUCH_EASE in figure_steer.c
	b3Vec3 steerBefore;
	float crouchEase;
	float gaitBend;
	float gaitBendRate;

	// How far a steered figure is down in the stance of its gait from where its clip stands, 0 to 1, and how fast that
	// changes, see NB_STAND_RISE
	float stanceDown;
	// How far the figure walks steadily on even ground, 0 to 1, and for how long the ground under its capsule has been
	// even, in seconds: there its root comes up faster after a foot lands, see NB_ROOT_SETTLE_STEADY in figure.c
	float steadyShare;
	float evenTime;
	// The stance the gait of a steered humanoid walks from, see nbWalkFromStance in figure.c: the idle clip of the
	// library, how far root and legs of the pose are those of it instead of those of the clip that plays, 1 as it walks
	// and 0 as it stands, and how fast that changes; how far each foot is turned as that stance has it, which changes
	// only while the foot swings; the rotations of the feet in the frame as the clip that plays and as the stance have
	// them; whether a clip of another stance plays in this update and takes part in the pose, and whether one plays at
	// all, see NB_START_BEHIND
	const struct nbClip* stanceClip;
	float stanceShare;
	float stanceShareRate;
	// How far trunk, head and arms of its idle clip have gone to that stance, and how fast, see NB_GAIT_POSE_TIME
	float poseShare;
	float poseShareRate;
	// Stopping out of a walk, the way a foot that swung before the stop still has along the way of the capsule, in
	// meters, and whether it has been measured in this stop, see NB_HALT_BACK
	float haltWay[2];
	bool haltWaySet[2];
	float footStance[2];
	b3Quat stanceFeet[2][2];
	bool stanceOn;
	bool stanceOwn;
	// Whether it walks in its own stance or stops out of that walk, and how far its steps have gone over to the rate of
	// that walk, 0 to 1, see NB_STANCE_WALK_AHEAD in figure.c
	bool stanceWalks;
	float stanceRateShare;
	// Where that stance goes, 1 or 0, see stanceShare; for how long a swing that begins still turns its foot over its
	// first half, in seconds, after the figure left walking in its own stance while it walked, and whether it walked in
	// its stance in the last update with its gait on, see NB_STANCE_LEAVE_TIME in figure.c
	float stanceGoal;
	float stanceLeft;
	bool stanceWalked;
	// Whether a foot stands that its stance turns from how the gait has it, as the figure leaves walking in its own
	// stance, see NB_STANCE_HOLD_RATE in figure.c
	bool stanceTurnedStands;
	// How much of the turn its stance gives a foot it gave up standing as the figure left walking in its own stance, from
	// 0 to 1, until it lands, see nbGiveStanceTurn in figure.c
	float stanceGiven[2];
	// For each swing whether it began while the figure walked in its own stance, whether it began within
	// NB_STANCE_LEAVE_TIME of the figure leaving that walk, and how far its foot was turned as the stance has it as it
	// lifted, see footStance
	bool swingInStance[2];
	bool swingLeft[2];
	float swingFromStance[2];
	float stanceDownRate;

	// How far the feet let the legs turn in this update, see nbHoldLegs, how fast the program asks the figure to go over
	// the ground, and the unit of the speeds of the gait, sqrt(g l), see nbLegTurnAt
	float legRoom;
	float askedSpeed;
	float gaitUnit;

	// The foot in the air the legs wait for, see NB_LEG_WAIT_HURRY, or -1, and the foot that steps out for the legs and
	// lands turned ahead freely, see NB_LEG_LEAD_SPEED: 0 the left one, 1 the right one
	int legWaits;
	int legLead;

	// How long each swinging foot has until it lands, in seconds, see NB_SWING_DROP_SHARE
	float swingRest[2];

	// What it last came down from, to the bit: the root and the legs of the pose in the frame and how far down, and the
	// legs solved for that, see nbComeDownForGait
	float downFrom[32];
	b3Quat downLegs[6];
	float rootDrop;
	float rootDropRate;
	float rootCrouch;
	float gaitBob;
	float gaitStance;
	float gaitPhaseRate;

	// Not facing where it moves, see nbSteer::faceVelocity and NB_LEG_TURN_WALK: how far its legs turn from its heading,
	// where they face in the world and how fast they turn there, whether they turn about and where they faced as that
	// began, see NB_LEG_FAR, how far from its heading they turn to, which they keep as it stops, whether they walk
	// backward, whether each foot lifted as they ran backward, see nbSwingLift, and as they went backward, see
	// NB_GAIT_HEEL, how long in a row they waited for the feet on the ground and whether each of those holds them back,
	// see NB_LEG_KEEP
	float legTurn;
	float legHeading;
	float legHeadingRate;
	bool legFar;
	float legFarFrom;
	float legAim;
	bool legBack;
	bool swingBack[2];
	bool stepBack[2];
	float legHeld;
	bool legBlocks[2];

	// On stairs, see nbFindFoothold: how sure the figure is that it walks stairs, from 0 to 1, how deep a tread is along its
	// way and how much higher the next one lies, how many treads a step goes, where each foot stands or lands and where a
	// swinging foot lifted, the ground under the middle of its sole, whether a swinging foot chose where it lands and
	// whether it found ground there, see NB_GAIT_LEVEL, and how much faster than its cadence the gait goes, and each
	// swinging foot, so that the foot lands there as far into the stance as on level ground, see NB_STAIR_RATE
	float stairWeight;
	float stairDepth;
	float stairRise;
	int stairStep;
	b3Pos foothold[2];
	b3Pos liftHold[2];
	bool footholdChosen[2];
	bool targetGround[2];
	float gaitRate;
	float swingRate[2];

	// How far the root goes on from where it was as the gait starts or ends on stairs or ends in the air, see nbCarryRoot,
	// the ground the body followed in the last update, see nbStairGround, and the frame, the height of the root over it
	// and whether the figure walked in the last update
	float rootCarry;
	b3Pos stairBase;
	b3Pos carryFrame;
	float carryRoot;
	bool carryGait;

	// Driven by a learned network toward a motion, see figure_track.c: the network, the motion and what the network
	// gave out last, NULL for a figure that never tracked
	struct nbTrack* track;

	// The time step of the last update of the animation: the bodies of an animated figure reach the pose of an update
	// in the step after it, so its animation is this far ahead of them, see nbFigure_TrackAnimation. Zero before the
	// first update.
	float animatedStep;

	uint16_t generation;
	bool isFree;
} nbFigure;

NB_ARRAY_DECLARE( nbFigure, nbFigureArray );

// The clips of the library for the humanoid of one height, built once per world for the figures that take them
typedef struct nbClipSet
{
	float height;
	nbClip clips[nb_figureClipCount];
} nbClipSet;

typedef nbClipSet* nbClipSetPointer;
NB_ARRAY_DECLARE( nbClipSetPointer, nbClipSetArray );

// The figure and the bone a Box3D body belongs to, by the index of the body, both -1 for a body of no figure
typedef struct nbBoneRef
{
	int figure;
	int bone;
} nbBoneRef;

NB_ARRAY_DECLARE( nbBoneRef, nbBoneRefArray );

// Move the animated figures, set the joints of the ragdolls and get up those that can, in every update after a step
void nbUpdateFigures( nbWorld* world, float timeStep );
// Lay the hits pressed on figures since the last step on their bones as forces over the step of timeStep seconds about
// to come, see nbPressHit, right before it
void nbLayHits( nbWorld* world, float timeStep );
// The hits pressed on a figure that no step laid on yet go, for bones placed anew, see nbFigure_DropHits
void nbDropHits( nbFigure* f );
// The swing limits that follow the hinge of a parent go to the angle it stands at, in Box3D and for the targets, see
// nbBoneDef::lowerSwingYBent, right before every step
void nbFollowBends( nbFigure* f );
// The armature the joints of a figure have without the network, and its bones may sleep again, see nbTrackSprings
void nbGiveBackJoints( nbFigure* f );

// A figure driven by a learned network, figure_track.c: start to follow a motion, placed in its first frame with its
// bones dynamic, false where the figure, the network and the motion do not fit; let the network see when its time has
// come, in every update of a tracked figure, see nbUpdateTracked; how far the bone farthest from the motion is from it;
// free what tracking took, as the figure goes
// Whether a figure can start to track the motion with the network, or its animation for a null motion: the motion has
// frames and the bones of the figure are those the network learnt on
bool nbTrackCanStart( const nbFigure* f, const nbTracker* tracker, const nbTrackMotion* motion );
bool nbStartTracking( nbFigure* f, const nbTracker* tracker, const nbTrackMotion* motion, float ground, bool found );
// Whether the network decides in the next update of timeStep seconds; its anchor bone and how high above the motion it
// starts a figure; the height of the ground under the anchor bone for the next decision, found or not
bool nbTrackDecidesIn( const nbFigure* f, float timeStep );
int nbTrackerAnchor( const nbTracker* tracker );
int nbTrackAnchorBone( const nbFigure* f );
// The height of the ground the network was shown the root over at its last decision, and the same by the id of the
// figure for the tests
float nbTrackGround( const nbFigure* f );
float nbFigureTrackGround( nbFigureId figureId );
float nbTrackerLift( const nbTracker* tracker );
void nbTrackSetGround( nbFigure* f, float height, bool found );
// Whether the world and the figure are those the network learnt in, where its file says, see figure_track.c
bool nbTrackFitsWorld( const nbWorld* world, const nbFigure* f, const nbTracker* t );
nbTrackFit nbTrackWorldFit( const nbWorld* world, const nbFigure* f, const nbTracker* t );
bool nbTrackFitsBones( const nbFigure* f, const nbTracker* t );
// The time of a tracked figure goes on. True where its network decides in this update: it has seen the bodies and the
// motion and has yet to think, nbTrackThink, which reads and writes only what is the figure's own and its network, on
// any thread, and then to send the joints where it gave out, nbTrackAct. See nbUpdateFigures, F103 E5.
bool nbUpdateTracked( nbFigure* f, float timeStep );
void nbTrackThink( nbFigure* f );
void nbTrackAct( nbFigure* f );
float nbTrackError( const nbFigure* f );

// Whether a figure that follows its animation lost its body, once an update: a bone past NB_TRACK_LOST from where the
// network sent it for NB_TRACK_HOLD seconds, its anchor bone past NB_TRACK_LOST or any bone past NB_TRACK_FAR, the
// arms of the humanoid not counted, see NB_TRACK_LOST. The rule by itself, with the seconds a bone has been past it,
// which it keeps.
bool nbTrackLost( nbFigure* f, float timeStep );
// Whether a bone of a figure that follows its animation was more than NB_TRACK_LOST from where the network sent it at
// the last decision, the arms of the humanoid not counted; then its animation catches the body, see nbMatchAdvance.
// At the next decision the network goes for the poses of the animation from the catch on instead of those it had kept:
// nbTrackTakeCatch forgets them and measures the bones against the pose caught, true where the animation caught the
// body since the last decision. Before that decision the ghost then has to go ahead of the body again, see
// nbGhostGoesOnFromCatch in figure.c.
bool nbTrackStraying( const nbFigure* f );
bool nbTrackCalm( const nbFigure* f );
void nbTrackCaught( nbFigure* f );
bool nbTrackTakeCatch( nbFigure* f );
bool nbTrackLostRule( float error, float anchorError, float* held, float timeStep );

// How much of its short half-life the ghost of a figure that follows its animation goes after its bones with, see
// NB_TRACK_PULL in figure_steer.c: none where the bone farthest from where the network sent it is within 0.3 m, all of
// it from 0.45 m, smooth between. The weight of the last decision of a figure, none where it follows no animation.
float nbTrackPullWeight( float farthest );
float nbTrackPull( const nbFigure* f );

// How high the bones of a figure that begins to track its animation are lifted above where the animation has them, as
// the training lifted its figures, until its first decision; zero after it and for a figure that does not track

// The turn in world axes that brings the end of a limb closer to its place, by a share of the error: a small turn about
// the joint moves the end across the lever from the joint to the end. Three quarters of how far the joint itself is off
// belong to the rest of the body and are left out, the lever is padded by 0.2 m so that a folded limb does not turn
// far, and no turn goes past 0.26 radians, about 15 degrees.
b3Vec3 nbTrackReachTurn( b3Vec3 lever, b3Vec3 endError, b3Vec3 jointError, float gain );

// How much of nbTrackFollowTurn the joints of trunk and arms take: all of it where the bone farthest from the animation
// is within 0.16 m of it, none from 0.36 m, smooth between, and no more than the weight of the decision before plus
// two a second, so that it is back in half a second. The turn by which a target goes toward the rotation its joint has
// in the animation: the share of the turn from the rotation it has now to that one, no further than about 0.25 radians.
float nbTrackFollowWeight( float farthest, float before, float period );
b3Quat nbTrackFollowTurn( b3Quat current, b3Quat reference, float share );
float nbTrackTime( const nbFigure* f );
void nbFreeTrack( nbFigure* f );

// The decisions the ghost of a figure that follows its animation runs ahead of the pose its bones go after, which is
// itself one decision ahead of the bones as in the training. A motion of a training has with every pose the velocity it
// goes on with from there: to_proto.py takes the difference to the next 1, 2 and 3 frames and of those the least for
// every body. An animation that runs as steered does not know what comes, and the library took what the ghost did over
// its last update. The network of training 6 followed 90 recordings of the ghost of a minute each and lost 3 with the
// velocities of the training, 22 with those of the last 1/60 s, 10 looking a frame ahead and 4 with the least of the
// next 1 and 2 frames. So the ghost runs these decisions further ahead, the network goes for the pose it had that long
// ago and is shown the least of how it went on from there to each pose since. The figure answers its steering that
// much later, 1/15 s. With that network, 288 minutes steered as by a gamepad and 288 at random: on the seeds 149 to 181
// 0 and 3 falls where there were 7 and 7, on eight fresh seeds 2 and 3 where there were 9 and 14. One decision gave 3
// and 7 on the first seeds, three gave 2 and 2, no better than two. See tools/protomotions/README.md.
// Since 25 December 2026 a network may see the poses of these decisions themselves too, see nbTracker::poses. Networks
// of short trainings whose motions went after their figure, as the ghost does, fell 10.3 times a minute steered at
// random with them and 13.1 times without, see docs/Roadmap.md.
#define NB_TRACK_LEAD 2

// A figure that follows its own animation, figure_track.c and nbFigure_TrackAnimation: start with its bones dynamic
// where they stand, its animation as the motion, false where the figure and the network do not fit; after every update
// of the animation, which no longer moves the bones, count the seconds it went on; keep its pose as the newest of the
// last NB_TRACK_LEAD + 1 decisions, the oldest of them the motion one decision ahead; the first decision; how long a
// decision lasts; whether a tracking figure follows its animation; where its anchor bone was at the last decision from
// where the decision before sent it, zero before; and what the network is shown of a bone, the pose of the animation
// its bones go after and the velocity it goes on with from there, false where the figure does not follow its animation;
// and of a bone the poses of the motion as the network was shown them at its last decision, the first 0, seen from the
// anchor bone, false for a pose it does not see. The last two by the id of the figure for the tests.
bool nbStartTrackingAnimation( nbFigure* f, const nbTracker* tracker, float ground, bool found );
void nbTrackAnimationMoved( nbFigure* f, float timeStep );
void nbTrackKeep( nbFigure* f );
bool nbTrackShown( const nbFigure* f, int bone, b3WorldTransform* transform, b3Vec3* velocity );
bool nbTrackShownOf( nbFigureId figureId, int bone, b3WorldTransform* transform, b3Vec3* velocity );
bool nbTrackShownPose( const nbFigure* f, int bone, int pose, b3Transform* transform );
bool nbTrackShownPoseOf( nbFigureId figureId, int bone, int pose, b3Transform* transform );
void nbTrackDecideNow( nbFigure* f );
float nbTrackPeriod( const nbFigure* f );
bool nbTracksAnimation( const nbFigure* f );

// The network that drives the figure, after its animation or a motion; null where none does
const nbTracker* nbTrackDrivingTracker( const nbFigure* f );
bool nbTrackFeetDown( const nbFigure* f, bool* feet );
void nbFigureFeetDown( const nbFigure* f, bool* feet );
b3Vec3 nbTrackDrift( const nbFigure* f );

// The ghost of a figure that follows its animation went this fast over its update to go after the bones, on top of its
// animation, see NB_TRACK_PULL in figure_steer.c. The velocities of the animation the network is shown leave it out:
// the motions of a training have those of their recording, also where they go after the figure, as since 25 December
// 2026, and with it the network saw its target rush toward the bones just when they were far from it, 0.5 m/s at 0.3 m
// and 3 m/s at 0.45 m, more than the 1.7 m/s its inputs can tell.
// Measured with the network of training 6 on the seeds 149 to 181: the bone farthest from the animation 15.6 instead
// of 17.3 cm steered as by a gamepad and 14.2 instead of 15.0 cm at random, the speed 0.36 instead of 0.39 m/s off;
// 7 and 7 falls where there were 6 and 7.
void nbTrackPulled( nbFigure* f, b3Vec3 velocity );

// e to the minus x for x from 0 to a few, the same bits everywhere, see figure.c
float nbDecay( float x );

// The frame of a figure: the point on the ground and the heading about up, see figure.c
b3WorldTransform nbMakeFrame( const nbWorld* world, b3Pos position, float heading );

// Steering, see figure_steer.c: the capsule of a steered figure from its body when it is created, and its move in an
// update while it stands, false where it falls
void nbInitSteering( nbFigure* f, const b3WorldTransform* transforms );
bool nbMoveSteered( nbWorld* world, int index, nbFigure* f, float timeStep, b3Vec3 up );

// Whether a body lay on a figure as it began to get up, or on what lay on it, see nbFigure::loads
bool nbIsLoad( const nbWorld* world, const nbFigure* f, b3BodyId bodyId );

// Which steered figures can meet in this update, from where they are at its start, see nbMoveSteered: each gets the
// others its capsule can come near, in the order of the figures
void nbFindMeetings( nbWorld* world, float timeStep, b3Vec3 up );

// A steered figure stands again or is placed: still, on the ground, its feet where they stand
void nbResetSteering( nbFigure* f );

// From the right foot to the left one, each where it is, a swinging one without what its clearance grew by on its way,
// see NB_SWING_GROW_TIME in figure.c. What holds a turn by the feet, see NB_LEG_KEEP and NB_FACE_KEEP, takes them so:
// with the foot where it is, the turn found room sooner, the body turned two updates earlier and faster, and a standing
// foot slid 15.8 instead of 6.8 mm as it turned on its ball in a start turned about, round 211.
static inline b3Vec3 nbFeetOffset( const nbFigure* f )
{
	b3Vec3 offset = b3SubPos( f->feet[0].plant, f->feet[1].plant );
	for ( int k = 0; k < 2; ++k )
	{
		if ( f->footSwings[k] )
		{
			offset = k == 0 ? b3Sub( offset, f->swingGrown[k] ) : b3Add( offset, f->swingGrown[k] );
		}
	}
	return offset;
}

// An angle from minus pi to pi
float nbWrapAngle( float angle );

// A steered humanoid that walks after a bank of motions, see figure_match.c: the pose, root, velocity and heading of
// this update, from the frame it plays and the one it looks for every NB_MATCH_PERIOD. It starts over from its pose
// where it walked after the bank neither in the update before nor already in this one, and then looks from the
// features its body has: its feet as the bones have them, at rest, its root going as its capsule goes, the way ahead
// left empty, NB_BANK_FEATURES numbers for a figure of the given scale.
void nbMatchAdvance( const nbWorld* world, nbFigure* f, float timeStep );
void nbMatchOwnFeatures( const nbFigure* f, float scale, float* out );
// The pose the bodies have as the pose of the animation, its root where the pelvis is in the frame, which stays: the
// animation of a figure that catches its body starts from it, see nbMatchAdvance
void nbTakeBodyPose( nbFigure* f );
void nbMatchFromBody( nbFigure* f );
// How far the offset of a bone has turned by now as it fades after its bank went over to another frame, in radians,
// slot 0 the root; the tests weigh what nbMatchHoldJoints lets a ball joint have against it
float nbMatchOffsetLength( const nbFigure* f, int slot );

// Play a motion of a bank through from a frame, the pose and root the figure has fading into it over a time, and walk
// after the bank it has again at its end, see nbFigure_SetGetUp
void nbMatchStartThrough( const nbWorld* world, nbFigure* f, const nbMotionBank* bank, float time, float fade );

// The frame of a bank a lying figure gets up from, its pose and root those it lies in: near them, see nbBankFindLying,
// and with a way there over that time that keeps the body out of the ground. Only motions that end with the root at
// least stands high; -1 for a bank without one. Its root may face any way over the ground: turn is how far the frame it
// lies in has to turn about up for the root to lie nearest that of the frame of the bank, -pi to pi.
int nbMatchFindLying( nbFigure* f, const nbMotionBank* bank, float stands, float fade, float* turn );

// The velocity of the way ahead of a search one step of dt further toward the one the game wants, see figure_match.c:
// with the time constant NB_MATCH_EASE, and changing no faster than NB_MATCH_ACCEL
void nbMatchEaseVelocity( float* vx, float* vz, float wantX, float wantZ, float dt );

// An angle turned toward the one it wants at the turn rate of a steered figure, which it gets to and slows down from at
// its turn acceleration: as fast as it can still stop there, slowing down by as much in every update, see
// figure_steer.c. It writes how fast it turns to rate.
float nbTurnToward( float angle, float want, float* rate, const nbFigureSteering* def, float timeStep );

// How far a steered humanoid that does not face where it moves turns its legs from its heading to go with a velocity in
// its frame, whether they walk backward then, and how far across where they walk it goes once they turned there, in
// parts of its speed, see NB_LEG_TURN_WALK in figure.c
float nbLegTurnFor( const nbFigure* f, b3Vec3 local, bool* back, float* across );

// The same for a velocity at an angle from its heading and with a speed, its legs walking backward before or not.
// across may be NULL.
float nbLegTurnAt( const nbFigure* f, float theta, float speed, bool wasBack, bool* back, float* across );

// How fast a steered humanoid that leaves walking in its own stance may get faster, see NB_STANCE_HOLD_RATE in figure.c
float nbStanceRate( const nbFigure* f, b3Vec3 asked );

// How fast the legs of a steered humanoid that does not face where it moves let it go at an angle from its heading, of
// the speed it wants there, turned by legTurn from its heading and walking backward or not, see nbMoveSteered in
// figure_steer.c, and the same with how far across them it goes once they turned there, see nbLegTurnAt
float nbLegCap( const nbFigure* f, float theta, float speed, float legTurn, bool legBack );
float nbLegCapAcross( const nbFigure* f, float theta, float speed, float legTurn, bool legBack, float turned );

// A blast at a point, before Box3D pushes the dynamic bodies around it, see nbWorld_ApplyImpact: a standing figure that it
// hits hard enough falls first, so the blast throws its bones, a weaker blast makes it flinch
void nbBlastFigures( nbWorld* world, const nbImpactDef* def );

// The index of the figure whose bone this Box3D body is and the bone, NB_NULL_INDEX for a body of no figure
int nbFigureOfBody( const nbWorld* world, b3BodyId bodyId, int* bone );

// The filter of the queries of a figure: Box3D leaves out the shapes of its bones before it computes them. Their
// callbacks still leave out the figure, which takes the same shapes away, so what the queries find stays the same.
b3QueryFilter nbFigureQueryFilter( const nbWorld* world, int index );

// The id of the figure at an index
nbFigureId nbFigureIdOf( const nbWorld* world, int index );

// Read the velocities of the bones of the ragdolls as the next step begins with them, after a blast threw them
void nbReadFigureVelocities( nbWorld* world );

// A ragdoll broke through what it hit: every bone gets back up to this share of its speed toward it from before the step,
// along the normal out of what it hit, all together no more than this share of the momentum of the figure. Returns the
// share of its momentum toward it the figure kept.
float nbPassFigureThrough( nbWorld* world, int index, b3Vec3 normal, float keep );

// The ragdolls whose bones are awake in Box3D, see nbFigureStats::awakeRagdollCount
int nbCountAwakeRagdolls( const nbWorld* world );

// Destroy every figure of the world with its bodies and free the arrays, for nbDestroyWorld
void nbDestroyFigures( nbWorld* world );

// The static body that the upright holds of figures that catch themselves and the drives of figures that follow their
// clips hold against, one for the world, made the first time a figure needs it
b3BodyId nbFigureAnchor( nbWorld* world );

// The clips of the library for the humanoid, see figure_clips.c and nbMakeHumanoidClip
int nbBuildHumanoidClip( nbFigureClip which, float height, nbKeyframe* keyframes, b3Quat* rotations, int capacity,
						 nbClipDef* clip );

// The part of a rotation, from none to all of it: the same axis, that part of the angle, the short way round
b3Quat nbPartOf( b3Quat rotation, float weight );

// Two bones from a pivot to a target, the middle joint toward a side, see figure_clips.c: the pivots of the middle and
// the end bone and the axis of the middle joint
b3Vec3 nbSolveTwoBones( b3Vec3 pivot, b3Vec3 target, float upper, float lower, b3Vec3 side, b3Vec3* middle, b3Vec3* end );

// The rotation whose x and y axes are these, made orthonormal around y
b3Quat nbRotationFromAxes( b3Vec3 x, b3Vec3 y );

// A spring in cycles per second for Box3D from a stiffness in newton meters per radian, against the rotational mass of the
// two bodies about the softest axis of the joint frame of body B, its z axis alone for a hinge
float nbJointSpringHertz( b3BodyId bodyA, b3BodyId bodyB, b3Quat frameB, bool hingeOnly, float stiffness, float armature );

// How far the ball joint of a bone lets it swing out of its rest direction toward one side, in radians: the swing about an
// axis in the xy plane of the joint frame, (axisX, axisY) of length 1, within the limit in each of four directions, or the
// cone in every direction, see nbBoneDef::lowerSwingX
float nbSwingLimit( const nbBone* bone, float axisX, float axisY );

// Ask the muscles of the joint of a bone for a strength of the motors, see nbFigureMotors, or let them relax. They follow
// in the update, see nbUpdateMuscles.
void nbSetBoneSpring( nbFigure* f, int index, float strength, bool enable );

// Balance, see figure_balance.c. Can the figure catch itself, the humanoid of the library? The legs at rest and the
// height of the center of mass standing, at creation.
bool nbCanBalance( const nbFigure* f );
void nbInitBalancer( nbFigure* f, float standCenter );

// Begin to catch itself, the bones already dynamic: the upright hold and what balance measures. End it, without the hold.
void nbBeginBalance( nbWorld* world, int index, nbFigure* f );
void nbEndBalance( nbFigure* f );

// Measure, decide and give the targets of the joints: the pose of the clip comes in, the legs and the arms of balance go
// out. Fell when the steps do not catch the figure, settled when it stands calm.
nbBalanceResult nbUpdateBalance( nbWorld* world, int index, nbFigure* f, float timeStep, b3Quat* pose );

// A figure that catches itself swings a foot, where it faces and the height of the ground under its feet
bool nbBalanceStepping( const nbFigure* f );
b3Vec3 nbBalanceForward( const nbFigure* f );
float nbBalanceGround( const nbFigure* f );

// Does a foot of the humanoid, 0 left or 1 right, touch ground it could stand on, as balance measures it: contacts of the
// foot with faces no steeper than walkable ground that carry it, and their mean height
bool nbFootOnGround( const nbWorld* world, int index, const nbFigure* f, int foot, b3Vec3 up, float* height );

// How far a rotation of a joint as Box3D sees it, joint frame B against joint frame A, lies past the limits of a bone
nbJointCheck nbCheckJointRotation( const nbCheckBone* bone, b3Quat relative );

// The angle of a hinge for its rotation as Box3D sees it, as the check takes it: the twist about the z axis
float nbHingeAngle( b3Quat relative );

// The swing limits about y, lower and upper, for an angle of the hinge they follow, see nbBoneDef::lowerSwingYBent:
// straight with it at bendFrom, bent at bendTo, in a straight line between and staying beyond
void nbBendLimits( const float straight[2], const float bent[2], float bendFrom, float bendTo, float angle, float out[2] );

// A bone of the check with the swing limits about y it has for an angle of the hinge of its parent, see
// nbBoneDef::lowerSwingYBent, a bone whose limits follow no hinge as it is
nbCheckBone nbBendCheckBone( const nbCheckBone* bone, float parentAngle );

// A bone of the check for a bone of a figure, with the limits its joint has in Box3D as nbFigure_CheckPose takes
// them, those about y that follow the hinge of its parent for the angle that hinge has in pose, see
// nbMatchHoldJoints in figure_match.c
nbCheckBone nbFigureCheckBone( const nbFigure* f, int bone, const b3Quat* pose );

// Read the limits of the joints of a figure from Box3D once, for nbFigureCheckBone to take from then on, see there;
// again it does nothing
void nbFigureReadLimits( nbFigure* f );

// The same as nbFigureCheckBone with the limits read from Box3D now, as it took them until 22 December 2026; the
// tests weigh the limits read once against it
nbCheckBone nbFigureReadCheckBone( const nbFigure* f, int bone, const b3Quat* pose );

// A rotation about the axis of q by a share of it, none at 0 and all of it at 1, see nbHumanoidFeetWithin
b3Quat nbWithinShare( b3Quat q, float share );

// Checks a pose of count bones: the rotation of every joint as Box3D sees it, the bones in a frame of their own, and
// the same at rest, where bones may lie in each other already, see nbPoseCheck. Past may be null.
nbPoseCheck nbCheckBones( const nbCheckBone* bones, int count, const b3Quat* joints, const b3Transform* transforms,
						  const b3Transform* rest, float* past, int capacity );

// The most points of the shape of a bone, see nbBonePoints
#define NB_BONE_POINTS 48

// The points that span the shape of a box or a rounded box in the frame of the bone, its hull: 8 corners, or 6 points on
// each rounded corner. Returns how many, none for a capsule.
int nbBonePoints( const nbBoneDef* bone, b3Vec3* points );

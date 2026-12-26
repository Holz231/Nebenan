// swing244.c speed [seconds]: how a swinging foot of a steered humanoid moves beside the clip of its gait, round 244.
// The figure walks or runs straight ahead at the speed after clips the library makes itself: its own gait recorded at
// 1.6 and 4.8 m/s, see nbMakeHumanoidGaitClip, and with KICK in degrees each knee bent that much farther in the middle
// of its swing in the faster clip, with KICKWALK in the slower one, so the heel comes up as no gait of the library has
// it. Prints what the clip nearest the speed has the left foot do (CLIP: speed, cycle, time of the swing, the most the
// ankle is over where it is lowest in the cycle in meters and the most the knee bends in degrees over the swing, then
// both at eleven shares of the swing) and, in every update after the figure is steered off (U), for each foot how far
// its ankle is to the side of the pelvis, over where it is standing and ahead of the pelvis in meters, the pitch of
// the foot, toes down, and the bend of the knee in degrees, and where the ankle is along the way, from the targets of
// the bones; then the height of the pelvis. END says whether it stands. NOCLIPS: the figure without clips.
#include "nebenan/nebenan.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

static nbBoneDef s_bones[nb_humanoidBoneCount];
static nbKeyframe s_keyframes[2][128];
static b3Quat s_rotations[2][128 * nb_humanoidBoneCount];
static const float s_degree = 3.14159265f / 180.0f;

// Forward kinematics of a keyframe: the bones in the frame of the figure
static void Pose( const nbKeyframe* key, b3Transform* world )
{
	world[0] = key->root;
	for ( int i = 1; i < nb_humanoidBoneCount; ++i )
	{
		b3Transform parent = world[s_bones[i].parent];
		world[i].p = b3Add( parent.p, b3RotateVector( parent.q, s_bones[i].restTransform.p ) );
		world[i].q = b3NormalizeQuat( b3MulQuat( b3MulQuat( parent.q, s_bones[i].restTransform.q ), key->rotations[i] ) );
	}
}

static float Wrap( float t, float cycle )
{
	return t - cycle * floorf( t / cycle );
}

static float KneeCosine( const b3Transform* pose, int shin )
{
	b3Vec3 thigh = b3Normalize( b3Sub( pose[shin].p, pose[shin - 1].p ) );
	return b3Dot( thigh, b3Normalize( b3Sub( pose[shin + 1].p, pose[shin].p ) ) );
}

// Bend each knee farther by up to kick in the middle of the swing of its foot, about the axis of its hinge the way that
// bends it
static void Kick( nbGaitClipDef* gait, b3Quat* rotations, int count, float kick )
{
	const nbKeyframe* keys = gait->clip.keyframes;
	float cycle = keys[count - 1].time - keys[0].time;
	for ( int k = 0; k < 2; ++k )
	{
		int shin = nb_humanoidShinLeft + 3 * k;
		float swing = Wrap( gait->footDown[k] - gait->footUp[k], cycle );
		for ( int i = 0; i < count; ++i )
		{
			float since = Wrap( keys[i].time - keys[0].time - gait->footUp[k], cycle );
			if ( since > swing )
			{
				continue;
			}
			float s = sinf( 3.14159265f * since / swing );
			b3Quat* q = rotations + i * nb_humanoidBoneCount + shin;
			b3Transform before[nb_humanoidBoneCount], after[nb_humanoidBoneCount];
			Pose( keys + i, before );
			b3Quat kept = *q;
			*q = b3NormalizeQuat( b3MulQuat( kept, b3MakeQuatFromAxisAngle( b3Vec3_axisX, kick * s * s ) ) );
			Pose( keys + i, after );
			if ( KneeCosine( after, shin ) > KneeCosine( before, shin ) )
			{
				*q = b3NormalizeQuat( b3MulQuat( kept, b3MakeQuatFromAxisAngle( b3Vec3_axisX, -kick * s * s ) ) );
			}
		}
	}
}

// What the clip has the left foot do at eleven shares of its swing
static void ShowClip( const nbGaitClipDef* gait )
{
	int count = gait->clip.keyframeCount;
	const nbKeyframe* keys = gait->clip.keyframes;
	float cycle = keys[count - 1].time - keys[0].time;
	nbKeyframe restKey = keys[0];
	b3Quat identity[nb_humanoidBoneCount];
	for ( int i = 0; i < nb_humanoidBoneCount; ++i )
	{
		identity[i] = b3Quat_identity;
	}
	restKey.rotations = identity;
	restKey.root.q = b3Quat_identity;
	b3Transform rest[nb_humanoidBoneCount];
	Pose( &restKey, rest );
	float swing = Wrap( gait->footDown[0] - gait->footUp[0], cycle );
	float low = 1.0e9f;
	for ( int i = 0; i < count; ++i )
	{
		b3Transform world[nb_humanoidBoneCount];
		Pose( keys + i, world );
		low = fminf( low, world[nb_humanoidFootLeft].p.y );
	}
	float topLift = 0.0f, topKnee = 0.0f;
	for ( int i = 0; i < count; ++i )
	{
		float since = Wrap( keys[i].time - keys[0].time - gait->footUp[0], cycle );
		if ( since > swing )
		{
			continue;
		}
		b3Transform world[nb_humanoidBoneCount];
		Pose( keys + i, world );
		topLift = fmaxf( topLift, world[nb_humanoidFootLeft].p.y - low );
		b3Vec3 thighAxis = b3Sub( world[nb_humanoidShinLeft].p, world[nb_humanoidThighLeft].p );
		b3Vec3 shinAxis = b3Sub( world[nb_humanoidFootLeft].p, world[nb_humanoidShinLeft].p );
		topKnee = fmaxf( topKnee, acosf( b3Dot( b3Normalize( thighAxis ), b3Normalize( shinAxis ) ) ) / s_degree );
	}
	printf( "CLIP speed %.3f cycle %.3f swing %.3f top %.4f %.1f", gait->speed, cycle, swing, topLift, topKnee );
	for ( int s = 0; s <= 10; ++s )
	{
		float time = Wrap( gait->footUp[0] + swing * (float)s / 10.0f, cycle ) + keys[0].time;
		int i = 0;
		while ( i < count - 2 && keys[i + 1].time < time )
		{
			i += 1;
		}
		float t = ( time - keys[i].time ) / ( keys[i + 1].time - keys[i].time );
		b3Transform a[nb_humanoidBoneCount], b[nb_humanoidBoneCount];
		Pose( keys + i, a );
		Pose( keys + i + 1, b );
		float lift[2], knee[2];
		for ( int e = 0; e < 2; ++e )
		{
			const b3Transform* w = e == 0 ? a : b;
			lift[e] = w[nb_humanoidFootLeft].p.y - low;
			b3Vec3 thighAxis = b3Sub( w[nb_humanoidShinLeft].p, w[nb_humanoidThighLeft].p );
			b3Vec3 shinAxis = b3Sub( w[nb_humanoidFootLeft].p, w[nb_humanoidShinLeft].p );
			knee[e] = acosf( b3Dot( b3Normalize( thighAxis ), b3Normalize( shinAxis ) ) );
		}
		printf( "  %.4f %.1f", lift[0] + t * ( lift[1] - lift[0] ), ( knee[0] + t * ( knee[1] - knee[0] ) ) / s_degree );
	}
	printf( "\n" );
}

int main( int argc, char** argv )
{
	float speed = argc > 1 ? (float)atof( argv[1] ) : 4.8f;
	float seconds = argc > 2 ? (float)atof( argv[2] ) : 8.0f;
	bool clipped = getenv( "NOCLIPS" ) == NULL;
	float kick = getenv( "KICK" ) != NULL ? (float)atof( getenv( "KICK" ) ) * s_degree : 0.0f;
	float kickWalk = getenv( "KICKWALK" ) != NULL ? (float)atof( getenv( "KICKWALK" ) ) * s_degree : 0.0f;
	b3WorldDef wd = b3DefaultWorldDef();
	b3WorldId physics = b3CreateWorld( &wd );
	b3BodyDef bd = b3DefaultBodyDef();
	bd.position = b3ToPos( (b3Vec3){ 0.0f, -1.0f, 0.0f } );
	b3BodyId ground = b3CreateBody( physics, &bd );
	b3BoxHull box = b3MakeBoxHull( 200.0f, 1.0f, 200.0f );
	b3ShapeDef sd = b3DefaultShapeDef();
	b3CreateHullShape( ground, &sd, &box.base );
	nbWorldDef def = nbDefaultWorldDef();
	def.physicsWorld = physics;
	nbWorldId world = nbCreateWorld( &def );
	float stand = nbMakeHumanoidBones( 1.8f, 74.0f, s_bones, nb_humanoidBoneCount );
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = s_bones;
	rig.boneCount = nb_humanoidBoneCount;
	nbFigureDef fd = nbDefaultFigureDef();
	fd.rig = &rig;
	fd.standHeight = stand;
	fd.position = b3ToPos( (b3Vec3){ 0.0f, 0.0f, -90.0f } );
	fd.steered = true;
	nbGaitClipDef clips[2];
	const float speeds[2] = { 1.6f, 4.8f };
	for ( int c = 0; c < 2; ++c )
	{
		int count = nbMakeHumanoidGaitClip( speeds[c], 1.8f, s_keyframes[c], s_rotations[c], 128, clips + c );
		if ( count == 0 )
		{
			printf( "no clip\n" );
			return 1;
		}
		if ( ( c == 0 ? kickWalk : kick ) > 0.0f )
		{
			Kick( clips + c, s_rotations[c], count, c == 0 ? kickWalk : kick );
		}
	}
	ShowClip( clips + ( speed > 3.2f ? 1 : 0 ) );
	nbFigureId figure = nbCreateFigure( world, &fd );
	if ( clipped )
	{
		nbFigure_SetGaitClips( figure, clips, 2 );
	}
	int steps = (int)( seconds * 60.0f );
	float rest[2] = { 0.0f, 0.0f };
	b3Quat restQ[2] = { b3Quat_identity, b3Quat_identity };
	for ( int s = 0; s < steps; ++s )
	{
		nbSteer steer = { { 0.0f, 0.0f, s < 30 ? 0.0f : speed }, 0.0f, true };
		nbFigure_Steer( figure, &steer );
		nbWorld_Step( world, 1.0f / 60.0f, nbGetSubStepCount( 60.0f ) );
		b3WorldTransform t[nb_humanoidBoneCount];
		nbFigure_GetTargetTransforms( figure, t, nb_humanoidBoneCount );
		if ( s == 20 )
		{
			// standing: the height of the ankles and the rotation of the feet flat on the ground
			rest[0] = (float)t[nb_humanoidFootLeft].p.y;
			rest[1] = (float)t[nb_humanoidFootRight].p.y;
			restQ[0] = t[nb_humanoidFootLeft].q;
			restQ[1] = t[nb_humanoidFootRight].q;
		}
		if ( s < 30 )
		{
			continue;
		}
		printf( "U %d", s );
		for ( int k = 0; k < 2; ++k )
		{
			int thigh = nb_humanoidThighLeft + 3 * k;
			b3Quat turned = b3MulQuat( t[thigh + 2].q, b3Conjugate( restQ[k] ) );
			b3Vec3 ahead = b3RotateVector( turned, (b3Vec3){ 0.0f, 0.0f, 1.0f } );
			float pitch = atan2f( -ahead.y, sqrtf( ahead.x * ahead.x + ahead.z * ahead.z ) );
			b3Vec3 ankle = b3SubPos( t[thigh + 2].p, t[0].p );
			b3Vec3 thighAxis = b3SubPos( t[thigh + 1].p, t[thigh].p );
			b3Vec3 shinAxis = b3SubPos( t[thigh + 2].p, t[thigh + 1].p );
			float knee = acosf( b3Dot( b3Normalize( thighAxis ), b3Normalize( shinAxis ) ) );
			printf( "  %.4f %.4f %.4f %.1f %.1f %.4f", ankle.x, (float)t[thigh + 2].p.y - rest[k], ankle.z, pitch / s_degree,
					knee / s_degree, (float)t[thigh + 2].p.z );
		}
		printf( "  %.4f\n", (float)t[0].p.y );
	}
	printf( "END %s\n", nbFigure_GetState( figure ) == nb_figureAnimated ? "stands" : "fell" );
	return 0;
}

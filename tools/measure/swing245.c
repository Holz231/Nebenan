// swing245.c speed [seconds]: how the legs of a steered humanoid swing beside the clips of its gait, round 245. The
// figure walks or runs straight ahead at the speed after clips the library makes itself, its own gait recorded at 1.6
// and 4.8 m/s, see nbMakeHumanoidGaitClip, changed as style245.h says: with KICK, LIFT and TOE in degrees the knees
// bent, the thighs turned ahead and the toes pointed down that much farther in the middle of the swing in the faster
// clip, and WALK times as much in the slower one (a third without it), and with SHIFT in milliseconds the times both
// clips say their feet lift and land moved. NOCLIPS: the figure without clips. REAL, round 246: after the two clips of
// demo/style_walk.h and demo/style_run.h, a walk and a run of the 100STYLE dataset, in place of the changed ones, and
// OWN then says what the gait of the library has the leg do at the speed of each of the two and then what the clip has
// it do; with ROOT=0 without the root of the clips, as the demo has them. REAL=2: the walk of the two alone, the run
// stays the gait of the library recorded at 4.8 m/s.
// Prints for each clip a line OWN with what the clip has its left leg do as the library made it and then as it was
// changed, see StyleOwn245: OWN walk|run and twice under, kneeJolt, kneeJoltMost, ankleJolt, ankleJoltMost in mm, the
// most the knee bends in degrees and the ankle comes up in m, then kneeAir, thighAir and toesAir in degrees and
// ankleAir in m. Then in every update after the figure is steered off a line U: the update, and for each foot how far
// its ankle is to the side of the pelvis, over where it stands and ahead of the pelvis in meters, the pitch of the
// foot, toes down, and the bend of the knee in degrees, where the ankle is along the way in meters and how far the
// thigh points ahead of straight down in degrees, from the targets of the bones; then the height of the pelvis. END
// says whether it stands.
#include "style245.h"

#include "style_run.h"
#include "style_walk.h"

#include <stdio.h>
#include <stdlib.h>

static nbBoneDef s_bones[nb_humanoidBoneCount];
static nbKeyframe s_keyframes[2][128];
static b3Quat s_rotations[2][128 * nb_humanoidBoneCount];
static const float s_degree = 3.14159265f / 180.0f;

static float Env( const char* name, float otherwise )
{
	return getenv( name ) != NULL ? (float)atof( getenv( name ) ) : otherwise;
}

static void ShowOwn( StyleOwn245 own )
{
	printf( "  %.2f %.2f %.2f %.2f %.2f %.1f %.4f %.2f %.2f %.2f %.4f", 1000.0f * own.under, 1000.0f * own.kneeJolt,
			1000.0f * own.kneeJoltMost, 1000.0f * own.ankleJolt, 1000.0f * own.ankleJoltMost, own.knee / s_degree, own.ankleUp,
			own.kneeAir / s_degree, own.thighAir / s_degree, own.toesAir / s_degree, own.ankleAir );
}

int main( int argc, char** argv )
{
	float speed = argc > 1 ? (float)atof( argv[1] ) : 4.8f;
	float seconds = argc > 2 ? (float)atof( argv[2] ) : 8.0f;
	bool clipped = getenv( "NOCLIPS" ) == NULL;
	int reals = (int)Env( "REAL", 0.0f );
	Style245 style = { Env( "KICK", 0.0f ) * s_degree, Env( "LIFT", 0.0f ) * s_degree, Env( "TOE", 0.0f ) * s_degree,
					   Env( "SHIFT", 0.0f ) * 0.001f };
	float walk = Env( "WALK", 1.0f / 3.0f );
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
	const float speeds[2] = { reals > 0 ? styleWalkGait.speed : 1.6f, reals == 1 ? styleRunGait.speed : 4.8f };
	for ( int c = 0; c < 2; ++c )
	{
		if ( nbMakeHumanoidGaitClip( speeds[c], 1.8f, s_keyframes[c], s_rotations[c], 128, clips + c ) == 0 )
		{
			printf( "no clip\n" );
			return 1;
		}
		bool real = reals == 1 || ( reals == 2 && c == 0 );
		float share = c == 0 ? walk : 1.0f;
		Style245 own = { share * style.kick, share * style.lift, share * style.toe, 0.0f };
		printf( "OWN %s", c == 0 ? "walk" : "run" );
		ShowOwn( StyleMeasure245( clips + c, s_bones ) );
		if ( real )
		{
			clips[c] = c == 0 ? styleWalkGait : styleRunGait;
			clips[c].clip.moveRoot = Env( "ROOT", 1.0f ) != 0.0f;
		}
		else
		{
			StyleClip245( clips + c, s_rotations[c], s_bones, own );
		}
		ShowOwn( StyleMeasure245( clips + c, s_bones ) );
		printf( "\n" );
		if ( real == false )
		{
			StyleClip245( clips + c, s_rotations[c], s_bones, (Style245){ 0.0f, 0.0f, 0.0f, style.shift } );
		}
	}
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
		nbSteer steer = { { 0.0f, 0.0f, s < 30 ? 0.0f : speed }, 0.0f, true, false };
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
			printf( "  %.4f %.4f %.4f %.1f %.1f %.4f %.1f", ankle.x, (float)t[thigh + 2].p.y - rest[k], ankle.z, pitch / s_degree,
					knee / s_degree, (float)t[thigh + 2].p.z, atan2f( thighAxis.z, -thighAxis.y ) / s_degree );
		}
		printf( "  %.4f\n", (float)t[0].p.y );
	}
	printf( "END %s\n", nbFigure_GetState( figure ) == nb_figureAnimated ? "stands" : "fell" );
	return 0;
}

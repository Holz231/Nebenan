// clips234.c: whether the clips of the demo and of the library hold poses a person can take, round 234: nbCheckClip
// for each of them. One line per clip and joint that lies more than a degree past its limits in a keyframe, with the
// limit, the keyframe where it is worst and in how many keyframes, and one line for the bones that lie deepest in each
// other.
#include "nebenan/nebenan.h"

#include <stdio.h>
// The clips of the demo, which need the types of the library from above
#include "aggro_idle.h"
#include "fight_idle.h"
#include "kick.h"
#include "normal_walk.h"

#define N nb_humanoidBoneCount

static nbBoneDef bones[N];
static nbRigDef rig;

static const char* limits[9] = { "none",		"swing +x",	   "swing -x",		"swing +y", "swing -y",
								 "twist above", "twist below", "off its hinge", "cone" };

static void Check( const char* name, const nbClipDef* clip )
{
	const float degree = B3_PI / 180.0f;
	float past[N];
	nbPoseCheck check = nbCheckClip( &rig, clip, past, N );
	printf( "%s, %d keyframes\n", name, clip->keyframeCount );
	for ( int i = 1; i < N; ++i )
	{
		if ( past[i] <= degree )
		{
			continue;
		}
		// Where this bone is worst, at what, and in how many keyframes it lies more than a degree past
		int count = 0, at = 0;
		float most = 0.0f;
		nbJointLimit limit = nb_limitNone;
		for ( int key = 0; key < clip->keyframeCount; ++key )
		{
			nbJointCheck joint = nbCheckJoint( bones + i, clip->keyframes[key].rotations[i] );
			float here = joint.twist > joint.swing ? joint.twist : joint.swing;
			count += here > degree ? 1 : 0;
			if ( here > most )
			{
				most = here;
				at = key;
				limit = joint.twist >= joint.swing ? joint.twistLimit : joint.swingLimit;
			}
		}
		printf( "  %-16s %5.1f degrees past, %s, in keyframe %d, past in %d keyframes\n", bones[i].name, past[i] / degree,
				limits[limit], at, count );
	}
	if ( check.depth > 0.005f )
	{
		printf( "  %s and %s %.0f mm in each other in keyframe %d\n", bones[check.boneA].name, bones[check.boneB].name,
				1000.0f * check.depth, check.depthKeyframe );
	}
}

int main( void )
{
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, N );
	rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = N;
	static const nbClipDef aggro = { aggroIdleKeyframes, AGGROIDLE_KEYFRAMES, N, true, true };
	static const nbClipDef fight = { fightIdleKeyframes, FIGHTIDLE_KEYFRAMES, N, true, true };
	static const nbClipDef kick = { kickKeyframes, KICK_KEYFRAMES, N, false, true };
	Check( "aggro_idle.h", &aggro );
	Check( "fight_idle.h", &fight );
	Check( "kick.h", &kick );
	Check( "normal_walk.h", &normalWalkGait.clip );
	static nbKeyframe keys[NB_HUMANOID_CLIP_KEYFRAMES];
	static b3Quat rotations[NB_HUMANOID_CLIP_KEYFRAMES * N];
	static const char* names[nb_figureClipCount] = {
		"idle", "fall", "curl", "brace", "get up from the front", "get up from the back" };
	for ( int c = 0; c < nb_figureClipCount; ++c )
	{
		nbClipDef clip;
		if ( nbMakeHumanoidClip( (nbFigureClip)c, 1.8f, keys, rotations, NB_HUMANOID_CLIP_KEYFRAMES, &clip ) > 0 )
		{
			char name[64];
			snprintf( name, sizeof( name ), "library, %s", names[c] );
			Check( name, &clip );
		}
	}
	return 0;
}

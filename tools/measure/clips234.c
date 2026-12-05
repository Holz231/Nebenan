// clips234.c: whether the clips of the demo and of the library hold poses a person can take, round 234, see
// human234.h. For every keyframe of a clip, the bones as the clip has them on the root of the keyframe: how far each
// joint lies past the limits of the skeleton, and how deep bones lie in each other. One line per clip and joint that
// lies more than a degree past, and one line for the bones in each other.
#include "human234.h"
// The clips of the demo, which need the types of the library from above
#include "aggro_idle.h"
#include "fight_idle.h"
#include "kick.h"
#include "normal_walk.h"

#define N nb_humanoidBoneCount

static nbBoneDef bones[N];

static const char* kinds[7] = { "swing +x", "swing -x", "swing +y", "swing -y", "above", "below", "off its hinge" };

static void Check( const char* name, const nbClipDef* clip )
{
	const float deg = 180.0f / B3_PI;
	float most[N] = { 0 }, deep = 0.0f;
	int count[N] = { 0 }, kind[N] = { 0 }, at[N] = { 0 }, deepA = 0, deepB = 0, deepAt = 0, deepCount = 0;
	for ( int key = 0; key < clip->keyframeCount; ++key )
	{
		b3Transform tf[N];
		tf[0] = clip->moveRoot ? clip->keyframes[key].root : b3Transform_identity;
		for ( int i = 1; i < N; ++i )
		{
			b3Quat q = b3NormalizeQuat( b3MulQuat( bones[i].restTransform.q, clip->keyframes[key].rotations[i] ) );
			tf[i] = b3MulTransforms( tf[bones[i].parent], ( b3Transform ){ bones[i].restTransform.p, q } );
			int k;
			float angles[3], of[7];
			float past = HumanPast( bones + i, HumanJoint( bones, tf, i ), &k, angles, of );
			count[i] += past > B3_PI / 180.0f ? 1 : 0;
			if ( past > most[i] )
			{
				most[i] = past;
				kind[i] = k;
				at[i] = key;
			}
		}
		bool any = false;
		for ( int a = 0; a < N; ++a )
		{
			for ( int b = a + 1; b < N; ++b )
			{
				float depth = humanSkip[a][b] ? 0.0f : HumanDepth( tf, a, b );
				any = any || depth > HUMAN_DEEP;
				if ( depth > deep )
				{
					deep = depth;
					deepA = a;
					deepB = b;
					deepAt = key;
				}
			}
		}
		deepCount += any ? 1 : 0;
	}
	printf( "%s, %d keyframes\n", name, clip->keyframeCount );
	for ( int i = 1; i < N; ++i )
	{
		if ( most[i] > B3_PI / 180.0f )
		{
			printf( "  %-16s %5.1f degrees past, %s, in keyframe %d, past in %d keyframes\n", bones[i].name, deg * most[i],
					kinds[kind[i]], at[i], count[i] );
		}
	}
	if ( deep > HUMAN_DEEP )
	{
		printf( "  %s and %s %.0f mm in each other in keyframe %d, a pair deeper than 5 mm in %d keyframes\n", bones[deepA].name,
				bones[deepB].name, 1000.0f * deep, deepAt, deepCount );
	}
}

int main( void )
{
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, N );
	HumanSetup( bones );
	static const nbClipDef aggro = { aggroIdleKeyframes, AGGROIDLE_KEYFRAMES, N, true, true };
	static const nbClipDef fight = { fightIdleKeyframes, FIGHTIDLE_KEYFRAMES, N, true, true };
	static const nbClipDef kick = { kickKeyframes, KICK_KEYFRAMES, N, false, true };
	Check( "aggro_idle.h", &aggro );
	Check( "fight_idle.h", &fight );
	Check( "kick.h", &kick );
	Check( "normal_walk.h", &normalWalkGait.clip );
	static nbKeyframe keys[NB_HUMANOID_CLIP_KEYFRAMES];
	static b3Quat rotations[NB_HUMANOID_CLIP_KEYFRAMES * N];
	static const char* names[6] = { "idle", "fall", "curl", "brace", "get up from the front", "get up from the back" };
	for ( int c = nb_clipIdle; c <= nb_clipGetUpBack; ++c )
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

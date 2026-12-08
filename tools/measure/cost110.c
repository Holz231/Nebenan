// cost110.c mode count steps: time of the figure update for figures that stand (mode 0), walk steered facing where they
// move (mode 1, as cost84), walk steered facing ahead while they go to the side (mode 2, faceVelocity false), walk
// forward and run backward facing ahead (mode 3), or walk steadily to the side at 1.6 m/s facing ahead (mode 4). Modes
// 5 and 6 are modes 1 and 2 for figures with clips of their gait, the gait of the library recorded at 1.6 and 4.8 m/s,
// see nbMakeHumanoidGaitClip. 7 and 8 are 5 and 6 with the legs of the clips changed as style245.h says, the knees
// bent 26, the thighs turned ahead 10 and the toes pointed down 12 degrees farther in the swing in the faster clip and
// a third of that in the slower one: clips whose legs are not those of the gait of the library, round 245. With OWN=1,
// round 253, the figures have a stance of their own, the idle clip of the library made again, so that it is not the
// stance clip of the library.
#include "style245.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>

int main( int argc, char** argv )
{
	int mode = argc > 1 ? atoi( argv[1] ) : 1;
	int count = argc > 2 ? atoi( argv[2] ) : 20;
	b3WorldDef wd = b3DefaultWorldDef();
	b3WorldId physics = b3CreateWorld( &wd );
	b3BodyDef bd = b3DefaultBodyDef();
	bd.position = b3ToPos( (b3Vec3){ 0.0f, -1.0f, 0.0f } );
	b3BodyId ground = b3CreateBody( physics, &bd );
	b3BoxHull box = b3MakeBoxHull( 100.0f, 1.0f, 100.0f );
	b3ShapeDef sd = b3DefaultShapeDef();
	b3CreateHullShape( ground, &sd, &box.base );
	nbWorldDef def = nbDefaultWorldDef();
	def.physicsWorld = physics;
	nbWorldId world = nbCreateWorld( &def );
	nbBoneDef bones[nb_humanoidBoneCount];
	float stand = nbMakeHumanoidBones( 1.8f, 74.0f, bones, nb_humanoidBoneCount );
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = nb_humanoidBoneCount;
	static nbKeyframe keyframes[2][128];
	static b3Quat rotations[2][128 * nb_humanoidBoneCount];
	nbGaitClipDef clips[2];
	bool clipped = mode >= 5 && mode <= 8;
	bool styled = mode == 7 || mode == 8;
	if ( clipped )
	{
		mode = mode == 5 || mode == 7 ? 1 : 2;
		if ( nbMakeHumanoidGaitClip( 1.6f, 1.8f, keyframes[0], rotations[0], 128, clips ) == 0 ||
			 nbMakeHumanoidGaitClip( 4.8f, 1.8f, keyframes[1], rotations[1], 128, clips + 1 ) == 0 )
		{
			printf( "no clips\n" );
			return 1;
		}
		for ( int c = 0; c < 2 && styled; ++c )
		{
			float share = ( c == 0 ? 1.0f / 3.0f : 1.0f ) * 3.14159265f / 180.0f;
			StyleClip245( clips + c, rotations[c], bones, (Style245){ 26.0f * share, 10.0f * share, 12.0f * share, 0.0f } );
		}
	}
	static nbKeyframe ownKeys[NB_HUMANOID_CLIP_KEYFRAMES];
	static b3Quat ownRotations[NB_HUMANOID_CLIP_KEYFRAMES * nb_humanoidBoneCount];
	static nbClipDef own;
	bool owned = getenv( "OWN" ) != NULL && atoi( getenv( "OWN" ) ) != 0;
	if ( owned )
	{
		nbMakeHumanoidClip( nb_clipIdle, 1.8f, ownKeys, ownRotations, NB_HUMANOID_CLIP_KEYFRAMES, &own );
	}
	nbFigureId figures[64];
	for ( int k = 0; k < count; ++k )
	{
		nbFigureDef fd = nbDefaultFigureDef();
		fd.rig = &rig;
		fd.standHeight = stand;
		fd.position = b3ToPos( (b3Vec3){ 3.0f * (float)( k % 8 ) - 10.0f, 0.0f, 6.0f * (float)( k / 8 ) - 10.0f } );
		fd.steered = mode != 0;
		fd.gaitClips = clipped ? clips : NULL;
		fd.gaitClipCount = clipped ? 2 : 0;
		fd.clips[nb_clipIdle] = owned ? &own : NULL;
		figures[k] = nbCreateFigure( world, &fd );
	}
	double update = 0.0;
	int steps = argc > 3 ? atoi( argv[3] ) : 1200;
	for ( int s = 0; s < steps; ++s )
	{
		// Walk forth and back every 2 s, run in between; facing ahead, the same to the side
		float t = (float)s / 60.0f;
		float phase = t - 4.0f * floorf( t / 4.0f );
		float speed = phase < 2.0f ? 1.5f : -4.5f;
		for ( int k = 0; k < count && mode != 0; ++k )
		{
			nbSteer steer = { { 0.0f, 0.0f, speed }, 0.0f, true };
			if ( mode == 3 )
			{
				steer.faceVelocity = false;
			}
			if ( mode == 2 )
			{
				steer.velocity = (b3Vec3){ speed, 0.0f, 0.0f };
				steer.faceVelocity = false;
			}
			if ( mode == 4 )
			{
				steer.velocity = (b3Vec3){ 1.6f, 0.0f, 0.0f };
				steer.faceVelocity = false;
			}
			nbFigure_Steer( figures[k], &steer );
		}
		nbWorld_Step( world, 1.0f / 60.0f, 4 );
		nbProfile profile = nbWorld_GetProfile( world );
		update += profile.stages[nb_profileFigures];
	}
	printf( "mode %d%s, %d figures: figure update avg %.4f ms\n", mode, clipped ? " with clips" : "", count, update / steps );
	return 0;
}

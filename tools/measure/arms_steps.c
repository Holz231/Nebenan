// arms_steps.c base...: what nbHumanoidArmsOut does to the hands of recorded motions, 20 December 2026. For each base
// it reads base.f32, the rotations of a motion before its arms are turned out of the body (19 bones x y z w per frame,
// float32, as arms_dump.patch lets export_motion.arms_out write them), turns the arms as nbsim_arms_out does, and
// prints a line M: the frames, how far the hands lie from the recorded ones afterwards (mean and most, m), in how many
// frames a hand goes more than 20 and 50 mm farther than recorded from one frame to the next and the most with its
// frame and side, how many steps of a hand pass 100 mm that did not in the recording, the most a step grew, and the
// result of the library. With OUT_DIR the turned rotations are written there under the same name, to compare two
// builds byte for byte. FIGURE_CHECK is the figure_check.c to measure, so that a second working tree with other
// constants runs beside this one. From the root of the repository, after building build-sim, in one line:
//   cc -O2 -DNDEBUG -std=gnu17 -ffp-contract=off -D_POSIX_C_SOURCE=199309L -DFIGURE_CHECK="\"$PWD/src/figure_check.c\""
//     -I include -I src -isystem extern/box3d/include -isystem build-sim/extern/box3d/src -o arms_steps
//     tools/measure/arms_steps.c build-sim/src/libnebenan.a build-sim/extern/box3d/src/libbox3d.a -lm -lpthread
// Then:
//   ls dumps/*.f32 | sed 's/[.]f32$//' | xargs -n 20 ./arms_steps > steps.txt
//   python3 -I tools/measure/arms_steps.py steps.txt
#include FIGURE_CHECK
#include <stdio.h>
#include <stdlib.h>
#include <time.h>

static b3Quat* Load( const char* path, int* frames )
{
	FILE* f = fopen( path, "rb" );
	if ( f == NULL )
	{
		return NULL;
	}
	fseek( f, 0, SEEK_END );
	long size = ftell( f );
	fseek( f, 0, SEEK_SET );
	*frames = (int)( size / (long)( sizeof( float ) * 4 * nb_humanoidBoneCount ) );
	float* raw = malloc( (size_t)size );
	if ( raw == NULL || fread( raw, 1, (size_t)size, f ) != (size_t)size )
	{
		fclose( f );
		free( raw );
		return NULL;
	}
	fclose( f );
	b3Quat* poses = malloc( sizeof( b3Quat ) * nb_humanoidBoneCount * (size_t)*frames );
	for ( int k = 0; k < nb_humanoidBoneCount * *frames; ++k )
	{
		const float* r = raw + 4 * k;
		poses[k] = (b3Quat){ { r[0], r[1], r[2] }, r[3] };
	}
	free( raw );
	return poses;
}

static void Hands( const nbArmsOutBody* body, const b3Quat* pose, b3Vec3* hands )
{
	b3Transform t[nb_humanoidBoneCount];
	nbArmsOutTransforms( body, pose, t );
	hands[0] = t[nb_humanoidHandLeft].p;
	hands[1] = t[nb_humanoidHandRight].p;
}

int main( int argc, char** argv )
{
	nbBoneDef bones[nb_humanoidBoneCount];
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, nb_humanoidBoneCount );
	nbRigDef rig = nbDefaultRigDef();
	rig.bones = bones;
	rig.boneCount = nb_humanoidBoneCount;
	nbArmsOutBody* body = calloc( 1, sizeof( nbArmsOutBody ) );
	body->defs = bones;
	for ( int a = 1; a < argc; ++a )
	{
		char path[1024];
		int frames = 0;
		snprintf( path, sizeof( path ), "%s.f32", argv[a] );
		b3Quat* recorded = Load( path, &frames );
		if ( recorded == NULL || frames == 0 )
		{
			printf( "SKIP %s\n", argv[a] );
			continue;
		}
		const char* base = strrchr( argv[a], '/' ) != NULL ? strrchr( argv[a], '/' ) + 1 : argv[a];
		size_t bytes = sizeof( b3Quat ) * nb_humanoidBoneCount * (size_t)frames;
		b3Quat* turned = malloc( bytes );
		memcpy( turned, recorded, bytes );
		struct timespec t0, t1;
		clock_gettime( CLOCK_MONOTONIC, &t0 );
		nbArmsOutResult r = nbHumanoidArmsOut( &rig, turned, frames, 0.005f );
		clock_gettime( CLOCK_MONOTONIC, &t1 );
		double seconds = (double)( t1.tv_sec - t0.tv_sec ) + 1.0e-9 * (double)( t1.tv_nsec - t0.tv_nsec );
		if ( getenv( "OUT_DIR" ) != NULL )
		{
			snprintf( path, sizeof( path ), "%s/%s.f32", getenv( "OUT_DIR" ), base );
			FILE* out = fopen( path, "wb" );
			for ( int k = 0; out != NULL && k < nb_humanoidBoneCount * frames; ++k )
			{
				float q[4] = { turned[k].v.x, turned[k].v.y, turned[k].v.z, turned[k].s };
				fwrite( q, sizeof( float ), 4, out );
			}
			if ( out != NULL )
			{
				fclose( out );
			}
		}
		int steps20 = 0, steps50 = 0, stepAt = -1, stepSide = -1, over100 = 0, grewAt = -1, grewSide = -1;
		float offSum = 0.0f, offMost = 0.0f, stepMost = 0.0f, grewMost = 0.0f;
		b3Vec3 lastTurned[2], lastRecorded[2];
		for ( int j = 0; j < frames; ++j )
		{
			b3Vec3 ht[2], hr[2];
			Hands( body, turned + (size_t)j * nb_humanoidBoneCount, ht );
			Hands( body, recorded + (size_t)j * nb_humanoidBoneCount, hr );
			for ( int s = 0; s < 2; ++s )
			{
				float off = b3Distance( ht[s], hr[s] );
				offSum += off;
				offMost = b3MaxFloat( offMost, off );
				if ( j > 0 )
				{
					// How far the hand goes beyond the recording: the step of its offset from the recorded hand
					float step = b3Length( b3Sub( b3Sub( ht[s], lastTurned[s] ), b3Sub( hr[s], lastRecorded[s] ) ) );
					steps20 += step > 0.02f;
					steps50 += step > 0.05f;
					if ( step > stepMost )
					{
						stepMost = step;
						stepAt = j;
						stepSide = s;
					}
					float whole = b3Distance( ht[s], lastTurned[s] );
					float wholeRecorded = b3Distance( hr[s], lastRecorded[s] );
					over100 += whole > 0.1f && wholeRecorded <= 0.1f;
					if ( whole - wholeRecorded > grewMost )
					{
						grewMost = whole - wholeRecorded;
						grewAt = j;
						grewSide = s;
					}
				}
				lastTurned[s] = ht[s];
				lastRecorded[s] = hr[s];
			}
		}
		printf( "M %s %d off %.5f %.4f steps20 %d steps50 %d most %.4f at %d side %d new100 %d longer %.4f at %d side %d "
				"turned %d stillin %d sum %.3f mostturn %.4f seconds %.3f\n",
				base, frames, offSum / ( 2.0f * frames ), offMost, steps20, steps50, stepMost, stepAt, stepSide, over100,
				grewMost, grewAt, grewSide, r.armsTurned, r.armsStillIn, r.sumTurn, r.mostTurn, seconds );
		free( turned );
		free( recorded );
	}
	free( body );
	return 0;
}

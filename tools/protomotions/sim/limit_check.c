// limit_check.c: how far the joints of the recordings go, against the limits of the humanoid of the library:
//   nebenan_limit_check file.nbbank ...
// For every frame of the banks that tools/protomotions/export_bank.py wrote, every joint as the library takes it: the
// rotation of a bone against its rest pose, in the frame of its joint (see nbBoneDef::jointFrame). Of a ball joint the
// swing about the x and about the y axis of that frame, each as the angle Box3D's limit takes along that axis, four arc
// tangents of the tangent of a quarter, and the twist about z, from the center of its limits where it has one, see
// nbBoneDef::limitCenter; of a hinge its angle. For each: its limits, where the recordings have it (0.5, 2, 50, 98 and
// 99.5 % of the frames) and how many frames lie more than 2 and 5 degrees past each end. Then how often a joint lies
// more than 5 degrees past its limits as nbCheckPoseJoint takes it, the swing within the ellipse of the four limits,
// per bone and per bank. Swing limits that follow the hinge of the parent, the turn of the toes with the bend of the
// knee (see nbBoneDef::lowerSwingYBent), hold for the angle of that hinge in the frame, here as in the library; until
// 19 December 2026 this took the widest of them, as nbCheckJoint does, and counted a foot turned out by 30 degrees with
// the knee straight as within its limits. Only reads the banks; prints, returns 0 if all of them load.
// With NB_DUMP_ARMS set, also a line per frame with the twist of upper arm and hand and the angle of the elbow, left
// and right, as tools look at where the turn of an arm lies, see the README.
#define _CRT_SECURE_NO_WARNINGS
#include "nebenan/nebenan.h"

#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define BONES nb_humanoidBoneCount
#define BINS 7200 // a tenth of a degree from -360 to 360
#define DEGREE ( 180.0f / B3_PI )

typedef struct Spread
{
	long long count[BINS];
	long long total;
	long long below[2], above[2];
} Spread;

static Spread spreads[BONES][3];
static long long pastBone[BONES];
static long long pastLimit[BONES][10];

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
	unsigned char* bytes = length > 0 ? malloc( (size_t)length ) : NULL;
	if ( bytes != NULL && fread( bytes, 1, (size_t)length, file ) != (size_t)length )
	{
		free( bytes );
		bytes = NULL;
	}
	fclose( file );
	*size = bytes != NULL ? (size_t)length : 0;
	return bytes;
}

static void Add( Spread* s, float degrees, float lower, float upper )
{
	int bin = (int)floorf( ( degrees + 360.0f ) * 10.0f );
	bin = bin < 0 ? 0 : ( bin >= BINS ? BINS - 1 : bin );
	s->count[bin] += 1;
	s->total += 1;
	s->below[0] += degrees < lower - 2.0f;
	s->below[1] += degrees < lower - 5.0f;
	s->above[0] += degrees > upper + 2.0f;
	s->above[1] += degrees > upper + 5.0f;
}

static float Percentile( const Spread* s, double share )
{
	long long want = (long long)( share * (double)s->total );
	long long seen = 0;
	for ( int i = 0; i < BINS; ++i )
	{
		seen += s->count[i];
		if ( seen > want )
		{
			return (float)i / 10.0f - 360.0f + 0.05f;
		}
	}
	return 360.0f;
}

static void Print( const char* what, const Spread* s, float lower, float upper )
{
	double n = s->total > 0 ? (double)s->total : 1.0;
	printf( "    %-8s %7.1f %7.1f | %7.1f %7.1f %7.1f %7.1f %7.1f | below %5.1f %5.1f %% above %5.1f %5.1f %%\n", what,
			lower, upper, Percentile( s, 0.005 ), Percentile( s, 0.02 ), Percentile( s, 0.5 ), Percentile( s, 0.98 ),
			Percentile( s, 0.995 ), 100.0 * (double)s->below[0] / n, 100.0 * (double)s->below[1] / n,
			100.0 * (double)s->above[0] / n, 100.0 * (double)s->above[1] / n );
}

int main( int argc, char** argv )
{
	if ( argc < 2 )
	{
		fprintf( stderr, "nebenan_limit_check file.nbbank ...\n" );
		return 1;
	}
	nbBoneDef bones[BONES];
	nbMakeHumanoidBones( 1.8f, 74.0f, bones, BONES );
	long long frames = 0, framesPast = 0;
	int failed = 0;
	printf( "bank: frames, of them with a joint more than 5 degrees past its limits\n" );
	for ( int a = 1; a < argc; ++a )
	{
		size_t size = 0;
		unsigned char* bytes = ReadFile( argv[a], &size );
		nbMotionBank* bank = bytes != NULL ? nbCreateMotionBank( bytes, size ) : NULL;
		free( bytes );
		if ( bank == NULL )
		{
			printf( "%s: does not load\n", argv[a] );
			failed = 1;
			continue;
		}
		nbMotionBankInfo info = nbMotionBank_GetInfo( bank );
		long long past = 0;
		for ( int k = 0; k < info.frameCount; ++k )
		{
			b3Quat rotations[BONES];
			nbMotionBank_GetFrame( bank, k, rotations, BONES, NULL, NULL );
			bool any = false;
			float armAngle[BONES] = { 0 };
			for ( int i = 1; i < BONES; ++i )
			{
				const nbBoneDef* def = bones + i;
				nbJointCheck check = nbCheckPoseJoint( bones, i, rotations );
				float far = check.twist > check.swing ? check.twist : check.swing;
				nbJointLimit limit = check.twist > check.swing ? check.twistLimit : check.swingLimit;
				if ( far > 5.0f / DEGREE )
				{
					pastBone[i] += 1;
					pastLimit[i][limit] += 1;
					any = true;
				}
				b3Quat q = b3NormalizeQuat(
					b3MulQuat( b3MulQuat( b3Conjugate( def->jointFrame ), rotations[i] ), def->jointFrame ) );
				b3Quat c = def->limitCenter;
				if ( def->joint == nb_ballJoint && ( c.v.x != 0.0f || c.v.y != 0.0f || c.v.z != 0.0f ) )
				{
					q = b3NormalizeQuat( b3InvMulQuat( b3NormalizeQuat( c ), q ) );
				}
				q = q.s < 0.0f ? b3NegateQuat( q ) : q;
				float twist = b3GetTwistAngle( q ) * DEGREE;
				armAngle[i] = twist;
				Add( &spreads[i][2], twist, def->lowerAngle * DEGREE, def->upperAngle * DEGREE );
				if ( def->joint != nb_ballJoint )
				{
					continue;
				}
				float w = sqrtf( q.v.z * q.v.z + q.s * q.s );
				if ( w < 1.0e-6f )
				{
					continue;
				}
				if ( def->swingAfterTwist )
				{
					// the swing after the twist, as the joint limits it: t s = t (s t) t^-1, see nbBoneDef::swingAfterTwist
					b3Quat t = { { 0.0f, 0.0f, q.v.z / w }, q.s / w };
					q = b3MulQuat( b3MulQuat( b3Conjugate( t ), q ), t );
				}
				float inv = 1.0f / ( w * ( 1.0f + w ) );
				float tx = ( q.s * q.v.x - q.v.z * q.v.y ) * inv;
				float ty = ( q.v.z * q.v.x + q.s * q.v.y ) * inv;
				Add( &spreads[i][0], 4.0f * atanf( tx ) * DEGREE, def->lowerSwingX * DEGREE, def->upperSwingX * DEGREE );
				float lowerY = def->lowerSwingY, upperY = def->upperSwingY;
				if ( ( def->lowerSwingYBent != 0.0f || def->upperSwingYBent != 0.0f ) && def->parent > 0 &&
					 bones[def->parent].joint == nb_hingeJoint )
				{
					// the limits for the angle of the hinge of the parent in the frame, as nbCheckPoseJoint takes them
					const nbBoneDef* hinge = bones + def->parent;
					b3Quat h = b3NormalizeQuat(
						b3MulQuat( b3MulQuat( b3Conjugate( hinge->jointFrame ), rotations[def->parent] ), hinge->jointFrame ) );
					float angle = b3GetTwistAngle( h.s < 0.0f ? b3NegateQuat( h ) : h );
					float span = def->bendTo - def->bendFrom;
					float share = span != 0.0f ? b3ClampFloat( ( angle - def->bendFrom ) / span, 0.0f, 1.0f ) : 0.0f;
					lowerY += share * ( def->lowerSwingYBent - def->lowerSwingY );
					upperY += share * ( def->upperSwingYBent - def->upperSwingY );
				}
				Add( &spreads[i][1], 4.0f * atanf( ty ) * DEGREE, lowerY * DEGREE, upperY * DEGREE );
			}
			past += any;
			if ( getenv( "NB_DUMP_ARMS" ) != NULL )
			{
				// per frame the twist of upper arm and hand and the angle of the elbow, left then right
				printf( "arms %d", k );
				for ( int i = 1; i < BONES; ++i )
				{
					if ( strstr( bones[i].name, "upper arm" ) || strstr( bones[i].name, "forearm" ) || strstr( bones[i].name, "hand" ) )
					{
						printf( " %s=%.1f", bones[i].name, armAngle[i] );
					}
				}
				printf( "\n" );
			}
		}
		printf( "%s: %d frames, %.1f %%\n", argv[a], info.frameCount, 100.0 * (double)past / info.frameCount );
		frames += info.frameCount;
		framesPast += past;
		nbDestroyMotionBank( bank );
	}
	printf( "all: %lld frames, %.1f %% with a joint more than 5 degrees past its limits\n\n", frames,
			frames > 0 ? 100.0 * (double)framesPast / (double)frames : 0.0 );
	printf( "per joint, in degrees: limits | 0.5, 2, 50, 98, 99.5 %% of the frames | more than 2 and 5 degrees past\n" );
	for ( int i = 1; i < BONES; ++i )
	{
		const nbBoneDef* def = bones + i;
		printf( "%s (%s), more than 5 degrees past in %.2f %% of the frames", def->name,
				def->joint == nb_ballJoint ? "ball" : "hinge", frames > 0 ? 100.0 * (double)pastBone[i] / frames : 0.0 );
		const char* names[10] = { "none", "+x", "-x", "+y", "-y", "+angle", "-angle", "axis", "cone", "?" };
		for ( int l = 1; l < 10; ++l )
		{
			if ( pastLimit[i][l] > 0 )
			{
				printf( ", %s %.2f %%", names[l], 100.0 * (double)pastLimit[i][l] / frames );
			}
		}
		printf( "\n" );
		if ( def->joint == nb_ballJoint )
		{
			Print( "swing x", &spreads[i][0], def->lowerSwingX * DEGREE, def->upperSwingX * DEGREE );
			if ( def->lowerSwingYBent != 0.0f || def->upperSwingYBent != 0.0f )
			{
				printf( "  swing y follows the hinge of its parent: %.1f..%.1f up to %.1f, %.1f..%.1f from %.1f; "
						"the counts below take them per frame\n",
						def->lowerSwingY * DEGREE, def->upperSwingY * DEGREE, def->bendFrom * DEGREE,
						def->lowerSwingYBent * DEGREE, def->upperSwingYBent * DEGREE, def->bendTo * DEGREE );
			}
			Print( "swing y", &spreads[i][1], def->lowerSwingY * DEGREE, def->upperSwingY * DEGREE );
			Print( "twist", &spreads[i][2], def->lowerAngle * DEGREE, def->upperAngle * DEGREE );
		}
		else
		{
			Print( "angle", &spreads[i][2], def->lowerAngle * DEGREE, def->upperAngle * DEGREE );
		}
	}
	return failed;
}

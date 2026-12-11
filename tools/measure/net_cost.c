// SPDX-License-Identifier: MIT

// net_cost.c: what a decision of the tracker network costs on this computer, F103 in the roadmap. A network with
// made-up weights is computed as nbTrackForward in src/figure_track.c computes it: input by input, every output adding
// its weight in the same order, inputs that are zero skipped, a ramp between the layers. Then the same for eight
// figures at a time, every weight row read once for all eight, and for smaller networks. Every way gives the same
// bits as the first, which the program checks; build it with and without -mavx2 to see that the bits stay the same
// there too.
//
//   cc -O3 -ffp-contract=off -std=c11 -D_POSIX_C_SOURCE=199309L tools/measure/net_cost.c -o net_cost -lm && ./net_cost
//
// Prints for each size the weights, the time per figure one by one and eight at a time, and a hash of the outputs.

#include <math.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

// The inputs and joint coordinates of the humanoid of the library: 1 + 15 * 19 - 3 + 24 * 19 + 46, see nbCreateTracker
#define INPUTS 785
#define OUTPUTS 46
#define FIGURES 32
#define BATCH 8
#define REPEATS 20

typedef struct
{
	int layers;
	int sizes[16];
	float* weights[16];
	float* biases[16];
	int widest;
} Net;

static uint32_t seed = 12345u;

static float Uniform( void )
{
	seed = seed * 1664525u + 1013904223u;
	return (float)( seed >> 8 ) / 16777216.0f * 2.0f - 1.0f;
}

static void Make( Net* n, int hidden, int count )
{
	n->layers = count + 1;
	n->sizes[0] = INPUTS;
	for ( int l = 1; l <= count; ++l )
	{
		n->sizes[l] = hidden;
	}
	n->sizes[count + 1] = OUTPUTS;
	n->widest = INPUTS > hidden ? INPUTS : hidden;
	for ( int l = 0; l < n->layers; ++l )
	{
		int in = n->sizes[l], out = n->sizes[l + 1];
		n->weights[l] = malloc( sizeof( float ) * (size_t)in * (size_t)out );
		n->biases[l] = malloc( sizeof( float ) * (size_t)out );
		float scale = 1.7f / sqrtf( (float)in );
		for ( int i = 0; i < in * out; ++i )
		{
			n->weights[l][i] = Uniform() * scale;
		}
		for ( int j = 0; j < out; ++j )
		{
			n->biases[l][j] = Uniform() * 0.1f;
		}
	}
}

// One figure, as the library computes it
static void Forward( const Net* n, const float* input, float* buffer, float* output )
{
	float* x = buffer;
	float* y = buffer + n->widest;
	memcpy( x, input, sizeof( float ) * INPUTS );
	for ( int l = 0; l < n->layers; ++l )
	{
		int in = n->sizes[l], out = n->sizes[l + 1];
		int last = l == n->layers - 1;
		float* to = last ? output : y;
		memcpy( to, n->biases[l], sizeof( float ) * (size_t)out );
		for ( int i = 0; i < in; ++i )
		{
			float xi = x[i];
			if ( xi == 0.0f )
			{
				continue;
			}
			const float* row = n->weights[l] + (size_t)i * (size_t)out;
			for ( int j = 0; j < out; ++j )
			{
				to[j] += xi * row[j];
			}
		}
		if ( last == 0 )
		{
			for ( int j = 0; j < out; ++j )
			{
				to[j] = to[j] > 0.0f ? to[j] : 0.0f;
			}
			float* swap = x;
			x = y;
			y = swap;
		}
	}
}

// BATCH figures, each weight row read once for all of them; every output of every figure sums in the order of Forward
static void ForwardBatch( const Net* n, const float* inputs, float* buffer, float* outputs )
{
	size_t w = (size_t)n->widest;
	float* x = buffer;
	float* y = buffer + BATCH * w;
	for ( int k = 0; k < BATCH; ++k )
	{
		memcpy( x + k * w, inputs + k * INPUTS, sizeof( float ) * INPUTS );
	}
	for ( int l = 0; l < n->layers; ++l )
	{
		int in = n->sizes[l], out = n->sizes[l + 1];
		int last = l == n->layers - 1;
		for ( int k = 0; k < BATCH; ++k )
		{
			float* to = last ? outputs + (size_t)k * OUTPUTS : y + k * w;
			memcpy( to, n->biases[l], sizeof( float ) * (size_t)out );
		}
		for ( int i = 0; i < in; ++i )
		{
			const float* row = n->weights[l] + (size_t)i * (size_t)out;
			for ( int k = 0; k < BATCH; ++k )
			{
				float xi = x[k * w + (size_t)i];
				if ( xi == 0.0f )
				{
					continue;
				}
				float* to = last ? outputs + (size_t)k * OUTPUTS : y + k * w;
				for ( int j = 0; j < out; ++j )
				{
					to[j] += xi * row[j];
				}
			}
		}
		if ( last == 0 )
		{
			for ( int k = 0; k < BATCH; ++k )
			{
				float* to = y + k * w;
				for ( int j = 0; j < out; ++j )
				{
					to[j] = to[j] > 0.0f ? to[j] : 0.0f;
				}
			}
			float* swap = x;
			x = y;
			y = swap;
		}
	}
}

static double Now( void )
{
	struct timespec t;
	clock_gettime( CLOCK_MONOTONIC, &t );
	return (double)t.tv_sec + (double)t.tv_nsec * 1.0e-9;
}

static uint32_t Hash( const float* values, size_t count )
{
	uint32_t h = 2166136261u;
	const unsigned char* p = (const unsigned char*)values;
	for ( size_t i = 0; i < count * sizeof( float ); ++i )
	{
		h = ( h ^ p[i] ) * 16777619u;
	}
	return h;
}

int main( void )
{
	const int sizes[][2] = { { 1024, 6 }, { 1024, 4 }, { 512, 4 }, { 512, 3 }, { 256, 3 } };
	for ( int c = 0; c < 5; ++c )
	{
		Net n;
		Make( &n, sizes[c][0], sizes[c][1] );
		float* inputs = malloc( sizeof( float ) * FIGURES * INPUTS );
		for ( int i = 0; i < FIGURES * INPUTS; ++i )
		{
			inputs[i] = Uniform();
		}
		float* one = malloc( sizeof( float ) * FIGURES * OUTPUTS );
		float* batch = malloc( sizeof( float ) * FIGURES * OUTPUTS );
		float* buffer = malloc( sizeof( float ) * 2 * BATCH * (size_t)n.widest );
		long weights = 0;
		for ( int l = 0; l < n.layers; ++l )
		{
			weights += (long)n.sizes[l] * n.sizes[l + 1];
		}
		double bestOne = 1.0e9, bestBatch = 1.0e9;
		for ( int r = 0; r < REPEATS; ++r )
		{
			double a = Now();
			for ( int f = 0; f < FIGURES; ++f )
			{
				Forward( &n, inputs + f * INPUTS, buffer, one + f * OUTPUTS );
			}
			double b = Now();
			bestOne = b - a < bestOne ? b - a : bestOne;
			a = Now();
			for ( int f = 0; f < FIGURES; f += BATCH )
			{
				ForwardBatch( &n, inputs + f * INPUTS, buffer, batch + f * OUTPUTS );
			}
			b = Now();
			bestBatch = b - a < bestBatch ? b - a : bestBatch;
		}
		bool same = memcmp( one, batch, sizeof( float ) * FIGURES * OUTPUTS ) == 0;
		printf( "%4d x %d: %.2f M weights, %.3f ms a figure one by one, %.3f ms %d at a time (x%.2f), same bits %s, "
				"hash %08x\n",
				sizes[c][0], sizes[c][1], (double)weights / 1.0e6, bestOne / FIGURES * 1.0e3, bestBatch / FIGURES * 1.0e3,
				BATCH, bestOne / bestBatch, same ? "yes" : "NO", Hash( one, FIGURES * OUTPUTS ) );
	}
	return 0;
}

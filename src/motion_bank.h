// SPDX-License-Identifier: MIT

// What the steering over recordings needs of a bank of motions inside the library, see motion_bank.c and
// figure_match.c, F101 in the roadmap

#pragma once

#include "nebenan/types.h"

// The groups of the features a search weighs, see NB_BANK_FEATURES: the way ahead, where the figure faces ahead, the
// feet, how fast the feet go, how fast the root goes
#define NB_BANK_GROUPS 5

// The motion a frame belongs to, and its last frame
int nbBankMotionOf( const nbMotionBank* bank, int frame );
int nbBankLastFrame( const nbMotionBank* bank, int frame );

// The frame of the bank that a steering can go on from whose features lie nearest to the query, every group weighed and
// measured in the spread of its features over the bank; its cost goes to cost. -1 for a bank without such frames.
int nbBankSearch( const nbMotionBank* bank, const float* query, const float* weights, float* cost );

// As nbBankSearch, among the frames whose root goes within reach of a velocity, x to the left and z ahead in meters a
// second of the bank: now, and in the mean over the third of a second to the first point of its way ahead. -1 where
// no frame to go on from lies within reach. Where the frame nbBankSearch finds lies within reach, this one.
int nbBankSearchWithin( const nbMotionBank* bank, const float* query, const float* weights, float vx, float vz, float reach,
						float* cost );

// Whether the root of a frame goes within reach of a velocity, as nbBankSearchWithin asks
bool nbBankWithin( const float* features, float vx, float vz, float reach );

// The cost of one frame against the query, as nbBankSearch weighs it
float nbBankCost( const nbMotionBank* bank, int frame, const float* query, const float* weights );

// The features of the frame at or below a time in frames, counted over the whole bank
const float* nbBankFeaturesAt( const nbMotionBank* bank, float time );

// A time of the bank in frames, between two frames of one motion: the rotation of every bone against its rest pose, the
// root's identity; the root in the frame of the figure on the ground under it, which faces where the root faces, its
// place over that point and its rotation; and that frame on the ground of the recording, where it is and where it
// faces, as a heading about up.
void nbBankSample( const nbMotionBank* bank, float time, b3Quat* pose, b3Transform* root, b3Vec3* ground, float* heading );

// Whether the left and the right foot stand at a time of the bank in frames, as the frame at or below it has them
void nbBankFeet( const nbMotionBank* bank, float time, bool* feet );

// A frame a lying figure may get up from, and how far its pose and root lie from those of the figure, see
// nbBankFindLying
typedef struct nbLyingFrame
{
	int frame;
	float cost;
} nbLyingFrame;

// The frames of a bank whose pose and root, in the frame on the ground the bank gives it, see nbBankSample, are nearest
// a lying pose and its root over the ground, whichever way that faces, among the frames in the first half of each
// motion that ends with its root at least stands high, for a figure scale times as large as the bank: a figure that
// lies gets up after one of them, see nbFigure_SetGetUp. The nearest of every NB_LYING_STRETCH frames, at most capacity
// of them, the nearest first. Returns how many, 0 for a bank without such a motion.
int nbBankFindLying( const nbMotionBank* bank, const b3Quat* pose, b3Transform root, float scale, float stands,
					 nbLyingFrame* frames, int capacity );

/************************************************************************
     File:        Layout.cpp

     Comment:     The default track: the figure 8 and the 20 elements
                  that go in its slots (see Layout.H)

*************************************************************************/

#include "Layout.H"
#include "ControlPoint.H"
#include <math.h>

namespace {

struct SlotPlace {
	int before;			// the element goes in before this row of BASE
	float x, z;			// entry point (the height is SLOT_HEIGHT)
	float fx, fz;		// along the slot
	float ox, oz;		// sideways, away from the middle of the figure 8
};
const float SLOT_HEIGHT = 10;

// Every slot is a straight 100 long. Elements are given in the slot's own
// frame {along, up, outward, up vector (along, up, outward)}: they start
// at along = 12 and end at along = 88, level, at the slot's height, so the
// track around them is always the same
// (on drops the up vector points forward: the top of the track faces the
// outside of the bend over the crest, so the riders stay on top)
// the figure 8 the penguins live on, {x, y, z, up x, up y, up z}
static const float BASE[][6] = {
	{ 22.392f, 5.99f, 22.392f, 0, 1, 0 },
	{ 44.783f, 6.979f, 44.783f, 0, 1, 0 },
	{ 67.175f, 7.969f, 67.175f, 0, 1, 0 },
	{ 89.567f, 8.958f, 89.567f, 0, 1, 0 },
	{ 111.959f, 9.948f, 111.959f, 0, 1, 0 },
	{ 134.35f, 10, 134.35f, 0, 1, 0 },
	{ 153.816f, 10, 147.357f, 0, 1, 0 },
	{ 176.777f, 10, 151.924f, 0, 1, 0 },
	{ 196.777f, 10, 151.924f, 0, 1, 0 },
	{ 296.777f, 10, 151.924f, 0, 1, 0 },
	{ 316.777f, 10, 151.924f, 0, 1, 0 },
	{ 343.565f, 10, 146.595f, 0, 1, 0 },
	{ 366.274f, 10, 131.421f, 0, 1, 0 },
	{ 381.448f, 10, 108.712f, 0, 1, 0 },
	{ 386.777f, 10, 81.924f, 0, 1, 0 },
	{ 386.777f, 10, 40, 0, 1, 0 },
	{ 373.777f, 10, 0, 0, 1, 0 },
	{ 378.11f, 23, -22.517f, 0, 0.5f, 0.866f },
	{ 382.443f, 49, -22.517f, 0, -0.5f, 0.866f },
	{ 386.777f, 62, 0, 0, -1, 0 },
	{ 391.11f, 49, 22.517f, 0, -0.5f, -0.866f },
	{ 395.443f, 23, 22.517f, 0, 0.5f, -0.866f },
	{ 399.777f, 10, 0, 0, 1, 0 },
	{ 386.777f, 10, -40, 0, 1, 0 },
	{ 386.777f, 10, -81.924f, 0, 1, 0 },
	{ 381.448f, 10, -108.712f, 0, 1, 0 },
	{ 366.274f, 10, -131.421f, 0, 1, 0 },
	{ 343.565f, 10, -146.595f, 0, 1, 0 },
	{ 316.777f, 10, -151.924f, 0, 1, 0 },
	{ 296.777f, 10, -151.924f, 0, 1, 0 },
	{ 196.777f, 10, -151.924f, 0, 1, 0 },
	{ 176.777f, 10, -151.924f, 0, 1, 0 },
	{ 153.816f, 10, -147.357f, 0, 1, 0 },
	{ 134.35f, 11.176f, -134.35f, 0, 1, 0 },
	{ 111.959f, 14.902f, -111.959f, 0, 1, 0 },
	{ 89.567f, 18.627f, -89.567f, 0, 1, 0 },
	{ 67.175f, 22.353f, -67.175f, 0, 1, 0 },
	{ 44.783f, 26.078f, -44.783f, 0, 1, 0 },
	{ 22.392f, 29.804f, -22.392f, 0, 1, 0 },
	{ 0, 30, 0, 0, 1, 0 },
	{ -22.392f, 29.804f, 22.392f, 0, 1, 0 },
	{ -44.783f, 26.078f, 44.783f, 0, 1, 0 },
	{ -67.175f, 22.353f, 67.175f, 0, 1, 0 },
	{ -89.567f, 18.627f, 89.567f, 0, 1, 0 },
	{ -111.959f, 14.902f, 111.959f, 0, 1, 0 },
	{ -134.35f, 11.176f, 134.35f, 0, 1, 0 },
	{ -153.816f, 10, 147.357f, 0, 1, 0 },
	{ -176.777f, 10, 151.924f, 0, 1, 0 },
	{ -196.777f, 10, 151.924f, 0, 1, 0 },
	{ -296.777f, 10, 151.924f, 0, 1, 0 },
	{ -316.777f, 10, 151.924f, 0, 1, 0 },
	{ -343.565f, 10, 146.595f, 0, 1, 0 },
	{ -366.274f, 10, 131.421f, 0, 1, 0 },
	{ -381.448f, 10, 108.712f, 0, 1, 0 },
	{ -386.777f, 10, 81.924f, 0, 1, 0 },
	{ -386.777f, 10, 70, 0, 1, 0 },
	{ -386.777f, 10, 50, 0, 1, 0 },
	{ -386.777f, 10, -50, 0, 1, 0 },
	{ -386.777f, 10, -70, 0, 1, 0 },
	{ -386.777f, 10, -81.924f, 0, 1, 0 },
	{ -381.448f, 10, -108.712f, 0, 1, 0 },
	{ -366.274f, 10, -131.421f, 0, 1, 0 },
	{ -343.565f, 10, -146.595f, 0, 1, 0 },
	{ -316.777f, 10, -151.924f, 0, 1, 0 },
	{ -296.777f, 10, -151.924f, 0, 1, 0 },
	{ -196.777f, 10, -151.924f, 0, 1, 0 },
	{ -176.777f, 10, -151.924f, 0, 1, 0 },
	{ -153.816f, 10, -147.357f, 0, 1, 0 },
	{ -134.35f, 10, -134.35f, 0, 1, 0 },
	{ -111.959f, 9.948f, -111.959f, 0, 1, 0 },
	{ -89.567f, 8.958f, -89.567f, 0, 1, 0 },
	{ -67.175f, 7.969f, -67.175f, 0, 1, 0 },
	{ -44.783f, 6.979f, -44.783f, 0, 1, 0 },
	{ -22.392f, 5.99f, -22.392f, 0, 1, 0 },
};

// the slots: the element goes in before this row of BASE; entry point (x, z),
// the way along the slot (x, z) and sideways away from the middle (x, z)
static const SlotPlace SLOT_PLACES[NUM_SLOTS] = {
	{ 9, 196.777f, 151.924f, 1, 0, 0, 1 },
	{ 30, 296.777f, -151.924f, -1, 0, 0, -1 },
	{ 49, -196.777f, 151.924f, -1, 0, 0, 1 },
	{ 57, -386.777f, 50, 0, -1, -1, 0 },
	{ 65, -296.777f, -151.924f, 1, 0, 0, -1 },
};
const int UPPER_PASS = 39;		// the row where the bridge crosses the middle

static const float CAMEL[][6] = {
	{ 12, 0, 0, 0, 1, 0 },
	{ 32, 10, 0, 0, 1, 0 },
	{ 50, 24, 0, 0, 1, 0 },
	{ 68, 10, 0, 0, 1, 0 },
	{ 88, 0, 0, 0, 1, 0 },
};
static const float BUNNY[][6] = {
	{ 12, 0, 0, 0, 1, 0 },
	{ 24, 9, 0, 0, 1, 0 },
	{ 37, 0, 0, 0, 1, 0 },
	{ 50, 9, 0, 0, 1, 0 },
	{ 63, 0, 0, 0, 1, 0 },
	{ 76, 9, 0, 0, 1, 0 },
	{ 88, 0, 0, 0, 1, 0 },
};
static const float DIP[][6] = {
	{ 12, 0, 0, 0, 1, 0 },
	{ 28, -3, 0, 0, 1, 0 },
	{ 40, -8, 0, 0, 1, 0 },
	{ 60, -8, 0, 0, 1, 0 },
	{ 72, -3, 0, 0, 1, 0 },
	{ 88, 0, 0, 0, 1, 0 },
};
static const float LOOP[][6] = {
	{ 12, 0, 0, 0, 1, 0 },
	{ 30, 0, -8, 0, 1, 0 },
	{ 50, 0, -8, 0, 1, 0 },
	{ 61.258f, 6.5f, -5.333f, -0.866f, 0.5f, 0 },
	{ 61.258f, 19.5f, -2.667f, -0.866f, -0.5f, 0 },
	{ 50, 26, 0, 0, -1, 0 },
	{ 38.742f, 19.5f, 2.667f, 0.866f, -0.5f, 0 },
	{ 38.742f, 6.5f, 5.333f, 0.866f, 0.5f, 0 },
	{ 50, 0, 8, 0, 1, 0 },
	{ 70, 0, 8, 0, 1, 0 },
	{ 88, 0, 0, 0, 1, 0 },
};
static const float ROLL[][6] = {
	{ 12, 0, 0, 0, 1, 0 },
	{ 22, 4, 0, 0, 1, 0 },
	{ 38, 6, 0, 0, 0.5f, 0.866f },
	{ 46, 6, 0, 0, -0.5f, 0.866f },
	{ 54, 6, 0, 0, -1, 0 },
	{ 62, 6, 0, 0, -0.5f, -0.866f },
	{ 70, 6, 0, 0, 0.5f, -0.866f },
	{ 78, 4, 0, 0, 1, 0 },
	{ 88, 0, 0, 0, 1, 0 },
};
static const float CORKSCREW[][6] = {
	{ 12, 0, 0, 0, 1, 0 },
	{ 22, 0, 0, 0, 1, 0 },
	{ 28, 0, 0, 0, 1, 0 },
	{ 36, 4, -6.928f, 0, 0.5f, 0.866f },
	{ 44, 12, -6.928f, 0, -0.5f, 0.866f },
	{ 52, 16, 0, 0, -1, 0 },
	{ 60, 12, 6.928f, 0, -0.5f, -0.866f },
	{ 68, 4, 6.928f, 0, 0.5f, -0.866f },
	{ 76, 0, 0, 0, 1, 0 },
	{ 88, 0, 0, 0, 1, 0 },
};
static const float OVERBANK[][6] = {
	{ 12, 0, 0, 0, 1, 0 },
	{ 30, 4, 14, 0, 0.819f, -0.574f },
	{ 50, 10, 34, 0, -0.342f, -0.94f },
	{ 70, 4, 14, 0, 0.819f, -0.574f },
	{ 88, 0, 0, 0, 1, 0 },
};
static const float S_CURVE[][6] = {
	{ 12, 0, 0, 0, 1, 0 },
	{ 32, 2, 16, 0, 0.819f, -0.574f },
	{ 50, 3, 0, 0, 1, 0 },
	{ 68, 2, -16, 0, 0.819f, 0.574f },
	{ 88, 0, 0, 0, 1, 0 },
};
static const float HELIX_DOWN[][6] = {
	{ 12, 0, 0, 0, 1, 0 },
	{ 22, 4, 0, 0, 1, 0 },
	{ 36, 18, 0, 0, 1, 0 },
	{ 50, 24, 0, 0, 0.944f, 0.33f },
	{ 64.142f, 21, 5.858f, -0.234f, 0.944f, 0.234f },
	{ 70, 18, 20, -0.33f, 0.944f, 0 },
	{ 64.142f, 15, 34.142f, -0.234f, 0.944f, -0.234f },
	{ 50, 12, 40, 0, 0.944f, -0.33f },
	{ 35.858f, 9, 34.142f, 0.234f, 0.944f, -0.234f },
	{ 30, 6, 20, 0.33f, 0.944f, 0 },
	{ 35.858f, 3, 5.858f, 0.234f, 0.944f, 0.234f },
	{ 50, 0, 0, 0, 0.944f, 0.33f },
	{ 66, 0, 0, 0, 1, 0 },
	{ 88, 0, 0, 0, 1, 0 },
};
static const float HELIX_UP[][6] = {
	{ 12, 0, 0, 0, 1, 0 },
	{ 34, 0, 0, 0, 0.944f, 0.33f },
	{ 48.142f, 3, 5.858f, -0.234f, 0.944f, 0.234f },
	{ 54, 6, 20, -0.33f, 0.944f, 0 },
	{ 48.142f, 9, 34.142f, -0.234f, 0.944f, -0.234f },
	{ 34, 12, 40, 0, 0.944f, -0.33f },
	{ 19.858f, 15, 34.142f, 0.234f, 0.944f, -0.234f },
	{ 14, 18, 20, 0.33f, 0.944f, 0 },
	{ 19.858f, 21, 5.858f, 0.234f, 0.944f, 0.234f },
	{ 34, 24, 0, 0, 0.944f, 0.33f },
	{ 52, 18, 0, 0, 1, 0 },
	{ 68, 6, 0, 0, 1, 0 },
	{ 88, 0, 0, 0, 1, 0 },
};
static const float WAVE[][6] = {
	{ 12, 0, 0, 0, 1, 0 },
	{ 24, 2, -4, 0, 0.866f, -0.5f },
	{ 37, 2, 4, 0, 0.866f, 0.5f },
	{ 50, 2, -4, 0, 0.866f, -0.5f },
	{ 63, 2, 4, 0, 0.866f, 0.5f },
	{ 76, 2, -4, 0, 0.866f, -0.5f },
	{ 88, 0, 0, 0, 1, 0 },
};
static const float ICE_CAVE[][6] = {
	{ 12, 0, 0, 0, 1, 0 },
	{ 30, -2, 0, 0, 1, 0 },
	{ 50, -3, 0, 0, 1, 0 },
	{ 70, -2, 0, 0, 1, 0 },
	{ 88, 0, 0, 0, 1, 0 },
};
static const float SAKURA_ARCH[][6] = {
	{ 12, 0, 0, 0, 1, 0 },
	{ 30, 0, 0, 0, 1, 0 },
	{ 50, 0, 0, 0, 1, 0 },
	{ 70, 0, 0, 0, 1, 0 },
	{ 88, 0, 0, 0, 1, 0 },
};
static const float SPLASH[][6] = {
	{ 12, 0, 0, 0, 1, 0 },
	{ 30, -5, 0, 0, 1, 0 },
	{ 42, -8.7f, 0, 0, 1, 0 },
	{ 58, -8.7f, 0, 0, 1, 0 },
	{ 70, -5, 0, 0, 1, 0 },
	{ 88, 0, 0, 0, 1, 0 },
};
static const float TILT[][6] = {
	{ 12, 0, 0, 0, 1, 0 },
	{ 20, 6, 0, 0, 1, 0 },
	{ 28, 20, 0, 0, 1, 0 },
	{ 34, 34, 0, 0, 1, 0 },
	{ 39, 41, 0, 0, 1, 0 },
	{ 44, 42, 0, 0, 1, 0 },
	{ 48, 42, 0, 0, 1, 0 },
	{ 52, 42, 0, 0, 1, 0 },
	{ 52.8f, 38, 0, 1, 0, 0 },
	{ 54.8f, 28, 0, 1, 0, 0 },
	{ 56.8f, 18, 0, 1, 0, 0 },
	{ 58.8f, 8, 0, 0.999f, 0.053f, 0 },
	{ 66, -4, 0, 0.555f, 0.832f, 0 },
	{ 77, -1, 0, 0, 1, 0 },
	{ 88, 0, 0, 0, 1, 0 },
};
static const float JUMP[][6] = {
	{ 12, 0, 0, 0, 1, 0 },
	{ 28, 5, 0, 0, 1, 0 },
	{ 40, 12, 0, 0, 1, 0 },
	{ 50, 15, 0, 0, 1, 0 },
	{ 60, 12, 0, 0, 1, 0 },
	{ 72, 5, 0, 0, 1, 0 },
	{ 88, 0, 0, 0, 1, 0 },
};
static const float ICICLES[][6] = {
	{ 12, 0, 0, 0, 1, 0 },
	{ 28, -3, 0, 0, 1, 0 },
	{ 45, -5, 0, 0, 1, 0 },
	{ 60, -5, 0, 0, 1, 0 },
	{ 75, -3, 0, 0, 1, 0 },
	{ 88, 0, 0, 0, 1, 0 },
};
static const float AVALANCHE[][6] = {
	{ 12, 0, 0, 0, 1, 0 },
	{ 30, 6, 0, 0, 1, 0 },
	{ 45, 8, 0, 0, 1, 0 },
	{ 62, 0, 0, 0, 1, 0 },
	{ 75, -3, 0, 0, 1, 0 },
	{ 88, 0, 0, 0, 1, 0 },
};
static const float TOWER[][6] = {
	{ 12, 0, 0, 0, 1, 0 },
	{ 20, 10, 0, 0, 1, 0 },
	{ 28, 28, 0, 0, 1, 0 },
	{ 34, 40, 0, 0, 1, 0 },
	{ 40, 45, 0, 0, 1, 0 },
	{ 43, 44, 0, 0.707f, 0.707f, 0 },
	{ 44, 33, 0, 1, 0, 0 },
	{ 44, 21, 0, 1, 0, 0 },
	{ 44, 11, 0, 0.97f, 0.243f, 0 },
	{ 52, 1, 0, 0.394f, 0.919f, 0 },
	{ 66, 0, 0, 0, 1, 0 },
	{ 88, 0, 0, 0, 1, 0 },
};
static const float SLALOM[][6] = {
	{ 12, 0, 0, 0, 1, 0 },
	{ 22, 0, -12, 0, 0.906f, 0.423f },
	{ 33, 0, 12, 0, 0.906f, -0.423f },
	{ 44, 0, -12, 0, 0.906f, 0.423f },
	{ 55, 0, 12, 0, 0.906f, -0.423f },
	{ 66, 0, -12, 0, 0.906f, 0.423f },
	{ 77, 0, 12, 0, 0.906f, -0.423f },
	{ 88, 0, 0, 0, 1, 0 },
};

struct ElementShape {
	const float (*pts)[6];
	int count;
};
#define SHAPE(t) { t, (int)(sizeof(t) / sizeof(t[0])) }
const ElementShape SHAPES[NUM_ELEMENTS] = {
	SHAPE(CAMEL), SHAPE(BUNNY), SHAPE(DIP), SHAPE(LOOP), SHAPE(ROLL), SHAPE(CORKSCREW),
	SHAPE(OVERBANK), SHAPE(S_CURVE), SHAPE(HELIX_DOWN), SHAPE(HELIX_UP), SHAPE(WAVE),
	SHAPE(ICE_CAVE), SHAPE(SAKURA_ARCH), SHAPE(SPLASH), SHAPE(TILT), SHAPE(JUMP),
	SHAPE(ICICLES), SHAPE(AVALANCHE), SHAPE(TOWER), SHAPE(SLALOM)
};
#undef SHAPE

const float NONE = -100;
#define NO2 { NONE, NONE }
// name, lift end, drop start / end, hold, pivot, piece end,
// tunnel, pool, gap, decoration, side camera, first person, side camera place
const ElementInfo INFO[NUM_ELEMENTS] = {
	{ "camel",		NONE, NONE, NONE, NONE, NONE, NONE, NO2, NO2, NO2, NO2, NO2, NO2, { 0, 0, 0 } },
	{ "bunny hops",	NONE, NONE, NONE, NONE, NONE, NONE, NO2, NO2, NO2, NO2, NO2, NO2, { 0, 0, 0 } },
	{ "dip",		NONE, NONE, NONE, NONE, NONE, NONE, NO2, NO2, NO2, { 1, 4 }, NO2, NO2, { 0, 0, 0 } },
	{ "loop",		NONE, NONE, NONE, NONE, NONE, NONE, NO2, NO2, NO2, NO2, { 1.5f, 9 }, NO2, { 50, 14, 58 } },
	{ "roll",		NONE, NONE, NONE, NONE, NONE, NONE, NO2, NO2, NO2, NO2, NO2, NO2, { 0, 0, 0 } },
	{ "corkscrew",	NONE, NONE, NONE, NONE, NONE, NONE, NO2, NO2, NO2, NO2, { 1.5f, 8.5f }, NO2, { 52, 10, 50 } },
	{ "overbank",	NONE, NONE, NONE, NONE, NONE, NONE, NO2, NO2, NO2, NO2, NO2, NO2, { 0, 0, 0 } },
	{ "s curve",	NONE, NONE, NONE, NONE, NONE, NONE, NO2, NO2, NO2, NO2, NO2, NO2, { 0, 0, 0 } },
	{ "helix down",	NONE, NONE, NONE, NONE, NONE, NONE, NO2, NO2, NO2, NO2, NO2, NO2, { 0, 0, 0 } },
	{ "helix up",	NONE, NONE, NONE, NONE, NONE, NONE, NO2, NO2, NO2, NO2, NO2, NO2, { 0, 0, 0 } },
	{ "wave",		NONE, NONE, NONE, NONE, NONE, NONE, NO2, NO2, NO2, NO2, NO2, NO2, { 0, 0, 0 } },
	{ "ice cave",	NONE, NONE, NONE, NONE, NONE, NONE, { 0.6f, 3.4f }, NO2, NO2, NO2, NO2, { 0.6f, 3.4f }, { 0, 0, 0 } },
	{ "sakura arch",NONE, NONE, NONE, NONE, NONE, NONE, { 0.6f, 3.4f }, NO2, NO2, NO2, NO2, { 0.6f, 3.4f }, { 0, 0, 0 } },
	{ "splash",		NONE, NONE, NONE, NONE, NONE, NONE, NO2, { 1.8f, 3.2f }, NO2, NO2, NO2, NO2, { 0, 0, 0 } },
	// the piece: the engine stops TILT_STOP_AT past the pivot (the game works
	// out that place); side camera up to there, first person down the drop
	{ "tilt",		7, 7, 12, NONE, 7, 10, NO2, NO2, NO2, NO2, { 0, 7 }, { 7, 14 }, { 24, 44, 72 } },
	{ "jump",		NONE, NONE, NONE, NONE, NONE, NONE, NO2, NO2, { 2.8f, 3.2f }, NO2, { 1, 5.5f }, NO2, { 50, 10, 55 } },
	{ "icicles",	NONE, NONE, NONE, NONE, NONE, NONE, NO2, NO2, NO2, { 0, 5 }, NO2, NO2, { 0, 0, 0 } },
	{ "avalanche",	NONE, NONE, NONE, NONE, NONE, NONE, NO2, NO2, NO2, { 1, 4 }, NO2, NO2, { 0, 0, 0 } },
	{ "tower",		5.3f, 5.3f, 9.5f, 5.3f, NONE, NONE, NO2, NO2, NO2, NO2, { 1, 5.3f }, { 5.3f, 11 }, { 40, 28, 80 } },
	{ "slalom",		NONE, NONE, NONE, NONE, NONE, NONE, NO2, NO2, NO2, NO2, NO2, NO2, { 0, 0, 0 } },
};
#undef NO2

} // namespace

// (a tunnel too: it curves with the track)
const int EDITOR_ELEMENTS[NUM_SLOTS] = { EL_LOOP, EL_ICE_CAVE, EL_TILT, EL_TOWER, EL_CORKSCREW };

const ElementInfo& elementInfo(int type)
{
	return INFO[type];
}

int slotHalf(int slot)
{
	return slot < 2 ? 0 : 1;
}

Pnt3f TrackSlot::
local(float along, float up, float out) const
{
	return entry + along * forward + up * Pnt3f(0, 1, 0) + out * outward;
}

//****************************************************************************
//
// * the figure 8 with the elements in its slots
//============================================================================
void buildDefaultTrack(const int types[NUM_SLOTS], std::vector<ControlPoint>& points,
					   std::vector<TrackSlot>& slots, float dividers[2])
{
	points.clear();
	slots.clear();
	const int rows = (int)(sizeof(BASE) / sizeof(BASE[0]));
	int next = 0;
	for (int r = 0; r < rows; ++r) {
		if (next < NUM_SLOTS && SLOT_PLACES[next].before == r) {
			const SlotPlace& place = SLOT_PLACES[next];
			TrackSlot slot;
			slot.type = types[next];
			slot.first = (int)points.size();
			slot.entry = Pnt3f(place.x, SLOT_HEIGHT, place.z);
			slot.forward = Pnt3f(place.fx, 0, place.fz);
			slot.outward = Pnt3f(place.ox, 0, place.oz);
			const ElementShape& shape = SHAPES[slot.type];
			for (int k = 0; k < shape.count; ++k) {
				const float* p = shape.pts[k];
				Pnt3f up = p[3] * slot.forward + p[4] * Pnt3f(0, 1, 0) + p[5] * slot.outward;
				points.push_back(ControlPoint(slot.local(p[0], p[1], p[2]), up));
			}
			slot.count = shape.count;
			slots.push_back(slot);
			next++;
		}
		if (r == UPPER_PASS)
			dividers[1] = (float)points.size();
		points.push_back(ControlPoint(Pnt3f(BASE[r][0], BASE[r][1], BASE[r][2]),
									  Pnt3f(BASE[r][3], BASE[r][4], BASE[r][5])));
	}
	dividers[0] = 0;
}

#pragma once

#include <vector>

class CTrack;

// cherry blossom groves in open places (x, z, radius); the snow melts
// into a green, petal covered patch under them, and the ground is level
static const float SAKURA_GROVES[][3] = {
	{ -120, 235, 45 }, { 160, -235, 50 }, { -410, 40, 55 }, { 420, -40, 50 },
	{ 40, -200, 32 }, { 30, 205, 38 }, { -300, -260, 45 }, { 320, 260, 45 },
	{ -210, -185, 40 }, { 215, 185, 40 }, { -520, -160, 55 }, { 520, 170, 55 },
	{ 0, 330, 50 }, { 0, -335, 50 } };
static const int NUM_GROVES = sizeof(SAKURA_GROVES) / sizeof(SAKURA_GROVES[0]);

// Non-flat ground: a height field on a grid of TERRAIN_CELLS x TERRAIN_CELLS
// cells. Rolling hills (a few sine waves), flat where the frozen lakes and the
// cherry groves are, and pressed down under and beside the track:
//   height <= (track height - 3) + 0.5 * (distance - flat radius)
// so the ground never comes up through the track. Low track runs in a
// valley, high track stands on ice pillars of different lengths.
const int   TERRAIN_CELLS = 260;
const float TERRAIN_SIZE  = 1300.0f;		// half width of the ground
const float TERRAIN_AMP   = 16.0f;			// highest hill

class Terrain {
	public:
		Terrain() : on(true), signature(0), valid(false) {}

		// on: hills; off: flat ground (height 0 everywhere)
		bool on;

		// recompute the heights when the track (or the mode) changed since
		// the last call; true when they did (anything cached must be redone)
		bool update(const CTrack& track, bool gameMode);

		// height of the ground at (x, z), bilinear between the grid points
		float height(float x, float z) const;

		// unit normal of the ground at (x, z)
		void normal(float x, float z, float n[3]) const;

		// the hills without any flattening (used to place things)
		static float rough(float x, float z);

		// grid point (i, j) is at x = -SIZE + i * step, z = -SIZE + j * step
		float at(int i, int j) const { return heights[j * (TERRAIN_CELLS + 1) + i]; }
		static float step() { return 2 * TERRAIN_SIZE / TERRAIN_CELLS; }

		// how many grid points are held down by the track (for the panel)
		int pressedCells;

	private:
		std::vector<float> heights;
		unsigned long long signature;
		bool valid;
};

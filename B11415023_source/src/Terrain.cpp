#include "Terrain.H"
#include "Track.H"
#include "Game.H"

#include <math.h>
#include <string.h>
#include <algorithm>

static float clamp01(float t) { return (std::min)((std::max)(t, 0.0f), 1.0f); }
static float smooth(float t) { t = clamp01(t); return t * t * (3 - 2 * t); }

// the ground around the track is level this far from it; further out the
// hills are let up at half a unit per unit
static const float EDITOR_FLAT = 14.0f;		// editor: just the track
static const float GAME_FLAT   = 30.0f;		// game: also the igloos, stairs, stakes
static const float HILL_SLOPE  = 0.5f;
static const float CLEARANCE   = 3.0f;		// ground stays this far under the track

float Terrain::
rough(float x, float z)
{
	// wavelengths of 150 ~ 500, not lined up with each other
	float n = 0.50f * sinf(x * 0.021f + 1.3f) * sinf(z * 0.017f + 0.4f)
			+ 0.30f * sinf(x * 0.043f - z * 0.037f + 2.0f)
			+ 0.20f * sinf(x * 0.011f + z * 0.014f + 0.7f)
			+ 0.12f * sinf(x * 0.083f + z * 0.071f + 4.0f);
	float t = clamp01(0.5f + 0.5f * n * 1.15f);
	float h = TERRAIN_AMP * t * t;

	// level around the frozen lakes and under the cherry groves
	float pad = 1;
	for (int i = 0; i < 2; ++i) {
		float dx = (x - LAKES[i][0]) / LAKES[i][2], dz = (z - LAKES[i][1]) / LAKES[i][3];
		pad = (std::min)(pad, smooth((sqrtf(dx * dx + dz * dz) - 1.15f) / 0.5f));
	}
	for (int i = 0; i < NUM_GROVES; ++i) {
		float dx = x - SAKURA_GROVES[i][0], dz = z - SAKURA_GROVES[i][1];
		pad = (std::min)(pad, smooth((sqrtf(dx * dx + dz * dz) / (SAKURA_GROVES[i][2] * 1.3f) - 1) / 0.4f));
	}

	// no hills at the very edge, where the ground ends
	float r = sqrtf(x * x + z * z);
	float edge = 1 - smooth((r - 850) / 400);
	return h * pad * edge;
}

bool Terrain::
update(const CTrack& track, bool gameMode)
{
	// what the heights depend on: the shape of the track and the mode
	unsigned long long sig = 1469598103934665603ull;
	auto mix = [&sig](float v) {
		unsigned int bits;
		memcpy(&bits, &v, sizeof(bits));
		sig = (sig ^ bits) * 1099511628211ull;
	};
	mix(on ? 1.0f : 0.0f);
	mix(gameMode ? 1.0f : 0.0f);
	mix((float)track.splineType);
	mix((float)track.points.size());
	for (size_t i = 0; i < track.points.size(); ++i) {
		mix(track.points[i].pos.x);
		mix(track.points[i].pos.y);
		mix(track.points[i].pos.z);
	}
	for (size_t i = 0; i < track.slots.size(); ++i)
		mix((float)track.slots[i].type);
	mix(floorf(track.totalLength * 2));

	if (valid && sig == signature)
		return false;
	signature = sig;
	valid = true;

	const int N = TERRAIN_CELLS + 1;
	heights.assign(N * N, 0.0f);
	pressedCells = 0;
	if (!on)
		return true;

	for (int j = 0; j < N; ++j)
		for (int i = 0; i < N; ++i)
			heights[j * N + i] = rough(-TERRAIN_SIZE + i * step(), -TERRAIN_SIZE + j * step());

	// press the ground down under and beside the track
	if (track.totalLength <= 0)
		return true;
	float flat = gameMode ? GAME_FLAT : EDITOR_FLAT;
	for (float s = 0; s < track.totalLength; s += 5) {
		Pnt3f p = track.frameAtS(s).pos;
		float base = (std::max)(0.0f, p.y - CLEARANCE);
		if (base >= TERRAIN_AMP)
			continue;
		// farthest the track can still hold a hill down
		float reach = flat + (TERRAIN_AMP - base) / HILL_SLOPE;
		int i0 = (std::max)(0, (int)floorf((p.x - reach + TERRAIN_SIZE) / step()));
		int i1 = (std::min)(N - 1, (int)ceilf((p.x + reach + TERRAIN_SIZE) / step()));
		int j0 = (std::max)(0, (int)floorf((p.z - reach + TERRAIN_SIZE) / step()));
		int j1 = (std::min)(N - 1, (int)ceilf((p.z + reach + TERRAIN_SIZE) / step()));
		for (int j = j0; j <= j1; ++j)
			for (int i = i0; i <= i1; ++i) {
				float dx = -TERRAIN_SIZE + i * step() - p.x, dz = -TERRAIN_SIZE + j * step() - p.z;
				float d = sqrtf(dx * dx + dz * dz);
				// the grid is coarse: the track can be up to half a cell
				// off the nearest point, so stay clear of that too
				float cap = base + HILL_SLOPE * (std::max)(0.0f, d - flat);
				float& h = heights[j * N + i];
				if (cap < h)
					h = cap;
			}
	}
	for (size_t k = 0; k < heights.size(); ++k)
		if (heights[k] < 0.01f)
			++pressedCells;
	return true;
}

float Terrain::
height(float x, float z) const
{
	if (!on || heights.empty())
		return 0;
	float fx = (x + TERRAIN_SIZE) / step(), fz = (z + TERRAIN_SIZE) / step();
	if (fx < 0 || fz < 0 || fx >= TERRAIN_CELLS || fz >= TERRAIN_CELLS)
		return 0;
	int i = (int)fx, j = (int)fz;
	float tx = fx - i, tz = fz - j;
	float a = at(i, j), b = at(i + 1, j), c = at(i, j + 1), d = at(i + 1, j + 1);
	return (a * (1 - tx) + b * tx) * (1 - tz) + (c * (1 - tx) + d * tx) * tz;
}

void Terrain::
normal(float x, float z, float n[3]) const
{
	float e = step();
	float dx = height(x + e, z) - height(x - e, z);
	float dz = height(x, z + e) - height(x, z - e);
	float nx = -dx, ny = 2 * e, nz = -dz;
	float l = sqrtf(nx * nx + ny * ny + nz * nz);
	n[0] = nx / l;
	n[1] = ny / l;
	n[2] = nz / l;
}

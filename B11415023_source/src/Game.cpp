/************************************************************************
     File:        Game.cpp

     Comment:     "Save the Penguins" - the game played on the roller coaster
						(see Game.H for the rules)

*************************************************************************/

#include "Game.H"
#include "Track.H"

#include <math.h>
#include <stdio.h>
#include <algorithm>

//****************************************************************************
//
// * small helpers
//============================================================================

// wrap a difference of arc lengths into (-len/2, len/2]
static float wrapDelta(float d, float len)
{
	d = fmodf(d, len);
	if (d > len / 2) d -= len;
	if (d <= -len / 2) d += len;
	return d;
}

// did moving from "from" to "to" (either direction) cross "target"?
static bool passed(float from, float to, float target, float len)
{
	float d = wrapDelta(to - from, len);
	float dt = wrapDelta(target - from, len);
	if (d > 0) return dt > 0 && dt <= d;
	if (d < 0) return dt < 0 && dt >= d;
	return false;
}

// is a car at this sideways offset driving over something on this lane?
static bool sameLane(float carOffset, int lane)
{
	return fabsf(carOffset - lane * LANE_HALF_WIDTH) < 3.0f;
}

// is a car at this sideways offset driving into something at that offset?
static bool sameOffset(float carOffset, float offset)
{
	return fabsf(carOffset - offset) < 3.0f;
}

static float distance3(const Pnt3f& a, const Pnt3f& b)
{
	float dx = a.x - b.x, dy = a.y - b.y, dz = a.z - b.z;
	return sqrtf(dx * dx + dy * dy + dz * dz);
}

static float track_wrap(float s, float len)
{
	s = fmodf(s, len);
	return s < 0 ? s + len : s;
}

// a point beside the track in world space
static Pnt3f trackPoint(const CTrack& track, float s, float sideways, float height)
{
	TrackFrame f = track.frameAtS(s);
	return f.pos + sideways * f.right + height * f.up;
}

static float groundDistance(const Pnt3f& a, const Pnt3f& b)
{
	float dx = a.x - b.x, dz = a.z - b.z;
	return sqrtf(dx * dx + dz * dz);
}

// walk on the ground towards target; true when it got there
static bool walkTo(Pnt3f& pos, Pnt3f& facing, const Pnt3f& target, float step)
{
	float d = groundDistance(pos, target);
	if (d <= step) {
		pos = Pnt3f(target.x, 0, target.z);
		return true;
	}
	facing = Pnt3f((target.x - pos.x) / d, 0, (target.z - pos.z) / d);
	pos = pos + step * facing;
	return false;
}

//****************************************************************************
//
// * Constructor - the real setup happens in reset, which needs the track
//============================================================================
CGame::
CGame() : seed(1), lastTrack(0)
//============================================================================
{
	targetLane = -1;
	lanePos = -1;
	distance = 0;
	headS = 0;
	trainSpeed = 0;
	cameraSeat = 0;
	gameTime = 0;
	over = false;
	hitPenguins = 0;
	snowmenHit = 0;
	messageTime = 0;
	points = fishEaten = missionsDone = comboCount = fishStreak = 0;
	lastGood = 0;
	scoreTime = -10;
	zoneSpeed = 1;
	holdUntil = -10;
	tiltDownAt = 1e9f;
	tiltUpAt = -10;
	splashTime = -10;
	swaps.clear();
	for (int k = 0; k < NUM_SLOTS; ++k)
		fogStart[k] = -10;
	crates.clear();
	popups.clear();
	sounds.clear();
	event = GameEvent::NONE;
	eventEnd = 0;
	nextEvent = EVENT_FIRST;
	bestScore = 0;
	newRecord = false;
	keepPenguinsTied = true;
	mission.type = Mission::KNOCK;
	mission.house = 0;
	mission.target = 1;
	mission.progress = 0;
	recordLane();
}

float CGame::
random()
{
	seed = seed * 1103515245u + 12345u;
	return ((seed >> 16) & 0x7fff) / 32768.0f;
}

//****************************************************************************
//
// * level places on the track, away from where the track passes near
//   itself (the bridge crossing and the loop)
//============================================================================
void CGame::
findSpots(const CTrack& track)
//============================================================================
{
	float len = track.totalLength;
	vector<Pnt3f> samples;
	for (float s = 0; s < len; s += 4)
		samples.push_back(track.frameAtS(s).pos);

	spots.clear();
	for (float s = 0; s < len; s += 10) {
		// the elements are just for fun: nothing is put there (they change)
		if (track.slotAt(track.sToU(s), 1.5f) >= 0)
			continue;
		TrackFrame f = track.frameAtS(s);
		if (fabsf(f.forward.y) > 0.12f || f.up.y < 0.95f)
			continue;
		bool clear = true;
		for (size_t k = 0; k < samples.size() && clear; ++k) {
			if (fabsf(wrapDelta(k * 4.0f - s, len)) < 60)
				continue;
			float dx = samples[k].x - f.pos.x, dz = samples[k].z - f.pos.z;
			clear = dx * dx + dz * dz > 40 * 40;
		}
		if (clear)
			spots.push_back(s);
	}
}

//****************************************************************************
//
// * nothing else near this place, and not right in front of / under the train
//============================================================================
bool CGame::
spotFree(float s, float len, bool nearTrainOk) const
//============================================================================
{
	for (size_t i = 0; i < penguins.size(); ++i) {
		const Penguin& p = penguins[i];
		if ((p.state == Penguin::TIED || p.state == Penguin::KNOCKED || p.state == Penguin::WALKING) &&
			fabsf(wrapDelta(p.s - s, len)) < SPOT_GAP)
			return false;
		// nor anywhere on a walking penguin's way home (so a gas can never
		// blocks the free lane next to it)
		if (p.state == Penguin::WALKING) {
			float ahead = wrapDelta(s - p.s, len);
			float home = wrapDelta(houses[p.home].s - p.s, len);
			if (ahead > -25 && ahead < home + 5)
				return false;
		}
	}
	for (size_t i = 0; i < gasCans.size(); ++i)
		if (fabsf(wrapDelta(gasCans[i].s - s, len)) < SPOT_GAP)
			return false;
	for (size_t i = 0; i < snowmen.size(); ++i) {
		const Snowman& sm = snowmen[i];
		if (sm.onTrack && fabsf(wrapDelta(sm.trackS - s, len)) < SPOT_GAP)
			return false;
		bool going = sm.state == Snowman::ON_TRACK || sm.state == Snowman::TO_TRACK ||
					 sm.state == Snowman::TYING || sm.type == Snowman::THROWER;
		if (going && fabsf(wrapDelta(sm.s - s, len)) < SPOT_GAP)
			return false;
	}
	for (size_t i = 0; i < stairways.size(); ++i)
		if (fabsf(wrapDelta(stairways[i].s - s, len)) < 15)
			return false;
	for (size_t c = 0; c < crates.size(); ++c)
		if (crates[c].active && fabsf(wrapDelta(crates[c].s - s, len)) < SPOT_GAP)
			return false;
	for (size_t r = 0; r < fishRuns.size(); ++r) {
		if (!fishRuns[r].active)
			continue;
		const vector<Fish>& fish = fishRuns[r].fish;
		for (size_t k = 0; k < fish.size(); ++k)
			if (!fish[k].eaten && fabsf(wrapDelta(fish[k].s - s, len)) < 15)
				return false;
	}
	for (size_t h = 0; h < houses.size(); ++h)
		if (fabsf(wrapDelta(houses[h].s - s, len)) < 30 ||
			fabsf(wrapDelta(houses[h].stationS - s, len)) < SPOT_GAP)
			return false;

	if (nearTrainOk)
		return true;
	float ahead = wrapDelta(s - headS, len);
	float trainLength = numCars() * CAR_SPACING + 10;
	return ahead > 80 || ahead < -trainLength;
}

// a random free spot, or -1
float CGame::
pickSpot(float len)
{
	if (spots.empty())
		return -1;
	for (int tries = 0; tries < 50; ++tries) {
		float s = spots[(size_t)(random() * spots.size()) % spots.size()];
		if (spotFree(s, len))
			return s;
	}
	return -1;
}

// penguins tied on the track, or on their way to be
int CGame::
countTied() const
{
	int n = 0;
	for (size_t i = 0; i < penguins.size(); ++i)
		if (penguins[i].state == Penguin::TIED || penguins[i].state == Penguin::KNOCKED ||
			penguins[i].state == Penguin::CARRIED)
			n++;
	return n;
}

//****************************************************************************
//
// * there are always a few penguins tied on the track to rescue: if there
//   are too few, one appears (from home, or a new one if all are out)
//============================================================================
void CGame::
keepTied(const CTrack& track)
//============================================================================
{
	int onTrack = 0;
	int count[NUM_HOUSES] = { 0, 0 };
	for (size_t i = 0; i < penguins.size(); ++i) {
		onTrack += penguins[i].state == Penguin::TIED || penguins[i].state == Penguin::KNOCKED;
		count[penguins[i].home]++;
	}
	// a "deliver" mission needs one of its color to rescue
	int wanted = -1;
	if (mission.type == Mission::DELIVER) {
		bool there = false;
		for (size_t i = 0; i < penguins.size() && !there; ++i)
			there = penguins[i].home == mission.house &&
					(penguins[i].state == Penguin::TIED || penguins[i].state == Penguin::KNOCKED ||
					 penguins[i].state == Penguin::RIDING || penguins[i].state == Penguin::WALKING);
		if (!there)
			wanted = mission.house;
	}
	if ((onTrack >= MIN_TIED && wanted < 0) || onTrack >= MAX_TIED || !keepPenguinsTied)
		return;

	float s = pickSpot(track.totalLength);
	if (s < 0)
		return;

	int who = -1;
	for (size_t i = 0; i < penguins.size() && who < 0; ++i)
		if (penguins[i].state == Penguin::HOME && (wanted < 0 || penguins[i].home == wanted))
			who = (int)i;
	if (who < 0) {
		if ((int)penguins.size() >= MAX_PENGUINS)
			return;
		Penguin p = {};
		p.walkSpeed = WALK_SPEED;
		p.home = wanted >= 0 ? wanted : (count[0] <= count[1] ? 0 : 1);
		p.pos = houses[p.home].door;
		penguins.push_back(p);
		who = (int)penguins.size() - 1;
	}
	Penguin& p = penguins[who];
	p.state = Penguin::TIED;
	p.s = s;
	p.lane = random() < 0.5f ? -1 : 1;
	p.landTime = 0;
	p.hasFish = false;
}

//****************************************************************************
//
// * the side of the track (+1 right, -1 left) with more room at s
//============================================================================
int CGame::
roomySide(const CTrack& track, float s)
//============================================================================
{
	float len = track.totalLength;
	TrackFrame f = track.frameAtS(s);
	float room[2] = { 1e9f, 1e9f };
	for (int side = 0; side < 2; ++side) {
		Pnt3f p = f.pos + ((side ? 1.0f : -1.0f) * 25.0f) * f.right;
		for (float q = 0; q < len; q += 4) {
			if (fabsf(wrapDelta(q - s, len)) < 40)
				continue;
			Pnt3f t = track.frameAtS(q).pos;
			float dx = t.x - p.x, dz = t.z - p.z;
			room[side] = (std::min)(room[side], dx * dx + dz * dz);
		}
	}
	return room[1] >= room[0] ? 1 : -1;
}

//****************************************************************************
//
// * start a new game
//============================================================================
void CGame::
reset(const CTrack& track, unsigned newSeed)
//============================================================================
{
	seed = newSeed;
	float len = track.totalLength;

	penguins.clear();
	gasCans.clear();
	snowmen.clear();
	seats.clear();
	debris.clear();
	houses.clear();

	targetLane = -1;
	lanePos = -1;
	distance = 0;
	headS = 0;
	trainSpeed = 0;
	gameTime = 0;
	laneHistory.clear();
	recordLane();
	cameraSeat = 0;
	over = false;
	hitPenguins = 0;
	snowmenHit = 0;
	message.clear();
	messageTime = 0;
	points = fishEaten = missionsDone = comboCount = fishStreak = 0;
	lastGood = 0;
	scoreTime = -10;
	zoneSpeed = 1;
	holdUntil = -10;
	tiltDownAt = 1e9f;
	tiltUpAt = -10;
	splashTime = -10;
	swaps.clear();
	for (int k = 0; k < NUM_SLOTS; ++k)
		fogStart[k] = -10;
	crates.clear();
	popups.clear();
	sounds.clear();
	event = GameEvent::NONE;
	eventEnd = 0;
	nextEvent = EVENT_FIRST;
	newRecord = false;
	keepPenguinsTied = true;
	fishRuns.clear();

	findSpots(track);
	if (spots.empty())
		return;

	trackLine.clear();
	stairways.clear();
	for (float q = 0; q < len; q += 4)
		trackLine.push_back(track.frameAtS(q).pos);

	// two houses, on level ground roughly half a track apart; each fishes
	// at the frozen lake closest to it
	for (int h = 0; h < NUM_HOUSES; ++h) {
		// the door: on the ground, just past the outer edge of the platform
		auto doorAt = [&](float s, int side) {
			TrackFrame f = track.frameAtS(s);
			float rx = f.right.x, rz = f.right.z, rl = sqrtf(rx * rx + rz * rz);
			return Pnt3f(f.pos.x + side * 26 * rx / rl, 0, f.pos.z + side * 26 * rz / rl);
		};
		auto nearestLake = [&](const Pnt3f& door) {
			int lake = 0;
			for (int k = 1; k < 2; ++k)
				if (groundDistance(door, Pnt3f(LAKES[k][0], 0, LAKES[k][1])) <
					groundDistance(door, Pnt3f(LAKES[lake][0], 0, LAKES[lake][1])))
					lake = k;
			return Pnt3f(LAKES[lake][0], 0, LAKES[lake][1]);
		};
		// the spot closest to where it should be, where the door is well away
		// from any other part of the track, the walk to the lake doesn't go
		// under the track, and the walk home from the station stays off the
		// elements. Which side of the track the house is on (0: unusable)
		auto usable = [&](float s) {
			for (float q = 0; q <= STATION_DISTANCE; q += 10)
				if (track.slotAt(track.sToU(s - q), 1.0f) >= 0)
					return 0;
			int roomy = roomySide(track, s);
			for (int side = roomy; side == roomy || side == -roomy; side = side == roomy ? -roomy : 2) {
				Pnt3f door = doorAt(s, side);
				bool clear = groundClear(door, nearestLake(door));
				for (size_t k = 0; k < trackLine.size() && clear; ++k)
					clear = trackLine[k].y >= SNOWMAN_CLEARANCE || groundDistance(door, trackLine[k]) >= 16;
				if (clear)
					return side;
			}
			return 0;
		};
		float target = (0.25f + 0.5f * h) * len;
		float best = -1;
		for (size_t i = 0; i < spots.size(); ++i)
			if ((best < 0 || fabsf(wrapDelta(spots[i] - target, len)) < fabsf(wrapDelta(best - target, len))) &&
				usable(spots[i]))
				best = spots[i];
		int side = best < 0 ? 0 : usable(best);
		if (best < 0) {
			best = spots[0];
			side = roomySide(track, best);
		}

		House house;
		house.s = best;
		house.stationS = track.wrapS(best - STATION_DISTANCE);
		house.side = side;
		house.delivered = 0;
		house.nextOut = 2 + random() * 4;
		house.door = doorAt(best, house.side);
		house.pond = nearestLake(house.door);
		houses.push_back(house);
	}

	// everybody starts at home
	for (int h = 0; h < NUM_HOUSES; ++h)
		for (int i = 0; i < PENGUINS_PER_HOUSE; ++i) {
			Penguin p = {};
			p.walkSpeed = WALK_SPEED;
			p.state = Penguin::HOME;
			p.home = h;
			p.lane = 1;
			p.pos = houses[h].door;
			penguins.push_back(p);
		}

	// stairways spread around the track (on level places, both loops of
	// the figure 8 get some), stairs going down sideways on both sides
	for (int i = 0; i < NUM_STAIRWAYS; ++i) {
		float target = (0.08f + (float)i / NUM_STAIRWAYS) * len;
		float best = -1;
		for (size_t k = 0; k < spots.size(); ++k) {
			if (!spotFree(spots[k], len))
				continue;
			if (best < 0 || fabsf(wrapDelta(spots[k] - target, len)) < fabsf(wrapDelta(best - target, len)))
				best = spots[k];
		}
		if (best < 0)
			continue;
		Stairway st;
		st.s = best;
		TrackFrame f = track.frameAtS(best);
		float rx = f.right.x, rz = f.right.z, rl = sqrtf(rx * rx + rz * rz);
		rx /= rl;
		rz /= rl;
		float run = (std::max)(10.0f, f.pos.y * 1.5f);
		for (int side = 0; side < 2; ++side) {
			float sign = side ? 1.0f : -1.0f;
			st.top[side] = Pnt3f(f.pos.x + sign * TRACK_HALF_WIDTH * rx, f.pos.y + 0.4f,
								 f.pos.z + sign * TRACK_HALF_WIDTH * rz);
			st.bottom[side] = Pnt3f(st.top[side].x + sign * run * rx, 0, st.top[side].z + sign * run * rz);
		}
		stairways.push_back(st);
	}

	// the snowmen: two throwers beside the track
	for (int i = 0; i < NUM_THROWERS; ++i) {
		float target = (0.06f + (float)i / NUM_THROWERS) * len;
		float best = -1;
		for (size_t k = 0; k < spots.size(); ++k) {
			if (!spotFree(spots[k], len))
				continue;
			if (best < 0 || fabsf(wrapDelta(spots[k] - target, len)) < fabsf(wrapDelta(best - target, len)))
				best = spots[k];
		}
		if (best < 0)
			continue;
		Snowman sm = {};
		sm.type = Snowman::THROWER;
		sm.state = Snowman::IDLE;
		sm.s = best;
		sm.side = roomySide(track, best);
		TrackFrame f = track.frameAtS(best);
		float rx = f.right.x, rz = f.right.z, rl = sqrtf(rx * rx + rz * rz);
		sm.pos = Pnt3f(f.pos.x + sm.side * SNOWMAN_DISTANCE * rx / rl, 0,
					   f.pos.z + sm.side * SNOWMAN_DISTANCE * rz / rl);
		sm.home = sm.pos;
		sm.facing = Pnt3f(-sm.side * rx / rl, 0, -sm.side * rz / rl);
		sm.along = Pnt3f(rz / rl, 0, -rx / rl);
		sm.phase = random() * 6.28f;
		sm.nextThrow = 3 + random() * 4;
		sm.lastThrow = -100;
		sm.carrying = sm.target = -1;
		snowmen.push_back(sm);
	}

	// the kidnappers live in the middle of the map, in the notches
	// between the two loops of the figure 8
	for (int i = 0; i < NUM_KIDNAPPERS; ++i) {
		Snowman kid = {};
		kid.type = Snowman::KIDNAPPER;
		kid.state = Snowman::IDLE;
		kid.home = kid.pos = Pnt3f(0, 0, i % 2 ? -95.0f : 95.0f);
		kid.facing = Pnt3f(0, 0, i % 2 ? 1.0f : -1.0f);
		kid.timer = KIDNAP_WAIT + 4 * i;
		kid.phase = random() * 6.28f;
		kid.lastThrow = -100;
		kid.carrying = kid.target = -1;
		snowmen.push_back(kid);
	}

	// the blockers stand on the track
	for (int i = 0; i < NUM_BLOCKERS; ++i) {
		Snowman block = {};
		block.type = Snowman::BLOCKER;
		block.state = Snowman::ON_TRACK;
		block.s = pickSpot(len);
		if (block.s < 0)
			continue;
		block.lane = random() < 0.5f ? -1 : 1;
		block.timer = BLOCKER_MOVE_TIME + 7 * i;
		block.phase = random() * 6.28f;
		block.lastThrow = -100;
		block.carrying = block.target = -1;
		block.onTrack = true;
		block.trackS = block.s;
		block.trackOffset = block.lane * LANE_HALF_WIDTH;
		block.pos = trackPoint(track, block.s, block.trackOffset, 0.8f);
		block.facing = Pnt3f(0, 0, 1);
		snowmen.push_back(block);
	}

	// rows of fish
	for (int i = 0; i < FISH_RUNS; ++i) {
		FishRun run;
		run.frenzy = false;
		if (placeFishRun(run, track))
			fishRuns.push_back(run);
	}
	lastTrack = &track;
	newMission(&track);

	// crates with empty cars
	for (int i = 0; i < NUM_CRATES; ++i) {
		Crate c = { 0, 1, false, 0 };
		placeCrate(c, len);
		crates.push_back(c);
	}

	// a few penguins are already tied up when the game starts
	for (int i = 0; i < INITIAL_TIED; ++i) {
		Penguin& p = penguins[(i % NUM_HOUSES) * PENGUINS_PER_HOUSE + i / NUM_HOUSES];
		float s = pickSpot(len);
		if (s < 0)
			break;
		p.state = Penguin::TIED;
		p.s = s;
		p.lane = random() < 0.5f ? -1 : 1;
		p.landTime = 0;
	}
}

//****************************************************************************
//
// * the engine picked up a penguin: front-most empty seat, or a new car
//============================================================================
void CGame::
board(int penguin)
//============================================================================
{
	std::vector<int>::iterator empty = std::find(seats.begin(), seats.end(), -1);
	if (empty != seats.end())
		*empty = penguin;
	else
		seats.push_back(penguin);
	penguins[penguin].state = Penguin::RIDING;
	good(0, Pnt3f(0, 0, 0));
	sounds.push_back(SOUND_PICKUP);
	showMessage(penguins[penguin].home == 0 ? "+1 藍圍巾企鵝" : "+1 粉圍巾企鵝");
}

//****************************************************************************
//
// * a thrower throws a gas can onto a free place on the track near it
//============================================================================
void CGame::
throwGasCan(int snowman, float len)
//============================================================================
{
	Snowman& sm = snowmen[snowman];
	vector<float> near;
	for (size_t k = 0; k < spots.size(); ++k)
		if (fabsf(wrapDelta(spots[k] - sm.s, len)) <= THROW_RANGE && spotFree(spots[k], len))
			near.push_back(spots[k]);
	if (near.empty())
		return;

	GasCan can = { near[(size_t)(random() * near.size()) % near.size()],
				   random() < 0.5f ? -1 : 1, false, gameTime + THROW_TIME, snowman };
	gasCans.push_back(can);
	sm.lastThrow = gameTime;
}

//****************************************************************************
//
// * the train is coming: throw a can onto its lane, in front of it, where
//   it will get to a moment after the can lands. The other lane there is
//   free, so it can always be dodged. False if the train isn't in reach
//============================================================================
bool CGame::
ambush(int snowman, float len, float reachScale)
//============================================================================
{
	Snowman& sm = snowmen[snowman];
	if (trainSpeed < 1)
		return false;
	float aim = track_wrap(headS + trainSpeed * THROW_TIME + AMBUSH_LEAD + random() * 40, len);
	if (fabsf(wrapDelta(aim - sm.s, len)) > AMBUSH_REACH * reachScale)
		return false;

	float best = -1;
	for (size_t k = 0; k < spots.size(); ++k) {
		float d = fabsf(wrapDelta(spots[k] - aim, len));
		if (d < 30 && spotFree(spots[k], len, true) &&
			(best < 0 || d < fabsf(wrapDelta(best - aim, len))))
			best = spots[k];
	}
	if (best < 0)
		return false;

	GasCan can = { best, targetLane, false, gameTime + THROW_TIME, snowman };
	gasCans.push_back(can);
	sm.lastThrow = gameTime;
	return true;
}

//****************************************************************************
//
// * a penguin flies off; it limps home and is back there after a while
//============================================================================
void CGame::
flyPenguin(int penguin, const Pnt3f& where)
//============================================================================
{
	Penguin& p = penguins[penguin];
	p.state = Penguin::RECOVERING;
	p.timer = RECOVER_TIME;
	p.hasFish = false;
	p.golden = false;
	Debris flying = { Debris::PENGUIN, p.home, where + Pnt3f(0, 1.5f, 0),
		Pnt3f((random() - 0.5f) * 16, 28 + random() * 8, (random() - 0.5f) * 16), 540, 0 };
	debris.push_back(flying);
}

//****************************************************************************
//
// * the engine knocked a snowman off the track. A penguin it was
//   carrying drops onto the train (or onto the track if there's no room)
//============================================================================
void CGame::
knockSnowman(Snowman& sm, const Pnt3f& where)
//============================================================================
{
	Debris flying = { Debris::SNOWMAN, 0, where,
		Pnt3f((random() - 0.5f) * 20, 35, (random() - 0.5f) * 20), 300, 0 };
	debris.push_back(flying);

	if (sm.carrying >= 0) {
		Penguin& p = penguins[sm.carrying];
		int empty = (int)std::count(seats.begin(), seats.end(), -1);
		if (empty > 0 || (int)seats.size() < MAX_SEATS)
			board(sm.carrying);
		else {
			p.state = Penguin::TIED;
			p.s = sm.s;
			p.lane = sm.lane;
			p.landTime = 0;
		}
		sm.carrying = -1;
	}
	sm.state = Snowman::KNOCKED;
	sm.timer = SNOWMAN_KNOCKED_TIME;
	sm.target = -1;
	sm.path.clear();
	sm.onTrack = false;
	snowmenHit++;
	good(SNOWMAN_POINTS, where + Pnt3f(0, 6, 0));
	sounds.push_back(SOUND_SNOWMAN);
	missionStep(Mission::KNOCK);
	showMessage("撞飛椰子蟹!");
}

//****************************************************************************
//
// * a car hit a gas can. The engine: the first seat's penguin flies off.
//   A seat car flies off with its penguin and the cars behind close up
//============================================================================
void CGame::
blowUpCar(const CTrack& track, int car, float s)
//============================================================================
{
	Pnt3f where = trackPoint(track, s, carLaneOffset(car), 2);
	Debris fire = { Debris::FIRE, 0, where, Pnt3f(0, 0, 0), 0, 0 };
	debris.push_back(fire);
	sounds.push_back(SOUND_BOOM);
	bad();
	if (mission.type == Mission::NO_BOOM)
		mission.progress = 0;

	if (car == 0) {
		if (!seats.empty() && seats[0] >= 0) {
			flyPenguin(seats[0], trackPoint(track, s - CAR_SPACING, carLaneOffset(1), 2));
			seats[0] = -1;
			showMessage("Boom! 第一節的企鵝飛走了");
		} else
			showMessage("Boom!");
		return;
	}

	int seat = car - 1;
	Debris chunk = { Debris::SEAT, 0, where,
		Pnt3f((random() - 0.5f) * 20, 22 + random() * 8, (random() - 0.5f) * 20), 400, 0 };
	debris.push_back(chunk);
	if (seats[seat] >= 0)
		flyPenguin(seats[seat], where);
	seats.erase(seats.begin() + seat);

	// the camera stays on the same car, or moves to the one in front
	if (cameraSeat >= car)
		cameraSeat--;
	showMessage("Boom!");
}

//****************************************************************************
//
// * penguins going fishing, walking home, getting up, limping home
//============================================================================
void CGame::
updatePenguins(const CTrack& track, float dt)
//============================================================================
{
	float len = track.totalLength;

	for (size_t i = 0; i < penguins.size(); ++i) {
		Penguin& p = penguins[i];
		House& house = houses[p.home];
		Pnt3f facing;
		switch (p.state) {
			case Penguin::TO_POND:
				if (walkTo(p.pos, facing, p.target, GROUND_WALK_SPEED * dt)) {
					p.state = Penguin::FISHING;
					p.timer = FISH_TIME;
				}
				break;
			case Penguin::FISHING:
				if ((p.timer -= dt) <= 0) {
					p.state = Penguin::FROM_POND;
					p.hasFish = true;
					p.target = house.door;
				}
				break;
			case Penguin::FROM_POND:
				if (walkTo(p.pos, facing, p.target, GROUND_WALK_SPEED * dt)) {
					p.state = Penguin::HOME;
					p.hasFish = false;
				}
				break;
			case Penguin::KNOCKED:
				if ((p.timer -= dt) <= 0)
					p.state = Penguin::TIED;
				break;
			case Penguin::RECOVERING:
				if ((p.timer -= dt) <= 0) {
					p.state = Penguin::HOME;
					p.pos = house.door;
				}
				break;
			case Penguin::WALKING: {
				// along its lane, home to the igloo
				float remaining = wrapDelta(house.s - p.s, len);
				float walk = p.walkSpeed * dt;
				if (remaining <= walk) {
					p.state = Penguin::HOME;
					p.pos = house.door;
					house.delivered++;
					good(HOME_POINTS * (p.golden ? GOLDEN_FACTOR : 1), trackPoint(track, p.s, p.lane * LANE_HALF_WIDTH, 5));
					sounds.push_back(SOUND_HOME);
					missionStep(Mission::DELIVER, p.home);
					if (p.golden) showMessage("黃金企鵝 x5!");
					p.golden = false;
				} else
					p.s = track.wrapS(p.s + walk);
				break;
			}
			default:
				break;
		}
	}

	// every now and then a penguin goes fishing (a few at a time)
	for (int h = 0; h < (int)houses.size(); ++h) {
		House& house = houses[h];
		if (gameTime < house.nextOut)
			continue;
		house.nextOut = gameTime + GO_OUT_INTERVAL + random() * 4;
		int out = 0, waiting = -1;
		for (size_t i = 0; i < penguins.size(); ++i) {
			const Penguin& p = penguins[i];
			if (p.home != h)
				continue;
			if (p.state == Penguin::TO_POND || p.state == Penguin::FISHING || p.state == Penguin::FROM_POND)
				out++;
			else if (p.state == Penguin::HOME && waiting < 0)
				waiting = (int)i;
		}
		if (out < MAX_OUT_PER_HOUSE && waiting >= 0) {
			Penguin& p = penguins[waiting];
			float a = random() * 2 * 3.14159f;
			p.state = Penguin::TO_POND;
			p.pos = house.door;
			p.target = house.pond + Pnt3f((FISHING_HOLE_RADIUS + 1.5f) * cosf(a), 0,
										   (FISHING_HOLE_RADIUS + 1.5f) * sinf(a));
		}
	}
}

//****************************************************************************
//
// * can a snowman walk straight from a to b on the ground? Not where the
//   track is too low to walk under
//============================================================================
bool CGame::
groundClear(const Pnt3f& a, const Pnt3f& b) const
//============================================================================
{
	float d = groundDistance(a, b);
	int steps = (std::max)(1, (int)(d / 2));
	const float reach = TRACK_HALF_WIDTH + 2;
	for (int i = 0; i <= steps; ++i) {
		float t = (float)i / steps;
		float x = a.x + t * (b.x - a.x), z = a.z + t * (b.z - a.z);
		for (size_t k = 0; k < trackLine.size(); ++k) {
			const Pnt3f& q = trackLine[k];
			if (q.y >= SNOWMAN_CLEARANCE)
				continue;
			float dx = q.x - x, dz = q.z - z;
			if (dx * dx + dz * dz < reach * reach)
				return false;
		}
	}
	return true;
}

// the stairway closest to s along the track
int CGame::
closestStairway(float s, float len) const
{
	int best = -1;
	for (size_t i = 0; i < stairways.size(); ++i)
		if (best < 0 || fabsf(wrapDelta(stairways[i].s - s, len)) <
						fabsf(wrapDelta(stairways[best].s - s, len)))
			best = (int)i;
	return best;
}

//****************************************************************************
//
// * plan a walk on the ground; if the track is in the way, go up one
//   side of a stairway, across the track, and down the other side
//============================================================================
void CGame::
planGround(Snowman& sm, const Pnt3f& from, const Pnt3f& to)
//============================================================================
{
	Pnt3f goal(to.x, 0, to.z);
	if (groundClear(from, goal)) {
		SnowmanLeg leg = { SnowmanLeg::POINT, goal, 0, 0, false };
		sm.path.push_back(leg);
		return;
	}

	int bestStair = -1, bestSide = 0;
	float bestCost = 1e9f;
	for (size_t i = 0; i < stairways.size(); ++i)
		for (int side = 0; side < 2; ++side) {
			const Stairway& st = stairways[i];
			if (!groundClear(from, st.bottom[side]) || !groundClear(st.bottom[1 - side], goal))
				continue;
			float cost = groundDistance(from, st.bottom[side]) + groundDistance(st.bottom[1 - side], goal);
			if (cost < bestCost) {
				bestCost = cost;
				bestStair = (int)i;
				bestSide = side;
			}
		}
	// over the track twice (from one loop of the figure 8 into the other)
	int secondStair = -1, secondSide = 0;
	if (bestStair < 0)
		for (size_t i = 0; i < stairways.size(); ++i)
			for (size_t j = 0; j < stairways.size(); ++j)
				for (int si = 0; si < 2 && i != j; ++si)
					for (int sj = 0; sj < 2; ++sj) {
						const Stairway& a = stairways[i];
						const Stairway& b = stairways[j];
						if (!groundClear(from, a.bottom[si]) || !groundClear(a.bottom[1 - si], b.bottom[sj]) ||
							!groundClear(b.bottom[1 - sj], goal))
							continue;
						float cost = groundDistance(from, a.bottom[si]) +
									 groundDistance(a.bottom[1 - si], b.bottom[sj]) +
									 groundDistance(b.bottom[1 - sj], goal);
						if (cost < bestCost) {
							bestCost = cost;
							bestStair = (int)i;
							bestSide = si;
							secondStair = (int)j;
							secondSide = sj;
						}
					}
	if (bestStair < 0) {		// no way around: just go
		SnowmanLeg leg = { SnowmanLeg::POINT, goal, 0, 0, false };
		sm.path.push_back(leg);
		return;
	}

	auto cross = [&](const Stairway& st, int side) {
		SnowmanLeg legs[4] = {
			{ SnowmanLeg::POINT, st.bottom[side], 0, 0, false },
			{ SnowmanLeg::POINT, st.top[side], st.s, 0, true },			// up
			{ SnowmanLeg::POINT, st.top[1 - side], st.s, 0, true },		// across the lanes
			{ SnowmanLeg::POINT, st.bottom[1 - side], 0, 0, false } };	// down
		sm.path.insert(sm.path.end(), legs, legs + 4);
	};
	cross(stairways[bestStair], bestSide);
	if (secondStair >= 0)
		cross(stairways[secondStair], secondSide);
	SnowmanLeg leg = { SnowmanLeg::POINT, goal, 0, 0, false };
	sm.path.push_back(leg);
}

//****************************************************************************
//
// * plan a walk from the ground onto the track (up a stairway) and along
//   it to s, ending at this sideways offset
//============================================================================
void CGame::
planOntoTrack(Snowman& sm, const Pnt3f& from, float s, float offset)
//============================================================================
{
	float len = (float)trackLine.size() * 4;
	int bestStair = -1, bestSide = 0;
	float bestCost = 1e9f;
	for (size_t i = 0; i < stairways.size(); ++i)
		for (int side = 0; side < 2; ++side) {
			const Stairway& st = stairways[i];
			float cost = groundDistance(from, st.bottom[side]) + fabsf(wrapDelta(st.s - s, len));
			if (!groundClear(from, st.bottom[side]))
				cost += 400;		// it has to cross the track first
			if (cost < bestCost) {
				bestCost = cost;
				bestStair = (int)i;
				bestSide = side;
			}
		}
	if (bestStair < 0)
		return;

	const Stairway& st = stairways[bestStair];
	planGround(sm, from, st.bottom[bestSide]);
	SnowmanLeg up = { SnowmanLeg::POINT, st.top[bestSide], st.s, 0, true };
	SnowmanLeg along = { SnowmanLeg::TRACK, Pnt3f(0, 0, 0), s, offset, true };
	sm.path.push_back(up);
	sm.path.push_back(along);
}

//****************************************************************************
//
// * plan a walk from the track at s back down to the ground and on to "to"
//============================================================================
void CGame::
planOffTrack(Snowman& sm, float s, const Pnt3f& to)
//============================================================================
{
	float len = (float)trackLine.size() * 4;
	int bestStair = -1, bestSide = 0;
	float bestCost = 1e9f;
	for (size_t i = 0; i < stairways.size(); ++i)
		for (int side = 0; side < 2; ++side) {
			const Stairway& st = stairways[i];
			float cost = fabsf(wrapDelta(st.s - s, len)) + groundDistance(st.bottom[side], to);
			if (!groundClear(st.bottom[side], to))
				cost += 400;
			if (cost < bestCost) {
				bestCost = cost;
				bestStair = (int)i;
				bestSide = side;
			}
		}
	if (bestStair < 0)
		return;

	const Stairway& st = stairways[bestStair];
	SnowmanLeg along = { SnowmanLeg::TRACK, Pnt3f(0, 0, 0), st.s, 0, true };
	SnowmanLeg edge = { SnowmanLeg::POINT, st.top[bestSide], st.s, 0, true };
	SnowmanLeg down = { SnowmanLeg::POINT, st.bottom[bestSide], 0, 0, false };
	sm.path.push_back(along);
	sm.path.push_back(edge);
	sm.path.push_back(down);
	planGround(sm, st.bottom[bestSide], to);
}

//****************************************************************************
//
// * walk along the planned legs; true when there is nothing left to walk
//============================================================================
bool CGame::
followPath(const CTrack& track, Snowman& sm, float speed, float dt)
//============================================================================
{
	float len = track.totalLength;
	float step = speed * dt;
	while (!sm.path.empty() && step > 0) {
		SnowmanLeg& leg = sm.path.front();
		if (leg.kind == SnowmanLeg::POINT) {
			float d = distance3(sm.pos, leg.target);
			bool reached = d <= step;
			float dx = leg.target.x - sm.pos.x, dz = leg.target.z - sm.pos.z;
			float flat = sqrtf(dx * dx + dz * dz);
			if (flat > 0.01f)
				sm.facing = Pnt3f(dx / flat, 0, dz / flat);
			if (d <= step) {
				sm.pos = leg.target;
				step -= d;
			} else {
				sm.pos = sm.pos + (step / d) * (leg.target + (-1.0f) * sm.pos);
				step = 0;
			}
			sm.onTrack = leg.onTrack;
			if (leg.onTrack) {
				// how far sideways from the track center it is right now
				TrackFrame f = track.frameAtS(leg.s);
				Pnt3f rel = sm.pos + (-1.0f) * f.pos;
				sm.trackS = leg.s;
				sm.trackOffset = rel.x * f.right.x + rel.y * f.right.y + rel.z * f.right.z;
			}
			if (reached)
				sm.path.erase(sm.path.begin());
		} else {
			// along the track, sliding over to the wanted offset on the way
			float d = wrapDelta(leg.s - sm.trackS, len);
			float move = (std::min)(fabsf(d), step);
			sm.trackS = track.wrapS(sm.trackS + (d < 0 ? -move : move));
			float side = leg.offset - sm.trackOffset;
			float slide = (std::min)(fabsf(side), speed * dt * 0.5f);
			sm.trackOffset += side < 0 ? -slide : slide;
			sm.onTrack = true;
			TrackFrame f = track.frameAtS(sm.trackS);
			sm.pos = f.pos + sm.trackOffset * f.right + 0.8f * f.up;
			float fx = f.forward.x * (d < 0 ? -1 : 1), fz = f.forward.z * (d < 0 ? -1 : 1);
			float fl = sqrtf(fx * fx + fz * fz);
			if (fl > 0.01f && fabsf(d) > 0.01f)
				sm.facing = Pnt3f(fx / fl, 0, fz / fl);
			step -= move;
			// (the sideways slide only goes so far each step)
			if (fabsf(wrapDelta(leg.s - sm.trackS, len)) < 0.01f && fabsf(leg.offset - sm.trackOffset) < 0.01f)
				sm.path.erase(sm.path.begin());
			else
				break;
		}
	}
	return sm.path.empty();
}

//****************************************************************************
//
// * the snowmen: throwers pace and throw, the kidnapper strolls around
//   its home, fetches penguins and ties them onto the track, the blocker
//   walks along the track from place to place
//============================================================================
void CGame::
updateSnowmen(const CTrack& track, float dt)
//============================================================================
{
	float len = track.totalLength;

	for (size_t i = 0; i < snowmen.size(); ++i) {
		Snowman& sm = snowmen[i];

		if (sm.state == Snowman::KNOCKED) {
			if ((sm.timer -= dt) > 0)
				continue;
			// back to work
			sm.path.clear();
			if (sm.type == Snowman::BLOCKER) {
				// it comes back up a stairway
				float s = pickSpot(len);
				int st = s < 0 ? -1 : closestStairway(s, len);
				if (st < 0) {
					sm.timer = 1;
					continue;
				}
				sm.state = Snowman::ON_TRACK;
				sm.s = s;
				sm.lane = random() < 0.5f ? -1 : 1;
				sm.timer = BLOCKER_MOVE_TIME;
				sm.pos = stairways[st].bottom[0];
				sm.onTrack = false;
				planOntoTrack(sm, sm.pos, s, sm.lane * LANE_HALF_WIDTH);
			} else {
				sm.state = Snowman::IDLE;
				sm.pos = sm.home;
				sm.timer = KIDNAP_WAIT;
			}
			continue;
		}

		switch (sm.type) {
			case Snowman::THROWER:
				// pace back and forth beside the track
				sm.pos = sm.home + (THROWER_PACE * sinf(gameTime * 0.6f + sm.phase)) * sm.along;
				if (gameTime >= sm.nextThrow) {
					if (event == GameEvent::RAID) {
						// all of them ambush the train, often
						sm.nextThrow = gameTime + RAID_INTERVAL;
						if ((int)gasCans.size() < MAX_GAS_CANS)
							ambush((int)i, len, 2);
					} else {
						// more often as the game goes on
						float p = progress();
						sm.nextThrow = gameTime + THROW_INTERVAL + p * (END_THROW_INTERVAL - THROW_INTERVAL) +
									   random() * (4 - 2 * p);
						if ((int)gasCans.size() < MAX_GAS_CANS && !ambush((int)i, len))
							throwGasCan((int)i, len);
					}
				}
				break;

			case Snowman::BLOCKER:
				followPath(track, sm, SNOWMAN_SPEED, dt);
				if ((sm.timer -= dt) <= 0 && sm.path.empty() && sm.onTrack) {
					// walk along the track to a new place (maybe the other lane)
					float s = -1;
					for (int tries = 0; tries < 30 && s < 0; ++tries) {
						float c = track.wrapS(sm.trackS + (random() * 2 - 1) * 120);
						float best = -1;
						for (size_t k = 0; k < spots.size(); ++k)
							if (best < 0 || fabsf(wrapDelta(spots[k] - c, len)) < fabsf(wrapDelta(best - c, len)))
								best = spots[k];
						if (best >= 0 && spotFree(best, len))
							s = best;
					}
					if (s >= 0) {
						sm.s = s;
						sm.lane = random() < 0.5f ? -1 : 1;
						SnowmanLeg walk = { SnowmanLeg::TRACK, Pnt3f(0, 0, 0), s, sm.lane * LANE_HALF_WIDTH, true };
						sm.path.push_back(walk);
					}
					sm.timer = BLOCKER_MOVE_TIME;
				}
				break;

			case Snowman::KIDNAPPER:
				switch (sm.state) {
					case Snowman::IDLE: {
						followPath(track, sm, SNOWMAN_SPEED * 0.4f, dt);
						if ((sm.timer -= dt) > 0 || countTied() >= MAX_TIED) {
							// stroll around home
							if (sm.path.empty() && random() < dt * 0.5f) {
								float a = random() * 6.28f, r = random() * KIDNAPPER_WANDER;
								Pnt3f spot = sm.home + Pnt3f(r * cosf(a), 0, r * sinf(a));
								if (groundClear(sm.pos, spot))
									planGround(sm, sm.pos, spot);
							}
							break;
						}
						// go for the closest penguin that is out fishing
						int best = -1;
						for (size_t k = 0; k < penguins.size(); ++k) {
							const Penguin& p = penguins[k];
							if (p.state != Penguin::TO_POND && p.state != Penguin::FISHING &&
								p.state != Penguin::FROM_POND)
								continue;
							if (best < 0 || groundDistance(p.pos, sm.pos) < groundDistance(penguins[best].pos, sm.pos))
								best = (int)k;
						}
						if (best >= 0) {
							sm.target = best;
							sm.state = Snowman::TO_PENGUIN;
							sm.path.clear();
							planGround(sm, sm.pos, penguins[best].pos);
						} else
							sm.timer = 1;
						break;
					}
					case Snowman::TO_PENGUIN: {
						Penguin& p = penguins[sm.target];
						if (p.state != Penguin::TO_POND && p.state != Penguin::FISHING &&
							p.state != Penguin::FROM_POND) {
							// it got away: finish crossing the track if on it, then go home
							sm.target = -1;
							sm.state = Snowman::RETURNING;
							if (!sm.onTrack)
								sm.path.clear();
							break;
						}
						bool arrived = followPath(track, sm, SNOWMAN_SPEED, dt);
						if (!sm.onTrack && groundDistance(sm.pos, p.pos) < 3) {
							// got it! pick a place to tie it, near a stairway
							int st = -1;
							float bestDist = 1e9f;
							for (size_t k = 0; k < stairways.size(); ++k) {
								float d = (std::min)(groundDistance(sm.pos, stairways[k].bottom[0]),
													 groundDistance(sm.pos, stairways[k].bottom[1]));
								if (d < bestDist) {
									bestDist = d;
									st = (int)k;
								}
							}
							vector<float> near;
							for (size_t k = 0; st >= 0 && k < spots.size(); ++k)
								if (fabsf(wrapDelta(spots[k] - stairways[st].s, len)) < TIE_RANGE &&
									spotFree(spots[k], len))
									near.push_back(spots[k]);
							if (near.empty()) {
								sm.target = -1;
								sm.state = Snowman::RETURNING;
								sm.path.clear();
								break;
							}
							p.state = Penguin::CARRIED;
							p.hasFish = false;
							sm.carrying = sm.target;
							sm.target = -1;
							sm.s = near[(size_t)(random() * near.size()) % near.size()];
							sm.lane = random() < 0.5f ? -1 : 1;
							sm.state = Snowman::TO_TRACK;
							sm.path.clear();
							planOntoTrack(sm, sm.pos, sm.s, sm.lane * LANE_HALF_WIDTH);
							showMessage("椰子蟹抓走了一隻企鵝!");
						} else if (arrived)
							planGround(sm, sm.pos, p.pos);		// it moved: follow it
						break;
					}
					case Snowman::TO_TRACK:
						if (followPath(track, sm, SNOWMAN_SPEED, dt)) {
							sm.state = Snowman::TYING;
							sm.timer = TIE_TIME;
							sm.onTrack = true;
						}
						break;
					case Snowman::TYING:
						if ((sm.timer -= dt) <= 0) {
							Penguin& p = penguins[sm.carrying];
							p.state = Penguin::TIED;
							p.s = sm.s;
							p.lane = sm.lane;
							p.landTime = 0;
							sm.carrying = -1;
							sm.state = Snowman::RETURNING;
							planOffTrack(sm, sm.trackS, sm.home);
						}
						break;
					case Snowman::RETURNING:
						if (followPath(track, sm, SNOWMAN_SPEED, dt)) {
							if (groundDistance(sm.pos, sm.home) < 1 && !sm.onTrack) {
								sm.state = Snowman::IDLE;
								sm.timer = (KIDNAP_WAIT + random() * 4) * (1 - (1 - END_KIDNAP_FACTOR) * progress());
							} else if (sm.onTrack)
								planOffTrack(sm, sm.trackS, sm.home);
							else
								planGround(sm, sm.pos, sm.home);
						}
						break;
					default:
						break;
				}
				break;
		}
	}
}

//****************************************************************************
//
// * scoring: good things raise the combo and give points times the
//   multiplier; bad things break the combo
//============================================================================
void CGame::
good(int basePoints, const Pnt3f& where)
//============================================================================
{
	int before = multiplier();
	int gained = basePoints * before;
	points += gained;
	if (gained > 0) {
		popup(where, gained);
		scoreTime = gameTime;
	}
	comboCount++;
	lastGood = gameTime;
	if (multiplier() > before)
		sounds.push_back(SOUND_COMBO);
}

void CGame::
popup(const Pnt3f& where, int amount, bool onScreen)
{
	ScorePopup p = { where, amount, onScreen, 0 };
	popups.push_back(p);
}

void CGame::
bad()
{
	comboCount = 0;
}

int CGame::
multiplier() const
{
	return (std::min)(MAX_MULTIPLIER, 1 + comboCount / COMBO_STEP);
}

float CGame::
comboProgress() const
{
	if (multiplier() >= MAX_MULTIPLIER)
		return 1;
	return (float)(comboCount % COMBO_STEP) / COMBO_STEP;
}

float CGame::
progress() const
{
	return (std::min)(gameTime / GAME_LENGTH, 1.0f);
}

float CGame::
speedScale() const
{
	if (gameTime < holdUntil)
		return 0;			// standing on the piece at the top
	return (1 + (END_SPEED_SCALE - 1) * progress()) * zoneSpeed;
}

// a penguin that got off walks home in about the time the train takes to
// come around again: you meet it on the way (and drive past on the other lane)
float CGame::
homeWalkSpeed(float len, float walk) const
{
	float speed = gameTime > 5 ? distance / gameTime : trainSpeed;
	float lap = len / (std::max)(speed, 1.0f);
	return (std::min)((std::max)(walk / (1.1f * lap), WALK_SPEED_MIN), WALK_SPEED);
}

float CGame::
pieceTilt() const
{
	auto smooth = [](float t) {
		t = (std::min)((std::max)(t, 0.0f), 1.0f);
		return t * t * (3 - 2 * t);
	};
	if (gameTime >= tiltUpAt && tiltUpAt > tiltDownAt)
		return smooth((gameTime - tiltUpAt) / TILT_BACK_TIME);
	if (gameTime >= tiltDownAt)
		return 1 - smooth((gameTime - tiltDownAt) / TILT_TIME);
	return 1;
}

// tuned by playing many games with a simple driver (see the rules test)
char CGame::
rank(int score)
{
	if (score >= RANK_S) return 'S';
	if (score >= RANK_A) return 'A';
	if (score >= RANK_B) return 'B';
	return 'C';
}

//****************************************************************************
//
// * missions: one at a time, a bit harder each time
//============================================================================
void CGame::
newMission(const CTrack* track)
//============================================================================
{
	Mission::Type last = mission.type;
	Mission::Type type;
	do
		type = (Mission::Type)((int)(random() * 5) % 5);
	while (type == last && missionsDone > 0);

	int level = missionsDone;
	mission.type = type;
	mission.house = random() < 0.5f ? 0 : 1;
	mission.progress = 0;
	switch (type) {
		case Mission::DELIVER:		mission.target = (std::min)(3, 1 + level / 3); break;
		case Mission::KNOCK:		mission.target = (std::min)(2, 1 + level / 4); break;
		case Mission::FISH_STREAK:	mission.target = (std::min)(30, 8 + 4 * level); break;
		case Mission::HOLD_COMBO:	mission.target = 10; break;
		case Mission::NO_BOOM:		mission.target = 25; break;
	}

	(void)track;
	mission.deadline = gameTime + MISSION_TIME;
}

void CGame::
missionStep(Mission::Type type, int house)
{
	if (mission.type == type && (type != Mission::DELIVER || house == mission.house))
		mission.progress += 1;
}

void CGame::
updateMission(float dt)
{
	// too long: a new one
	if (gameTime >= mission.deadline && mission.progress < mission.target) {
		showMessage("任務超時，換一個");
		newMission(lastTrack);
		return;
	}

	switch (mission.type) {
		case Mission::FISH_STREAK:
			mission.progress = (float)fishStreak;
			break;
		case Mission::HOLD_COMBO:
			mission.progress = multiplier() >= 3 ? mission.progress + dt : 0;
			break;
		case Mission::NO_BOOM:
			mission.progress += dt;
			break;
		default:
			break;
	}
	if (mission.progress >= mission.target) {
		int bonus = MISSION_POINTS * multiplier();
		points += bonus;
		scoreTime = gameTime;
		popup(Pnt3f(0, 0, 0), bonus, true);
		sounds.push_back(SOUND_MISSION);
		missionsDone++;
		char buf[64];
		snprintf(buf, sizeof(buf), "任務完成! +%d", bonus);
		showMessage(buf);
		newMission(lastTrack);
	}
}

std::string CGame::
missionText() const
{
	char buf[128];
	int done = (int)mission.progress, target = mission.target;
	int left = (std::max)(0, (int)ceilf(mission.deadline - gameTime));
	const char* color = mission.house == 0 ? "藍圍巾" : "粉圍巾";
	switch (mission.type) {
		case Mission::DELIVER:
			snprintf(buf, sizeof(buf), "載 %d 隻%s企鵝到站  %d/%d  (%d 秒)", target, color, done, target, left);
			break;
		case Mission::KNOCK:
			snprintf(buf, sizeof(buf), "撞飛 %d 隻椰子蟹  %d/%d  (%d 秒)", target, done, target, left);
			break;
		case Mission::FISH_STREAK:
			snprintf(buf, sizeof(buf), "連吃 %d 條魚，不能漏  %d/%d  (%d 秒)", target, done, target, left);
			break;
		case Mission::HOLD_COMBO:
			snprintf(buf, sizeof(buf), "維持 x3 以上 %d 秒  %d/%d  (%d 秒)", target, done, target, left);
			break;
		default:
			snprintf(buf, sizeof(buf), "%d 秒內不被椰子砸到  %d/%d", target, done, target);
			break;
	}
	return buf;
}

//****************************************************************************
//
// * fish: rows over the lanes, eaten by the engine. A row that is all
//   eaten comes back somewhere else a little later
//============================================================================
bool CGame::
placeFishRun(FishRun& run, const CTrack& track)
//============================================================================
{
	float len = track.totalLength;
	run.fish.clear();
	run.active = false;
	if (spots.empty())
		return false;

	for (int tries = 0; tries < 40; ++tries) {
		float start = spots[(size_t)(random() * spots.size()) % spots.size()];
		bool switches = random() < 0.5f;
		auto fishS = [&](int k) {
			float gap = switches && k >= FISH_PER_RUN / 2 ? FISH_SWITCH_GAP - FISH_SPACING : 0;
			return start + k * FISH_SPACING + gap;
		};
		float middle = track.wrapS((fishS(0) + fishS(FISH_PER_RUN - 1)) / 2);
		if (!spotFree(middle, len))
			continue;
		// every fish over a level place (not the loop or the bridge)
		bool level = true;
		for (int k = 0; k < FISH_PER_RUN && level; ++k) {
			float s = fishS(k);
			bool near = false;
			for (size_t q = 0; q < spots.size() && !near; ++q)
				near = fabsf(wrapDelta(spots[q] - s, len)) < 6;
			level = near;
		}
		if (!level)
			continue;

		int lane = random() < 0.5f ? -1 : 1;
		for (int k = 0; k < FISH_PER_RUN; ++k) {
			Fish f = { track.wrapS(fishS(k)),
					   switches && k >= FISH_PER_RUN / 2 ? -lane : lane, false, false };
			run.fish.push_back(f);
		}
		run.active = true;
		return true;
	}
	return false;
}

void CGame::
updateFish(const CTrack& track, float prevS, float curS, float dt)
{
	float len = track.totalLength;
	float engine = carLaneOffset(0);
	for (size_t r = 0; r < fishRuns.size(); ++r) {
		FishRun& run = fishRuns[r];
		if (!run.active) {
			if (gameTime >= run.respawnTime)
				placeFishRun(run, track);
			continue;
		}
		int left = 0;
		for (size_t k = 0; k < run.fish.size(); ++k) {
			Fish& f = run.fish[k];
			if (!f.eaten && passed(prevS, curS, f.s, len)) {
				if (sameLane(engine, f.lane)) {
					f.eaten = true;
					fishEaten++;
					fishStreak++;
					good(FISH_POINTS, trackPoint(track, f.s, f.lane * LANE_HALF_WIDTH, 4));
					sounds.push_back(SOUND_FISH);
				} else {
					f.passed = true;
					fishStreak = 0;		// missed one
				}
			}
			left += !f.eaten;
		}
		if (left == 0) {
			run.active = false;
			run.respawnTime = gameTime + FISH_RESPAWN;
		}
	}
}

//****************************************************************************
//
// * the elements in the slots: speed changes, stops, the tipping piece, the
//   splash; and swapping them while the train is on the other half
//============================================================================
void CGame::
updateSlots(const CTrack& track, float prevS, float curS)
//============================================================================
{
	zoneSpeed = 1;
	if (!track.hasSlots())
		return;
	float len = track.totalLength;
	float u = track.sToU(curS);

	// crossing the middle of the figure 8: new elements on the other half
	for (int d = 0; d < 2; ++d)
		if (passed(prevS, curS, track.uToS(track.dividers[d]), len))
			for (int k = 0; k < (int)track.slots.size(); ++k)
				if (slotHalf(k) != d)
					scheduleSwap(track, k);

	float tail = (numCars() - 1) * CAR_SPACING + 10;
	for (size_t k = 0; k < track.slots.size(); ++k) {
		const TrackSlot& slot = track.slots[k];
		const ElementInfo& info = elementInfo(slot.type);

		// slowly up, fast down, easing back after the drop
		float liftEnd = info.liftEnd > -50 ? slot.at(info.liftEnd) : -1;
		float drop0 = info.dropStart > -50 ? slot.at(info.dropStart) : -1;
		float drop1 = info.dropEnd > -50 ? slot.at(info.dropEnd) : -1;
		if (slot.type == EL_TILT)
			liftEnd = drop0 = track.sToU(tiltStopS(track, slot));
		if (u > slot.u0() && u < slot.u1() + 1.5f) {
			if (liftEnd >= 0 && u < liftEnd)
				zoneSpeed = LIFT_SPEED;
			else if (drop0 >= 0 && u >= drop0 && u < drop1)
				zoneSpeed = DROP_SPEED;
			else if (drop1 >= 0 && u >= drop1 && u < drop1 + 1.5f)
				zoneSpeed = DROP_SPEED + (1 - DROP_SPEED) * (u - drop1) / 1.5f;
		}

		// the tower: a moment at the top
		if (info.hold > -50 && passed(prevS, curS, track.uToS(slot.at(info.hold)), len))
			holdUntil = gameTime + TOWER_HOLD;

		// the tilting piece: stop at its end, tip down, drop; once the last
		// car is off it, it tips back up
		if (slot.type == EL_TILT) {
			if (passed(prevS, curS, tiltStopS(track, slot), len)) {
				tiltDownAt = gameTime + TILT_WAIT;
				holdUntil = tiltDownAt + TILT_TIME + TILT_HANG;
				tiltUpAt = -10;
			}
			if (passed(prevS - tail, curS - tail, track.uToS(slot.at(info.pieceEnd)), len))
				tiltUpAt = gameTime;
		}

		// into the pool
		if (info.pool[0] > -50 && passed(prevS, curS, track.uToS(slot.at(info.pool[0] + 0.2f)), len))
			splash(track, curS);
	}
}

// where the engine stops on the tilting piece
float CGame::
tiltStopS(const CTrack& track, const TrackSlot& slot) const
{
	return track.uToS(slot.at(elementInfo(EL_TILT).pivot)) + TILT_STOP_AT;
}

// water flies up on both sides of the engine
void CGame::
splash(const CTrack& track, float s)
{
	splashTime = gameTime;
	sounds.push_back(SOUND_SPLASH);
	sounds.push_back(SOUND_STREAM);
	TrackFrame f = track.frameAtS(s);
	for (int k = 0; k < 60; ++k) {
		float side = k % 2 ? 1.0f : -1.0f;
		Pnt3f at = f.pos + (side * (2 + random() * 6)) * f.right + Pnt3f(0, 1, 0) + (random() * 8) * f.forward;
		Pnt3f vel = (side * (4 + random() * 8)) * f.right + Pnt3f(0, 10 + random() * 14, 0) + (random() * 6) * f.forward;
		Debris drop = { Debris::WATER, 0, at, vel, 0, 0 };
		debris.push_back(drop);
	}
}

// a new element for a slot: one that isn't on the track (or coming) yet,
// so it is never the one it had
void CGame::
scheduleSwap(const CTrack& track, int slot)
{
	vector<int> taken;
	for (size_t k = 0; k < track.slots.size(); ++k)
		taken.push_back(track.slots[k].type);
	for (size_t k = 0; k < swaps.size(); ++k)
		taken.push_back(swaps[k].type);
	vector<int> free;
	for (int t = 0; t < NUM_ELEMENTS; ++t)
		if (t != EL_AVALANCHE && std::find(taken.begin(), taken.end(), t) == taken.end())
			free.push_back(t);
	if (free.empty())
		return;
	SlotSwap swap = { slot, free[(size_t)(random() * free.size()) % free.size()], gameTime + SWAP_AT };
	swaps.push_back(swap);
	fogStart[slot] = gameTime;
}

void CGame::
randomElements(unsigned seed, int types[NUM_SLOTS])
{
	vector<int> all;
	for (int t = 0; t < NUM_ELEMENTS; ++t)
		if (t != EL_AVALANCHE)		// (the snow slope with rolling chunks was taken out)
			all.push_back(t);
	for (int k = 0; k < NUM_SLOTS; ++k) {
		seed = seed * 1103515245u + 12345u;
		size_t pick = ((seed >> 16) & 0x7fff) % all.size();
		types[k] = all[pick];
		all.erase(all.begin() + pick);
	}
}

//****************************************************************************
//
// * the camera the ride forces in the riding view: first person while the
//   train is in a tunnel; on the big elements a side view, and first
//   person down their drops
//============================================================================
int CGame::
forcedCamera(const CTrack& track, int* slotOut) const
//============================================================================
{
	if (!track.hasSlots())
		return CAM_FREE;
	float len = track.totalLength;
	float u = track.sToU(headS);
	float trainLength = (numCars() - 1) * CAR_SPACING;
	for (size_t k = 0; k < track.slots.size(); ++k) {
		const TrackSlot& slot = track.slots[k];
		const ElementInfo& info = elementInfo(slot.type);
		if (slotOut)
			*slotOut = (int)k;

		// a tunnel: until the last car is out (the cave is gone: no tunnel view)
		if (false && info.tunnel[0] > -50) {
			float s0 = track.uToS(slot.at(info.tunnel[0])), s1 = track.uToS(slot.at(info.tunnel[1]));
			float in = wrapDelta(headS - s0, len);
			if (in > -4 && in < (s1 - s0) + trainLength + 4)
				return CAM_FIRST;
		}
		if (u < slot.u0() || u > slot.u1())
			continue;

		float side0 = info.side[0] > -50 ? slot.at(info.side[0]) : -1;
		float side1 = info.side[0] > -50 ? slot.at(info.side[1]) : -1;
		float first0 = info.firstPerson[0] > -50 ? slot.at(info.firstPerson[0]) : -1;
		float first1 = info.firstPerson[0] > -50 ? slot.at(info.firstPerson[1]) : -1;
		if (slot.type == EL_TILT) {
			// approach: side camera; at the top waiting to drop: bird's eye; riding down: first person
			float stop = track.sToU(tiltStopS(track, slot));
			if (gameTime < holdUntil && u > side0)
				return CAM_ABOVE;   // engine stopped at top, piece tipping: look straight down
			side1 = first0 = stop;
		}
		if (side0 >= 0 && u >= side0 && u < side1)
			return CAM_SIDE;
		if (first0 >= 0 && u >= first0 && u < first1)
			return CAM_FIRST;
	}
	return CAM_FREE;
}

//****************************************************************************
//
// * the elements were swapped: the track outside the slots is where it was,
//   but its arc length changed; move everything on the track along
//============================================================================
void CGame::
trackChanged(const CTrack& before, const CTrack& now)
//============================================================================
{
	auto move = [&](float& s) {
		s = now.uToS(now.remapU(before.sToU(s), before.slots));
	};
	for (size_t i = 0; i < penguins.size(); ++i)
		move(penguins[i].s);
	for (size_t i = 0; i < gasCans.size(); ++i)
		move(gasCans[i].s);
	for (size_t i = 0; i < snowmen.size(); ++i) {
		Snowman& sm = snowmen[i];
		move(sm.s);
		move(sm.trackS);
		for (size_t k = 0; k < sm.path.size(); ++k)
			move(sm.path[k].s);
	}
	for (size_t i = 0; i < houses.size(); ++i) {
		move(houses[i].s);
		move(houses[i].stationS);
	}
	for (size_t i = 0; i < stairways.size(); ++i)
		move(stairways[i].s);
	for (size_t i = 0; i < spots.size(); ++i)
		move(spots[i]);
	for (size_t r = 0; r < fishRuns.size(); ++r)
		for (size_t k = 0; k < fishRuns[r].fish.size(); ++k)
			move(fishRuns[r].fish[k].s);
	for (size_t i = 0; i < crates.size(); ++i)
		move(crates[i].s);
	move(headS);

	trackLine.clear();
	for (float q = 0; q < now.totalLength; q += 4)
		trackLine.push_back(now.frameAtS(q).pos);
}

//****************************************************************************
//
// * crates with an empty car: the engine picks them up
//============================================================================
bool CGame::
placeCrate(Crate& crate, float len)
//============================================================================
{
	float s = pickSpot(len);
	crate.active = s >= 0;
	if (s < 0) {
		crate.respawnTime = gameTime + 2;
		return false;
	}
	crate.s = s;
	crate.lane = random() < 0.5f ? -1 : 1;
	return true;
}

void CGame::
updateCrates(const CTrack& track, float prevS, float curS)
{
	float len = track.totalLength;
	float engine = carLaneOffset(0);
	for (size_t c = 0; c < crates.size(); ++c) {
		Crate& crate = crates[c];
		if (!crate.active) {
			if (gameTime >= crate.respawnTime)
				placeCrate(crate, len);
			continue;
		}
		if (!passed(prevS, curS, crate.s, len) || !sameLane(engine, crate.lane))
			continue;
		crate.active = false;
		crate.respawnTime = gameTime + CRATE_RESPAWN;
		if ((int)seats.size() < MAX_SEATS) {
			seats.push_back(-1);
			showMessage("+1 車廂");
		} else
			showMessage("車廂滿了");
		sounds.push_back(SOUND_CRATE);
	}
}

//****************************************************************************
//
// * random events, one at a time
//============================================================================
const char* CGame::
eventName() const
{
	switch (event) {
		case GameEvent::BLIZZARD:		return "熱帶暴雨";
		case GameEvent::RAID:			return "椰子蟹大進攻";
		case GameEvent::GOLDEN:			return "黃金企鵝";
		case GameEvent::FISH_FRENZY:	return "魚群大豐收";
		default:						return "";
	}
}

float CGame::
eventTimeLeft() const
{
	return event == GameEvent::NONE ? 0 : eventEnd - gameTime;
}

void CGame::
startEvent(const CTrack& track, int type)
{
	float len = track.totalLength;
	event = type;
	eventEnd = gameTime + EVENT_LENGTH;

	if (type == GameEvent::GOLDEN) {
		// a penguin from home is tied up somewhere, shining
		for (size_t i = 0; i < penguins.size(); ++i) {
			Penguin& p = penguins[i];
			if (p.state != Penguin::HOME)
				continue;
			float s = pickSpot(len);
			if (s < 0)
				break;
			p.state = Penguin::TIED;
			p.s = s;
			p.lane = random() < 0.5f ? -1 : 1;
			p.landTime = 0;
			p.golden = true;
			break;
		}
	} else if (type == GameEvent::FISH_FRENZY) {
		for (int i = 0; i < (FRENZY_FACTOR - 1) * FISH_RUNS; ++i) {
			FishRun run;
			run.frenzy = true;
			if (placeFishRun(run, track))
				fishRuns.push_back(run);
		}
	}
	char buf[64];
	snprintf(buf, sizeof(buf), "%s!", eventName());
	showMessage(buf);
	sounds.push_back(SOUND_EVENT);
}

void CGame::
endEvent()
{
	if (event == GameEvent::GOLDEN) {
		// not rescued yet: the snowmen take it away
		for (size_t i = 0; i < penguins.size(); ++i) {
			Penguin& p = penguins[i];
			if (!p.golden || p.state == Penguin::RIDING || p.state == Penguin::WALKING)
				continue;
			for (size_t k = 0; k < snowmen.size(); ++k)
				if (snowmen[k].carrying == (int)i)
					snowmen[k].carrying = -1;
			p.state = Penguin::HOME;
			p.golden = false;
		}
	} else if (event == GameEvent::FISH_FRENZY) {
		fishRuns.erase(std::remove_if(fishRuns.begin(), fishRuns.end(),
			[](const FishRun& r) { return r.frenzy; }), fishRuns.end());
	}
	event = GameEvent::NONE;
}

void CGame::
updateEvents(const CTrack& track)
{
	if (event != GameEvent::NONE && gameTime >= eventEnd) {
		endEvent();
		nextEvent = gameTime + EVENT_GAP + random() * 10;
	}
	if (event == GameEvent::NONE && gameTime >= nextEvent && gameTime + EVENT_LENGTH < GAME_LENGTH - 2)
		startEvent(track, 1 + (int)(random() * 4) % 4);
}

//****************************************************************************
//
// * run the rules of the game for one step of the train
//============================================================================
void CGame::
update(const CTrack& track, float prevS, float curS, float dt)
//============================================================================
{
	if (over)
		return;

	float len = track.totalLength;
	float before = timeLeft();
	gameTime += dt;
	messageTime -= dt;
	if (gameTime >= GAME_LENGTH) {
		gameTime = GAME_LENGTH;
		over = true;
		sounds.push_back(SOUND_GAMEOVER);
		return;
	}
	// a tick each second of the last ten
	if (timeLeft() <= 10 && ceilf(timeLeft()) != ceilf(before))
		sounds.push_back(SOUND_TICK);

	for (size_t i = 0; i < popups.size(); ++i)
		popups[i].age += dt;
	popups.erase(std::remove_if(popups.begin(), popups.end(),
		[](const ScorePopup& p) { return p.age > 1.2f; }), popups.end());

	// the engine slides towards the chosen lane as it drives forward
	float ds = wrapDelta(curS - prevS, len);
	distance += ds;
	headS = curS;
	if (dt > 0)
		trainSpeed = fabsf(ds) / dt;		// the same every step at a set speed
	float step = fabsf(ds) * 2 / LANE_SWITCH_DISTANCE;
	if (lanePos < targetLane) lanePos = (std::min)(lanePos + step, (float)targetLane);
	if (lanePos > targetLane) lanePos = (std::max)(lanePos - step, (float)targetLane);
	recordLane();

	// explosion debris falls down
	for (size_t i = 0; i < debris.size(); ++i) {
		Debris& d = debris[i];
		d.age += dt;
		d.vel.y -= 30 * dt;
		d.pos = d.pos + dt * d.vel;
	}
	debris.erase(std::remove_if(debris.begin(), debris.end(),
		[](const Debris& d) { return d.age > 2.5f; }), debris.end());

	updatePenguins(track, dt);
	updateSnowmen(track, dt);
	keepTied(track);
	updateFish(track, prevS, curS, dt);
	updateCrates(track, prevS, curS);
	updateSlots(track, prevS, curS);

	updateEvents(track);
	lastTrack = &track;
	updateMission(dt);
	if (comboCount > 0 && gameTime - lastGood > COMBO_TIMEOUT)
		comboCount = 0;

	// passing a station: the penguins that live in that house get off,
	// onto the lane their car is in, and start walking home
	for (int h = 0; h < (int)houses.size(); ++h) {
		if (!passed(prevS, curS, houses[h].stationS, len))
			continue;
		int off = 0;
		for (size_t k = 0; k < seats.size(); ++k) {
			if (seats[k] < 0 || penguins[seats[k]].home != h)
				continue;
			Penguin& p = penguins[seats[k]];
			int car = (int)k + 1;
			// they all walk on the lane on their house's side, so the
			// other lane always stays free to drive past them
			p.state = Penguin::WALKING;
			p.s = track.wrapS(curS - car * CAR_SPACING);
			p.lane = houses[h].side;
			p.safeUntil = distance + numCars() * CAR_SPACING + 10;
			p.walkSpeed = homeWalkSpeed(len, wrapDelta(houses[h].s - p.s, len));
			seats[k] = -1;
			off++;
		}
			// (no message: the score popup says enough)
	}

	// collisions: every car checks what it drove over on its own lane
	vector<int> exploding;		// cars that hit a gas can
	for (int car = 0; car < numCars(); ++car) {
		float from = prevS - car * CAR_SPACING;
		float to = curS - car * CAR_SPACING;
		float offset = carLaneOffset(car);

		for (size_t c = 0; c < gasCans.size(); ++c) {
			GasCan& can = gasCans[c];
			if (!can.exploded && gameTime >= can.landTime &&
				sameLane(offset, can.lane) && passed(from, to, can.s, len)) {
				can.exploded = true;
				exploding.push_back(car);
			}
		}

		for (size_t i = 0; i < penguins.size(); ++i) {
			Penguin& p = penguins[i];
			if (!sameLane(offset, p.lane))
				continue;

			if (p.state == Penguin::TIED && gameTime >= p.landTime && passed(from, to, p.s, len)) {
				// only the engine can pick a penguin up, and only if there's room
				int empty = (int)std::count(seats.begin(), seats.end(), -1);
				if (car == 0 && (empty > 0 || (int)seats.size() < MAX_SEATS))
					board((int)i);
				else {
					p.state = Penguin::KNOCKED;
					p.timer = KNOCKED_TIME;
					if (car == 0)
						showMessage("座位滿了!");
				}
			} else if (p.state == Penguin::WALKING && distance > p.safeUntil &&
					   (passed(from, to, p.s, len) ||
						fabsf(wrapDelta(to - p.s, len)) < CAR_LENGTH / 2)) {
				hitPenguins++;
				points -= HIT_PENALTY;
				popup(trackPoint(track, p.s, p.lane * LANE_HALF_WIDTH, 5), -HIT_PENALTY);
				sounds.push_back(SOUND_HIT);
				bad();
				flyPenguin((int)i, trackPoint(track, p.s, p.lane * LANE_HALF_WIDTH, 1));
				showMessage("撞到企鵝 -5");
			}
		}

		// snowmen on the track (walking there, tying, blocking)
		for (size_t k = 0; k < snowmen.size(); ++k) {
			Snowman& sm = snowmen[k];
			if (sm.state == Snowman::KNOCKED || !sm.onTrack ||
				!sameOffset(offset, sm.trackOffset) ||
				!(passed(from, to, sm.trackS, len) || fabsf(wrapDelta(to - sm.trackS, len)) < CAR_LENGTH / 2))
				continue;
			Pnt3f where = trackPoint(track, sm.trackS, sm.trackOffset, 2);
			// the engine knocks any snowman over; seat cars knock the
			// kidnapper, but the blocker grabs their penguins instead
			if (car == 0 || sm.type != Snowman::BLOCKER)
				knockSnowman(sm, where);
			else if (seats[car - 1] >= 0) {
				// the blocker grabs the penguin off this car and throws it
				// onto the track somewhere else
				float s = pickSpot(len);
				if (s >= 0) {
					Penguin& p = penguins[seats[car - 1]];
					p.state = Penguin::TIED;
					p.s = s;
					p.lane = random() < 0.5f ? -1 : 1;
					p.flyFrom = where + Pnt3f(0, 8, 0);
					p.landTime = gameTime + THROW_TIME;
					seats[car - 1] = -1;
					sm.lastThrow = gameTime;
					showMessage("椰子蟹搶走了企鵝!");
				}
			}
		}
	}

	// blow up from the back, so the car numbers in the list stay right
	std::sort(exploding.rbegin(), exploding.rend());
	exploding.erase(std::unique(exploding.begin(), exploding.end()), exploding.end());
	for (size_t i = 0; i < exploding.size(); ++i)
		blowUpCar(track, exploding[i], curS - exploding[i] * CAR_SPACING);
	gasCans.erase(std::remove_if(gasCans.begin(), gasCans.end(),
		[](const GasCan& c) { return c.exploded; }), gasCans.end());
}

//****************************************************************************
//
// *
//============================================================================
void CGame::
setLane(int lane, bool snap)
//============================================================================
{
	targetLane = lane;
	if (snap) {
		// the whole train jumps over
		lanePos = (float)lane;
		laneHistory.clear();
		recordLane();
	}
}

void CGame::
cycleSeat(int dir)
{
	int n = numCars();
	cameraSeat = ((cameraSeat + dir) % n + n) % n;
}

void CGame::
showMessage(const std::string& text)
{
	message = text;
	messageTime = 2.0f;
	printf("%s\n", text.c_str());
}

//****************************************************************************
//
// * remember the engine's lane at the current distance
//============================================================================
void CGame::
recordLane()
//============================================================================
{
	// driving backwards: forget what was ahead of us
	while (!laneHistory.empty() && laneHistory.back().dist >= distance)
		laneHistory.pop_back();
	LaneSample sample = { distance, lanePos };
	laneHistory.push_back(sample);

	// only keep as much as the longest possible train needs
	const float keep = (MAX_SEATS + 3) * CAR_SPACING;
	while (laneHistory.size() > 2 && laneHistory[1].dist < distance - keep)
		laneHistory.erase(laneHistory.begin());
}

//****************************************************************************
//
// * the lane the engine was in when it was at this distance
//============================================================================
float CGame::
laneAt(float dist) const
//============================================================================
{
	if (dist >= laneHistory.back().dist)
		return laneHistory.back().lane;
	if (dist <= laneHistory.front().dist)
		return laneHistory.front().lane;

	size_t k = 1;
	while (laneHistory[k].dist < dist)
		++k;
	const LaneSample& a = laneHistory[k - 1];
	const LaneSample& b = laneHistory[k];
	float t = (b.dist > a.dist) ? (dist - a.dist) / (b.dist - a.dist) : 0;
	return a.lane + t * (b.lane - a.lane);
}

float CGame::
carLaneOffset(int car) const
{
	return laneAt(distance - car * CAR_LANE_FOLLOW) * LANE_HALF_WIDTH;
}

// the car moves sideways as fast as the engine did at that point
float CGame::
carYaw(int car) const
{
	float d = distance - car * CAR_LANE_FOLLOW;
	float front = laneAt(d + CAR_LENGTH / 2);
	float back = laneAt(d - CAR_LENGTH / 2);
	// lanes increase to the right, the yaw is positive to the left
	float sideways = (front - back) * LANE_HALF_WIDTH;
	return -atan2f(sideways, CAR_LENGTH) * 180.0f / 3.14159265f;
}

int CGame::
numCars() const
{
	return 1 + (int)seats.size();
}

int CGame::
numRiding(int home) const
{
	int n = 0;
	for (size_t k = 0; k < seats.size(); ++k)
		if (seats[k] >= 0 && penguins[seats[k]].home == home)
			n++;
	return n;
}

int CGame::
numDelivered() const
{
	int n = 0;
	for (size_t h = 0; h < houses.size(); ++h)
		n += houses[h].delivered;
	return n;
}

int CGame::
score() const
{
	return points;
}

float CGame::
timeLeft() const
{
	return GAME_LENGTH - gameTime;
}

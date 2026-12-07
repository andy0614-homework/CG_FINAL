/************************************************************************
     File:        Game.H

     Comment:     "Save the Penguins" - the game played on the roller coaster

						- 12 penguins live in two igloos; they walk out to a
						  fishing hole on a frozen lake and back
						- snowmen make trouble:
						    throwers (2) throw gas cans onto the track,
						    the kidnapper grabs penguins that are out and ties
						    them onto the track,
						    the blocker stands on a lane and snatches penguins
						    off the seat cars that pass it
						- the track has two lanes, A / D switches the train
						  between them; the cars follow the engine's path
						- the engine picks up tied penguins (a seat car is
						  added, up to 10); at the station before its igloo
						  a penguin gets off and walks home along the track -
						  don't run it over!
						- the engine can knock snowmen that stand on the track
						- fish float over the lanes: eat them with the engine
						- points (times the combo multiplier): fish +1,
						  penguin home +5, snowman knocked +10, missions +20;
						  hitting a walking penguin -5
						- a mission is always going, random events now and
						  then, and it gets harder as time goes on
						- 3 minutes, then a rank (S A B C) and the best score

*************************************************************************/
#pragma once

#include <vector>
#include <string>

#include "Utilities/Pnt3f.H"
#include "Layout.H"

using std::vector;

class CTrack;

// how far apart (along the track) things on the track are kept
const float SPOT_GAP = 18.0f;

// sideways distance from the track center to the center of each lane
const float LANE_HALF_WIDTH = 4.0f;
// arc length between the centers of two cars
const float CAR_SPACING = 7.0f;
// length of a car, used to tilt it while it changes lanes
const float CAR_LENGTH = 6.0f;
// how far along the track the engine drives while moving from one lane to the other
const float LANE_SWITCH_DISTANCE = 16.0f;
// when changing lanes, each car takes the lane the engine had this much
// further back (less than CAR_SPACING): every car starts moving over a bit
// earlier than the one in front, so the back of the train cuts the corner
// and can hit what the engine just dodged
const float CAR_LANE_FOLLOW = 4.0f;

const int   MAX_SEATS = 10;
const float GAME_LENGTH = 180.0f;			// seconds
const float GAME_SPEED = 2.0f;				// default train speed in the game

// penguins
const int   NUM_HOUSES = 2;
const int   PENGUINS_PER_HOUSE = 8;
const int   INITIAL_TIED = 6;				// tied on the track when the game starts
const int   MAX_TIED = 10;					// the kidnappers stop at this many
const int   MIN_TIED = 3;					// fewer on the track: one appears at once
const int   MAX_PENGUINS = 30;				// ...made up if nobody is at home
const int   MAX_OUT_PER_HOUSE = 3;			// fishing at the same time
const float GO_OUT_INTERVAL = 6.0f;			// a penguin goes fishing every 6-10 s
const float FISH_TIME = 10.0f;
const float GROUND_WALK_SPEED = 7.0f;		// walking to and from the fishing hole
// walking home along the track: slow enough that they're still on their
// way when the train comes around again (so you see them, and go round)
const float WALK_SPEED_MIN = 3.0f;
const float WALK_SPEED = 8.0f;
const float KNOCKED_TIME = 6.0f;			// a knocked over penguin gets up again
const float RECOVER_TIME = 20.0f;			// a penguin that flew off limps home
const float STATION_DISTANCE = 200.0f;		// station is this far before its house

// gas cans and snowmen
const int   NUM_THROWERS = 3;
const int   NUM_KIDNAPPERS = 2;
const int   NUM_BLOCKERS = 2;
const int   MAX_GAS_CANS = 8;				// on the track at the same time
const float THROW_INTERVAL = 7.0f;			// a thrower throws every 7-11 s
const float THROW_TIME = 1.2f;				// a can (or penguin) flies this long
const float THROW_RANGE = 80.0f;			// lands this far along the track at most
// when the train comes close, a thrower aims in front of it, on its lane:
// far enough ahead that there is time to see the can fly and change lanes
const float AMBUSH_REACH = 220.0f;			// how far along the track it can throw then
const float AMBUSH_LEAD = 60.0f;			// lands this much (+0..40) past where the
											// engine will be when it lands
const float SNOWMAN_DISTANCE = 22.0f;		// throwers stand this far from the track
const float SNOWMAN_SPEED = 10.0f;			// the kidnapper walks this fast
const float KIDNAP_WAIT = 4.0f;				// the kidnapper rests 4-8 s between trips
const float TIE_TIME = 3.0f;				// standing on the track, tying
const float BLOCKER_MOVE_TIME = 20.0f;		// the blocker moves to a new place
const float SNOWMAN_KNOCKED_TIME = 15.0f;	// a knocked snowman is away this long
const float THROWER_PACE = 6.0f;			// throwers pace this far back and forth
const float KIDNAPPER_WANDER = 14.0f;		// the kidnapper strolls around its home
const float TIE_RANGE = 150.0f;				// ties penguins this far from its stairway

// snowmen use stairways to get onto the track (and over it); on the
// ground they only walk under the track where it is high enough
const int   NUM_STAIRWAYS = 4;
const float SNOWMAN_CLEARANCE = 15.0f;		// track lower than this is in the way
const float TRACK_HALF_WIDTH = 7.6f;		// from the track center to beside the ties

// points (multiplied by the combo multiplier, except the penalty)
const int   FISH_POINTS = 1;
const int   HOME_POINTS = 5;
const int   SNOWMAN_POINTS = 10;
const int   MISSION_POINTS = 20;
const int   HIT_PENALTY = 5;
const int   GOLDEN_FACTOR = 5;				// a golden penguin home is worth 5 times

// rank thresholds
// (a simple driver that sees everything scores about 60-400, 205 typical)
const int   RANK_S = 480;
const int   RANK_A = 320;
const int   RANK_B = 240;

// combo: good things in a row raise the multiplier
const int   COMBO_STEP = 10;				// +1 multiplier every 10 good things
const int   MAX_MULTIPLIER = 4;
const float COMBO_TIMEOUT = 8.0f;			// nothing good for this long: back to x1

// fish over the lanes
const int   FISH_RUNS = 5;					// rows of fish on the track
const int   FISH_PER_RUN = 8;
const float FISH_SPACING = 4.0f;
// a row that switches lanes leaves this much room between its halves: the
// engine needs LANE_SWITCH_DISTANCE to move over, the rest is time to react
const float FISH_SWITCH_GAP = 28.0f;
const float FISH_RESPAWN = 10.0f;			// an eaten row comes back elsewhere
const int   FRENZY_FACTOR = 3;				// fish frenzy: three times the rows

// empty car crates: the engine picks one up, the train gets a seat longer
const int   NUM_CRATES = 2;
const float CRATE_RESPAWN = 15.0f;

// sounds the game asks for (the window plays them)
enum GameSound {
	SOUND_FISH, SOUND_PICKUP, SOUND_HOME, SOUND_BOOM, SOUND_SNOWMAN, SOUND_HIT,
	SOUND_MISSION, SOUND_EVENT, SOUND_COMBO, SOUND_TICK, SOUND_GAMEOVER, SOUND_CRATE, SOUND_SPLASH,
	SOUND_STREAM,		// quiet running water, gliding over the pool
	NUM_GAME_SOUNDS
};

// missions are made to be done in about a minute; one that takes longer
// than that is swapped for another (no penalty)
const float MISSION_TIME = 60.0f;

// the elements in the slots (Layout.H) change the speed: slowly up lift
// hills, fast down drops. The tower stops the train at the top for a
// moment. On the tilting piece the engine stops at its end; the piece
// waits, tips down (with the train on it), the train hangs there a moment
// and drops. Once the train is off it, the piece tips back up
const float LIFT_SPEED = 0.6f;
const float DROP_SPEED = 1.8f;
const float TOWER_HOLD = 1.5f;
const float TILT_STOP_AT = 18.0f;		// how far onto the piece the engine stops
const float TILT_WAIT = 1.0f;			// standing at the end before it tips
const float TILT_TIME = 1.6f;			// tipping down
const float TILT_HANG = 0.6f;			// hanging nose down before the drop
const float TILT_BACK_TIME = 2.5f;		// tipping back up

// crossing the middle of the figure 8, the elements on the other half are
// swapped for new ones, hidden in a puff of snow
const float SWAP_FOG_TIME = 1.6f;		// how long the puff lasts
const float SWAP_AT = 0.7f;				// the element is swapped this far into it

// a camera the ride forces in the riding view (side view of the train on
// a loop, first person in a tunnel...)
enum ForcedCamera { CAM_FREE, CAM_SIDE, CAM_FIRST, CAM_ABOVE };

// an element waiting to be put in a slot (the window does that: it owns
// the track)
struct SlotSwap {
	int slot;
	int type;
	float at;			// game time
};

// random events
const float EVENT_FIRST = 30.0f;			// the first one starts after 30 s
const float EVENT_GAP = 30.0f;				// then one every 30-40 s
const float EVENT_LENGTH = 15.0f;
const float RAID_INTERVAL = 3.0f;			// snowman raid: throws this often

// it gets harder: by the end of the game
const float END_SPEED_SCALE = 2.6f / 2.0f;	// the train is this much faster
const float END_THROW_INTERVAL = 4.0f;		// throwers throw every 4-6 s
const float END_KIDNAP_FACTOR = 0.5f;		// kidnappers rest half as long

// frozen lakes: center x, center z, radius x, radius z; the fishing holes
// are in their middle
const float LAKES[2][4] = { { -140, 0, 60, 38 }, { 125, 0, 55, 34 } };
const float FISHING_HOLE_RADIUS = 6.0f;

struct Penguin {
	enum State {
		HOME,			// inside its igloo (not drawn)
		TO_POND,		// walking on the ground to the fishing hole
		FISHING,
		FROM_POND,		// walking home with a fish
		CARRIED,		// a snowman has it
		TIED,			// tied onto the track (maybe still flying there)
		KNOCKED,		// knocked over beside the track, gets up again
		RIDING,
		WALKING,		// got off the train, walking home along the track
		RECOVERING		// flew off, limping home (not drawn)
	};

	State state;
	int home;			// which house it lives in (its scarf color)
	float s;			// arc length where it is tied / walking on the track
	int lane;			// -1 = left lane, +1 = right lane
	float timer;		// FISHING / KNOCKED / RECOVERING: seconds left
	float safeUntil;	// WALKING: can't be hit until the engine drove this far
						// (so the train it just got off doesn't run it over)
	float walkSpeed;	// WALKING: world units per second
	Pnt3f pos;			// on the ground (fishing trips)
	Pnt3f target;		// where it is walking on the ground
	float landTime;		// TIED: in the air until then (thrown by a snowman)
	Pnt3f flyFrom;
	bool hasFish;
	bool golden;		// the golden penguin event: worth 5 times at home
};

// a fish floating over a lane
struct Fish {
	float s;
	int lane;
	bool eaten;
	bool passed;		// the engine went by (on the other lane)
};

// a row of fish; FISH_PER_RUN of them, some switch lanes half way
struct FishRun {
	vector<Fish> fish;
	bool active;
	bool frenzy;		// only for the fish frenzy event
	float respawnTime;
};

// a crate with an empty car in it, on a lane
struct Crate {
	float s;
	int lane;
	bool active;
	float respawnTime;
};

// "+5" floating up from where points were made
struct ScorePopup {
	Pnt3f pos;
	int amount;
	bool onScreen;		// no place in the world (missions): near the mission text
	float age;
};

struct Mission {
	enum Type { DELIVER, KNOCK, FISH_STREAK, HOLD_COMBO, NO_BOOM };

	Type type;
	int house;			// DELIVER: which color
	int target;			// how many (or seconds)
	float progress;
	float deadline;		// game time it is swapped for another
};

struct GameEvent {
	enum Type { NONE, BLIZZARD, RAID, GOLDEN, FISH_FRENZY };
};

struct GasCan {
	float s;			// where it lands
	int lane;
	bool exploded;
	float landTime;		// game time it lands (flying before that)
	int thrower;		// which snowman threw it
};

// one leg of a snowman's walk: straight to a point (on the ground, up or
// down a stairway, across the track), or along the track
struct SnowmanLeg {
	enum Kind { POINT, TRACK };

	Kind kind;
	Pnt3f target;		// POINT
	float s;			// TRACK: where to go; POINT: where on the track (if onTrack)
	float offset;		// TRACK: sideways offset to end up at
	bool onTrack;		// POINT: this part is on the track (the train can hit it)
};

// stairs up to the track on both sides, at one place
struct Stairway {
	float s;
	Pnt3f bottom[2];	// [0] left side, [1] right side, on the ground
	Pnt3f top[2];		// beside the ties, at track height
};

struct Snowman {
	enum Type { THROWER, KIDNAPPER, BLOCKER };
	enum State {
		IDLE,			// THROWER always; KIDNAPPER resting at home
		TO_PENGUIN, TO_TRACK, TYING, RETURNING,		// KIDNAPPER's trip
		ON_TRACK,		// BLOCKER
		KNOCKED			// hit by the engine, away for a while
	};

	Type type;
	State state;
	float s;			// THROWER: stands beside the track here;
						// BLOCKER / KIDNAPPER: where it is going on the track
	int side;			// THROWER: which side of the track
	int lane;			// the lane it is going to
	Pnt3f pos;			// where it is (on the ground, stairs or track)
	Pnt3f home;
	Pnt3f facing;
	Pnt3f along;		// THROWER: paces in this direction
	float phase;		// so they don't all move in step

	vector<SnowmanLeg>	path;
	bool onTrack;		// standing on the track: the train can hit it
	float trackS;		// ...here
	float trackOffset;	// ...this far sideways from the center
	float timer;
	float nextThrow;
	float lastThrow;
	int carrying;		// penguin, or -1
	int target;			// penguin it is going for, or -1
};

struct House {
	float s;			// the house is beside the track here
	float stationS;		// its penguins get off here
	int side;			// which side of the track: +1 = right, -1 = left
	int delivered;
	Pnt3f door;			// on the ground below the platform
	Pnt3f pond;			// its fishing hole
	float nextOut;		// game time the next penguin goes fishing
};

// things flying through the air after an explosion or a crash
struct Debris {
	enum Kind { FIRE, SEAT, PENGUIN, SNOWMAN, WATER };

	Kind kind;
	int home;			// PENGUIN: scarf color
	Pnt3f pos;
	Pnt3f vel;
	float spin;
	float age;
};

class CGame {
	public:
		CGame();

		// start a new game on this track (its arc length table must be built)
		void reset(const CTrack& track, unsigned seed);

		// the engine moved from prevS to curS (arc length);
		// dt is the game time that passed (0 when the train is stepped by hand)
		void update(const CTrack& track, float prevS, float curS, float dt);

		// A / D: pick a lane (-1 left, +1 right). If snap, jump there at once
		void setLane(int lane, bool snap);

		// W / S: ride one car further front / back (0 = engine), wrapping around
		void cycleSeat(int dir);

		// which side of the track has more room for something standing at s
		static int roomySide(const CTrack& track, float s);

		// sideways offset of a car (0 = engine) from the track center (world units)
		float carLaneOffset(int car) const;
		// how much a car is turned while changing lanes (degrees, + = nose to the left)
		float carYaw(int car) const;

		int numCars() const;			// engine + seat cars
		int numRiding(int home) const;
		int numDelivered() const;
		int score() const;
		float timeLeft() const;

		// combo multiplier (1..4) and how far to the next step (0..1)
		int multiplier() const;
		float comboProgress() const;

		// how far into the game (0..1), for the difficulty
		float progress() const;
		float speedScale() const;
		// the tilting piece: 1 = sticking out level, 0 = tipped down onto the
		// track below (the track's own shape)
		float pieceTilt() const;

		// five different random elements for the slots
		static void randomElements(unsigned seed, int types[NUM_SLOTS]);
		// the camera the ride forces right now; for CAM_SIDE also the slot
		int forcedCamera(const CTrack& track, int* slot = 0) const;
		// the track's elements were swapped: everything on the track moves
		// along with the track around it
		void trackChanged(const CTrack& before, const CTrack& now);

		// the current mission as text, e.g. "送 2 隻粉紅企鵝回家 1/2"
		std::string missionText() const;
		const char* eventName() const;
		float eventTimeLeft() const;

		// S A B C for a score
		static char rank(int score);

		void showMessage(const std::string& text);

		// events start and end by themselves; these are public for testing
		void startEvent(const CTrack& track, int type);
		void endEvent();

	public:
		vector<Penguin>	penguins;
		vector<GasCan>		gasCans;
		vector<Snowman>		snowmen;
		vector<House>		houses;
		vector<Stairway>	stairways;
		vector<Pnt3f>		trackLine;	// track samples, to walk around it
		vector<int>			seats;		// penguin index in each seat car, -1 = empty
		vector<Debris>		debris;

		// level places on the track (not on the loop or the bridge)
		// where penguins, gas cans and snowmen can be put
		vector<float>		spots;

		int					targetLane;	// -1 or +1
		float				lanePos;	// engine's lane, slides towards targetLane

		// the cars behind follow the engine: remember which lane the engine
		// was in at each distance it drove
		struct LaneSample { float dist; float lane; };
		vector<LaneSample>	laneHistory;
		float				distance;	// total (signed) distance the engine drove
		float				headS;		// where the engine is now
		float				trainSpeed;	// world units per second

		int					cameraSeat;	// 0 = engine, 1..10 = seat car
		float				gameTime;
		bool				over;
		int					hitPenguins;
		int					snowmenHit;

		int					points;
		int					fishEaten;
		int					missionsDone;
		int					comboCount;		// good things since the last miss
		float				lastGood;		// game time of the last good thing
		int					fishStreak;		// fish eaten without missing one

		vector<FishRun>		fishRuns;
		vector<Crate>		crates;
		vector<ScorePopup>	popups;
		vector<int>			sounds;			// GameSound, for the window to play
		float				scoreTime;		// game time the score last went up
		float				zoneSpeed;		// the thrill zones' speed factor
		float				holdUntil;		// the train stands still until then (on the piece)
		float				tiltDownAt;		// game time the piece starts tipping down
		float				tiltUpAt;		// game time it starts tipping back up
		float				splashTime;		// game time of the last splash
		vector<SlotSwap>	swaps;			// elements waiting to be swapped in
		float				fogStart[NUM_SLOTS];	// game time of each slot's last puff
		Mission				mission;
		int					event;			// GameEvent::Type
		float				eventEnd;
		float				nextEvent;

		std::string			message;
		float				messageTime;

		// the best score so far (kept in a file by the window) and whether
		// this game beat it
		int					bestScore;
		bool				newRecord;

		// keep at least MIN_TIED penguins on the track (tests turn it off)
		bool				keepPenguinsTied;

	private:
		float laneAt(float dist) const;
		void recordLane();
		void findSpots(const CTrack& track);
		bool spotFree(float s, float len, bool nearTrainOk = false) const;
		float pickSpot(float len);
		int countTied() const;
		void keepTied(const CTrack& track);
		void board(int penguin);
		void blowUpCar(const CTrack& track, int car, float s);
		void throwGasCan(int snowman, float len);
		bool ambush(int snowman, float len, float reachScale = 1);
		void flyPenguin(int penguin, const Pnt3f& where);

		// scoring
		void good(int basePoints, const Pnt3f& where);	// a good thing: combo + points
		void bad();							// the combo is broken
		void newMission(const CTrack* track = 0);
		void missionStep(Mission::Type type, int house = -1);
		void updateMission(float dt);

		// fish and events
		bool placeFishRun(FishRun& run, const CTrack& track);
		bool placeCrate(Crate& crate, float len);
		void updateCrates(const CTrack& track, float prevS, float curS);
		void updateSlots(const CTrack& track, float prevS, float curS);
		void scheduleSwap(const CTrack& track, int slot);
		float tiltStopS(const CTrack& track, const TrackSlot& slot) const;
		void splash(const CTrack& track, float s);
		float homeWalkSpeed(float len, float walk) const;
		void popup(const Pnt3f& where, int amount, bool onScreen = false);
		void updateFish(const CTrack& track, float prevS, float curS, float dt);
		void updateEvents(const CTrack& track);
		void knockSnowman(Snowman& sm, const Pnt3f& where);

		// walking: plan the legs of a snowman's walk, then follow them
		bool groundClear(const Pnt3f& a, const Pnt3f& b) const;
		void planGround(Snowman& sm, const Pnt3f& from, const Pnt3f& to);
		void planOntoTrack(Snowman& sm, const Pnt3f& from, float s, float offset);
		void planOffTrack(Snowman& sm, float s, const Pnt3f& to);
		bool followPath(const CTrack& track, Snowman& sm, float speed, float dt);
		int closestStairway(float s, float len) const;
		void updatePenguins(const CTrack& track, float dt);
		void updateSnowmen(const CTrack& track, float dt);
		float random();

		unsigned			seed;
		const CTrack*		lastTrack;		// for the mission deadline
};

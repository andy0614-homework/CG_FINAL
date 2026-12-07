/************************************************************************
     File:        Layout.H

     Comment:     The default track of the game: a figure 8 where the
                  penguins live (with a loop at the east end), and five
                  straight "slots" on it. Each slot holds one of 20
                  coaster elements (a loop, a corkscrew, a tunnel, a
                  tilting piece of track...); the game swaps them for
                  other ones while the train is on the other half of the
                  figure 8, so the ride keeps changing.

                  Every element starts and ends the same way, so the
                  track around a slot is the same whatever is in it; only
                  its length changes.

*************************************************************************/
#pragma once

#include <vector>
#include "Utilities/Pnt3f.H"

class ControlPoint;

enum ElementType {
	EL_CAMEL,			// one big hump
	EL_BUNNY,			// three small humps
	EL_DIP,				// down into a trench and up again
	EL_LOOP,			// a vertical loop
	EL_ROLL,			// the cars roll all the way around the track
	EL_CORKSCREW,
	EL_OVERBANK,		// a turn banked over 90 degrees
	EL_S_CURVE,
	EL_HELIX_DOWN,		// up, then a full turn down
	EL_HELIX_UP,		// a full turn up, then down
	EL_WAVE,			// leaning left and right
	EL_ICE_CAVE,		// tunnel through an ice cave
	EL_SAKURA_ARCH,		// tunnel of cherry blossom arches
	EL_SPLASH,			// through a pool
	EL_TILT,			// up onto a piece that sticks out, which tips down
	EL_JUMP,			// over a gap in the track
	EL_ICICLES,			// low through a forest of icicles
	EL_AVALANCHE,		// snow comes down beside the track
	EL_TOWER,			// up a tower, a stop, then straight down
	EL_SLALOM,
	NUM_ELEMENTS
};
const int NUM_SLOTS = 5;

// where an element is on the track; control points [first, first + count)
struct TrackSlot {
	int type;
	int first, count;
	Pnt3f entry;		// where it starts (on the penguin track's height)
	Pnt3f forward;		// along the slot (level)
	Pnt3f outward;		// sideways, away from the middle of the figure 8

	float u0() const { return first - 1.0f; }			// the entry point
	float u1() const { return (float)(first + count); }	// the exit point
	float at(float i) const { return first + i; }		// u of a place in the element
	// a point given in the slot's own frame (along, up, outward)
	Pnt3f local(float along, float up, float out) const;
};

// what is special about each element; places are given as offsets from
// the slot's first control point (TrackSlot::at), unused ones are < -50
struct ElementInfo {
	const char* name;
	float liftEnd;					// slowly up to here (from the start)
	float dropStart, dropEnd;		// fast from here to here
	float hold;						// the train stops here for a moment (the tower)
	float pivot, pieceEnd;			// the tilting piece
	float tunnel[2];				// a tunnel: seen in first person
	float pool[2];					// water just under the track
	float gap[2];					// no track here (the jump)
	float deco[2];					// where the trench / icicles / avalanche are
	float side[2];					// the side camera looks at the train here
	float firstPerson[2];			// then first person here
	float sideCam[3];				// side camera: along, up, outward (slot frame)
};
const ElementInfo& elementInfo(int type);

// the default track with these elements in its slots (editor: EDITOR_ELEMENTS)
void buildDefaultTrack(const int types[NUM_SLOTS], std::vector<ControlPoint>& points,
					   std::vector<TrackSlot>& slots, float dividers[2]);
extern const int EDITOR_ELEMENTS[NUM_SLOTS];

// the two places where the figure 8 crosses itself split it into halves:
// slots 0, 1 are on the first half, 2, 3, 4 on the second
int slotHalf(int slot);

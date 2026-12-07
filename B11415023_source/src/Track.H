/************************************************************************
     File:        Track.H

     Author:     
                  Michael Gleicher, gleicher@cs.wisc.edu
     Modifier
                  Yu-Chi Lai, yu-chi@cs.wisc.edu
     
     Comment:     Container for the "World"

						This provides a container for all of the "stuff" 
						in the world.

						It could have been all global variables, or it could 
						have just been
						contained in the window. The advantage of doing it 
						this way is that
						we might have multiple windows looking at the same 
						world. But, I don't	think we'll actually do that.

						See the readme for commentary on code style

     Platform:    Visio Studio.Net 2003/2005

*************************************************************************/
#pragma once

#include <vector>

using std::vector; // avoid having to say std::vector all of the time

// make use of other data structures from this project
#include "ControlPoint.H"
#include "Layout.H"

// these match the order of the entries in the spline browser (1-based)
enum SplineType { SPLINE_LINEAR = 1, SPLINE_CARDINAL = 2, SPLINE_BSPLINE = 3, SPLINE_C2 = 4 };

// a coordinate system that moves along with the curve
struct TrackFrame {
	Pnt3f pos;
	Pnt3f forward;	// tangent of the curve
	Pnt3f up;		// interpolated from the control point orientations
	Pnt3f right;
};

class CTrack {
	public:		
		// Constructor
		CTrack();

	public:
		// when we want to clear the control points, we really "reset" them 
		// to have 4 default positions (since we should never have fewer
		// than 4 points)
		void resetPoints();


		// read and write to files
		void readPoints(const char* filename);
		void writePoints(const char* filename);

		// evaluate the curve at parameter u (wraps around, the track is a loop)
		Pnt3f evalPos(float u) const;
		TrackFrame frameAtU(float u) const;
		TrackFrame frameAtS(float s) const;

		// arc-length parameterization - a table that maps u to arc length
		// needs to be rebuilt whenever the points or the spline type change
		void buildArcTable();
		float uToS(float u) const;
		float sToU(float s) const;

		float wrapU(float u) const;
		float wrapS(float s) const;

		// the default track's slots (none on other tracks, or once points
		// were added or deleted)
		bool hasSlots() const;
		// put these elements in the slots (rebuilds the arc length table)
		void setElements(const int types[NUM_SLOTS]);
		// the slot u is in (or near: margin past both ends), -1 if none
		int slotAt(float u, float margin = 0) const;
		// the slot holding this element, -1 if none
		int slotOf(int type) const;
		// after setElements: where parameter u of the track before is now
		// (the track outside the slots doesn't move, only its u shifts)
		float remapU(float uBefore, const vector<TrackSlot>& slotsBefore) const;

		// Interpolating C2 (the 4th spline type): a cubic B-spline whose control
		// polygon Q is solved so that the curve passes through every control
		// point:  (Q[i-1] + 4 Q[i] + Q[i+1]) / 6 = P[i]  (cyclic system)
		void updateInterp();
		// direct manipulation: move the curve at parameter u by delta. The 4
		// polygon points that shape it move by delta * b_j / sum(b^2), so the
		// curve at u moves by exactly delta, then the control points that are
		// passed through are recomputed. Only for SPLINE_C2.
		void dragCurve(float u, const Pnt3f& delta);
		// the parameter of the curve point nearest to a ray (and how far it is)
		float closestU(const Pnt3f& origin, const Pnt3f& dir, float& dist) const;

	private:
		vector<Pnt3f> ipos, iorient;	// the B-spline polygon of SPLINE_C2
		void solveInterp(const vector<Pnt3f>& P, vector<Pnt3f>& Q) const;
		// blend the 4 control points around parameter u with the spline weights
		Pnt3f blend(float u, bool useOrient) const;

	public:
		// rather than have generic objects, we make a special case for these few
		// objects that we know that all implementations are going to need and that
		// we're going to have to handle specially
		vector<ControlPoint> points;

		//###################################################################
		// TODO: you might want to do this differently
		//###################################################################
		// the state of the train - basically, all I need to remember is where
		// it is in parameter space
		float trainU;

		int splineType;			// one of SplineType
		float tension;			// for the cardinal cubic

		vector<float> arcTable;	// arc length at u = k / ARC_SAMPLES
		float totalLength;

		bool slotted;				// the default track (with its slots)
		vector<TrackSlot> slots;
		size_t slottedPoints;		// how many points it has (editing changes that)
		float dividers[2];			// u where the figure 8 crosses itself
};
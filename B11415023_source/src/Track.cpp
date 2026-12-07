/************************************************************************
     File:        Track.cpp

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

#include "Track.H"

#include <FL/fl_ask.h>

#include <math.h>
#include <algorithm>

// number of samples per curve segment in the arc length table
static const int ARC_SAMPLES = 100;

//****************************************************************************
//
// * Constructor
//============================================================================
CTrack::
CTrack() : trainU(0), splineType(SPLINE_BSPLINE), tension(0.5f), totalLength(0), slotted(false),
		   slottedPoints(0)
//============================================================================
{
	resetPoints();
	buildArcTable();
}

//****************************************************************************
//
// * provide a default set of points
//============================================================================
void CTrack::
resetPoints()
//============================================================================
{
	// a figure 8 (the second pass crosses over on a bridge) with a loop at
	// the east end, and five slots holding coaster elements (see Layout.H);
	// the editor always shows the same ones, the game swaps them around
	setElements(EDITOR_ELEMENTS);

	// we had better put the train back at the start of the track...
	trainU = 0.0;
}

//****************************************************************************
//
// * the slots of the default track
//============================================================================
bool CTrack::
hasSlots() const
{
	return slotted && points.size() == slottedPoints;
}

void CTrack::
setElements(const int types[NUM_SLOTS])
{
	buildDefaultTrack(types, points, slots, dividers);
	slotted = true;
	slottedPoints = points.size();
	buildArcTable();
}

int CTrack::
slotAt(float u, float margin) const
{
	if (!hasSlots())
		return -1;
	u = wrapU(u);
	for (size_t k = 0; k < slots.size(); ++k)
		if (u > slots[k].u0() - margin && u < slots[k].u1() + margin)
			return (int)k;
	return -1;
}

int CTrack::
slotOf(int type) const
{
	if (!hasSlots())
		return -1;
	for (size_t k = 0; k < slots.size(); ++k)
		if (slots[k].type == type)
			return (int)k;
	return -1;
}

float CTrack::
remapU(float uBefore, const vector<TrackSlot>& slotsBefore) const
{
	// count the control points added (or removed) by the slots before u;
	// inside a slot, stretch it over the new one
	float shift = 0;
	for (size_t k = 0; k < slotsBefore.size() && k < slots.size(); ++k) {
		const TrackSlot& was = slotsBefore[k];
		const TrackSlot& now = slots[k];
		if (uBefore >= was.u1())
			shift = (float)(now.u1() - was.u1());
		else if (uBefore > was.u0())
			return now.u0() + (uBefore - was.u0()) * (now.u1() - now.u0()) / (was.u1() - was.u0());
		else
			break;
	}
	return wrapU(uBefore + shift);
}

//****************************************************************************
//
// * Handy utility to break a string into a list of words
//============================================================================
void breakString(char* str, std::vector<const char*>& words) 
//============================================================================
{
	// start with no words
	words.clear();

	// scan through the string, starting at the beginning
	char* p = str;

	// stop when we hit the end of the string
	while(*p) {
		// skip over leading whitespace - stop at the first character or end of string
		while (*p && *p<=' ') p++;

		// now we're pointing at the first thing after the spaces
		// make sure its not a comment, and that we're not at the end of the string
		// (that's actually the same thing)
		if (! (*p) || *p == '#')
		break;

		// so we're pointing at a word! add it to the word list
		words.push_back(p);

		// now find the end of the word
		while(*p > ' ') p++;	// stop at space or end of string

		// if its ethe end of the string, we're done
		if (! *p) break;

		// otherwise, turn this space into and end of string (to end the word)
		// and keep going
		*p = 0;
		p++;
	}
}

//****************************************************************************
//
// * The file format is simple
//   first line: an integer with the number of control points
//	  other lines: one line per control point
//   either 3 (X,Y,Z) numbers on the line, or 6 numbers (X,Y,Z, orientation)
//============================================================================
void CTrack::
readPoints(const char* filename)
//============================================================================
{
	FILE* fp = fopen(filename,"r");
	if (!fp) {
		fl_alert("Can't Open File!\n");
	} 
	else {
		char buf[512];

		// first line = number of points
		fgets(buf,512,fp);
		size_t npts = (size_t) atoi(buf);

		if( (npts<4) || (npts>65535)) {
			fl_alert("Illegal Number of Points Specified in File");
		} else {
			points.clear();
			// get lines until EOF or we have enough points
			while( (points.size() < npts) && fgets(buf,512,fp) ) {
				Pnt3f pos,orient;
				vector<const char*> words;
				breakString(buf,words);
				if (words.size() >= 3) {
					pos.x = (float) strtod(words[0],0);
					pos.y = (float) strtod(words[1],0);
					pos.z = (float) strtod(words[2],0);
				} else {
					pos.x=0;
					pos.y=0;
					pos.z=0;
				}
				if (words.size() >= 6) {
					orient.x = (float) strtod(words[3],0);
					orient.y = (float) strtod(words[4],0);
					orient.z = (float) strtod(words[5],0);
				} else {
					orient.x = 0;
					orient.y = 1;
					orient.z = 0;
				}
				orient.normalize();
				points.push_back(ControlPoint(pos,orient));
			}
		}
		fclose(fp);
	}
	trainU = 0;
	slotted = false;		// the slots only fit the default track
}

//****************************************************************************
//
// * write the control points to our simple format
//============================================================================
void CTrack::
writePoints(const char* filename)
//============================================================================
{
	FILE* fp = fopen(filename,"w");
	if (!fp) {
		fl_alert("Can't open file for writing");
	} else {
		fprintf(fp,"%d\n",points.size());
		for(size_t i=0; i<points.size(); ++i)
			fprintf(fp,"%g %g %g %g %g %g\n",
				points[i].pos.x, points[i].pos.y, points[i].pos.z, 
				points[i].orient.x, points[i].orient.y, points[i].orient.z);
		fclose(fp);
	}
}

//****************************************************************************
//
// * small vector helpers that Pnt3f doesn't have
//============================================================================
static Pnt3f sub(const Pnt3f& a, const Pnt3f& b)
{
	return Pnt3f(a.x - b.x, a.y - b.y, a.z - b.z);
}

static float length(const Pnt3f& a)
{
	return sqrtf(a.x * a.x + a.y * a.y + a.z * a.z);
}

//****************************************************************************
//
// * the 4 basis weights of each spline type at local parameter t
//============================================================================
static void splineWeights(int type, float tension, float t, float w[4])
//============================================================================
{
	float t2 = t * t;
	float t3 = t2 * t;
	switch (type) {
		case SPLINE_LINEAR:
			w[0] = 0;
			w[1] = 1 - t;
			w[2] = t;
			w[3] = 0;
			break;
		case SPLINE_CARDINAL: {
			float s = tension;
			w[0] = -s * t + 2 * s * t2 - s * t3;
			w[1] = 1 + (s - 3) * t2 + (2 - s) * t3;
			w[2] = s * t + (3 - 2 * s) * t2 + (s - 2) * t3;
			w[3] = -s * t2 + s * t3;
			break;
		}
		default:	// cubic B-spline (also under the interpolating C2)
			w[0] = (1 - t) * (1 - t) * (1 - t) / 6;
			w[1] = (3 * t3 - 6 * t2 + 4) / 6;
			w[2] = (-3 * t3 + 3 * t2 + 3 * t + 1) / 6;
			w[3] = t3 / 6;
			break;
	}
}

//****************************************************************************
//
// * keep parameters inside [0, n) and arc lengths inside [0, length)
//============================================================================
float CTrack::
wrapU(float u) const
//============================================================================
{
	float n = static_cast<float>(points.size());
	u = fmodf(u, n);
	if (u < 0) u += n;
	return u;
}

float CTrack::
wrapS(float s) const
{
	if (totalLength <= 0) return 0;
	s = fmodf(s, totalLength);
	if (s < 0) s += totalLength;
	return s;
}

//****************************************************************************
//
// * segment i goes from point i to point i+1 (for the cubics,
//   points i-1 and i+2 are used as well)
//============================================================================
Pnt3f CTrack::
blend(float u, bool useOrient) const
//============================================================================
{
	int n = (int)points.size();
	u = wrapU(u);
	int i = (int)floorf(u);
	float w[4];
	splineWeights(splineType, tension, u - i, w);

	Pnt3f r(0, 0, 0);
	bool interp = splineType == SPLINE_C2 && (int)ipos.size() == n;
	for (int k = 0; k < 4; ++k) {
		int idx = (i + k - 1 + n) % n;
		if (interp)
			r = r + w[k] * (useOrient ? iorient[idx] : ipos[idx]);
		else
			r = r + w[k] * (useOrient ? points[idx].orient : points[idx].pos);
	}
	return r;
}

Pnt3f CTrack::
evalPos(float u) const
{
	return blend(u, false);
}

//****************************************************************************
//
// * forward is the tangent, up comes from the control point orientations
//   (so loops work), and right/up are made orthogonal to forward
//============================================================================
TrackFrame CTrack::
frameAtU(float u) const
//============================================================================
{
	const float e = 0.001f;
	TrackFrame f;
	f.pos = blend(u, false);
	f.forward = sub(blend(u + e, false), blend(u - e, false));
	f.forward.normalize();

	Pnt3f upHint = blend(u, true);
	upHint.normalize();
	f.right = f.forward * upHint;
	if (length(f.right) < 1e-4f)	// track points straight along the orientation
		f.right = f.forward * Pnt3f(0, 0, 1);
	f.right.normalize();
	f.up = f.right * f.forward;
	return f;
}

TrackFrame CTrack::
frameAtS(float s) const
{
	return frameAtU(sToU(s));
}

//****************************************************************************
//
// * sample the curve densely and accumulate the lengths of the line segments
//============================================================================
void CTrack::
buildArcTable()
//============================================================================
{
	updateInterp();
	int total = (int)points.size() * ARC_SAMPLES;
	arcTable.resize(total + 1);
	arcTable[0] = 0;
	Pnt3f prev = blend(0, false);
	for (int k = 1; k <= total; ++k) {
		Pnt3f p = blend((float)k / ARC_SAMPLES, false);
		arcTable[k] = arcTable[k - 1] + length(sub(p, prev));
		prev = p;
	}
	totalLength = arcTable[total];
}

float CTrack::
uToS(float u) const
{
	int total = (int)arcTable.size() - 1;
	float x = wrapU(u) * ARC_SAMPLES;
	int k = (std::min)((int)x, total - 1);
	return arcTable[k] + (x - k) * (arcTable[k + 1] - arcTable[k]);
}

float CTrack::
sToU(float s) const
{
	int total = (int)arcTable.size() - 1;
	s = wrapS(s);
	int k = (int)(std::upper_bound(arcTable.begin(), arcTable.end(), s) - arcTable.begin()) - 1;
	k = (std::max)(0, (std::min)(k, total - 1));
	float seg = arcTable[k + 1] - arcTable[k];
	float f = (seg > 0) ? (s - arcTable[k]) / seg : 0;
	return (k + f) / ARC_SAMPLES;
}

//****************************************************************************
//
// * Interpolating C2 curve: solve the cyclic tridiagonal system
//   Q[i-1] + 4 Q[i] + Q[i+1] = 6 P[i]. It is diagonally dominant, so a few
//   Gauss-Seidel sweeps converge (the error halves every sweep)
//============================================================================
void CTrack::
solveInterp(const vector<Pnt3f>& P, vector<Pnt3f>& Q) const
//============================================================================
{
	int n = (int)P.size();
	Q = P;
	for (int sweep = 0; sweep < 40; ++sweep)
		for (int i = 0; i < n; ++i)
			Q[i] = (1.0f / 4) * (6.0f * P[i] + (-1.0f) * (Q[(i + n - 1) % n] + Q[(i + 1) % n]));
}

void CTrack::
updateInterp()
{
	if (splineType != SPLINE_C2) {
		ipos.clear();
		iorient.clear();
		return;
	}
	vector<Pnt3f> P, O;
	for (size_t i = 0; i < points.size(); ++i) {
		P.push_back(points[i].pos);
		O.push_back(points[i].orient);
	}
	solveInterp(P, ipos);
	solveInterp(O, iorient);
}

void CTrack::
dragCurve(float u, const Pnt3f& delta)
{
	if (splineType != SPLINE_C2)
		return;
	updateInterp();
	int n = (int)points.size();
	u = wrapU(u);
	int i = (int)floorf(u);
	float w[4];
	splineWeights(SPLINE_BSPLINE, tension, u - i, w);
	float sum = 0;
	for (int k = 0; k < 4; ++k)
		sum += w[k] * w[k];
	for (int k = 0; k < 4; ++k)
		ipos[(i + k - 1 + n) % n] = ipos[(i + k - 1 + n) % n] + (w[k] / sum) * delta;
	// the points the curve passes through follow from the polygon
	for (int k = -1; k < 5; ++k) {
		int j = (i + k - 1 + 2 * n) % n;
		points[j].pos = (1.0f / 6) * (ipos[(j + n - 1) % n] + 4 * ipos[j] + ipos[(j + 1) % n]);
	}
}

float CTrack::
closestU(const Pnt3f& origin, const Pnt3f& dir, float& dist) const
{
	float best = 1e30f, bestU = 0;
	int total = (int)points.size() * 8;
	for (int k = 0; k < total; ++k) {
		float u = (float)k / 8;
		Pnt3f d = blend(u, false) + (-1.0f) * origin;
		float along = d.x * dir.x + d.y * dir.y + d.z * dir.z;
		if (along < 0)
			continue;
		Pnt3f off = d + (-along) * dir;
		float dd = length(off) / (along + 1.0f);	// angle: grabbing is easier up close
		if (dd < best) {
			best = dd;
			bestU = u;
		}
	}
	dist = best;
	return bestU;
}

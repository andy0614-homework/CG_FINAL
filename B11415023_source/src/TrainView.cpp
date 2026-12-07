/************************************************************************
     File:        TrainView.cpp

     Author:     
                  Michael Gleicher, gleicher@cs.wisc.edu

     Modifier
                  Yu-Chi Lai, yu-chi@cs.wisc.edu
     
     Comment:     
						The TrainView is the window that actually shows the 
						train. Its a
						GL display canvas (Fl_Gl_Window).  It is held within 
						a TrainWindow
						that is the outer window with all the widgets. 
						The TrainView needs 
						to be aware of the window - since it might need to 
						check the widgets to see how to draw

	  Note:        we need to have pointers to this, but maybe not know 
						about it (beware circular references)

     Platform:    Visio Studio.Net 2003/2005

*************************************************************************/

#include <iostream>
#include <math.h>
#include <algorithm>
#include <vector>
#include <Fl/fl.h>

// we will need OpenGL, and OpenGL needs windows.h
#include <windows.h>
//#include "GL/gl.h"
#include <glad/glad.h>
#include <glm/glm.hpp>
#include "GL/glu.h"
#include <map>
#include <time.h>
#include <FL/Fl_PNG_Image.H>
#include <FL/x.H>
#include <string>
#include <functional>

#include "TrainView.H"

// the renderer of the frame being drawn (for the photo-scanned models)
static Renderer* gRenderer = nullptr;
#include "AssetPath.H"

extern std::wstring gameFontNameW;		// main.cpp: the font that was found
#include "TrainWindow.H"
#include "Utilities/3DUtils.H"

using std::vector;


#ifdef EXAMPLE_SOLUTION
#	include "TrainExample/TrainExample.H"
#endif

// the color of the sky at the horizon; fog fades distant things into it
static const GLfloat HORIZON[4] = { 0.96f, 0.88f, 0.80f, 1.0f };		// warm afternoon haze

static void drawBoxAt(float x, float y, float z, float w, float h, float d);

// track and train sizes
static const float RAIL_GAUGE = 1.6f;		// lane center to each rail
static const float RAIL_WIDTH = 0.4f;
static const float RAIL_BOTTOM = 0.4f;		// rails sit on top of the ties
static const float RAIL_TOP = 0.8f;		// cars and penguins stand here
static const int SAMPLES_PER_SEGMENT = 40;	// even sampling of the curve for drawing
static const float TRUCK_OFFSET = 2.3f;		// the trucks (wheels) are this far from a car's middle
static const float TRUCK_HEIGHT = 0.6f;		// and lift the car this much


// rotate v around the unit axis a by angle (radians)
static Pnt3f rotateAround(const Pnt3f& v, const Pnt3f& a, float angle)
{
	float c = cosf(angle), s = sinf(angle);
	float dot = a.x * v.x + a.y * v.y + a.z * v.z;
	return c * v + s * (a * v) + ((1 - c) * dot) * a;
}
static void drawEllipsoid(float x, float y, float z, float sx, float sy, float sz);

// unit quaternions {w, x, y, z} for looking around with the right mouse:
// no yaw / pitch angles, so no angle it gets stuck at
static void quatAxis(float q[4], float ax, float ay, float az, float angle)
{
	float s = sinf(angle / 2);
	q[0] = cosf(angle / 2);
	q[1] = ax * s;
	q[2] = ay * s;
	q[3] = az * s;
}
static void quatMul(const float a[4], const float b[4], float out[4])
{
	float r[4] = {
		a[0] * b[0] - a[1] * b[1] - a[2] * b[2] - a[3] * b[3],
		a[0] * b[1] + a[1] * b[0] + a[2] * b[3] - a[3] * b[2],
		a[0] * b[2] - a[1] * b[3] + a[2] * b[0] + a[3] * b[1],
		a[0] * b[3] + a[1] * b[2] - a[2] * b[1] + a[3] * b[0] };
	float l = sqrtf(r[0] * r[0] + r[1] * r[1] + r[2] * r[2] + r[3] * r[3]);
	for (int i = 0; i < 4; ++i)
		out[i] = r[i] / l;
}
// rotate (x, y, z) by q
static void quatRotate(const float q[4], float v[3])
{
	float qv[4] = { 0, v[0], v[1], v[2] }, conj[4] = { q[0], -q[1], -q[2], -q[3] }, t[4], r[4];
	// (not normalized on the way: quatMul normalizes, so do it by hand)
	t[0] = q[0] * qv[0] - q[1] * qv[1] - q[2] * qv[2] - q[3] * qv[3];
	t[1] = q[0] * qv[1] + q[1] * qv[0] + q[2] * qv[3] - q[3] * qv[2];
	t[2] = q[0] * qv[2] - q[1] * qv[3] + q[2] * qv[0] + q[3] * qv[1];
	t[3] = q[0] * qv[3] + q[1] * qv[2] - q[2] * qv[1] + q[3] * qv[0];
	r[1] = t[0] * conj[1] + t[1] * conj[0] + t[2] * conj[3] - t[3] * conj[2];
	r[2] = t[0] * conj[2] - t[1] * conj[3] + t[2] * conj[0] + t[3] * conj[1];
	r[3] = t[0] * conj[3] + t[1] * conj[2] - t[2] * conj[1] + t[3] * conj[0];
	v[0] = r[1];
	v[1] = r[2];
	v[2] = r[3];
}
static GLUquadric* quadric();
static void drawLantern(bool doingShadows, float x, float y, float z, const GLubyte* color);

// cherry blossom pinks
static const GLubyte BLOSSOM_COLORS[4][3] = {
	{ 255, 183, 206 }, { 255, 160, 190 }, { 250, 208, 222 }, { 255, 140, 175 } };


//************************************************************************
//
// * Constructor to set up the GL window
//========================================================================
TrainView::
TrainView(int x, int y, int w, int h, const char* l) 
	: Fl_Gl_Window(x,y,w,h,l)
//========================================================================
{
	// multisampling smooths the rails and ties, so they don't shimmer while moving
	int m = FL_RGB|FL_ALPHA|FL_DOUBLE | FL_STENCIL;
	mode(can_do(m | FL_MULTISAMPLE) ? (m | FL_MULTISAMPLE) : m);

	camValid = false;
	camCar = 0;
	camPull = 0;
	camLoop = 0;
	thirdPerson = true;
	drone = false;
	droneHome = false;
	droneOverview = false;
	droneHomePitch = -89;
	forcedCamera = CAM_FREE;
	lastCamValid = false;
	blendStart = -1;
	lastPuff = 0;
	camBlendTime = 0.9f;
	sideScale = 1;
	aboveMode = 1;
	droneYaw = dronePitch = 0;
	tourStep = -1;
	tourStart = 0;
	showKeys = false;
	captured = false;
	lookQ[0] = 1;
	lookQ[1] = lookQ[2] = lookQ[3] = 0;
	looking = false;
	lookX = lookY = 0;
	retryX = retryY = retryW = retryH = 0;
	selectedCube = -1;		// nothing selected yet
	groundList = 0;
	perfLevel = 0;
	perfLast = 0;
	perfAvg = 0.016;
	perfCount = 0;
	sketching = false;
	grabbing = false;
	grabU = 0;

	resetArcball();
}

//************************************************************************
//
// * Reset the camera to look at the world
//========================================================================
void TrainView::
resetArcball()
//========================================================================
{
	// Set up the camera to look at the world
	// these parameters might seem magical, and they kindof are
	// a little trial and error goes a long way
	arcball.setup(this, 40, 480, .2f, .4f, 0);
}

//************************************************************************
//
// * FlTk Event handler for the window
//########################################################################
// TODO: 
//       if you want to make the train respond to other events 
//       (like key presses), you might want to hack this.
//########################################################################
//========================================================================
int TrainView::handle(int event)
{
	// the game gets the events first (the tour, its keys, looking around)
	if (tw->gameMode) {
		int used = handleGame(event);
		if (used)
			return used;
	}

	// see if the ArcBall will handle the event - if it does,
	// then we're done
	// note: the arcball only gets the event if we're in world view
	if (tw->worldCam->value())
		if (arcball.handle(event))
			return 1;

	// remember what button was used
	static int last_push;

	switch(event) {
		// Mouse button being pushed event
		case FL_PUSH:
		if (Fl::event_button() == FL_LEFT_MOUSE && (Fl::event_state() & FL_SHIFT) && !tw->gameMode) {
			// a stone into the water (for the wave equation)
			make_current();
			glMatrixMode(GL_PROJECTION);
			glLoadIdentity();
			setProjection();
			double r1x, r1y, r1z, r2x, r2y, r2z;
			getMouseLine(r1x, r1y, r1z, r2x, r2y, r2z);
			double dy = r2y - r1y;
			if (fabs(dy) > 1e-6) {
				double t = (Renderer::WATER_LEVEL - r1y) / dy;
				float x = (float)(r1x + t * (r2x - r1x)), z = (float)(r1z + t * (r2z - r1z));
				if (t > 0 && Renderer::groundHeight(x, z) < Renderer::WATER_LEVEL)
					pendingDrops.push_back(glm::vec4(x, z, 2.5f, -0.6f));
			}
			damage(1);
			return 1;
		}
			last_push = Fl::event_button();
			// if the left button be pushed is left mouse button
			if (last_push == FL_LEFT_MOUSE && !tw->gameMode) {
				if (tw->sketchButton->value()) {
					stroke.clear();
					sketching = true;
					sketchPoint();
					damage(1);
					return 1;
				}
				doPick();
				grabbing = false;
				// no control point under the mouse: with the interpolating C2
				// curve, grab the curve itself
				if (selectedCube < 0 && m_pTrack->splineType == SPLINE_C2) {
					double r1x, r1y, r1z, r2x, r2y, r2z;
					make_current();
					getMouseLine(r1x, r1y, r1z, r2x, r2y, r2z);
					Pnt3f o((float)r1x, (float)r1y, (float)r1z);
					Pnt3f d((float)(r2x - r1x), (float)(r2y - r1y), (float)(r2z - r1z));
					d.normalize();
					float dist;
					float u = m_pTrack->closestU(o, d, dist);
					if (dist < 0.03f) {
						grabbing = true;
						grabU = u;
					}
				}
				damage(1);
				return 1;
			};
			break;

	   // Mouse button release event
		case FL_RELEASE: // button release
			if (sketching) {
				sketching = false;
				finishSketch();
			}
			grabbing = false;
			damage(1);
			last_push = 0;
			return 1;

		// Mouse button drag event
		case FL_DRAG:

			if (sketching) {
				sketchPoint();
				damage(1);
				break;
			}
			// direct manipulation of the C2 curve
			if (last_push == FL_LEFT_MOUSE && grabbing && m_pTrack->splineType == SPLINE_C2) {
				double r1x, r1y, r1z, r2x, r2y, r2z;
				getMouseLine(r1x, r1y, r1z, r2x, r2y, r2z);
				Pnt3f at = m_pTrack->evalPos(grabU);
				double rx, ry, rz;
				mousePoleGo(r1x, r1y, r1z, r2x, r2y, r2z, at.x, at.y, at.z, rx, ry, rz,
							(Fl::event_state() & FL_CTRL) != 0);
				m_pTrack->dragCurve(grabU, Pnt3f((float)rx - at.x, (float)ry - at.y, (float)rz - at.z));
				damage(1);
				break;
			}

			// Compute the new control point position
			if ((last_push == FL_LEFT_MOUSE) && (selectedCube >= 0)) {
				ControlPoint* cp = &m_pTrack->points[selectedCube];

				double r1x, r1y, r1z, r2x, r2y, r2z;
				getMouseLine(r1x, r1y, r1z, r2x, r2y, r2z);

				double rx, ry, rz;
				mousePoleGo(r1x, r1y, r1z, r2x, r2y, r2z, 
								static_cast<double>(cp->pos.x), 
								static_cast<double>(cp->pos.y),
								static_cast<double>(cp->pos.z),
								rx, ry, rz,
								(Fl::event_state() & FL_CTRL) != 0);

				cp->pos.x = (float) rx;
				cp->pos.y = (float) ry;
				cp->pos.z = (float) rz;
				damage(1);
			}
			break;

		// in order to get keyboard events, we need to accept focus
		case FL_FOCUS:
		case FL_UNFOCUS:
			damage(1);		// the game shows whether it has the keyboard
			return 1;

		// every time the mouse enters this window, aggressively take focus
		case FL_ENTER:	
			// (in the game you click into the view instead)
			if (!tw->gameMode)
				focus(this);
			break;

		case FL_KEYBOARD:
		 		int k = Fl::event_key();
				int ks = Fl::event_state();
				if (k == 'p') {
					// Print out the selected control point information
					if (selectedCube >= 0) 
						printf("Selected(%d) (%g %g %g) (%g %g %g)\n",
								 selectedCube,
								 m_pTrack->points[selectedCube].pos.x,
								 m_pTrack->points[selectedCube].pos.y,
								 m_pTrack->points[selectedCube].pos.z,
								 m_pTrack->points[selectedCube].orient.x,
								 m_pTrack->points[selectedCube].orient.y,
								 m_pTrack->points[selectedCube].orient.z);
					else
						printf("Nothing Selected\n");

					return 1;
				};
				break;
	}

	return Fl_Gl_Window::handle(event);
}

//************************************************************************
//
// * this is the code that actually draws the window
//   it puts a lot of the work into other routines to simplify things
//========================================================================
void TrainView::draw()
{
	if (!glReady) {
		if (!gladLoadGL()) {
			typedef const unsigned char* (WINAPI *GetStringFn)(unsigned int);
			HMODULE gl = GetModuleHandleW(L"opengl32.dll");
			GetStringFn gs = gl ? (GetStringFn)GetProcAddress(gl, "glGetString") : nullptr;
			const char* v = gs ? (const char*)gs(0x1F02) : nullptr;
			wchar_t path[MAX_PATH] = L"?";
			if (gl) GetModuleFileNameW(gl, path, MAX_PATH);
			printf("ERROR: cannot load OpenGL functions (context %p, GL_VERSION %s, opengl32 from %ls)\n",
			       (void*)wglGetCurrentContext(), v ? v : "none", path);
			fflush(stdout);
			throw std::runtime_error("Could not initialize GLAD!");
		}
		glReady = true;
		if (!renderer.init())
			printf("ERROR: renderer initialization failed (see messages above)\n");
	}

	int W = pixel_w(), H = pixel_h();
	glViewport(0, 0, W, H);
	if (captured)
		confineMouse();

	// the curve (and the train view camera) depend on the current spline type
	if (tw->splineBrowser->value())
		m_pTrack->splineType = tw->splineBrowser->value();
	m_pTrack->buildArcTable();
	measureSpeed();

	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	setProjection();

	// remember the camera, to put "+5" popups over things in the HUD
	glGetDoublev(GL_MODELVIEW_MATRIX, viewModel);
	glGetDoublev(GL_PROJECTION_MATRIX, viewProjection);
	glGetIntegerv(GL_VIEWPORT, viewport3d);

	FrameParams fp;
	glGetFloatv(GL_PROJECTION_MATRIX, &fp.cam.proj[0][0]);
	glGetFloatv(GL_MODELVIEW_MATRIX, &fp.cam.view[0][0]);
	glm::mat4 inv = glm::inverse(fp.cam.view);
	fp.cam.pos = glm::vec3(inv[3]);
	fp.cam.ortho = tw->topCam->value() != 0;
	if (fp.cam.ortho) fp.cam.pos += glm::vec3(inv[2]) * 500.0f;
	fp.time = viewClock();
	fp.topView = fp.cam.ortho;
	fp.arcLength = tw->arcLength->value() != 0;
	fp.selected = selectedCube;
	// the editor uses the renderer's own steel track and train; the game
	// (two lanes, moving pieces, many cars) keeps the old drawing code
	fp.ownTrack = !tw->gameMode;
	fp.showPoints = fp.ownTrack && !tw->trainCam->value();
	fp.trainS = m_pTrack->uToS(m_pTrack->trainU);
	fp.waveMode = tw->waterHeight->value() ? 1 : tw->waterWave->value() ? 2 : 0;
	fp.planarReflection = tw->waterScene->value() != 0;
	fp.caustics = tw->waterCaustics->value() != 0;
	fp.waveScale = (float)tw->waveHeight->value();
	pickQuality();
	fp.quality = tw->qualLow->value() ? 0 : tw->qualMed->value() ? 1 : 2;
	if (tw->gameMode && tw->m_Game.event == GameEvent::BLIZZARD)
		fp.fogScale = 14.0f;		// the tropical downpour closes in
	{
		Pnt3f hp, hd;
		fp.headOn = headlight(hp, hd);
		if (fp.headOn && !tw->gameMode) {
			// the editor's train is the renderer's: light from its front
			Frame f = Renderer::carFrame(*m_pTrack, fp.trainS, 0);
			glm::vec3 p = f.pos + f.up * (1.2f * Renderer::TRAIN_SCALE) + f.fwd * (1.6f * Renderer::TRAIN_SCALE);
			glm::vec3 d = glm::normalize(f.fwd - 0.25f * f.up);
			hp = Pnt3f(p.x, p.y, p.z);
			hd = Pnt3f(d.x, d.y, d.z);
		}
		fp.headPos = glm::vec3(hp.x, hp.y, hp.z);
		fp.headDir = glm::vec3(hd.x, hd.y, hd.z);
	}

	// pushes into the wave equation: clicks, and the train when it skims the water
	fp.drops.swap(pendingDrops);
	pendingDrops.clear();
	if (fp.waveMode == 2 && m_pTrack->points.size() >= 4) {
		TrackFrame f = m_pTrack->frameAtS(fp.trainS);
		float above = f.pos.y - Renderer::WATER_LEVEL;
		bool overWater = Renderer::groundHeight(f.pos.x, f.pos.z) < Renderer::WATER_LEVEL - 0.3f;
		if (overWater && above < 4.5f && tw->runButton->value())
			fp.drops.push_back(glm::vec4(f.pos.x, f.pos.z, 3.0f, -0.12f * (4.5f - above)));
	}

	gRenderer = &renderer;
	renderer.legacyOpaque = [this](bool) { drawStuff(false); };
	renderer.legacyTransparent = [this]() {
		if (tw->gameMode)
			drawEffects();
	};
	renderer.updateTerrain(tw->terrainButton->value() != 0, *m_pTrack, fp.time);
	renderer.render(*m_pTrack, fp, W, H);

	// 2D overlays on the window
	glUseProgram(0);
	glViewport(0, 0, W, H);
	glMatrixMode(GL_PROJECTION);
	glLoadMatrixd(viewProjection);
	glMatrixMode(GL_MODELVIEW);
	glLoadMatrixd(viewModel);
	glDisable(GL_FOG);
	if (tw->gameMode)
		drawHUD();
	drawCaption();

	if (shotPath && ++frameCount == shotFrames) {
		saveBMP(shotPath, W, H);
		printf("average frame %.1f ms (%.1f fps)\n", lastFrameMs, lastFrameMs > 0 ? 1000.0f / lastFrameMs : 0.0f);
		exit(0);
	}
	if (tw->camTestVariant >= 0)
		tw->captureFrame(w(), h());
}

// quality: at the start from the GPU (gaming GPU: High, else Medium); with
// Auto on, one step down whenever 40 frames in a row average over 45 ms
void TrainView::pickQuality()
{
	static bool first = true;
	if (first && glReady) {
		first = false;
		if (tw->qualAuto->value() && renderer.softwareGL) {		// llvmpipe: the CPU draws
			tw->qualHigh->value(0);
			tw->qualMed->value(0);
			tw->qualLow->value(1);
		} else if (tw->qualAuto->value() && !renderer.discreteGPU) {
			tw->qualHigh->value(0);
			tw->qualMed->value(1);
		}
		printf("quality: %s (%s GPU)\n", tw->qualHigh->value() ? "High" : tw->qualMed->value() ? "Medium" : "Low",
		       renderer.discreteGPU ? "gaming" : "integrated / other");
	}
	LARGE_INTEGER now, freq;
	QueryPerformanceCounter(&now);
	QueryPerformanceFrequency(&freq);
	double t = (double)now.QuadPart / freq.QuadPart;
	static double last = 0, sum = 0;
	static int count = 0;
	double dt = last > 0 ? t - last : 0;
	last = t;
	if (dt <= 0 || dt > 5.0) return;		// paused: do not count
	static int warm = 0;
	if (++warm < 90 && !renderer.softwareGL) return;	// the first frames build the terrain etc.
	sum += dt;
	if (++count < 40) return;
	double avg = sum / count;
	sum = 0; count = 0;
	lastFrameMs = (float)(avg * 1000);
	if (!tw->qualAuto->value() || avg < 0.045) return;
	if (tw->qualHigh->value()) { tw->qualHigh->value(0); tw->qualMed->value(1); printf("slow (%.0f ms): quality Medium\n", avg * 1000); }
	else if (tw->qualMed->value()) { tw->qualMed->value(0); tw->qualLow->value(1); printf("slow (%.0f ms): quality Low\n", avg * 1000); }
}

// write the back buffer as a 24-bit .bmp
void TrainView::saveBMP(const char* path, int W, int H)
{
	std::vector<unsigned char> px((size_t)W * H * 3);
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glReadBuffer(GL_BACK);
	glReadPixels(0, 0, W, H, GL_BGR, GL_UNSIGNED_BYTE, px.data());
	int row = (W * 3 + 3) & ~3;
	unsigned int size = 54 + row * H;
	unsigned char hdr[54] = { 'B', 'M' };
	auto put = [&](int off, unsigned int v) { for (int k = 0; k < 4; ++k) hdr[off + k] = (unsigned char)(v >> (8 * k)); };
	put(2, size); put(10, 54); put(14, 40); put(18, W); put(22, H);
	hdr[26] = 1; hdr[28] = 24;
	FILE* f = fopen(path, "wb");
	if (!f) { printf("cannot write %s\n", path); return; }
	fwrite(hdr, 1, 54, f);
	std::vector<unsigned char> pad(row - W * 3, 0);
	for (int y = 0; y < H; ++y) {
		fwrite(&px[(size_t)y * W * 3], 1, W * 3, f);
		if (!pad.empty()) fwrite(pad.data(), 1, pad.size(), f);
	}
	fclose(f);
	printf("saved %s\n", path);
}

//************************************************************************
//
// * the engine's headlight: a spot light (GL_LIGHT3) at its front, so it
//   really lights up the track, the train and things in front of it.
//   The ground is drawn without lighting, so where the beam hits the
//   ground a soft pool of light is drawn instead
//========================================================================
bool TrainView::
headlight(Pnt3f& pos, Pnt3f& dir) const
{
	if (!tw->headlightButton->value() || tw->topCam->value())
		return false;
	float headS = m_pTrack->uToS(m_pTrack->trainU);
	TrackFrame f = shownFrame(headS);
	float lane = tw->gameMode ? tw->m_Game.carLaneOffset(0) : 0;
	pos = f.pos + lane * f.right + (RAIL_TOP + TRUCK_HEIGHT + 2.4f) * f.up + 3.3f * f.forward;
	dir = f.forward + (-0.3f) * f.up;
	dir.normalize();
	return true;
}

void TrainView::
setupHeadlight()
{
	Pnt3f pos, dir;
	if (!headlight(pos, dir)) {
		glDisable(GL_LIGHT3);
		return;
	}
	GLfloat p[4] = { pos.x, pos.y, pos.z, 1 };
	GLfloat d[3] = { dir.x, dir.y, dir.z };
	GLfloat warm[4] = { 1.0f, 0.92f, 0.65f, 1 };
	GLfloat none[4] = { 0, 0, 0, 1 };
	glLightfv(GL_LIGHT3, GL_POSITION, p);
	glLightfv(GL_LIGHT3, GL_SPOT_DIRECTION, d);
	glLightf(GL_LIGHT3, GL_SPOT_CUTOFF, 28);
	glLightf(GL_LIGHT3, GL_SPOT_EXPONENT, 10);
	glLightfv(GL_LIGHT3, GL_DIFFUSE, warm);
	glLightfv(GL_LIGHT3, GL_AMBIENT, none);
	glLightf(GL_LIGHT3, GL_CONSTANT_ATTENUATION, 0.6f);
	glLightf(GL_LIGHT3, GL_LINEAR_ATTENUATION, 0.012f);
	glEnable(GL_LIGHT3);
}

void TrainView::
drawHeadlightPool()
{
	Pnt3f pos, dir;
	if (!headlight(pos, dir) || dir.y > -0.05f)
		return;
	// the middle of the beam on the ground, stretched along it
	float t = 0;
	while (t < 120 && (pos + t * dir).y > groundY((pos + t * dir).x, (pos + t * dir).z))
		t += 2;
	if (t >= 120)
		return;
	Pnt3f hit = pos + t * dir;
	hit.y = groundY(hit.x, hit.z);
	float r = 2 + t * tanf(28 * 3.14159f / 180);
	float stretch = 1 / (std::max)(0.3f, -dir.y);
	Pnt3f along(dir.x, 0, dir.z);
	along.normalize();
	Pnt3f across(-along.z, 0, along.x);
	float bright = 0.55f * (1 - t / 120);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE);		// adds light
	glDepthMask(GL_FALSE);
	glBegin(GL_TRIANGLE_FAN);
	glColor4f(1, 0.92f, 0.65f, bright);
	glVertex3f(hit.x, hit.y + 0.08f, hit.z);
	for (int k = 0; k <= 32; ++k) {
		float a = k * 2 * 3.14159f / 32;
		Pnt3f q = hit + (r * stretch * 0.6f * cosf(a)) * along + (r * sinf(a)) * across;
		glColor4f(1, 0.92f, 0.65f, 0);
		glVertex3f(q.x, groundY(q.x, q.z) + 0.08f, q.z);
	}
	glEnd();
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
}

//************************************************************************
//
// * smoke from the engine's chimney: puffs that rise, drift, grow and fade
//========================================================================
void TrainView::
drawSmoke()
{
	float now = viewClock();
	bool running = tw->runButton->value() != 0;
	if (running && now - lastPuff > 0.12f) {
		lastPuff = now;
		float headS = m_pTrack->uToS(m_pTrack->trainU);
		TrackFrame f = shownFrame(headS);
		float lane = tw->gameMode ? tw->m_Game.carLaneOffset(0) : 0;
		Puff p;
		p.pos = f.pos + lane * f.right + (RAIL_TOP + TRUCK_HEIGHT + 4.9f) * f.up + 1.6f * f.forward;
		p.born = now;
		p.drift = 0.6f * f.right + Pnt3f(0, 1, 0);
		puffs.push_back(p);
	}
	const float life = 2.6f;
	while (!puffs.empty() && now - puffs.front().born > life)
		puffs.erase(puffs.begin());
	if (puffs.empty())
		return;

	glDisable(GL_LIGHTING);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glDepthMask(GL_FALSE);
	for (size_t i = 0; i < puffs.size(); ++i) {
		float age = (now - puffs[i].born) / life;
		Pnt3f p = puffs[i].pos + (age * 9.0f) * puffs[i].drift;
		float r = 0.4f + 1.5f * age;
		glColor4f(0.62f, 0.62f, 0.64f, 0.28f * (1 - age) * (1 - age));
		glPushMatrix();
		glTranslatef(p.x, p.y, p.z);
		gluSphere(quadric(), r, 10, 6);
		glPopMatrix();
	}
	glDepthMask(GL_TRUE);
	glDisable(GL_BLEND);
	glEnable(GL_LIGHTING);
}

//************************************************************************
//
// * This sets up both the Projection and the ModelView matrices
//   HOWEVER: it doesn't clear the projection first (the caller handles
//   that) - its important for picking
//========================================================================
void TrainView::
setProjection()
//========================================================================
{
	// Compute the aspect ratio (we'll need it)
	float aspect = static_cast<float>(w()) / static_cast<float>(h());

	// the ride takes the riding camera over on some elements (a side view,
	// first person in tunnels and down drops); cut to it, and back
	int forcedSlot = -1;
	int forced = CAM_FREE;
	if (tw->gameMode && tw->trainCam->value() && !drone && !touring())
		forced = tw->m_Game.forcedCamera(*m_pTrack, &forcedSlot);
	if (forced == CAM_ABOVE && aboveMode == 0)
		forced = CAM_SIDE;
	if (forced != forcedCamera) {
		forcedCamera = forced;
		camValid = false;
		// glide from where the camera was to the new one
		if (lastCamValid) {
			blendEye = lastEye;
			blendAt = lastAt;
			blendUp = lastUp;
			blendFov = lastFov;
			blendStart = viewClock();
		}
	}
	lastCamValid = false;		// set again by rideLookAt this frame

	// the tour flies its own camera
	if (tw->gameMode && touring()) {
		Pnt3f eye, target;
		tourCamera(eye, target);
		gluPerspective(50, aspect, .5, 3000);
		glMatrixMode(GL_MODELVIEW);
		glLoadIdentity();
		gluLookAt(eye.x, eye.y, eye.z, target.x, target.y, target.z, 0, 1, 0);
		return;
	}

	// Check whether we use the world camp
	if (tw->worldCam->value() && fixedLook) {
		// --look: a fixed camera (screenshots for the gallery)
		camValid = false;
		glMatrixMode(GL_PROJECTION);
		gluPerspective(50, aspect, 0.5, 3000);
		glMatrixMode(GL_MODELVIEW);
		glLoadIdentity();
		glm::vec3 e = lookEye, c = lookAt;
		if (lookChase) {	// --chase: offset from the front car
			m_pTrack->buildArcTable();
			Frame f = Renderer::carFrame(*m_pTrack, m_pTrack->uToS(m_pTrack->trainU), 0);
			c = f.pos + f.up * 2.0f;
			// offset in the car's own frame (x right, y up, z forward)
			e = c + f.right * lookEye.x + f.up * lookEye.y + f.fwd * lookEye.z;
		}
		gluLookAt(e.x, e.y, e.z, c.x, c.y, c.z, 0, 1, 0);
	}
	else if (tw->worldCam->value()) {
		camValid = false;
		arcball.setProjection(false);
	}
	// Or we use the top cam
	else if (tw->topCam->value()) {
		camValid = false;
		// fit the whole track
		float minX = 1e9f, maxX = -1e9f, minZ = 1e9f, maxZ = -1e9f;
		for (size_t i = 0; i < m_pTrack->points.size(); ++i) {
			const Pnt3f& p = m_pTrack->points[i].pos;
			minX = (std::min)(minX, p.x); maxX = (std::max)(maxX, p.x);
			minZ = (std::min)(minZ, p.z); maxZ = (std::max)(maxZ, p.z);
		}
		float half = (std::max)(maxX - minX, maxZ - minZ) / 2 + 40;
		float wi, he;
		if (aspect >= 1) {
			wi = half;
			he = wi / aspect;
		}
		else {
			he = half;
			wi = he * aspect;
		}

		// Set up the top camera drop mode to be orthogonal and set
		// up proper projection matrix
		glMatrixMode(GL_PROJECTION);
		glOrtho(-wi, wi, -he, he, 200, -200);
		glMatrixMode(GL_MODELVIEW);
		glLoadIdentity();
		glRotatef(-90,1,0,0);
		glTranslatef(-(minX + maxX) / 2, 0, -(minZ + maxZ) / 2);
	} 
	// the game's drone: flies anywhere (arrows, Q / E, right mouse, wheel)
	else if (tw->gameMode && drone) {
		// keys held down move it every frame (shift: faster)
		float yaw = droneYaw * 3.14159265f / 180, pitch = dronePitch * 3.14159265f / 180;
		Pnt3f flat(sinf(yaw), 0, cosf(yaw)), side(-cosf(yaw), 0, sinf(yaw));
		float speed = Fl::event_key(FL_Shift_L) || Fl::event_key(FL_Shift_R) ? 8.0f : 3.0f;
		if (Fl::event_key('w'))		dronePos = dronePos + speed * flat;
		if (Fl::event_key('s'))		dronePos = dronePos + (-speed) * flat;
		if (Fl::event_key('d'))		dronePos = dronePos + speed * side;
		if (Fl::event_key('a'))		dronePos = dronePos + (-speed) * side;
		if (Fl::event_key('q'))		dronePos.y += speed;
		if (Fl::event_key('e'))		dronePos.y = (std::max)(2.0f, dronePos.y - speed);

		// T: glide to droneHomePos at droneHomePitch
		if (droneHome) {
			dronePos = dronePos + 0.08f * (droneHomePos + (-1.0f) * dronePos);
			dronePitch += 0.08f * (droneHomePitch - dronePitch);
			if (fabsf(dronePos.y - droneHomePos.y) < 1 && fabsf(dronePitch - droneHomePitch) < 0.5f)
				droneHome = false;
		}

		Pnt3f dir(cosf(pitch) * sinf(yaw), sinf(pitch), cosf(pitch) * cosf(yaw));
		gluPerspective(70, aspect, .5, 3000);
		glMatrixMode(GL_MODELVIEW);
		glLoadIdentity();
		gluLookAt(dronePos.x, dronePos.y, dronePos.z,
				  dronePos.x + dir.x, dronePos.y + dir.y, dronePos.z + dir.z, 0, 1, 0);
	}
	// the ride's side view: from beside the element, following the train
	else if (forced == CAM_SIDE) {
		const TrackSlot& slot = m_pTrack->slots[forcedSlot];
		const float* c = elementInfo(slot.type).sideCam;
		Pnt3f eye = slot.local(c[0], c[1] * sideScale, c[2] * sideScale);
		// between the engine and the middle of the element, so both are seen
		Pnt3f engine = shownFrame(m_pTrack->uToS(m_pTrack->trainU)).pos;
		Pnt3f middle = slot.local(c[0], c[1] * 0.5f, 0);
		Pnt3f target = 0.65f * engine + 0.35f * middle;
		if (!camValid) {
			sideTarget = target;
			camValid = true;
		}
		sideTarget = sideTarget + 0.25f * (target + (-1.0f) * sideTarget);
		rideLookAt(55, aspect, eye, sideTarget, Pnt3f(0, 1, 0));
	}
	// bird's-eye: above the engine looking straight down (tilt piece hold phase)
	else if (forced == CAM_ABOVE) {
		TrackFrame ef = shownFrame(m_pTrack->uToS(m_pTrack->trainU));
		Pnt3f engine = ef.pos;
		// horizontal forward of the track: used as gluLookAt "up" so the top
		// of the frame shows where the train came from, bottom shows the drop
		Pnt3f fwd(ef.forward.x, 0, ef.forward.z);
		float fl = sqrtf(fwd.x * fwd.x + fwd.z * fwd.z);
		if (fl > 1e-4f) fwd = (1.0f / fl) * fwd;
		else fwd = Pnt3f(1, 0, 0);
		Pnt3f eye2 = engine + Pnt3f(0, 72, 0) + (-8.0f) * fwd;
		if (aboveMode == 2) {
			// slanted: above and behind the train, looking down past its nose
			eye2 = engine + Pnt3f(0, 34, 0) + (-30.0f) * fwd;
			rideLookAt(55, aspect, eye2, engine + 10.0f * fwd, Pnt3f(0, 1, 0));
			return;
		}
		rideLookAt(55, aspect, eye2, engine, fwd);
	}
	// Or the train view: sit on the engine and look along the track
	else {
		// in the game: above and a little behind the chosen seat car,
		// looking forward over it and the cars in front
		// in the editor: at the front of the engine
		// the camera glides from car to car (W / S, a new penguin): it
		// follows a smoothed car number, between two cars on the way
		int car = 0;
		float lane = 0, yaw = 0;
		if (tw->gameMode) {
			car = (std::min)(tw->m_Game.cameraSeat, (int)tw->m_Game.seats.size());
			if (!camValid)
				camCar = (float)car;
			camCar += 0.2f * (car - camCar);
			if (fabsf(camCar - car) < 0.01f)
				camCar = (float)car;
			int c0 = (int)floorf(camCar), c1 = (std::min)(c0 + 1, tw->m_Game.numCars() - 1);
			float k = camCar - c0;
			lane = (1 - k) * tw->m_Game.carLaneOffset(c0) + k * tw->m_Game.carLaneOffset(c1);
			yaw = ((1 - k) * tw->m_Game.carYaw(c0) + k * tw->m_Game.carYaw(c1)) * 3.14159265f / 180.0f;
			car = (int)(camCar + 0.5f);		// for "on the engine" below
			// tilt piece first-person: lock to the engine nose looking down the drop
			if (forced == CAM_FIRST && forcedSlot >= 0 &&
				m_pTrack->slots[forcedSlot].type == EL_TILT) {
				camCar = 0;
				car = 0;
				lane = tw->m_Game.carLaneOffset(0);
				yaw = tw->m_Game.carYaw(0) * 3.14159265f / 180.0f;
			}
		}
		float camBack = tw->gameMode ? camCar : 0;
		TrackFrame f = shownFrame(m_pTrack->uToS(m_pTrack->trainU) - camBack * CAR_SPACING);

		// look where the car's nose points (it turns while changing lanes)
		// (the camera only turns half as much as the car: less swaying)
		Pnt3f look = cosf(yaw * 0.5f) * f.forward + (-sinf(yaw * 0.5f)) * f.right;
		Pnt3f eye;
		if (tw->gameMode) {
			// the floor of the car (on top of the rails)
			Pnt3f base = f.pos + lane * f.right + (RAIL_TOP + TRUCK_HEIGHT) * f.up;
			// right mouse look-around (springs back when let go): a
			// quaternion in the frame (side, up, back) of the car
			if (!looking) {
				const float rest[4] = { 1, 0, 0, 0 };
				if (lookQ[0] < 0)
					for (int i = 0; i < 4; ++i)
						lookQ[i] = -lookQ[i];
				for (int i = 0; i < 4; ++i)
					lookQ[i] += 0.18f * (rest[i] - lookQ[i]);
				float l = sqrtf(lookQ[0] * lookQ[0] + lookQ[1] * lookQ[1] + lookQ[2] * lookQ[2] + lookQ[3] * lookQ[3]);
				for (int i = 0; i < 4; ++i)
					lookQ[i] /= l;
			}
			Pnt3f side = look * f.up;
			side.normalize();
			Pnt3f frameUp = side * look;			// up, square to look
			Pnt3f back = -1.0f * look;
			auto turnLook = [&](const Pnt3f& v) {
				float l[3] = { v.x * side.x + v.y * side.y + v.z * side.z,
							   v.x * frameUp.x + v.y * frameUp.y + v.z * frameUp.z,
							   v.x * back.x + v.y * back.y + v.z * back.z };
				quatRotate(lookQ, l);
				return l[0] * side + l[1] * frameUp + l[2] * back;
			};

			if (thirdPerson && forced != CAM_FIRST) {
				// diagonally behind and above the car, looking at it
				// (high enough to see over the penguin in the car behind);
				// looking around swings the camera around the car
				// (and further back and up the longer the train is, so you
				// see the train grow when a penguin gets on)
				float more = 0.8f * (float)tw->m_Game.seats.size();
				camPull += 0.1f * (more - camPull);
				// in the loop (the track is not upright) come in close, so
				// the camera stays inside the loop with the train
				float loop = (std::min)((std::max)((0.85f - f.up.y) / 0.5f, 0.0f), 1.0f);
				camLoop += 0.1f * (loop - camLoop);
				// (up is towards the middle of the loop, so it stays inside)
				float high = (11.0f + 0.6f * camPull) * (1 - camLoop) + 8.0f * camLoop;
				float back = (14.0f + 1.2f * camPull) * (1 - camLoop) + 7.0f * camLoop;
				eye = base + high * f.up + (-back) * look + (4.0f * (1 - camLoop)) * f.right;
				Pnt3f target = base + 1.0f * f.up + 6.0f * look;
				// looking around swings the camera around the car
				eye = target + turnLook(eye + (-1.0f) * target);
				look = target + (-1.0f) * eye;
			} else {
				if (car == 0)
					eye = base + 3.4f * f.up + 3.4f * look;		// on the front of the engine
				else
					eye = base + 3.6f * f.up + 0.2f * look + (-0.9f) * side;	// my head, on the left of the seat
				look = look + (-0.05f) * f.up;
				look.normalize();
				look = turnLook(look);
			}
			look.normalize();
		} else
			eye = f.pos + 5.0f * f.up + 2.0f * look;

		// rolling with the track and sudden turns are what make riding
		// dizzy: keep the horizon mostly level while the track is upright
		// (in a loop we have to follow the track), and ease the camera
		// towards the new direction over a few frames
		Pnt3f up = f.up;
		float level = (std::min)((std::max)((up.y - 0.3f) / 0.4f, 0.0f), 1.0f) * 0.8f;
		up = (1 - level) * up + Pnt3f(0, level, 0);
		up.normalize();
		if (tw->gameMode) {
			// looking around turns "up" too: looking straight up or down
			// (or over the top) never gets stuck
			Pnt3f side = look * f.up;
			if (side.x * side.x + side.y * side.y + side.z * side.z > 1e-6f) {
				float v[3] = { 0, 1, 0 };
				quatRotate(lookQ, v);
				float tilted = 1 - v[1];		// how far up has been turned away
				if (tilted > 1e-4f) {
					Pnt3f baseLook = cosf(yaw * 0.5f) * f.forward + (-sinf(yaw * 0.5f)) * f.right;
					Pnt3f s = baseLook * f.up;
					s.normalize();
					Pnt3f u = s * baseLook;
					Pnt3f b = -1.0f * baseLook;
					up = v[0] * s + v[1] * u + v[2] * b;
				}
			}
		}
		if (!camValid) {
			camLook = look;
			camUp = up;
			camValid = true;
		}
		camLook = camLook + 0.15f * (look + (-1.0f) * camLook);
		camLook.normalize();
		camUp = camUp + 0.15f * (up + (-1.0f) * camUp);
		camUp.normalize();
		Pnt3f at = eye + camLook;

		if (tw->gameMode)
			rideLookAt(70, aspect, eye, at, camUp);		// a wide view is easier on the stomach
		else {
			gluPerspective(70, aspect, .5, 3000);
			glMatrixMode(GL_MODELVIEW);
			glLoadIdentity();
			gluLookAt(eye.x, eye.y, eye.z, at.x, at.y, at.z, camUp.x, camUp.y, camUp.z);
		}
	}
}

// the clock the riding camera and the smoke use: real time, or in the
// camera test the frame number (30 a second), so recordings match
float TrainView::
viewClock() const
{
	if (tw->camTestVariant >= 0)
		return tw->camTestFrame / 30.0f;
	return (float)clock() / CLOCKS_PER_SEC;
}

//************************************************************************
//
// * the riding cameras (seat, side, above): when the ride switches from
//   one to another, glide over CAM_BLEND_TIME instead of cutting
//========================================================================
void TrainView::
rideLookAt(float fov, float aspect, Pnt3f eye, Pnt3f at, Pnt3f up)
//========================================================================
{
	float now = viewClock();
	if (blendStart >= 0) {
		float t = (now - blendStart) / camBlendTime;
		if (t >= 1 || t < 0)
			blendStart = -1;
		else {
			float k = t * t * (3 - 2 * t);
			Pnt3f dir0 = blendAt + (-1.0f) * blendEye, dir1 = at + (-1.0f) * eye;
			dir0.normalize();
			dir1.normalize();
			Pnt3f dir = (1 - k) * dir0 + k * dir1;
			if (dir.x * dir.x + dir.y * dir.y + dir.z * dir.z < 1e-4f)
				dir = dir1;
			dir.normalize();
			// the glide arcs up over the train instead of going through it
			Pnt3f gap = eye + (-1.0f) * blendEye;
			float span = sqrtf(gap.x * gap.x + gap.y * gap.y + gap.z * gap.z);
			eye = (1 - k) * blendEye + k * eye + Pnt3f(0, sinf(k * 3.14159f) * (std::min)(0.5f * span, 12.0f), 0);
			at = eye + dir;
			Pnt3f u = (1 - k) * blendUp + k * up;
			if (u.x * u.x + u.y * u.y + u.z * u.z > 1e-4f)
				up = u;
			fov = (1 - k) * blendFov + k * fov;
		}
	}
	up.normalize();
	lastEye = eye;
	lastAt = at;
	lastUp = up;
	lastFov = fov;
	lastCamValid = true;

	gluPerspective(fov, aspect, .5, 3000);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	gluLookAt(eye.x, eye.y, eye.z, at.x, at.y, at.z, up.x, up.y, up.z);
}

//************************************************************************
//
// * this draws all of the stuff in the world
//
//	NOTE: if you're drawing shadows, DO NOT set colors (otherwise, you get 
//       colored shadows). this gets called twice per draw 
//       -- once for the objects, once for the shadows
//########################################################################
// TODO: 
// if you have other objects in the world, make sure to draw them
//########################################################################
//========================================================================
void TrainView::drawStuff(bool doingShadows)
{
	// Draw the control points
	// don't draw the control points if you're driving 
	// (otherwise you get sea-sick as you drive through them)
	// the game hides them too, there is nothing to edit there
	if (false) {		// the renderer draws the control points
		for(size_t i=0; i<m_pTrack->points.size(); ++i) {
			if (!doingShadows) {
				if ( ((int) i) != selectedCube)
					glColor3ub(240, 60, 60);
				else
					glColor3ub(240, 240, 30);
			}
			m_pTrack->points[i].draw();
		}
	}
	if (tw->gameMode)
		drawTrack(doingShadows);
	// the other way at a branch
	if (!tw->gameMode && tw->hasBranch) {
		CTrack* mine = m_pTrack;
		m_pTrack = &tw->m_Alt;
		drawTrack(doingShadows);
		m_pTrack = mine;
	}
	if (!tw->gameMode && tw->adaptiveButton->value() && !doingShadows) {
		vector<float> us;
		adaptiveSamples(us);
		glDisable(GL_LIGHTING);
		glPointSize(4);
		glColor3ub(230, 40, 120);
		glBegin(GL_POINTS);
		for (size_t k = 0; k < us.size(); ++k) {
			TrackFrame f = m_pTrack->frameAtU(us[k]);
			Pnt3f p = f.pos + (RAIL_TOP + 0.6f) * f.up;
			glVertex3f(p.x, p.y, p.z);
		}
		glEnd();
		glEnable(GL_LIGHTING);
		static char info[64];
		snprintf(info, sizeof(info), "%d / %d pieces", (int)us.size() - 1,
				 (int)m_pTrack->points.size() * SAMPLES_PER_SEGMENT);
		if (strcmp(info, tw->sampleInfo->label() ? tw->sampleInfo->label() : "") != 0)
			tw->sampleInfo->copy_label(info);
	}
	if (tw->gameMode)
		drawBunting(doingShadows);	// festive flags only in the game
	drawElements(doingShadows);
	// (the ice scenery is replaced by the renderer's palms and rocks)
	if (tw->gameMode) {
		drawHouses(doingShadows);
		drawPenguins(doingShadows);
		drawGasCans(doingShadows);
		drawSnowmen(doingShadows);
		drawStairways(doingShadows);
		drawFishRuns(doingShadows);
		drawCrates(doingShadows);
	}
	if (tw->gameMode)
		drawTrain(doingShadows);
	else
		drawRiders(doingShadows);
	if (!doingShadows)
		drawSketch();

	if (tw->gameMode && touring() && !doingShadows)
		drawTourMarker();
}

// 
//************************************************************************
//
// * how long a frame takes (only counting frames that follow each other
//   closely); when it stays slow, draw less and less
//========================================================================
void TrainView::
measureSpeed()
{
	if (tw->demoMode)
		return;		// recording: always draw everything
	double now = (double)clock() / CLOCKS_PER_SEC;
	double dt = now - perfLast;
	perfLast = now;
	if (dt <= 0 || dt > 0.5)
		return;		// the program was idle, not slow
	perfAvg = 0.9 * perfAvg + 0.1 * dt;
	if (perfAvg > 0.045 && perfLevel < 2 && ++perfCount > 30) {
		++perfLevel;
		perfCount = 0;
		perfAvg = 0.016;
		printf("slow computer: drawing less (level %d)\n", perfLevel);
	} else if (perfAvg <= 0.045)
		perfCount = 0;
}

//************************************************************************
//
// * sketch interface. While the Sketch button is down, dragging the left
//   mouse draws on the ground (the mouse ray meets the plane y = 3).
//   When the mouse is let go the stroke is smoothed, closed, cut into
//   equal pieces and becomes the control points; the track switches to the
//   interpolating C2 curve, which passes through them smoothly.
//========================================================================
void TrainView::
sketchPoint()
{
	make_current();
	double r1x, r1y, r1z, r2x, r2y, r2z;
	getMouseLine(r1x, r1y, r1z, r2x, r2y, r2z);
	double dy = r2y - r1y;
	if (fabs(dy) < 1e-9)
		return;
	double t = (3.0 - r1y) / dy;
	Pnt3f p((float)(r1x + t * (r2x - r1x)), 3.0f, (float)(r1z + t * (r2z - r1z)));
	if (!stroke.empty()) {
		Pnt3f d = p + (-1.0f) * stroke.back();
		if (d.x * d.x + d.z * d.z < 4)		// not closer than 2 units
			return;
	}
	stroke.push_back(p);
}

void TrainView::
finishSketch()
{
	if (stroke.size() < 8) {
		stroke.clear();
		return;
	}
	// smooth the hand shake: a few passes of a moving average (the ends
	// stay, the shape is closed afterwards)
	std::vector<Pnt3f> s = stroke;
	for (int pass = 0; pass < 3; ++pass) {
		std::vector<Pnt3f> t = s;
		for (size_t i = 1; i + 1 < s.size(); ++i)
			t[i] = 0.25f * s[i - 1] + 0.5f * s[i] + 0.25f * s[i + 1];
		s = t;
	}
	s.push_back(s[0]);		// close the loop
	// length along the stroke
	std::vector<float> acc(s.size(), 0.0f);
	for (size_t i = 1; i < s.size(); ++i) {
		Pnt3f d = s[i] + (-1.0f) * s[i - 1];
		acc[i] = acc[i - 1] + sqrtf(d.x * d.x + d.z * d.z);
	}
	float total = acc.back();
	int n = (int)(total / 45);
	n = (std::max)(8, (std::min)(n, 40));
	// n points, equally far apart along the stroke
	std::vector<ControlPoint> pts;
	size_t seg = 1;
	for (int k = 0; k < n; ++k) {
		float target = total * k / n;
		while (seg + 1 < s.size() && acc[seg] < target)
			++seg;
		float f = acc[seg] > acc[seg - 1] ? (target - acc[seg - 1]) / (acc[seg] - acc[seg - 1]) : 0;
		Pnt3f p = (1 - f) * s[seg - 1] + f * s[seg];
		p.y = 5;
		pts.push_back(ControlPoint(p, Pnt3f(0, 1, 0)));
	}
	m_pTrack->points = pts;
	m_pTrack->slotted = false;
	m_pTrack->slots.clear();
	m_pTrack->trainU = 0;
	// the interpolating C2 curve, so the track really goes through the shape
	m_pTrack->splineType = SPLINE_C2;
	tw->splineBrowser->select(SPLINE_C2);
	m_pTrack->buildArcTable();
	selectedCube = -1;
	stroke.clear();
	tw->sketchButton->value(0);
	damage(1);
}

void TrainView::
drawSketch()
{
	if (stroke.size() < 2)
		return;
	glDisable(GL_LIGHTING);
	glLineWidth(4);
	glColor3f(1.0f, 0.85f, 0.1f);
	glBegin(GL_LINE_STRIP);
	for (size_t i = 0; i < stroke.size(); ++i)
		glVertex3f(stroke[i].x, stroke[i].y + 0.3f, stroke[i].z);
	glEnd();
	glLineWidth(1);
	glEnable(GL_LIGHTING);
}

//************************************************************************
//
// * this tries to see which control point is under the mouse
//	  (for when the mouse is clicked)
//		it uses OpenGL picking - which is always a trick
//########################################################################
// TODO: 
//		if you want to pick things other than control points, or you
//		changed how control points are drawn, you might need to change this
//########################################################################
//========================================================================
void TrainView::
doPick()
//========================================================================
{
	// since we'll need to do some GL stuff so we make this window as 
	// active window
	make_current();		

	// where is the mouse?
	int mx = Fl::event_x(); 
	int my = Fl::event_y();

	// get the viewport - most reliable way to turn mouse coords into GL coords
	int viewport[4];
	glGetIntegerv(GL_VIEWPORT, viewport);

	// Set up the pick matrix on the stack - remember, FlTk is
	// upside down!
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity ();
	gluPickMatrix((double)mx, (double)(viewport[3]-my), 
						5, 5, viewport);

	// now set up the projection
	setProjection();

	// now draw the objects - but really only see what we hit
	GLuint buf[100];
	glSelectBuffer(100,buf);
	glRenderMode(GL_SELECT);
	glInitNames();
	glPushName(0);

	// draw the cubes, loading the names as we go
	for(size_t i=0; i<m_pTrack->points.size(); ++i) {
		glLoadName((GLuint) (i+1));
		m_pTrack->points[i].draw();
	}

	// go back to drawing mode, and see how picking did
	int hits = glRenderMode(GL_RENDER);
	if (hits) {
		// warning; this just grabs the first object hit - if there
		// are multiple objects, you really want to pick the closest
		// one - see the OpenGL manual 
		// remember: we load names that are one more than the index
		selectedCube = buf[3]-1;
	} else // nothing hit, nothing selected
		selectedCube = -1;

	printf("Selected Cube %d\n",selectedCube);
}
//************************************************************************
//
// * Drawing the world: track, train, penguins, houses and scenery
//
//************************************************************************

// track dimensions (world units)
static const float TIE_SPACING = 3.0f;

// scarf / house colors: ice blue and pink (and gold for the golden penguin)
static const GLubyte HOUSE_COLORS[NUM_HOUSES + 1][3] = { { 80, 185, 255 }, { 255, 115, 180 }, { 255, 200, 40 } };
static const int GOLD_SCARF = NUM_HOUSES;

static int scarfOf(const Penguin& p)
{
	return p.golden ? GOLD_SCARF : p.home;
}

// only set colors when we're not drawing shadows
static void setColor(bool doingShadows, GLubyte r, GLubyte g, GLubyte b)
{
	if (!doingShadows)
		glColor3ub(r, g, b);
}

static void setColor(bool doingShadows, const GLubyte* c)
{
	setColor(doingShadows, c[0], c[1], c[2]);
}

static GLUquadric* quadric()
{
	static GLUquadric* q = gluNewQuadric();
	return q;
}

// a box of size w x h x d centered at the origin
static void drawBox(float w, float h, float d)
{
	float x = w / 2, y = h / 2, z = d / 2;
	glBegin(GL_QUADS);
		glNormal3f(0, 0, 1);
		glVertex3f(-x, -y, z); glVertex3f(x, -y, z); glVertex3f(x, y, z); glVertex3f(-x, y, z);
		glNormal3f(0, 0, -1);
		glVertex3f(-x, -y, -z); glVertex3f(-x, y, -z); glVertex3f(x, y, -z); glVertex3f(x, -y, -z);
		glNormal3f(1, 0, 0);
		glVertex3f(x, -y, -z); glVertex3f(x, y, -z); glVertex3f(x, y, z); glVertex3f(x, -y, z);
		glNormal3f(-1, 0, 0);
		glVertex3f(-x, -y, -z); glVertex3f(-x, -y, z); glVertex3f(-x, y, z); glVertex3f(-x, y, -z);
		glNormal3f(0, 1, 0);
		glVertex3f(-x, y, -z); glVertex3f(-x, y, z); glVertex3f(x, y, z); glVertex3f(x, y, -z);
		glNormal3f(0, -1, 0);
		glVertex3f(-x, -y, -z); glVertex3f(x, -y, -z); glVertex3f(x, -y, z); glVertex3f(-x, -y, z);
	glEnd();
}

static void drawBoxAt(float x, float y, float z, float w, float h, float d)
{
	glPushMatrix();
	glTranslatef(x, y, z);
	drawBox(w, h, d);
	glPopMatrix();
}

// a truck: a frame with four wheels on the rails, at the origin of the
// track frame (x = left, y = up, z = forward)
static void drawTruck(bool doingShadows)
{
	setColor(doingShadows, 70, 75, 90);
	drawBoxAt(0, 0.45f, 0, 2.6f, 0.35f, 2.0f);
	for (int side = -1; side <= 1; side += 2)
		for (int end = -1; end <= 1; end += 2) {
			glPushMatrix();
			glTranslatef(side * RAIL_GAUGE - side * 0.15f, 0.45f, end * 0.75f);
			glRotatef(90, 0, 1, 0);
			glTranslatef(0, 0, -0.15f);
			setColor(doingShadows, 40, 40, 50);
			gluCylinder(quadric(), 0.45, 0.45, 0.3, 12, 1);
			gluDisk(quadric(), 0, 0.45, 12, 1);
			glTranslatef(0, 0, 0.3f);
			gluDisk(quadric(), 0, 0.45, 12, 1);
			glPopMatrix();
		}
}

static void drawEllipsoid(float x, float y, float z, float sx, float sy, float sz)
{
	glPushMatrix();
	glTranslatef(x, y, z);
	glScalef(sx, sy, sz);
	gluSphere(quadric(), 1, 16, 12);
	glPopMatrix();
}

// upper half of a sphere, sitting on y = 0
static void drawDome(float r)
{
	const int rings = 8, segments = 24;
	for (int i = 0; i < rings; ++i) {
		glBegin(GL_QUAD_STRIP);
		for (int j = 0; j <= segments; ++j) {
			float az = j * 2 * 3.14159f / segments;
			for (int k = 1; k >= 0; --k) {
				float el = (i + k) * 3.14159f / 2 / rings;
				float nx = cosf(el) * cosf(az), ny = sinf(el), nz = cosf(el) * sinf(az);
				glNormal3f(nx, ny, nz);
				glVertex3f(r * nx, r * ny, r * nz);
			}
		}
		glEnd();
	}
}

// upper half of a tube along +z, sitting on y = 0
static void drawHalfTube(float r, float len)
{
	const int segments = 12;
	glBegin(GL_QUAD_STRIP);
	for (int j = 0; j <= segments; ++j) {
		float a = j * 3.14159f / segments;
		glNormal3f(cosf(a), sinf(a), 0);
		glVertex3f(r * cosf(a), r * sinf(a), 0);
		glVertex3f(r * cosf(a), r * sinf(a), len);
	}
	glEnd();
}

// move into the local coordinates of a track frame:
// +x = left, +y = up, +z = forward (right handed)
static void multFrame(const Pnt3f& pos, const TrackFrame& f)
{
	Pnt3f left = f.up * f.forward;
	float m[16] = {
		left.x,      left.y,      left.z,      0,
		f.up.x,      f.up.y,      f.up.z,      0,
		f.forward.x, f.forward.y, f.forward.z, 0,
		pos.x,       pos.y,       pos.z,       1 };
	glMultMatrixf(m);
}

// the track frame flattened onto the ground (for things that stand level)
static TrackFrame levelFrame(const TrackFrame& f)
{
	TrackFrame l = f;
	float fx = f.forward.x, fz = f.forward.z;
	float len = sqrtf(fx * fx + fz * fz);
	if (len < 1e-3f) { fx = 0; fz = 1; len = 1; }
	l.forward = Pnt3f(fx / len, 0, fz / len);
	l.up = Pnt3f(0, 1, 0);
	l.right = Pnt3f(-l.forward.z, 0, l.forward.x);
	return l;
}

//************************************************************************
//
// * a penguin standing at the origin, looking down +z, about 3.8 tall.
//   scarf is a house number, or -1 for none
//========================================================================
// draw a downloaded model at the current GL model matrix instead of the old
// shape; false if that model is not there (then the old shape is drawn)
static bool drawModelHere(ModelId id)
{
	if (!gRenderer || !gRenderer->hasModel(id))
		return false;
	glm::mat4 m;
	glGetFloatv(GL_MODELVIEW_MATRIX, &m[0][0]);
	gRenderer->drawModel(id, m);
	return true;
}

static void drawPenguin(bool doingShadows, bool armsUp, int scarf);
static void drawMe(bool doingShadows, bool armsUp);

// the editor's riders on the renderer's cars: a person in the left seat and
// a penguin in the right one of each row; hands up going downhill
void TrainView::drawRiders(bool doingShadows)
{
	if (tw->trainCam->value())
		return;		// we are the rider in front
	float s = m_pTrack->uToS(m_pTrack->trainU);
	const float S = Renderer::TRAIN_SCALE;
	for (int i = 0; i < Renderer::NUM_CARS; ++i) {
		Frame f = Renderer::carFrame(*m_pTrack, s, i);
		bool armsUp = f.fwd.y < -0.2f;
		glm::mat4 m = Renderer::frameMatrix(f);
		for (int row = 0; row < 2; ++row) {
			float z = (row ? -0.62f : 0.62f) * S;
			glPushMatrix();
			glMultMatrixf(&m[0][0]);
			glTranslatef(0.35f * S, 1.24f * S, z - 0.1f * S);
			glScalef(0.55f, 0.55f, 0.55f);
			drawMe(doingShadows, armsUp);
			glPopMatrix();
			glPushMatrix();
			glMultMatrixf(&m[0][0]);
			glTranslatef(-0.35f * S, 1.24f * S, z - 0.1f * S);
			glScalef(0.5f, 0.5f, 0.5f);
			drawPenguin(doingShadows, armsUp, (i + row) % 2);
			glPopMatrix();
		}
	}
}

static void drawPenguin(bool doingShadows, bool armsUp, int scarf)
//========================================================================
{
	if (drawModelHere(MODEL_PENGUIN))
		return;
	setColor(doingShadows, 25, 25, 35);
	drawEllipsoid(0, 1.5f, 0, 1.0f, 1.5f, 0.9f);		// body
	drawEllipsoid(0, 3.1f, 0, 0.75f, 0.75f, 0.75f);	// head

	// flippers hang from the shoulders, or go up in the air
	for (int side = -1; side <= 1; side += 2) {
		glPushMatrix();
		glTranslatef(side * 0.95f, 2.3f, 0);
		glRotatef(side * (armsUp ? 150.0f : 15.0f), 0, 0, 1);
		drawEllipsoid(0, -0.7f, 0, 0.2f, 0.8f, 0.45f);
		glPopMatrix();
	}

	setColor(doingShadows, 240, 240, 240);
	drawEllipsoid(0, 1.4f, 0.45f, 0.75f, 1.15f, 0.55f);	// belly
	drawEllipsoid(-0.28f, 3.25f, 0.6f, 0.18f, 0.18f, 0.18f);	// eyes
	drawEllipsoid( 0.28f, 3.25f, 0.6f, 0.18f, 0.18f, 0.18f);

	setColor(doingShadows, 10, 10, 10);
	drawEllipsoid(-0.28f, 3.27f, 0.74f, 0.08f, 0.08f, 0.08f);
	drawEllipsoid( 0.28f, 3.27f, 0.74f, 0.08f, 0.08f, 0.08f);

	setColor(doingShadows, 250, 150, 30);
	glPushMatrix();
	glTranslatef(0, 3.0f, 0.65f);
	gluCylinder(quadric(), 0.22, 0, 0.6, 10, 1);		// beak
	glPopMatrix();
	drawBoxAt(-0.45f, 0.08f, 0.5f, 0.5f, 0.16f, 0.8f);		// feet
	drawBoxAt( 0.45f, 0.08f, 0.5f, 0.5f, 0.16f, 0.8f);

	// a scarf in the color of its house
	if (scarf >= 0) {
		setColor(doingShadows, HOUSE_COLORS[scarf]);
		drawEllipsoid(0, 2.5f, 0, 0.88f, 0.25f, 0.85f);
		drawBoxAt(0.45f, 1.95f, -0.72f, 0.45f, 1.0f, 0.15f);
	}

	// the golden penguin shines: sparkles turning over its head
	if (scarf == GOLD_SCARF && !doingShadows) {
		float t = (float)clock() / CLOCKS_PER_SEC;
		glDisable(GL_LIGHTING);
		glBegin(GL_QUADS);
		for (int k = 0; k < 8; ++k) {
			float a = t * 2 + k * 0.785f, y = 4.5f + 0.3f * sinf(t * 4 + k);
			float x = 1.4f * cosf(a), z = 1.4f * sinf(a), r = 0.22f;
			glColor3ub(255, 230, (GLubyte)(80 + 100 * (k % 2)));
			glVertex3f(x - r, y, z); glVertex3f(x, y + r, z); glVertex3f(x + r, y, z); glVertex3f(x, y - r, z);
		}
		glEnd();
		glEnable(GL_LIGHTING);
	}
}

//************************************************************************
//
// * me, the driver: sitting at the origin, looking down +z, about 3.6
//   tall. Yellow beanie, red coat, green scarf; arms up going downhill
//========================================================================
static void drawMe(bool doingShadows, bool armsUp)
//========================================================================
{
	setColor(doingShadows, 50, 60, 110);						// legs, forward
	drawBoxAt(-0.33f, 0.35f, 0.55f, 0.42f, 0.42f, 1.3f);
	drawBoxAt( 0.33f, 0.35f, 0.55f, 0.42f, 0.42f, 1.3f);
	setColor(doingShadows, 220, 50, 50);						// coat
	drawEllipsoid(0, 1.45f, 0, 0.8f, 0.95f, 0.6f);
	for (int side = -1; side <= 1; side += 2) {				// arms
		glPushMatrix();
		glTranslatef(side * 0.8f, 2.05f, 0);
		glRotatef(side * (armsUp ? 160.0f : 25.0f), 0, 0, 1);
		drawBoxAt(0, -0.6f, 0, 0.32f, 1.2f, 0.32f);
		glPopMatrix();
	}
	setColor(doingShadows, 60, 170, 90);						// scarf
	drawEllipsoid(0, 2.3f, 0, 0.6f, 0.17f, 0.55f);
	setColor(doingShadows, 255, 215, 180);						// head
	drawEllipsoid(0, 2.85f, 0, 0.55f, 0.55f, 0.55f);
	setColor(doingShadows, 30, 30, 40);						// eyes
	drawEllipsoid(-0.19f, 2.92f, 0.48f, 0.07f, 0.09f, 0.05f);
	drawEllipsoid( 0.19f, 2.92f, 0.48f, 0.07f, 0.09f, 0.05f);
	setColor(doingShadows, 255, 200, 40);						// beanie and pompom
	drawEllipsoid(0, 3.18f, 0, 0.58f, 0.36f, 0.58f);
	setColor(doingShadows, 255, 255, 255);
	drawEllipsoid(0, 3.6f, 0, 0.18f, 0.18f, 0.18f);
}

//************************************************************************
//
// * the tilting piece (if it is on the track), while it's tipped up: it
//   turns about its pivot by angle (radians) around axis. The track's own
//   shape is the piece tipped down, so false when it's down (or not in the
//   game). u0, u1: where the piece is on the track
//========================================================================
bool TrainView::
tiltPiece(Pnt3f& pivot, Pnt3f& axis, float& angle, float& u0, float& u1) const
//========================================================================
{
	int k = m_pTrack->slotOf(EL_TILT);
	float tilt = tw->gameMode ? tw->m_Game.pieceTilt() : 0;
	if (k < 0 || tilt < 1e-4f)
		return false;
	const TrackSlot& slot = m_pTrack->slots[k];
	u0 = slot.at(elementInfo(EL_TILT).pivot);
	u1 = slot.at(elementInfo(EL_TILT).pieceEnd);

	// tipped all the way up, the piece points level in the direction the
	// train comes along the top
	pivot = m_pTrack->frameAtU(u0).pos;
	Pnt3f down = m_pTrack->frameAtU(u1).pos + (-1.0f) * pivot;
	Pnt3f level = m_pTrack->frameAtU(u0 - 1).forward;
	level.y = 0;
	down.normalize();
	level.normalize();
	axis = down * level;
	axis.normalize();
	float c = down.x * level.x + down.y * level.y + down.z * level.z;
	angle = tilt * acosf((std::min)((std::max)(c, -1.0f), 1.0f));
	return true;
}

// where something on the track at arc length s is shown (on the piece, it
// moves with the piece)
TrackFrame TrainView::
shownFrame(float s) const
{
	TrackFrame f = m_pTrack->frameAtS(s);
	Pnt3f pivot, axis;
	float angle, u0, u1;
	float u = m_pTrack->sToU(s);
	if (!tiltPiece(pivot, axis, angle, u0, u1) || u < u0 || u > u1)
		return f;
	f.pos = pivot + rotateAround(f.pos + (-1.0f) * pivot, axis, angle);
	f.forward = rotateAround(f.forward, axis, angle);
	f.up = rotateAround(f.up, axis, angle);
	f.right = rotateAround(f.right, axis, angle);
	return f;
}

//************************************************************************
//
// * adaptive sampling of the curve: split a piece in half while it bends
//   more than a degree or two (its tangents turn, or its middle is off the
//   straight line between its ends); straight track needs few pieces
//========================================================================
void TrainView::
adaptiveSamples(vector<float>& us) const
//========================================================================
{
	const float maxTurn = 0.9994f;		// cos of the most a piece may bend (2 degrees)
	const float maxOff = 0.04f;			// how far its middle may be off the chord
	const int maxDepth = 7;				// at most 128 pieces per segment
	int n = (int)m_pTrack->points.size();
	std::function<void(float, float, int)> split = [&](float u0, float u1, int depth) {
		TrackFrame a = m_pTrack->frameAtU(u0), b = m_pTrack->frameAtU(u1);
		float um = (u0 + u1) / 2;
		Pnt3f mid = m_pTrack->frameAtU(um).pos;
		Pnt3f chord = 0.5f * (a.pos + b.pos);
		float turn = a.forward.x * b.forward.x + a.forward.y * b.forward.y + a.forward.z * b.forward.z;
		float rollTurn = a.up.x * b.up.x + a.up.y * b.up.y + a.up.z * b.up.z;
		float off = sqrtf((mid.x - chord.x) * (mid.x - chord.x) + (mid.y - chord.y) * (mid.y - chord.y) +
						  (mid.z - chord.z) * (mid.z - chord.z));
		if (depth < maxDepth && (depth < 1 || turn < maxTurn || rollTurn < maxTurn || off > maxOff)) {
			split(u0, um, depth + 1);
			split(um, u1, depth + 1);
		} else
			us.push_back(u1);
	};
	us.clear();
	us.push_back(0);
	for (int i = 0; i < n; ++i)
		split((float)i, (float)(i + 1), 0);
}

//************************************************************************
//
// * a pair of rails on ties for each lane, on a packed snow bed,
//   held up by ice pillars where the track is in the air
//========================================================================
void TrainView::
drawTrack(bool doingShadows)
//========================================================================
{
	int n = (int)m_pTrack->points.size();

	// where along the curve to put the rail and bed vertices: evenly (40 per
	// segment), or adaptive: fewer where the track is straight
	vector<float> us;
	if (tw->adaptiveButton->value())
		adaptiveSamples(us);
	else
		for (int k = 0; k <= n * SAMPLES_PER_SEGMENT; ++k)
			us.push_back((float)k / SAMPLES_PER_SEGMENT);
	int total = (int)us.size() - 1;
	vector<TrackFrame> frames(total + 1);
	for (int k = 0; k <= total; ++k)
		frames[k] = m_pTrack->frameAtU(us[k]);

	// the jump: a gap with no track at all
	auto gap = [&](float u) {
		int k = m_pTrack->slotAt(u);
		if (k < 0 || m_pTrack->slots[k].type != EL_JUMP)
			return false;
		const ElementInfo& info = elementInfo(EL_JUMP);
		return u > m_pTrack->slots[k].at(info.gap[0]) && u < m_pTrack->slots[k].at(info.gap[1]);
	};

	// the tilting piece is drawn twice when it's tipped up: first
	// everything else, then the piece alone, turned about its pivot
	Pnt3f pivot, axis;
	float angle, piece0 = 0, piece1 = 0;
	bool tipped = tiltPiece(pivot, axis, angle, piece0, piece1);
	for (int pass = 0; pass < (tipped ? 2 : 1); ++pass) {
		auto broken = [&](float u) {
			bool onPiece = tipped && u > piece0 - 1e-3f && u < piece1 + 1e-3f;
			bool inside = u > piece0 + 1e-3f && u < piece1 - 1e-3f;
			return pass == 0 ? (gap(u) || (tipped && inside)) : !onPiece;
		};
		if (pass == 1) {
			glPushMatrix();
			glTranslatef(pivot.x, pivot.y, pivot.z);
			glRotatef(angle * 180 / 3.14159265f, axis.x, axis.y, axis.z);
			glTranslatef(-pivot.x, -pivot.y, -pivot.z);
		}

		// lane centers, measured from the track center
		vector<float> lanes;
		if (tw->gameMode) {
			lanes.push_back(-LANE_HALF_WIDTH);
			lanes.push_back(LANE_HALF_WIDTH);
		} else
			lanes.push_back(0);

		// each rail is a box swept along the curve: top, left side, right side
		setColor(doingShadows, 175, 200, 225);
		for (size_t lane = 0; lane < lanes.size(); ++lane) {
			for (int side = -1; side <= 1; side += 2) {
				float center = lanes[lane] + side * RAIL_GAUGE;
				float l = center - RAIL_WIDTH / 2;
				float r = center + RAIL_WIDTH / 2;
				// (offset, height) of the two edges of each face
				float faces[3][4] = {
					{ l, RAIL_TOP,    r, RAIL_TOP },
					{ l, RAIL_BOTTOM, l, RAIL_TOP },
					{ r, RAIL_TOP,    r, RAIL_BOTTOM } };
				for (int face = 0; face < 3; ++face) {
					bool open = false;
					for (int k = 0; k <= total; ++k) {
						if (broken(us[k])) {
							if (open)
								glEnd();
							open = false;
							continue;
						}
						if (!open)
							glBegin(GL_QUAD_STRIP);
						open = true;
						const TrackFrame& f = frames[k];
						Pnt3f normal = (face == 0) ? f.up : (face == 1 ? -1.0f * f.right : f.right);
						Pnt3f a = f.pos + faces[face][0] * f.right + faces[face][1] * f.up;
						Pnt3f b = f.pos + faces[face][2] * f.right + faces[face][3] * f.up;
						glNormal3f(normal.x, normal.y, normal.z);
						glVertex3f(a.x, a.y, a.z);
						glVertex3f(b.x, b.y, b.z);
					}
					if (open)
						glEnd();
				}
			}
		}

		// a packed snow bed under the ties
		float tieWidth = 2 * (lanes.back() + RAIL_GAUGE + 1.0f);
		setColor(doingShadows, 168, 160, 152);
		bool open = false;
		for (int k = 0; k <= total; ++k) {
			if (broken(us[k])) {
				if (open)
					glEnd();
				open = false;
				continue;
			}
			if (!open)
				glBegin(GL_QUAD_STRIP);
			open = true;
			const TrackFrame& f = frames[k];
			Pnt3f a = f.pos + (-tieWidth / 2 - 0.8f) * f.right + 0.05f * f.up;
			Pnt3f b = f.pos + ( tieWidth / 2 + 0.8f) * f.right + 0.05f * f.up;
			glNormal3f(f.up.x, f.up.y, f.up.z);
			glVertex3f(a.x, a.y, a.z);
			glVertex3f(b.x, b.y, b.z);
		}
		if (open)
			glEnd();

		// wooden ties: evenly spaced with arc length, uneven in parameter space without it
		setColor(doingShadows, 150, 112, 80);
		float len = m_pTrack->totalLength;
		int nTies = (std::max)(1, (int)(len / TIE_SPACING));
		for (int k = 0; k < nTies; ++k) {
			float u = tw->arcLength->value() ? m_pTrack->sToU(k * len / nTies) : (float)k * n / nTies;
			if (broken(u))
				continue;
			TrackFrame f = m_pTrack->frameAtU(u);
			glPushMatrix();
			multFrame(f.pos + (RAIL_BOTTOM / 2) * f.up, f);
			drawBox(tieWidth, RAIL_BOTTOM, 1.2f);
			glPopMatrix();
		}
		if (pass == 1)
			glPopMatrix();
	}


	// ice pillars under the track where it is in the air - but not where
	// they would go through a lower part of the track (under the bridge)
	float len = m_pTrack->totalLength;
	vector<Pnt3f> samples;
	for (float s = 0; s < len; s += 8)
		samples.push_back(m_pTrack->frameAtS(s).pos);
	setColor(doingShadows, 170, 205, 235);
	for (float s = 0; s < len; s += 24) {
		TrackFrame f = m_pTrack->frameAtS(s);
		float gy = groundY(f.pos.x, f.pos.z);
		if (f.pos.y - gy < 7 || f.up.y < 0.7f)
			continue;
		// the elements hold themselves up (towers, the piece's pivot), the
		// jump flies free, tunnels are inside their hill
		int slot = m_pTrack->slotAt(m_pTrack->sToU(s));
		if (slot >= 0) {
			int type = m_pTrack->slots[slot].type;
			if (type == EL_TILT || type == EL_JUMP || type == EL_TOWER || type == EL_ICE_CAVE)
				continue;
		}
		bool blocked = false;
		for (size_t k = 0; k < samples.size() && !blocked; ++k) {
			float d = fabsf(k * 8.0f - s);
			if ((std::min)(d, len - d) < 40)
				continue;
			float dx = samples[k].x - f.pos.x, dz = samples[k].z - f.pos.z;
			blocked = dx * dx + dz * dz < 12 * 12 && samples[k].y < f.pos.y;
		}
		if (!blocked)
			drawBoxAt(f.pos.x, (gy + f.pos.y - 0.3f) / 2, f.pos.z, 1.6f, f.pos.y - 0.3f - gy, 1.6f);
	}
}

//************************************************************************
//
// * the ice train: an engine and one seat car per penguin
//   (in the editor: an engine and two empty cars)
//   while changing lanes, each car is turned diagonally across the track
//========================================================================
void TrainView::
drawTrain(bool doingShadows)
//========================================================================
{
	CGame& game = tw->m_Game;
	float headS = m_pTrack->uToS(m_pTrack->trainU);
	int nCars = tw->gameMode ? game.numCars() : 3;

	for (int i = 0; i < nCars; ++i) {
		// don't draw the engine if you're looking out the front window
		// (in the game the seat camera is above the cars, so draw them all)
		if (i == 0 && tw->trainCam->value() && !tw->gameMode)
			continue;

		float lane = tw->gameMode ? game.carLaneOffset(i) : 0;
		float carS = headS - i * CAR_SPACING;
		TrackFrame f = shownFrame(carS);

		// real train wheels: a truck under each end of the car, each on the
		// track and turned with it (it swivels under the car on curves)
		TrackFrame trucks[2] = { shownFrame(carS + TRUCK_OFFSET), shownFrame(carS - TRUCK_OFFSET) };
		for (int t = 0; t < 2; ++t) {
			glPushMatrix();
			multFrame(trucks[t].pos + lane * trucks[t].right + RAIL_TOP * trucks[t].up, trucks[t]);
			drawTruck(doingShadows);
			glPopMatrix();
		}
		// in the editor the car sits on its two trucks: its body points from
		// the back truck to the front one, so both ends stay on the track
		if (!tw->gameMode) {
			Pnt3f front = trucks[0].pos, back = trucks[1].pos;
			Pnt3f fw = front + (-1.0f) * back;
			fw.normalize();
			Pnt3f up = trucks[0].up + trucks[1].up;
			Pnt3f right = fw * up;
			right.normalize();
			f.forward = fw;
			f.right = right;
			f.up = right * fw;
			f.pos = 0.5f * (front + back);
		}
		glPushMatrix();
		multFrame(f.pos + lane * f.right + (RAIL_TOP + TRUCK_HEIGHT) * f.up, f);
		if (tw->gameMode)
			glRotatef(game.carYaw(i), 0, 1, 0);

		// me, on the car the seat camera is on (not in first person: I'm the camera)
		bool me = tw->gameMode && i == (std::min)(game.cameraSeat, (int)game.seats.size()) &&
				  !(tw->trainCam->value() && (!thirdPerson || forcedCamera == CAM_FIRST));
		bool armsUp = f.forward.y < -0.2f;

		if (i == 0) {
			// engine: a big ice block with a chimney, headlight and red bumper
			setColor(doingShadows, 190, 28, 22);
			drawBoxAt(0, 1.7f, 0, 4.2f, 3.0f, 6.0f);
			drawBoxAt(0, 3.9f, 1.6f, 1.2f, 1.6f, 1.2f);
			setColor(doingShadows, 255, 240, 80);
			drawBoxAt(0, 2.4f, 3.05f, 1.2f, 1.0f, 0.2f);
			setColor(doingShadows, 220, 40, 40);
			drawBoxAt(0, 0.6f, 3.2f, 4.4f, 0.6f, 0.4f);
			if (me) {					// riding on the roof
				glPushMatrix();
				glTranslatef(0, 3.2f, -1.4f);
				drawMe(doingShadows, armsUp);
				glPopMatrix();
			}
		} else {
			// seat car: ice slab, seat back and a coupler to the car in front
			static const GLubyte PASTELS[8][3] = {
				{ 200, 30, 24 }, { 230, 170, 20 }, { 30, 90, 170 }, { 200, 30, 24 },
				{ 230, 170, 20 }, { 30, 90, 170 }, { 200, 30, 24 }, { 230, 170, 20 } };
			setColor(doingShadows, PASTELS[(i - 1) % 8]);
			drawBoxAt(0, 0.7f, 0, 4.0f, 1.0f, 5.0f);
			drawBoxAt(0, 2.0f, -2.2f, 4.0f, 2.6f, 0.6f);
			setColor(doingShadows, 90, 100, 120);
			drawBoxAt(0, 0.6f, 3.0f, 0.4f, 0.4f, 2.0f);

			// I sit on the left half, a penguin on the right half
			if (me) {
				glPushMatrix();
				glTranslatef(0.9f, 1.2f, -0.6f);
				drawMe(doingShadows, armsUp);
				glPopMatrix();
			}
			int who = tw->gameMode ? game.seats[i - 1] : -1;
			if (!tw->gameMode) {
				// the editor's riders: hands up when going downhill!
				glPushMatrix();
				glTranslatef(0.9f, 1.2f, -0.6f);
				drawMe(doingShadows, armsUp);
				glPopMatrix();
				glTranslatef(-0.9f, 1.2f, -0.3f);
				glScalef(0.8f, 0.8f, 0.8f);
				drawPenguin(doingShadows, armsUp, i % 2);
			} else if (who >= 0) {
				// hands up when going downhill!
				glTranslatef(-0.9f, 1.2f, -0.3f);
				glScalef(0.8f, 0.8f, 0.8f);
				drawPenguin(doingShadows, armsUp, scarfOf(game.penguins[who]));
			}
		}
		glPopMatrix();
	}
}

//************************************************************************
//
// * a fish held in the beak of a penguin drawn at the origin
//========================================================================
static void drawFish(bool doingShadows)
//========================================================================
{
	setColor(doingShadows, 200, 215, 230);
	drawEllipsoid(0, 3.0f, 1.45f, 0.22f, 0.3f, 0.75f);
	setColor(doingShadows, 255, 150, 60);
	drawEllipsoid(0, 3.0f, 0.7f, 0.08f, 0.35f, 0.2f);		// tail
}

//************************************************************************
//
// * penguins outside: walking to / from the fishing hole (with a fish on
//   the way back), fishing, tied up on the track (or still flying there),
//   knocked over at the edge, or waddling home along their lane
//========================================================================
void TrainView::
drawPenguins(bool doingShadows)
//========================================================================
{
	CGame& game = tw->m_Game;

	for (size_t i = 0; i < game.penguins.size(); ++i) {
		const Penguin& p = game.penguins[i];
		float t = game.gameTime * 9 + i;

		// on the ground
		if (p.state == Penguin::TO_POND || p.state == Penguin::FROM_POND || p.state == Penguin::FISHING) {
			Pnt3f dir(p.target.x - p.pos.x, 0, p.target.z - p.pos.z);
			if (p.state == Penguin::FISHING) {		// face the hole
				const Pnt3f& hole = game.houses[p.home].pond;
				dir = Pnt3f(hole.x - p.pos.x, 0, hole.z - p.pos.z);
			}
			glPushMatrix();
			glTranslatef(p.pos.x, groundY(p.pos.x, p.pos.z), p.pos.z);
			glRotatef(radiansToDegrees(atan2f(dir.x, dir.z)), 0, 1, 0);
			if (p.state == Penguin::FISHING) {
				// dip the beak into the water now and then
				glRotatef(25 * (std::max)(0.0f, sinf(game.gameTime * 2 + i)), 1, 0, 0);
			} else {
				glTranslatef(0, 0.15f * fabsf(sinf(t)), 0);
				glRotatef(8 * sinf(t), 0, 0, 1);
			}
			drawPenguin(doingShadows, false, scarfOf(p));
			if (p.hasFish)
				drawFish(doingShadows);
			glPopMatrix();
			continue;
		}

		if (p.state != Penguin::TIED && p.state != Penguin::KNOCKED && p.state != Penguin::WALKING)
			continue;

		TrackFrame f = m_pTrack->frameAtS(p.s);
		Pnt3f feet = f.pos + (p.lane * LANE_HALF_WIDTH) * f.right + RAIL_TOP * f.up;

		// thrown by a snowman, still in the air
		float left = p.landTime - game.gameTime;
		if (p.state == Penguin::TIED && left > 0) {
			float k = 1 - left / THROW_TIME;
			Pnt3f at = (1 - k) * p.flyFrom + k * feet + Pnt3f(0, 20 * sinf(k * 3.14159f), 0);
			glPushMatrix();
			glTranslatef(at.x, at.y, at.z);
			glRotatef(k * 540, 1, 0, 0.4f);
			drawPenguin(doingShadows, true, scarfOf(p));
			glPopMatrix();
			continue;
		}

		if (p.state == Penguin::WALKING) {
			// waddle: rock from side to side and bob a little
			glPushMatrix();
			multFrame(feet + (0.15f * fabsf(sinf(t))) * f.up, f);
			glRotatef(8 * sinf(t), 0, 0, 1);
			drawPenguin(doingShadows, false, scarfOf(p));
			glPopMatrix();
			continue;
		}

		if (p.state == Penguin::KNOCKED) {
			// lying on its side at the edge of the track
			Pnt3f edge = f.pos + (p.lane * (LANE_HALF_WIDTH + 2.4f)) * f.right + 0.9f * f.up;
			glPushMatrix();
			multFrame(edge, f);
			glRotatef(-90.0f * p.lane, 0, 0, 1);
			drawPenguin(doingShadows, true, scarfOf(p));
			glPopMatrix();
			continue;
		}

		// the tied penguin faces the oncoming train, with rope wrapped around it
		glPushMatrix();
		multFrame(feet, f);
		glRotatef(180, 0, 1, 0);
		drawPenguin(doingShadows, false, scarfOf(p));
		glPopMatrix();

		// a stake on the ground beside the track, as tall as the track
		Pnt3f stake = f.pos + (p.lane * (LANE_HALF_WIDTH + 6)) * f.right;
		float stakeGround = groundY(stake.x, stake.z);
		float stakeTop = (std::max)(stake.y + 2.0f, stakeGround + 2.0f);
		setColor(doingShadows, 110, 80, 60);
		drawBoxAt(stake.x, (stakeGround + stakeTop) / 2, stake.z, 0.6f, stakeTop - stakeGround, 0.6f);

		// the rope
		if (!doingShadows)
			glDisable(GL_LIGHTING);
		setColor(doingShadows, 215, 185, 120);
		glLineWidth(3);
		glPushMatrix();
		multFrame(feet, f);
		for (int loop = 0; loop < 2; ++loop) {
			glBegin(GL_LINE_LOOP);
			for (int a = 0; a < 16; ++a) {
				float r = a * 2 * 3.14159f / 16;
				glVertex3f(1.05f * cosf(r), 1.2f + 0.8f * loop, 0.95f * sinf(r));
			}
			glEnd();
		}
		glPopMatrix();
		Pnt3f waist = feet + 1.6f * f.up;
		glBegin(GL_LINES);
			glVertex3f(waist.x, waist.y, waist.z);
			glVertex3f(stake.x, stakeTop, stake.z);
		glEnd();
		glLineWidth(1);
		if (!doingShadows)
			glEnable(GL_LIGHTING);
	}
}

//************************************************************************
//
// * a red gas can standing at the origin
//========================================================================
static void drawGasCan(bool doingShadows)
//========================================================================
{
	if (drawModelHere(MODEL_COCONUT))	// the crabs throw coconuts
		return;
	// a husked coconut: brown, a little oval, fibres, three dark "eyes"
	setColor(doingShadows, 104, 66, 36);
	drawEllipsoid(0, 1.45f, 0, 1.25f, 1.45f, 1.2f);
	setColor(doingShadows, 82, 50, 26);
	for (int k = 0; k < 6; ++k) {
		glPushMatrix();
		glRotatef(k * 30.0f, 0, 1, 0);
		drawEllipsoid(0, 1.45f, 0, 1.28f, 1.3f, 0.12f);		// fibre ridges
		glPopMatrix();
	}
	setColor(doingShadows, 30, 20, 12);
	for (int k = 0; k < 3; ++k) {
		float a = k * 2.094f;
		drawEllipsoid(0.32f * cosf(a), 2.82f, 0.32f * sinf(a), 0.13f, 0.08f, 0.13f);
	}
}

//************************************************************************
//
// * gas cans on the track, and the ones still flying from a thrower's
//   hand (an arc, tumbling)
//========================================================================
void TrainView::
drawGasCans(bool doingShadows)
//========================================================================
{
	CGame& game = tw->m_Game;
	for (size_t c = 0; c < game.gasCans.size(); ++c) {
		const GasCan& can = game.gasCans[c];
		if (can.exploded)
			continue;
		TrackFrame f = m_pTrack->frameAtS(can.s);
		Pnt3f landing = f.pos + (can.lane * LANE_HALF_WIDTH) * f.right + RAIL_TOP * f.up;

		glPushMatrix();
		float left = can.landTime - game.gameTime;
		if (left > 0 && can.thrower < (int)game.snowmen.size()) {
			const Snowman& sm = game.snowmen[can.thrower];
			Pnt3f hand = sm.pos + Pnt3f(0, 9.5f, 0) + 1.5f * sm.facing;
			float t = 1 - left / THROW_TIME;
			Pnt3f p = (1 - t) * hand + t * landing + Pnt3f(0, 25 * sinf(t * 3.14159f), 0);
			glTranslatef(p.x, p.y, p.z);
			glRotatef(t * 720, 1, 0, 0.3f);
		} else
			multFrame(landing, f);
		drawGasCan(doingShadows);
		glPopMatrix();
	}
}

//************************************************************************
//
// * an evil snowman at the origin, looking down +z, about 13 tall:
//   red eyes, angry brows, a frown and a top hat.
//   throw (0..1) swings the right arm forward; armsUp holds both arms up
//   (carrying something)
//========================================================================
static void drawSnowman(bool doingShadows, float throwing, bool armsUp, float wave = 0)
//========================================================================
{
	if (drawModelHere(MODEL_CRAB))		// the snowmen are coconut crabs now
		return;

	// a coconut crab (Birgus latro), drawn: about 9 wide with its legs, front = +z.
	// throwing: 0..1 while the big left claw swings forward (throws a coconut);
	// armsUp: both claws raised (carrying a penguin); wave: -15..15, the legs step
	const GLubyte SHELL[3] = { 62, 58, 112 };		// purple-blue carapace
	const GLubyte SHELL2[3] = { 92, 76, 140 };		// lighter plates
	const GLubyte LEG[3] = { 176, 92, 46 };		// orange-brown legs
	const GLubyte JOINT[3] = { 120, 52, 32 };

	// body: carapace, the front part, the tail tucked under
	setColor(doingShadows, SHELL);
	drawEllipsoid(0, 2.9f, -0.2f, 2.3f, 1.25f, 2.6f);
	setColor(doingShadows, SHELL2);
	drawEllipsoid(0, 3.25f, 1.8f, 1.75f, 1.05f, 1.25f);
	drawEllipsoid(0, 3.6f, -0.6f, 1.6f, 0.55f, 1.7f);		// plate on the back
	setColor(doingShadows, SHELL);
	drawEllipsoid(0, 2.2f, -2.6f, 1.5f, 1.0f, 1.4f);		// abdomen

	// eyes on stalks, long antennae
	for (int side = -1; side <= 1; side += 2) {
		setColor(doingShadows, JOINT);
		glPushMatrix();
		glTranslatef(side * 0.45f, 3.9f, 2.7f);
		glRotatef(-70, 1, 0, 0);
		gluCylinder(quadric(), 0.12, 0.1, 0.9, 8, 1);
		glPopMatrix();
		setColor(doingShadows, 15, 15, 20);
		drawEllipsoid(side * 0.45f, 4.75f, 3.0f, 0.22f, 0.22f, 0.22f);
		setColor(doingShadows, LEG);
		glPushMatrix();
		glTranslatef(side * 0.25f, 3.6f, 2.9f);
		glRotatef(side * 18.0f + wave * 0.6f, 0, 1, 0);
		glRotatef(-25, 1, 0, 0);
		gluCylinder(quadric(), 0.06, 0.02, 5.5, 6, 1);
		glPopMatrix();
	}

	// four pairs of walking legs: out and up, then down to the ground
	for (int side = -1; side <= 1; side += 2)
		for (int k = 0; k < 4; ++k) {
			float z = 1.2f - k * 1.05f;
			float step = (k % 2 ? 1 : -1) * side * wave * 0.8f;
			glPushMatrix();
			glTranslatef(side * 1.9f, 2.6f, z);
			glRotatef(side * (20.0f + k * 6.0f) + step, 0, 1, 0);		// fan out
			glRotatef(side * 15.0f, 0, 0, 1);							// a little up
			setColor(doingShadows, LEG);
			glPushMatrix();
			glRotatef(side * 90.0f, 0, 1, 0);
			gluCylinder(quadric(), 0.42, 0.34, 2.0, 8, 1);
			glPopMatrix();
			glTranslatef(side * 2.0f, 0, 0);
			setColor(doingShadows, JOINT);
			drawEllipsoid(0, 0, 0, 0.38f, 0.38f, 0.38f);
			glRotatef(side * -78.0f, 0, 0, 1);							// down to the ground
			setColor(doingShadows, LEG);
			glPushMatrix();
			glRotatef(side * 90.0f, 0, 1, 0);
			gluCylinder(quadric(), 0.32, 0.12, 2.7, 8, 1);
			glPopMatrix();
			glPopMatrix();
		}

	// the big claws: an arm, then a heavy pincer; the left one throws
	float swing = armsUp ? 0 : (throwing < 1 ? -110.0f + 170.0f * throwing : wave * 0.6f);
	for (int side = -1; side <= 1; side += 2) {
		glPushMatrix();
		glTranslatef(side * 1.3f, 2.9f, 2.6f);
		if (armsUp)
			glRotatef(-70, 1, 0, 0);
		else if (side < 0)
			glRotatef(swing, 1, 0, 0);
		glRotatef(side * 25.0f, 0, 1, 0);
		setColor(doingShadows, LEG);
		gluCylinder(quadric(), 0.38, 0.32, 1.8, 10, 1);
		glTranslatef(0, 0, 1.8f);
		setColor(doingShadows, JOINT);
		drawEllipsoid(0, 0, 0, 0.42f, 0.42f, 0.42f);
		glRotatef(side * -40.0f, 0, 1, 0);
		setColor(doingShadows, SHELL2);
		drawEllipsoid(0, 0, 1.2f, 0.75f, 0.65f, 1.3f);			// the palm of the claw
		setColor(doingShadows, LEG);
		glPushMatrix();
		glTranslatef(0, 0.25f, 2.2f);
		glRotatef(-12 - 8 * fabsf(wave) / 15, 1, 0, 0);
		drawEllipsoid(0, 0, 0.6f, 0.3f, 0.22f, 0.8f);			// upper finger
		glPopMatrix();
		glPushMatrix();
		glTranslatef(0, -0.25f, 2.2f);
		glRotatef(12, 1, 0, 0);
		drawEllipsoid(0, 0, 0.55f, 0.28f, 0.2f, 0.75f);			// lower finger
		glPopMatrix();
		glPopMatrix();
	}
}

//************************************************************************
//
// * the snowmen, wherever they are (ground, stairs, track), facing the
//   way they walk. They are never still: they waddle when walking, and
//   otherwise hop a little, sway and wave their arms
//========================================================================
void TrainView::
drawSnowmen(bool doingShadows)
//========================================================================
{
	CGame& game = tw->m_Game;
	float t = game.gameTime;
	for (size_t i = 0; i < game.snowmen.size(); ++i) {
		const Snowman& sm = game.snowmen[i];
		if (sm.state == Snowman::KNOCKED)
			continue;
		float throwing = (t - sm.lastThrow) / 0.6f;
		bool carrying = sm.carrying >= 0;
		bool walking = !sm.path.empty() || sm.type == Snowman::THROWER;
		float phase = t * 3 + sm.phase;

		glPushMatrix();
		glTranslatef(sm.pos.x, sm.pos.y + (sm.pos.y < 0.01f ? groundY(sm.pos.x, sm.pos.z) : 0), sm.pos.z);
		if (sm.type == Snowman::BLOCKER && sm.path.empty())
			glRotatef(radiansToDegrees(atan2f(-sm.facing.x, -sm.facing.z)), 0, 1, 0);	// faces the train
		else
			glRotatef(radiansToDegrees(atan2f(sm.facing.x, sm.facing.z)), 0, 1, 0);
		if (sm.type != Snowman::THROWER)
			glScalef(0.75f, 0.75f, 0.75f);		// small enough for the stairs

		if (walking)
			glRotatef(6 * sinf(phase * 2), 0, 0, 1);					// waddle
		else {
			glTranslatef(0, 0.5f * fabsf(sinf(phase)), 0);			// hop
			glRotatef(4 * sinf(phase * 0.7f), 0, 0, 1);				// sway
		}
		drawSnowman(doingShadows, throwing, carrying, 15 * sinf(phase * 1.3f));

		// the kidnapped penguin, held up over the head
		if (carrying) {
			glTranslatef(0, 6.0f, 1.5f);
			glRotatef(90, 1, 0, 0);
			glTranslatef(0, -1.8f, 0);
			drawPenguin(doingShadows, true, scarfOf(game.penguins[sm.carrying]));
		}
		glPopMatrix();
	}
}

//************************************************************************
//
// * fish floating over the lanes, bobbing and turning, silver
//========================================================================
void TrainView::
drawFishRuns(bool doingShadows)
//========================================================================
{
	CGame& game = tw->m_Game;
	float t = (float)clock() / CLOCKS_PER_SEC;
	for (size_t r = 0; r < game.fishRuns.size(); ++r) {
		const FishRun& run = game.fishRuns[r];
		if (!run.active)
			continue;
		for (size_t k = 0; k < run.fish.size(); ++k) {
			const Fish& f = run.fish[k];
			if (f.eaten)
				continue;
			TrackFrame tf = m_pTrack->frameAtS(f.s);
			Pnt3f at = tf.pos + (f.lane * LANE_HALF_WIDTH) * tf.right +
					   (RAIL_TOP + 2.4f + 0.4f * sinf(t * 3 + k)) * tf.up;
			glPushMatrix();
			multFrame(at, tf);
			glRotatef(t * 90 + k * 25, 0, 1, 0);
			setColor(doingShadows, 205, 220, 235);
			drawEllipsoid(0, 0, 0, 0.45f, 0.55f, 1.25f);
			setColor(doingShadows, 150, 175, 205);
			drawEllipsoid(0, 0.15f, -0.2f, 0.12f, 0.35f, 0.7f);		// fin
			glPushMatrix();
			glTranslatef(0, 0, -1.3f);
			glRotatef(45, 0, 0, 1);
			drawBox(0.12f, 0.7f, 0.7f);								// tail
			glPopMatrix();
			setColor(doingShadows, 20, 20, 30);
			drawEllipsoid(0.32f, 0.12f, 0.75f, 0.1f, 0.1f, 0.1f);		// eyes
			drawEllipsoid(-0.32f, 0.12f, 0.75f, 0.1f, 0.1f, 0.1f);
			glPopMatrix();
		}
	}
}

//************************************************************************
//
// * crates with an empty car: a wooden box with a green +
//========================================================================
void TrainView::
drawCrates(bool doingShadows)
//========================================================================
{
	CGame& game = tw->m_Game;
	for (size_t c = 0; c < game.crates.size(); ++c) {
		const Crate& crate = game.crates[c];
		if (!crate.active)
			continue;
		TrackFrame f = m_pTrack->frameAtS(crate.s);
		glPushMatrix();
		multFrame(f.pos + (crate.lane * LANE_HALF_WIDTH) * f.right + RAIL_TOP * f.up, f);
		glRotatef(20 * sinf((float)clock() / CLOCKS_PER_SEC * 2 + (float)c), 0, 1, 0);
		setColor(doingShadows, 175, 125, 75);
		drawBoxAt(0, 1.6f, 0, 3.2f, 3.2f, 3.2f);
		setColor(doingShadows, 120, 80, 48);
		for (int k = -1; k <= 1; k += 2) {
			drawBoxAt(0, 1.6f + k * 1.0f, 0, 3.3f, 0.25f, 3.3f);		// bands
			drawBoxAt(k * 1.0f, 1.6f, 0, 0.25f, 3.3f, 3.3f);
		}
		setColor(doingShadows, 70, 200, 90);
		for (int side = -1; side <= 1; side += 2) {
			drawBoxAt(0, 1.6f, side * 1.66f, 1.6f, 0.45f, 0.1f);		// a + on both ends
			drawBoxAt(0, 1.6f, side * 1.66f, 0.45f, 1.6f, 0.1f);
		}
		glPopMatrix();
	}
}

//************************************************************************
//
// * an arch over the track from u0 to u1, R from the track (inner side
//   lit), in two alternating colors
//========================================================================
void TrainView::
drawArch(bool doingShadows, float u0, float u1, float R, const GLubyte* c0, const GLubyte* c1)
//========================================================================
{
	const int steps = 60;
	float s0 = m_pTrack->uToS(u0), s1 = m_pTrack->uToS(u1);
	for (int seg = 0; seg < 12; ++seg) {
		float a0 = seg * 3.14159f / 12, a1 = (seg + 1) * 3.14159f / 12;
		setColor(doingShadows, seg % 2 ? c1 : c0);
		glBegin(GL_QUAD_STRIP);
		for (int k = 0; k <= steps; ++k) {
			TrackFrame f = m_pTrack->frameAtS(s0 + (s1 - s0) * k / steps);
			Pnt3f n0 = cosf(a0) * f.right + sinf(a0) * f.up, n1 = cosf(a1) * f.right + sinf(a1) * f.up;
			Pnt3f p0 = f.pos + R * n0, p1 = f.pos + R * n1;
			glNormal3f(-n0.x, -n0.y, -n0.z);		// lit from the inside
			glVertex3f(p0.x, p0.y, p0.z);
			glVertex3f(p1.x, p1.y, p1.z);
		}
		glEnd();
	}
}

//************************************************************************
//
// * what goes with the elements in the slots: tunnels, the pool, the
//   tower, icicles... and the puff of snow when one is swapped
//========================================================================
void TrainView::
drawElements(bool doingShadows)
//========================================================================
{
	if (!m_pTrack->hasSlots())
		return;
	float t = (float)clock() / CLOCKS_PER_SEC;
	for (size_t k = 0; k < m_pTrack->slots.size(); ++k) {
		const TrackSlot& slot = m_pTrack->slots[k];
		const ElementInfo& info = elementInfo(slot.type);
		Pnt3f out = slot.outward, fw = slot.forward;
		Pnt3f across = fw * Pnt3f(0, 1, 0);		// sideways (either way)

		switch (slot.type) {
			case EL_ICE_CAVE:
				break;			// (the cave was removed: the track just runs through)
			case EL_SAKURA_ARCH:
				break;			// (the blossom arches were removed)
			case EL_SPLASH: {
				if (doingShadows)
					break;
				// the pool: real water drawn by the renderer (waves, sky, depth)
				TrackFrame pool = levelFrame(m_pTrack->frameAtU(slot.at((info.pool[0] + info.pool[1]) / 2)));
				if (!doingShadows)
					renderer.addPond(pool.pos.x, pool.pos.z, 20.0f, 36.0f, atan2f(pool.forward.x, pool.forward.z),
					                 groundY(pool.pos.x, pool.pos.z) + 0.15f);
				break;
			}
			case EL_TILT: {
				// the piece's pivot sits on a tall ice tower (just behind it,
				// clear of the track going down)
				TrackFrame f = levelFrame(m_pTrack->frameAtU(slot.at(info.pivot)));
				Pnt3f p = f.pos + (-3.0f) * f.forward;
				setColor(doingShadows, 150, 185, 220);
				drawBoxAt(p.x, (p.y - 1) / 2, p.z, 4, p.y - 1, 4);
				break;
			}
			case EL_DIP: case EL_ICICLES: case EL_AVALANCHE: {
				float s0 = m_pTrack->uToS(slot.at(info.deco[0])), s1 = m_pTrack->uToS(slot.at(info.deco[1]));
				int q = 0;
				for (float s = s0; s <= s1; s += 6, ++q) {
					TrackFrame f = levelFrame(m_pTrack->frameAtS(s));
					for (int side = -1; side <= 1; side += 2) {
						float jitter = (float)((q * 7 + side * 3 + 11) % 5);
						Pnt3f p = f.pos + (side * (12.0f + jitter)) * f.right;
						if (slot.type == EL_DIP) {
							// sand banks: the track runs down in a trench
							setColor(doingShadows, 196, 172, 128);
							drawEllipsoid(p.x, 2, p.z, 7, 6 + jitter, 6);
						} else if (slot.type == EL_ICICLES) {
							// bamboo poles up from the ground, some leaning in
							setColor(doingShadows, 128, 142, 68);
							glPushMatrix();
							glTranslatef(p.x, groundY(p.x, p.z), p.z);
							glRotatef(-90 + side * 8.0f * (q % 3), 1, 0, 0);
							gluCylinder(quadric(), 1.6, 0, 10 + 2 * jitter, 8, 1);
							glPopMatrix();
						} else if (side == 1) {
							// a sand dune on the outside
							Pnt3f bank = f.pos + 22.0f * out;
							setColor(doingShadows, 200, 178, 134);
							drawEllipsoid(bank.x, 4, bank.z, 12, 16, 10);
						}
					}
				}
				if (slot.type == EL_AVALANCHE && !doingShadows) {
					setColor(false, 250, 252, 255);
					for (int c = 0; c < 14; ++c) {
						float ph = fmodf(t * 0.5f + c * 0.37f, 1.0f);
						float s = s0 + (s1 - s0) * ((c * 0.618f) - floorf(c * 0.618f));
						TrackFrame f = levelFrame(m_pTrack->frameAtS(s));
						Pnt3f p = f.pos + (26 - 20 * ph) * out + Pnt3f(0, 30 * (1 - ph) * (1 - ph), 0);
						drawEllipsoid(p.x, (std::max)(p.y, 1.5f), p.z, 1.6f, 1.4f, 1.6f);
					}
				}
				break;
			}
			default:
				break;
		}

		// the puff of snow while it is swapped
		float fog = tw->gameMode ? (tw->m_Game.gameTime - tw->m_Game.fogStart[k]) / SWAP_FOG_TIME : 2;
		if (fog >= 0 && fog < 1 && !doingShadows) {
			float a = sinf(fog * 3.14159f);
			glDisable(GL_LIGHTING);
			glEnable(GL_BLEND);
			glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
			glDepthMask(GL_FALSE);
			glColor4f(0.96f, 0.97f, 1.0f, 0.75f * a);
			for (int c = 0; c < 40; ++c) {
				float along = 6 + 88 * ((c * 0.618f) - floorf(c * 0.618f));
				float side = ((c * 0.414f) - floorf(c * 0.414f)) * 70 - 25;
				float up = ((c * 0.732f) - floorf(c * 0.732f)) * 40;
				Pnt3f p = slot.local(along, up, side);
				float r = (8 + 6 * ((c * 0.3f) - floorf(c * 0.3f))) * (0.6f + 0.6f * a);
				glPushMatrix();
				glTranslatef(p.x, p.y, p.z);
				gluSphere(quadric(), r, 10, 6);
				glPopMatrix();
			}
			glDepthMask(GL_TRUE);
			glDisable(GL_BLEND);
			glEnable(GL_LIGHTING);
		}
	}
}

//************************************************************************
//
// * strings of colored flags along the track, on poles at its edges
//   (not on the loop, and not where the stairways come up)
//========================================================================
void TrainView::
drawBunting(bool doingShadows)
//========================================================================
{
	static const GLubyte FLAGS[6][3] = {
		{ 235, 70, 80 }, { 255, 190, 40 }, { 80, 190, 110 }, { 70, 150, 235 }, { 180, 100, 220 }, { 255, 130, 60 } };
	const float step = 24;
	float len = m_pTrack->totalLength;
	float edge = (tw->gameMode ? LANE_HALF_WIDTH : 0) + RAIL_GAUGE + 2.5f;
	int n = (int)(len / step);

	auto usable = [&](int k, TrackFrame& f) {
		f = m_pTrack->frameAtS(k * len / n);
		if (f.up.y < 0.9f)
			return false;
		// not on the elements (they come and go)
		if (m_pTrack->slotAt(m_pTrack->sToU(k * len / n), 0.5f) >= 0)
			return false;
		if (tw->gameMode)
			for (size_t i = 0; i < tw->m_Game.stairways.size(); ++i) {
				float d = fabsf(tw->m_Game.stairways[i].s - k * len / n);
				if ((std::min)(d, len - d) < 10)
					return false;
			}
		return true;
	};

	for (int k = 0; k < n; ++k) {
		TrackFrame f, g;
		if (!usable(k, f))
			continue;
		bool next = usable((k + 1) % n, g);
		for (int side = -1; side <= 1; side += 2) {
			Pnt3f base = f.pos + (side * edge) * f.right;
			Pnt3f top = base + 5.0f * f.up;
			setColor(doingShadows, 95, 70, 50);
			glPushMatrix();
			multFrame(base, f);
			drawBoxAt(0, 2.5f, 0, 0.25f, 5.0f, 0.25f);
			glPopMatrix();
			if (!next || doingShadows)
				continue;

			// the string sags between the poles; flags hang from it
			Pnt3f top2 = g.pos + (side * edge) * g.right + 5.0f * g.up;
			glDisable(GL_LIGHTING);
			glColor3ub(90, 80, 70);
			glBegin(GL_LINE_STRIP);
			for (int q = 0; q <= 8; ++q) {
				float t = q / 8.0f;
				Pnt3f p = (1 - t) * top + t * top2 + Pnt3f(0, -1.2f * sinf(t * 3.14159f), 0);
				glVertex3f(p.x, p.y, p.z);
			}
			glEnd();
			glBegin(GL_TRIANGLES);
			for (int q = 1; q < 8; ++q) {
				float t0 = (q - 0.35f) / 8, t1 = (q + 0.35f) / 8, tm = q / 8.0f;
				Pnt3f a = (1 - t0) * top + t0 * top2 + Pnt3f(0, -1.2f * sinf(t0 * 3.14159f), 0);
				Pnt3f b = (1 - t1) * top + t1 * top2 + Pnt3f(0, -1.2f * sinf(t1 * 3.14159f), 0);
				Pnt3f c = (1 - tm) * top + tm * top2 + Pnt3f(0, -1.2f * sinf(tm * 3.14159f) - 1.3f, 0);
				const GLubyte* col = FLAGS[(k * 7 + q) % 6];
				glColor3ub(col[0], col[1], col[2]);
				glVertex3f(a.x, a.y, a.z);
				glVertex3f(b.x, b.y, b.z);
				glVertex3f(c.x, c.y, c.z);
			}
			glEnd();
			glEnable(GL_LIGHTING);
		}
	}
}

// a paper lantern hanging at (x, y, z): it glows (no lighting)
static void drawLantern(bool doingShadows, float x, float y, float z, const GLubyte* color)
{
	setColor(doingShadows, 60, 45, 35);
	drawBoxAt(x, y + 1.1f, z, 0.5f, 0.2f, 0.5f);
	drawBoxAt(x, y - 1.1f, z, 0.5f, 0.2f, 0.5f);
	if (!doingShadows)
		glDisable(GL_LIGHTING);
	setColor(doingShadows, color);
	drawEllipsoid(x, y, z, 0.8f, 1.0f, 0.8f);
	if (!doingShadows)
		glEnable(GL_LIGHTING);
}

//************************************************************************
//
// * ice stairs up to the track on both sides: solid steps from the ground
//========================================================================
void TrainView::
drawStairways(bool doingShadows)
//========================================================================
{
	CGame& game = tw->m_Game;
	for (size_t i = 0; i < game.stairways.size(); ++i) {
		const Stairway& st = game.stairways[i];
		for (int side = 0; side < 2; ++side) {
			const Pnt3f& top = st.top[side];
			const Pnt3f& bottom = st.bottom[side];
			float dx = top.x - bottom.x, dz = top.z - bottom.z;
			float run = sqrtf(dx * dx + dz * dz);
			int n = (std::max)(4, (int)(top.y / 1.2f));

			glPushMatrix();
			glTranslatef(bottom.x, groundY(bottom.x, bottom.z), bottom.z);
			glRotatef(radiansToDegrees(atan2f(dx, dz)), 0, 1, 0);		// +z goes up the stairs
			// wooden steps: a dark frame under each plank
			for (int k = 0; k < n; ++k) {
				float y = top.y * (k + 1) / n;
				setColor(doingShadows, 110, 74, 48);
				drawBoxAt(0, (y - 0.3f) / 2, run * (k + 0.5f) / n, 4.6f, y - 0.3f, run / n);
				if (k % 2)
					setColor(doingShadows, 170, 118, 72);
				else
					setColor(doingShadows, 150, 102, 62);
				drawBoxAt(0, y - 0.15f, run * (k + 0.5f) / n, 5.0f, 0.3f, run / n + 0.1f);
			}
			// wooden railings on posts
			setColor(doingShadows, 100, 68, 44);
			for (int r = -1; r <= 1; r += 2)
				for (int k = 0; k <= n; k += 2) {
					float y = top.y * k / n;
					drawBoxAt(r * 2.6f, y + 1.5f, run * k / n, 0.3f, 3.0f, 0.3f);
				}
			for (int r = -1; r <= 1; r += 2) {
				glPushMatrix();
				glTranslatef(r * 2.6f, top.y / 2 + 1.5f, run / 2);
				glRotatef(-radiansToDegrees(atan2f(top.y, run)), 1, 0, 0);
				drawBox(0.3f, 0.3f, sqrtf(run * run + top.y * top.y));
				glPopMatrix();
			}
			glPopMatrix();
		}
	}
}

//************************************************************************
//
// * igloos on ice platforms raised to track height beside the track,
//   and a station sign before each one
//========================================================================
void TrainView::
drawHouses(bool doingShadows)
//========================================================================
{
	CGame& game = tw->m_Game;

	// the fishing holes in the frozen lakes: a ragged hole, deep water in
	// the middle getting lighter towards the edge, a rim of packed snow,
	// broken ice around it and a bucket of fish
	for (size_t h = 0; h < game.houses.size(); ++h) {
		const Pnt3f& hole = game.houses[h].pond;
		if (h > 0 && hole.x == game.houses[0].pond.x && hole.z == game.houses[0].pond.z)
			continue;
		const float R = FISHING_HOLE_RADIUS;
		const int n = 32;
		glPushMatrix();
		glTranslatef(hole.x, 0, hole.z);

		// the water itself is drawn by the renderer
		if (!doingShadows)
			renderer.addPond(hole.x, hole.z, R * 1.08f, R * 1.08f, 0.0f, groundY(hole.x, hole.z) + 0.12f);

		// stones lying around
		setColor(doingShadows, 120, 112, 100);
		for (int k = 0; k < 7; ++k) {
			float a = k * 0.9f + 0.4f, d = R + 2.5f + 1.5f * sinf(k * 2.3f);
			glPushMatrix();
			glTranslatef(d * cosf(a), 0.3f, d * sinf(a));
			glRotatef(k * 47.0f, 0, 1, 0);
			glRotatef(8.0f * (k % 3 - 1), 1, 0, 0);
			drawBox(1.4f + 0.3f * (k % 2), 0.5f, 1.0f + 0.2f * (k % 3));
			glPopMatrix();
		}

		// a wooden bucket with fish sticking out
		glPushMatrix();
		glTranslatef(R + 4.5f, 0, 1.5f);
		glRotatef(-90, 1, 0, 0);
		setColor(doingShadows, 140, 95, 60);
		gluCylinder(quadric(), 1.0, 1.25, 1.8, 14, 1);
		gluDisk(quadric(), 0, 1.0, 14, 1);
		glPopMatrix();
		setColor(doingShadows, 200, 215, 230);
		drawEllipsoid(0.3f + R + 4.5f, 2.0f, 1.3f, 0.25f, 0.8f, 0.35f);
		drawEllipsoid(-0.3f + R + 4.5f, 1.9f, 1.8f, 0.25f, 0.7f, 0.35f);

		glPopMatrix();
	}

	for (size_t h = 0; h < game.houses.size(); ++h) {
		const House& house = game.houses[h];
		const GLubyte* c = HOUSE_COLORS[h % NUM_HOUSES];
		GLubyte igloo[3] = { (GLubyte)(c[0] / 3 + 170), (GLubyte)(c[1] / 3 + 170), (GLubyte)(c[2] / 3 + 170) };
		int side = house.side;

		TrackFrame f = levelFrame(m_pTrack->frameAtS(house.s));
		float top = f.pos.y + RAIL_BOTTOM;		// platform at the height of the ties
		glPushMatrix();
		multFrame(Pnt3f(f.pos.x, top, f.pos.z), f);

		// local x is to the left, so the right side of the track is -x
		// a wooden deck on wooden posts
		float cx = -side * 16.0f;
		setColor(doingShadows, 155, 106, 66);
		drawBoxAt(cx, -0.5f, 0, 16, 1, 24);
		setColor(doingShadows, 110, 74, 48);
		for (int plank = -5; plank <= 5; ++plank)
			drawBoxAt(cx, 0.02f, plank * 2.2f, 16, 0.05f, 0.15f);
		if (top > 1.5f)
			for (int px = -1; px <= 1; px += 2)
				for (int pz = -1; pz <= 1; pz += 2)
					drawBoxAt(cx + px * 6.5f, -(top + 1) / 2, pz * 10.0f, 1.4f, top - 1, 1.4f);

		// the igloo, its tunnel pointing at the track
		glPushMatrix();
		glTranslatef(cx, 0, 0);
		glPushMatrix();
		glRotatef(side * 90.0f, 0, 1, 0);
		bool hut = drawModelHere(MODEL_HUT);		// a thatched hut instead of the igloo
		glPopMatrix();
		if (hut) {
			glPopMatrix();
			goto penguinsAtHome;
		}
		// a thatched hut: bamboo walls, a steep straw roof, a door to the track,
		// a band in the house color under the roof
		glPushMatrix();
		glRotatef(-90, 1, 0, 0);
		setColor(doingShadows, 168, 138, 88);
		gluCylinder(quadric(), 4.6, 4.6, 4.2, 20, 1);			// walls
		setColor(doingShadows, igloo);
		glTranslatef(0, 0, 3.6f);
		gluCylinder(quadric(), 4.65, 4.65, 0.6, 20, 1);			// colored band
		glTranslatef(0, 0, 0.6f);
		setColor(doingShadows, 150, 118, 66);
		gluDisk(quadric(), 0, 6.6, 20, 1);
		gluCylinder(quadric(), 6.6, 0.2, 5.4, 20, 1);			// straw roof
		glPopMatrix();
		glRotatef(side * 90.0f, 0, 1, 0);
		setColor(doingShadows, 45, 32, 20);
		drawBoxAt(0, 1.4f, 4.55f, 1.8f, 2.8f, 0.2f);				// door
		glPopMatrix();

	penguinsAtHome:
		// the penguins that made it home, lined up on the platform
		int shown = (std::min)(house.delivered, 6);
		for (int k = 0; k < shown; ++k) {
			glPushMatrix();
			glTranslatef(cx + side * 6.0f, 0, -9.0f + 3.6f * k);
			glRotatef(side * 90.0f, 0, 1, 0);
			glScalef(0.6f, 0.6f, 0.6f);
			drawPenguin(doingShadows, true, (int)h);
			glPopMatrix();
		}

		// lanterns on posts at the corners of the deck
		static const GLubyte LANTERNS[2][3] = { { 255, 110, 60 }, { 255, 200, 70 } };
		for (int px = -1; px <= 1; px += 2)
			for (int pz = -1; pz <= 1; pz += 2) {
				setColor(doingShadows, 95, 65, 42);
				drawBoxAt(cx + px * 7.5f, 2.2f, pz * 11.5f, 0.3f, 4.4f, 0.3f);
				drawLantern(doingShadows, cx + px * 7.5f, 5.5f, pz * 11.5f, LANTERNS[(px + pz + 2) / 2 % 2]);
			}
		glPopMatrix();

		// station sign: a post with a board in the house color
		TrackFrame sf = levelFrame(m_pTrack->frameAtS(house.stationS));
		Pnt3f post = sf.pos + (side * (LANE_HALF_WIDTH + RAIL_GAUGE + 4.0f)) * sf.right;
		float postTop = post.y + 8;
		setColor(doingShadows, 120, 82, 52);
		drawBoxAt(post.x, postTop / 2, post.z, 0.5f, postTop, 0.5f);
		glPushMatrix();
		multFrame(Pnt3f(post.x, postTop, post.z), sf);
		setColor(doingShadows, c);
		drawBox(5, 3, 0.3f);
		setColor(doingShadows, 255, 255, 255);
		drawBoxAt(0, 0, 0.2f, 3.6f, 0.5f, 0.1f);
		drawBoxAt(0, 0, -0.2f, 3.6f, 0.5f, 0.1f);
		static const GLubyte SIGN_LANTERN[3] = { 255, 120, 70 };
		drawLantern(doingShadows, -2.2f, -2.6f, 0, SIGN_LANTERN);
		drawLantern(doingShadows, 2.2f, -2.6f, 0, SIGN_LANTERN);
		glPopMatrix();
	}
}

//************************************************************************
//
// * fire balls, flying seats and flying penguins (no shadows)
//========================================================================
void TrainView::
drawEffects()
//========================================================================
{
	CGame& game = tw->m_Game;

	// a tropical downpour: rain falling around the train
	if (game.event == GameEvent::BLIZZARD) {
		TrackFrame f = m_pTrack->frameAtU(m_pTrack->trainU);
		float t = (float)clock() / CLOCKS_PER_SEC;
		glDisable(GL_LIGHTING);
		glColor3f(0.62f, 0.68f, 0.74f);
		glBegin(GL_QUADS);
		for (int k = 0; k < 700; ++k) {
			float a = k * 2.399f, d = 4 + fmodf(k * 7.31f, 70);
			float x = f.pos.x + d * cosf(a) + fmodf(t * 18 + k * 3.7f, 40) - 20;
			float z = f.pos.z + d * sinf(a);
			float y = f.pos.y + 30 - fmodf(t * 9 + k * 1.37f, 40);
			float r = 0.18f;
			glVertex3f(x - r, y, z); glVertex3f(x, y + r, z); glVertex3f(x + r, y, z); glVertex3f(x, y - r, z);
		}
		glEnd();
		glEnable(GL_LIGHTING);
	}

	for (size_t i = 0; i < game.debris.size(); ++i) {
		const Debris& d = game.debris[i];
		glPushMatrix();
		glTranslatef(d.pos.x, d.pos.y, d.pos.z);
		if (d.kind == Debris::FIRE) {
			float t = d.age / 0.8f;
			if (t < 1) {
				glDisable(GL_LIGHTING);
				glEnable(GL_BLEND);
				glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
				glDepthMask(GL_FALSE);
				glColor4f(1.0f, 0.85f - 0.5f * t, 0.2f, 1 - t);
				gluSphere(quadric(), 2 + 8 * t, 16, 12);
				glColor4f(1.0f, 1.0f, 0.7f, (1 - t) * 0.8f);
				gluSphere(quadric(), 1 + 4 * t, 12, 8);
				glDepthMask(GL_TRUE);
				glDisable(GL_BLEND);
				glEnable(GL_LIGHTING);
			}
		} else {
			glRotatef(d.spin * d.age, 1, 0.3f, 0.5f);
			if (d.kind == Debris::SEAT) {
				glColor3ub(200, 30, 24);
				drawBoxAt(0, 0, 0, 4.0f, 1.0f, 5.0f);
				drawBoxAt(0, 1.3f, -2.2f, 4.0f, 2.6f, 0.6f);
			} else if (d.kind == Debris::SNOWMAN) {
				glScalef(0.75f, 0.75f, 0.75f);
				glTranslatef(0, -2.5f, 0);
				drawSnowman(false, 1, true);
			} else if (d.kind == Debris::WATER) {
				float fade = (std::max)(0.0f, 1 - d.age / 1.2f);
				glDisable(GL_LIGHTING);
				glEnable(GL_BLEND);
				glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
				glColor4f(0.85f, 0.93f, 1.0f, fade);
				gluSphere(quadric(), 0.45, 6, 4);
				glDisable(GL_BLEND);
				glEnable(GL_LIGHTING);
			} else
				drawPenguin(false, true, d.home);
		}
		glPopMatrix();
	}
}



// a cherry tree at the origin, about 12 tall; hue picks its pinks
static void drawSakura(bool doingShadows, float hue)
{
	setColor(doingShadows, 95, 60, 50);
	drawBoxAt(0, 3.0f, 0, 1.1f, 6.0f, 1.1f);
	for (int b = -1; b <= 1; b += 2) {
		glPushMatrix();
		glTranslatef(0, 5.0f, 0);
		glRotatef(b * 35.0f, 0, 0, 1);
		drawBoxAt(0, 1.5f, 0, 0.6f, 3.0f, 0.6f);
		glPopMatrix();
	}
	const float blobs[5][4] = {
		{ 0, 8.6f, 0, 3.4f }, { 2.4f, 7.6f, 1.0f, 2.5f }, { -2.2f, 7.8f, -1.2f, 2.7f },
		{ 0.8f, 10.0f, -1.5f, 2.3f }, { -1.2f, 9.7f, 1.6f, 2.2f } };
	for (int k = 0; k < 5; ++k) {
		setColor(doingShadows, BLOSSOM_COLORS[(k + (int)(hue * 4)) % 4]);
		drawEllipsoid(blobs[k][0], blobs[k][1], blobs[k][2], blobs[k][3], blobs[k][3] * 0.85f, blobs[k][3]);
	}
}

//************************************************************************
//
// * scenery: snowy pines, snow bushes, ice rocks and ice crystals
//   scattered at many distances (never on the track), and snowy
//   mountains on the horizon
//========================================================================
void TrainView::
drawScenery(bool doingShadows)
//========================================================================
{
	// a fixed pseudo random sequence, so the scenery is the same every frame
	unsigned int seed = 12345;
	auto rnd = [&seed]() {
		seed = seed * 1103515245u + 12345u;
		return ((seed >> 16) & 0x7fff) / 32767.0f;
	};

	// samples of the track, to keep the scenery off it
	vector<Pnt3f> trackPts;
	for (float s = 0; s < m_pTrack->totalLength; s += 6)
		trackPts.push_back(m_pTrack->frameAtS(s).pos);

	for (int i = 0; i < 170; ++i) {
		// half of them near the track, so there is always something close by
		float range = (i % 2) ? 700.0f : 320.0f;
		float x = (rnd() * 2 - 1) * range;
		float z = (rnd() * 2 - 1) * range;
		float size = 0.7f + rnd() * 1.1f;
		float hue = rnd();
		int kind = (int)(rnd() * 8);	// 0,1 = pine, 2 = bush, 3 = rock, 4 = crystal, 5 = cherry, 6,7 = flowers
		if ((perfLevel >= 1 && (i & 1)) || (perfLevel >= 2 && (i & 2)))
			continue;

		bool nearTrack = false;
		for (size_t k = 0; k < trackPts.size() && !nearTrack; ++k) {
			float dx = trackPts[k].x - x, dz = trackPts[k].z - z;
			nearTrack = dx * dx + dz * dz < 34 * 34;
		}
		if (nearTrack)
			continue;

		glPushMatrix();
		glTranslatef(x, groundY(x, z), z);
		glScalef(size, size, size);
		if (kind <= 1) {
			float height = 9 + 4 * hue;
			setColor(doingShadows, 95, 70, 55);
			drawBoxAt(0, 1.5f, 0, 1.0f, 3, 1.0f);
			glTranslatef(0, 2.5f, 0);
			glRotatef(-90, 1, 0, 0);
			setColor(doingShadows, (GLubyte)(30 + 25 * hue), (GLubyte)(85 + 35 * hue), (GLubyte)(70 + 20 * hue));
			gluCylinder(quadric(), 3.5, 0, height, 14, 1);
			// snow on the top and on the lower branches
			setColor(doingShadows, 245, 248, 255);
			glTranslatef(0, 0, height * 0.55f);
			gluCylinder(quadric(), 3.5 * 0.47, 0, height * 0.45, 14, 1);
			glTranslatef(0, 0, -height * 0.4f);
			gluDisk(quadric(), 0, 3.5 * 0.88, 14, 1);
		} else if (kind == 2) {
			setColor(doingShadows, 240, 245, 252);
			drawEllipsoid(0, 1.2f, 0, 3.0f, 2.2f, 2.6f);
		} else if (kind == 3) {
			GLubyte g = (GLubyte)(120 + 40 * hue);
			setColor(doingShadows, g, (GLubyte)(g + 15), (GLubyte)(g + 35));
			drawEllipsoid(0, 0.6f, 0, 2.5f, 1.4f, 1.9f);
			setColor(doingShadows, 245, 248, 255);
			drawEllipsoid(0, 1.3f, 0, 1.8f, 0.6f, 1.4f);
		} else if (kind == 5) {
			drawSakura(doingShadows, hue);
		} else if (kind >= 6) {
			// a green mound with flowers of several colors
			static const GLubyte BLOOMS[5][3] = {
				{ 235, 60, 80 }, { 255, 205, 40 }, { 170, 90, 230 }, { 255, 140, 50 }, { 80, 140, 240 } };
			setColor(doingShadows, 90, 160, 80);
			drawEllipsoid(0, 0.3f, 0, 3.2f, 0.8f, 2.6f);
			for (int k = 0; k < 9; ++k) {
				float a = k * 2.399f, d = 0.6f + 1.9f * ((k * 37) % 10) / 10.0f;
				setColor(doingShadows, BLOOMS[(k + (int)(hue * 5)) % 5]);
				drawEllipsoid(d * cosf(a), 0.95f + 0.1f * (k % 3), d * sinf(a), 0.45f, 0.35f, 0.45f);
			}
		} else {
			setColor(doingShadows, (GLubyte)(140 + 40 * hue), 215, 245);
			for (int k = 0; k < 3; ++k) {
				glPushMatrix();
				glRotatef(k * 120.0f + hue * 60, 0, 1, 0);
				glRotatef(-90 + 15.0f * (k - 1), 1, 0, 0);
				gluCylinder(quadric(), 0.9, 0, 5 + 3 * hue + k, 6, 1);
				glPopMatrix();
			}
		}
		glPopMatrix();
	}

	// the cherry groves (where they don't overlap the track)
	for (int g = 0; g < NUM_GROVES; ++g) {
		int trees = (int)(SAKURA_GROVES[g][2] / 7);
		for (int k = 0; k < trees; ++k) {
			float a = k * 2.399f + g, d = sqrtf((k + 0.5f) / trees) * SAKURA_GROVES[g][2] * 0.8f;
			float x = SAKURA_GROVES[g][0] + d * cosf(a), z = SAKURA_GROVES[g][1] + d * sinf(a);
			bool nearTrack = false;
			for (size_t q = 0; q < trackPts.size() && !nearTrack; ++q) {
				float dx = trackPts[q].x - x, dz = trackPts[q].z - z;
				nearTrack = dx * dx + dz * dz < 30 * 30;
			}
			if (nearTrack)
				continue;
			glPushMatrix();
			glTranslatef(x, groundY(x, z), z);
			glRotatef(k * 53.0f, 0, 1, 0);
			float size = 0.9f + 0.35f * sinf(k * 1.7f + g);
			glScalef(size, size, size);
			drawSakura(doingShadows, (float)((k + g) % 4) / 4);
			glPopMatrix();
		}
	}

	// snowy mountains around the world: a fixed reference on the horizon.
	// they are so far away that they don't need shadows
	if (doingShadows)
		return;

	// petals drifting down in the cherry groves
	float t = (float)clock() / CLOCKS_PER_SEC;
	glDisable(GL_LIGHTING);
	glBegin(GL_QUADS);
	for (int g = 0; g < NUM_GROVES; ++g)
		for (int k = 0; k < 45; ++k) {
			float ph = k * 0.618f + g * 0.37f;
			ph -= floorf(ph);
			float a = k * 2.399f, d = sqrtf(ph) * SAKURA_GROVES[g][2];
			float x = SAKURA_GROVES[g][0] + d * cosf(a) + 3 * sinf(t * 0.8f + k);
			float z = SAKURA_GROVES[g][1] + d * sinf(a) + 3 * cosf(t * 0.6f + k * 1.3f);
			float y = 14 - fmodf(t * 1.6f + ph * 14, 14);
			float s = 0.35f, tilt = sinf(t * 3 + k);
			const GLubyte* c = BLOSSOM_COLORS[k % 4];
			glColor3ub(c[0], c[1], c[2]);
			glVertex3f(x - s, y - s * tilt, z);
			glVertex3f(x, y, z - s);
			glVertex3f(x + s, y + s * tilt, z);
			glVertex3f(x, y, z + s);
		}
	glEnd();
	glEnable(GL_LIGHTING);
	for (int i = 0; i < 18; ++i) {
		float angle = (i + rnd() * 0.6f) * 2 * 3.14159f / 18;
		float dist = 1000 + rnd() * 120;
		float radius = 180 + rnd() * 90;
		float height = 150 + rnd() * 120;
		GLubyte shade = (GLubyte)(110 + rnd() * 35);
		glPushMatrix();
		glTranslatef(dist * cosf(angle), 0, dist * sinf(angle));
		glRotatef(-90, 1, 0, 0);
		glColor3ub(shade - 10, shade + 10, shade + 35);
		gluCylinder(quadric(), radius, 0, height, 24, 1);
		glColor3ub(240, 245, 252);
		glTranslatef(0, 0, height * 0.62f);
		gluCylinder(quadric(), radius * 0.38f, 0, height * 0.38f, 24, 1);
		glPopMatrix();
	}
}

//************************************************************************
//
// * a sky dome: pale at the horizon, deeper blue overhead
//========================================================================
void TrainView::
drawSky()
//========================================================================
{
	const float zenith[3] = { 0.36f, 0.56f, 0.88f };
	const float radius = 1800;
	const int rings = 8, segments = 32;

	glDisable(GL_LIGHTING);
	glDisable(GL_FOG);
	glDepthMask(GL_FALSE);
	for (int r = 0; r < rings; ++r) {
		glBegin(GL_QUAD_STRIP);
		for (int s = 0; s <= segments; ++s) {
			float az = s * 2 * 3.14159f / segments;
			for (int k = 0; k < 2; ++k) {
				float t = (float)(r + k) / rings;		// 0 = horizon, 1 = top
				float el = t * 3.14159f / 2;
				float c = 1 - (1 - t) * (1 - t);		// stays pale near the horizon
				glColor3f(HORIZON[0] + c * (zenith[0] - HORIZON[0]),
						  HORIZON[1] + c * (zenith[1] - HORIZON[1]),
						  HORIZON[2] + c * (zenith[2] - HORIZON[2]));
				glVertex3f(radius * cosf(el) * cosf(az), radius * sinf(el) - 40,
						   radius * cosf(el) * sinf(az));
			}
		}
		glEnd();
	}
	glDepthMask(GL_TRUE);
	glEnable(GL_LIGHTING);
}

//************************************************************************
//
// * snow: soft patches of white and pale blue from a few sine waves at
//   unrelated frequencies (no repeating pattern to flicker), with two
//   frozen lakes inside the loops of the figure 8
//========================================================================
static void snowRGB(float x, float z, float out[3])
{
	float n = sinf(x * 0.031f + 1.7f) * sinf(z * 0.027f + 0.4f)
			+ 0.6f * sinf(x * 0.071f - z * 0.053f + 2.1f)
			+ 0.4f * sinf(x * 0.013f + z * 0.019f);
	float t = (std::min)((std::max)(0.5f + 0.25f * n, 0.0f), 1.0f);
	float r = 0.70f + 0.20f * t, g = 0.77f + 0.16f * t, b = 0.88f + 0.10f * t;

	// frozen lakes: blue ice, a little lighter at the edge
	const float lakes[2][4] = { { -140, 0, 60, 38 }, { 125, 0, 55, 34 } };
	for (int i = 0; i < 2; ++i) {
		float dx = (x - lakes[i][0]) / lakes[i][2], dz = (z - lakes[i][1]) / lakes[i][3];
		float d = sqrtf(dx * dx + dz * dz);
		float m = (std::min)((std::max)((1.08f - d) / 0.12f, 0.0f), 1.0f);
		float ice = 0.5f + 0.5f * sinf(x * 0.09f + z * 0.05f);
		r += m * (0.38f + 0.10f * ice - r);
		g += m * (0.66f + 0.08f * ice - g);
		b += m * (0.86f + 0.05f * ice - b);
	}
	// melted snow under the cherry groves: grass, with fallen petals
	for (int i = 0; i < NUM_GROVES; ++i) {
		float dx = x - SAKURA_GROVES[i][0], dz = z - SAKURA_GROVES[i][1];
		float d = sqrtf(dx * dx + dz * dz) / (SAKURA_GROVES[i][2] * 1.25f);
		float m = (std::min)((std::max)((1.0f - d) / 0.3f, 0.0f), 1.0f);
		if (m <= 0)
			continue;
		float grass = 0.5f + 0.5f * sinf(x * 0.21f) * sinf(z * 0.17f);
		r += m * (0.52f + 0.1f * grass - r);
		g += m * (0.74f + 0.08f * grass - g);
		b += m * (0.45f - b);
		float pink = m * 0.45f * (std::max)(0.0f, sinf(x * 0.33f + 1) * sinf(z * 0.29f + 2));
		r += pink * (1.0f - r);
		g += pink * (0.75f - g);
		b += pink * (0.84f - b);
	}
	out[0] = r;
	out[1] = g;
	out[2] = b;
}

static void snowColor(float x, float z)
{
	float c[3];
	snowRGB(x, z, c);
	glColor3fv(c);
}

void TrainView::
drawGround()
//========================================================================
{
	// the hills only change with the track (or the Terrain button): record
	// the ground, and record it again then
	terrain.on = tw->terrainButton->value() != 0;
	bool changed = terrain.update(*m_pTrack, tw->gameMode);
	if (groundList && !changed) {
		glCallList(groundList);
		return;
	}
	if (!groundList)
		groundList = glGenLists(1);
	glNewList(groundList, GL_COMPILE_AND_EXECUTE);

	const float size = TERRAIN_SIZE;
	const int cells = TERRAIN_CELLS;
	const float step = Terrain::step();

	// no lighting on the ground, so the hills are shaded here: slopes that
	// face the sun are lighter, the others darker (level ground is as before)
	const float sun[3] = { 0.45f, 0.80f, 0.40f };
	const float sunLen = sqrtf(sun[0] * sun[0] + sun[1] * sun[1] + sun[2] * sun[2]);
	auto vertex = [&](int i, int j) {
		float x = -size + i * step, z = -size + j * step;
		float y = terrain.at(i, j);
		float n[3];
		terrain.normal(x, z, n);
		float shade = (n[0] * sun[0] + n[1] * sun[1] + n[2] * sun[2]) / sunLen / (sun[1] / sunLen);
		shade = 0.45f + 0.55f * (std::min)((std::max)(shade, 0.0f), 1.25f);
		float c[3];
		snowRGB(x, z, c);
		glColor3f(c[0] * shade, c[1] * shade, c[2] * shade);
		glNormal3fv(n);
		glVertex3f(x, y, z);
	};
	for (int i = 0; i < cells; ++i) {
		glBegin(GL_QUAD_STRIP);
		for (int j = 0; j <= cells; ++j) {
			vertex(i + 1, j);
			vertex(i, j);
		}
		glEnd();
	}
	glEndList();
}

//************************************************************************
//
// * the game's heads up display, drawn over the 3D view:
//   top bar with seats / penguins / home / time / score, short
//   messages in the middle, and the results when the time is up
//========================================================================

// icons (Lucide, rendered to white PNGs that we tint)
enum { ICON_SEAT, ICON_BIRD, ICON_HOUSE, ICON_TIMER, ICON_TROPHY, ICON_FLAME,
	   ICON_FISH, ICON_TARGET, ICON_ZAP, ICON_SNOW, ICON_SPARKLES, ICON_BOMB, NUM_ICONS };
static const char* ICON_NAMES[NUM_ICONS] = { "armchair", "bird", "house", "timer", "trophy", "flame",
	"fish", "target", "zap", "cloud-snow", "sparkles", "bomb" };
static GLuint iconTextures[NUM_ICONS];

static void loadIcons()
{
	static bool loaded = false;
	if (loaded)
		return;
	loaded = true;

	glGenTextures(NUM_ICONS, iconTextures);
	for (int i = 0; i < NUM_ICONS; ++i) {
		// next to the sources, or relative to where the program runs
		std::string dirs[4] = { assetBase() + "/assets/icons/", std::string(PROJECT_DIR) + "/assets/icons/",
								"RollerCoasters/assets/icons/", "assets/icons/" };
		Fl_PNG_Image* img = 0;
		for (int d = 0; d < 4 && !img; ++d) {
			img = new Fl_PNG_Image((dirs[d] + ICON_NAMES[i] + ".png").c_str());
			if (img->w() <= 0) {
				delete img;
				img = 0;
			}
		}
		if (!img) {
			iconTextures[i] = 0;
			continue;
		}

		// convert whatever channels the PNG has to RGBA
		int w = img->w(), h = img->h(), ch = img->d();
		int stride = img->ld() ? img->ld() : w * ch;
		const unsigned char* src = (const unsigned char*)img->data()[0];
		vector<unsigned char> rgba(w * h * 4);
		for (int y = 0; y < h; ++y)
			for (int x = 0; x < w; ++x) {
				const unsigned char* p = src + y * stride + x * ch;
				unsigned char* q = &rgba[(y * w + x) * 4];
				q[0] = p[0];
				q[1] = ch >= 3 ? p[1] : p[0];
				q[2] = ch >= 3 ? p[2] : p[0];
				q[3] = ch == 4 ? p[3] : (ch == 2 ? p[1] : 255);
			}
		// mipmaps keep the thin lines clean when shrunk to HUD size
		glBindTexture(GL_TEXTURE_2D, iconTextures[i]);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, &rgba[0]);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
		glGenerateMipmap(GL_TEXTURE_2D);
		delete img;
	}
}

static void hudRect(float x, float y, float w, float h, float r, float g, float b, float a)
{
	glColor4f(r, g, b, a);
	glBegin(GL_QUADS);
		glVertex2f(x, y); glVertex2f(x + w, y); glVertex2f(x + w, y + h); glVertex2f(x, y + h);
	glEnd();
}

static void hudIcon(int icon, float x, float y, float size, float r, float g, float b, float a = 1)
{
	if (!iconTextures[icon])
		return;
	glEnable(GL_TEXTURE_2D);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glBindTexture(GL_TEXTURE_2D, iconTextures[icon]);
	glColor4f(r, g, b, a);
	x = floorf(x + 0.5f);
	y = floorf(y + 0.5f);
	glBegin(GL_QUADS);
		glTexCoord2f(0, 0); glVertex2f(x, y);
		glTexCoord2f(1, 0); glVertex2f(x + size, y);
		glTexCoord2f(1, 1); glVertex2f(x + size, y + size);
		glTexCoord2f(0, 1); glVertex2f(x, y + size);
	glEnd();
	glDisable(GL_TEXTURE_2D);
}

// characters that take two cells in the monospaced font (CJK, full width)
// screen pixels per layout unit (Windows display scaling, e.g. 1.5 at 150%).
// The HUD is laid out in units of the original 96-dpi design; text textures
// are made at the real pixel size so they stay sharp
float uiScale = 1.0f;

static bool isWide(unsigned c)
{
	return (c >= 0x1100 && c <= 0x115F) || (c >= 0x2E80 && c <= 0xA4CF) ||
		   (c >= 0xAC00 && c <= 0xD7A3) || (c >= 0xF900 && c <= 0xFAFF) ||
		   (c >= 0xFE30 && c <= 0xFE4F) || (c >= 0xFF00 && c <= 0xFF60) ||
		   (c >= 0xFFE0 && c <= 0xFFE6);
}

// text is drawn by Windows (GDI) into a texture at exactly the pixel size
// it is shown at, so it stays sharp and any (Chinese) character works.
// each text + size is made once and reused while it is on screen
struct TextTexture {
	GLuint tex;
	int w, h;
	int ascent;
	int lastUsed;		// frame number
	int pw = 0, ph = 0;	// texture size in real pixels
};
static std::map<std::string, TextTexture> textCache;
static int hudFrame = 0;

static const TextTexture& textTexture(const char* text, int size)
{
	char key[16];
	snprintf(key, sizeof(key), "%d|", size);
	std::string id = key + std::string(text);
	std::map<std::string, TextTexture>::iterator it = textCache.find(id);
	if (it != textCache.end()) {
		it->second.lastUsed = hudFrame;
		return it->second;
	}

	// UTF-8 to UTF-16 for Windows
	int n = MultiByteToWideChar(CP_UTF8, 0, text, -1, 0, 0);
	std::wstring wide(n, 0);
	MultiByteToWideChar(CP_UTF8, 0, text, -1, &wide[0], n);
	int len = n - 1;

	HDC dc = CreateCompatibleDC(0);
	int psize = (int)(size * uiScale + 0.5f);
	HFONT font = CreateFontW(-psize, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET,
							 OUT_TT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY,
							 DEFAULT_PITCH, gameFontNameW.c_str());
	HGDIOBJ oldFont = SelectObject(dc, font);
	TEXTMETRICW metrics;
	GetTextMetricsW(dc, &metrics);

	// the game font (jf open 粉圓) is proportional: let GDI space the
	// characters by the font's own advances
	SIZE extent = {};
	if (len > 0)
		GetTextExtentPoint32W(dc, wide.c_str(), len, &extent);
	int w = (std::max)(1, (int)extent.cx + 2);
	int h = (std::max)(1, (int)metrics.tmHeight);

	// white text on black: the brightness becomes the alpha
	BITMAPINFO info = {};
	info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	info.bmiHeader.biWidth = w;
	info.bmiHeader.biHeight = -h;		// top down
	info.bmiHeader.biPlanes = 1;
	info.bmiHeader.biBitCount = 32;
	info.bmiHeader.biCompression = BI_RGB;
	void* bits = 0;
	HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &bits, 0, 0);
	HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
	memset(bits, 0, w * h * 4);
	SetBkMode(dc, TRANSPARENT);
	SetTextColor(dc, RGB(255, 255, 255));
	ExtTextOutW(dc, 0, 0, 0, 0, wide.c_str(), len, 0);
	GdiFlush();

	vector<unsigned char> rgba(w * h * 4);
	const unsigned char* src = (const unsigned char*)bits;
	for (int i = 0; i < w * h; ++i) {
		rgba[i * 4 + 0] = rgba[i * 4 + 1] = rgba[i * 4 + 2] = 255;
		rgba[i * 4 + 3] = src[i * 4 + 1];
	}

	TextTexture t = { 0, w, h, (int)metrics.tmAscent, hudFrame };
	// layout sizes in HUD units; the texture keeps the real pixels
	t.pw = w; t.ph = h;
	t.w = (int)(w / uiScale + 0.5f);
	t.h = (int)(h / uiScale + 0.5f);
	t.ascent = (int)(metrics.tmAscent / uiScale + 0.5f);
	glGenTextures(1, &t.tex);
	glBindTexture(GL_TEXTURE_2D, t.tex);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
	glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
	glPixelStorei(GL_UNPACK_ALIGNMENT, 4);
	glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, &rgba[0]);

	SelectObject(dc, oldBitmap);
	SelectObject(dc, oldFont);
	DeleteObject(bitmap);
	DeleteObject(font);
	DeleteDC(dc);

	return textCache[id] = t;
}

// forget texts that haven't been shown for a while (like old timer values)
static void trimTextCache()
{
	hudFrame++;
	if (textCache.size() < 200)
		return;
	for (std::map<std::string, TextTexture>::iterator it = textCache.begin(); it != textCache.end();) {
		if (hudFrame - it->second.lastUsed > 60) {
			glDeleteTextures(1, &it->second.tex);
			it = textCache.erase(it);
		} else
			++it;
	}
}

static void drawTextTexture(const TextTexture& t, float x, float y, float r, float g, float b, float a)
{
	glEnable(GL_TEXTURE_2D);
	glTexEnvi(GL_TEXTURE_ENV, GL_TEXTURE_ENV_MODE, GL_MODULATE);
	glBindTexture(GL_TEXTURE_2D, t.tex);
	glColor4f(r, g, b, a);
	// exactly one texel per screen pixel: start on a whole pixel, real size
	x = floorf(x * uiScale + 0.5f) / uiScale;
	y = floorf(y * uiScale + 0.5f) / uiScale;
	float w = t.pw / uiScale, h = t.ph / uiScale;
	glBegin(GL_QUADS);
		glTexCoord2f(0, 0); glVertex2f(x, y);
		glTexCoord2f(1, 0); glVertex2f(x + w, y);
		glTexCoord2f(1, 1); glVertex2f(x + w, y + h);
		glTexCoord2f(0, 1); glVertex2f(x, y + h);
	glEnd();
	glDisable(GL_TEXTURE_2D);
}

// draws text with its baseline at y, returns its width
static float hudText(const char* text, float x, float y, int size,
					 float r, float g, float b, float a = 1, bool shadow = false)
{
	const TextTexture& t = textTexture(text, size);
	// whole pixels, so the texture lines up with the screen exactly
	float left = floorf(x + 0.5f), top = floorf(y - t.ascent + 0.5f);
	if (shadow)
		drawTextTexture(t, left + 2, top + 2, 0, 0, 0, a * 0.6f);
	drawTextTexture(t, left, top, r, g, b, a);
	return (float)t.w;
}

static float hudWidth(const char* text, int size)
{
	return (float)textTexture(text, size).w;
}

// read one character (code point) of UTF-8 text
static unsigned nextCodepoint(const char*& p)
{
	unsigned char c = (unsigned char)*p++;
	if (c < 0x80)
		return c;
	int extra = c >= 0xF0 ? 3 : (c >= 0xE0 ? 2 : 1);
	unsigned code = c & (0x3F >> extra);
	for (int i = 0; i < extra && (*p & 0xC0) == 0x80; ++i)
		code = (code << 6) | (*p++ & 0x3F);
	return code;
}

// break text into lines that fit in maxWidth pixels: Chinese can break
// anywhere, other text breaks at spaces; newlines in the text are kept
static vector<std::string> wrapText(const std::string& text, int size, float maxWidth)
{
	// one cell = half a Chinese character (the game font is proportional)
	float cell = hudWidth("中", size) * 0.5f;
	int maxCells = (std::max)(1, (int)(maxWidth / cell));
	vector<std::string> lines;
	std::string line;
	int cells = 0;
	size_t lastSpace = std::string::npos;
	int cellsAtSpace = 0;

	const char* p = text.c_str();
	while (*p) {
		const char* start = p;
		unsigned c = nextCodepoint(p);
		if (c == '\n') {
			lines.push_back(line);
			line.clear();
			cells = 0;
			lastSpace = std::string::npos;
			continue;
		}
		int width = isWide(c) ? 2 : 1;
		if (cells + width > maxCells) {
			if (!isWide(c) && lastSpace != std::string::npos) {
				// move the last word to the next line
				std::string rest = line.substr(lastSpace + 1);
				lines.push_back(line.substr(0, lastSpace));
				line = rest;
				cells -= cellsAtSpace + 1;
			} else {
				lines.push_back(line);
				line.clear();
				cells = 0;
			}
			lastSpace = std::string::npos;
			if (c == ' ')
				continue;
		}
		if (c == ' ') {
			lastSpace = line.size();
			cellsAtSpace = cells;
		}
		line.append(start, p - start);
		cells += width;
	}
	lines.push_back(line);
	return lines;
}

void TrainView::
drawCaption()
{
	if (caption.empty())
		return;
	// HUD units (96-dpi design), see uiScale
	int W = (int)(w() / uiScale), H = (int)(h() / uiScale);
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(0, W, H, 0, -1, 1);
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	glDisable(GL_LIGHTING);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_FOG);
	glDisable(GL_STENCIL_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	int size = (std::max)(18, W / 48);
	vector<std::string> lines = wrapText(caption, size, W - 60.0f);
	float lineH = size * 1.5f;
	float boxH = lines.size() * lineH + 14;
	hudRect(0, H - boxH - 10, (float)W, boxH + 10, 0.03f, 0.08f, 0.16f, 0.72f);
	for (size_t i = 0; i < lines.size(); ++i)
		hudText(lines[i].c_str(), 30, H - boxH + 6 + (i + 0.8f) * lineH, size, 1, 1, 1);
	glDisable(GL_BLEND);
	glEnable(GL_DEPTH_TEST);
}

void TrainView::
drawHUD()
//========================================================================
{
	CGame& game = tw->m_Game;
	loadIcons();
	trimTextCache();

	// HUD units (96-dpi design), see uiScale
	int W = (int)(w() / uiScale), H = (int)(h() / uiScale);
	glMatrixMode(GL_PROJECTION);
	glLoadIdentity();
	glOrtho(0, W, H, 0, -1, 1);		// pixels, y down
	glMatrixMode(GL_MODELVIEW);
	glLoadIdentity();
	glDisable(GL_LIGHTING);
	glDisable(GL_DEPTH_TEST);
	glDisable(GL_FOG);
	glDisable(GL_STENCIL_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);

	if (touring()) {
		drawTour();
		glDisable(GL_BLEND);
		glEnable(GL_DEPTH_TEST);
		return;
	}

	char buf[64];
	float colors[NUM_HOUSES][3];
	for (int h = 0; h < NUM_HOUSES; ++h)
		for (int k = 0; k < 3; ++k)
			colors[h][k] = HOUSE_COLORS[h][k] / 255.0f;

	// ---- top bar ----
	const float barH = 46, icon = 26, iconY = 10, textY = 31;
	const int textSize = 20;
	hudRect(0, 0, (float)W, barH, 0.05f, 0.12f, 0.22f, 0.62f);
	float x = 14;

	hudIcon(ICON_SEAT, x, iconY, icon, 1, 1, 1);
	snprintf(buf, sizeof(buf), "%d/%d", (int)game.seats.size(), MAX_SEATS);
	x += icon + 6 + hudText(buf, x + icon + 6, textY, textSize, 1, 1, 1) + 22;

	for (int h = 0; h < NUM_HOUSES; ++h) {
		hudIcon(ICON_BIRD, x, iconY, icon, colors[h][0], colors[h][1], colors[h][2]);
		snprintf(buf, sizeof(buf), "%d", game.numRiding(h));
		x += icon + 6 + hudText(buf, x + icon + 6, textY, textSize, colors[h][0], colors[h][1], colors[h][2]) + 16;
	}
	x += 6;

	hudIcon(ICON_HOUSE, x, iconY, icon, 1, 1, 1);
	snprintf(buf, sizeof(buf), "%d", game.numDelivered());
	x += icon + 6 + hudText(buf, x + icon + 6, textY, textSize, 1, 1, 1) + 22;

	hudIcon(ICON_FISH, x, iconY, icon, 0.75f, 0.85f, 0.95f);
	snprintf(buf, sizeof(buf), "%d", game.fishEaten);
	x += icon + 6 + hudText(buf, x + icon + 6, textY, textSize, 0.75f, 0.85f, 0.95f) + 22;

	int left = (int)ceilf(game.timeLeft());
	bool hurry = left <= 30;
	hudIcon(ICON_TIMER, x, iconY, icon, 1, hurry ? 0.45f : 1, hurry ? 0.4f : 1);
	snprintf(buf, sizeof(buf), "%d:%02d", left / 60, left % 60);
	x += icon + 6 + hudText(buf, x + icon + 6, textY, textSize, 1, hurry ? 0.45f : 1, hurry ? 0.4f : 1) + 22;

	// the score jumps up a moment when it goes up
	hudIcon(ICON_TROPHY, x, iconY, icon, 1, 0.84f, 0.3f);
	snprintf(buf, sizeof(buf), "%d", game.score());
	float bump = (std::max)(0.0f, 1 - (game.gameTime - game.scoreTime) / 0.4f);
	hudText(buf, x + icon + 6, textY + 2 * bump, textSize + (int)(8 * bump), 1, 0.84f + 0.16f * bump, 0.3f + 0.6f * bump);

	// second row, right: the combo multiplier and how far to the next step
	// (on its own row, so a narrow window doesn't squeeze the top bar)
	{
		int mult = game.multiplier();
		const float mc[MAX_MULTIPLIER][3] = { { 0.8f, 0.85f, 0.9f }, { 0.45f, 0.85f, 1 },
											  { 1, 0.8f, 0.3f }, { 1, 0.45f, 0.35f } };
		const float* c = mc[mult - 1];
		const float barW = 80;
		snprintf(buf, sizeof(buf), "x%d", mult);
		float tw_ = hudWidth(buf, 22);
		float boxW = 12 + 22 + 6 + tw_ + 10 + barW + 12;
		float bx = W - boxW, rx = W - 12 - barW;
		hudRect(bx, barH, boxW, 30, 0.05f, 0.12f, 0.22f, 0.5f);
		hudIcon(ICON_ZAP, bx + 12, barH + 4, 22, c[0], c[1], c[2]);
		hudText(buf, bx + 12 + 22 + 6, barH + 23, 22, c[0], c[1], c[2]);
		hudRect(rx, barH + 11, barW, 8, 1, 1, 1, 0.2f);
		hudRect(rx, barH + 11, barW * game.comboProgress(), 8, c[0], c[1], c[2], 0.95f);
	}

	// under the bar: the mission
	{
		std::string mission = game.missionText();
		float tw_ = hudWidth(mission.c_str(), 17);
		hudRect(0, barH, 14 + 24 + 8 + tw_ + 16, 30, 0.05f, 0.12f, 0.22f, 0.5f);
		hudIcon(ICON_TARGET, 14, barH + 4, 22, 1, 0.75f, 0.4f);
		hudText(mission.c_str(), 14 + 24 + 8, barH + 21, 17, 1, 0.92f, 0.8f);
	}

	// top middle: an event that is going on, with the time left
	if (game.event != GameEvent::NONE) {
		int eventIcon = game.event == GameEvent::BLIZZARD ? ICON_SNOW :
						game.event == GameEvent::RAID ? ICON_BOMB :
						game.event == GameEvent::GOLDEN ? ICON_SPARKLES : ICON_FISH;
		snprintf(buf, sizeof(buf), "%s  %d", game.eventName(), (int)ceilf(game.eventTimeLeft()));
		float tw_ = hudWidth(buf, 28);
		float bw = 36 + 10 + tw_ + 40, bx = (W - bw) / 2, by = barH + 44;
		float pulse = 0.75f + 0.25f * sinf(game.gameTime * 6);
		hudRect(bx, by, bw, 46, 0.45f * pulse, 0.12f, 0.2f, 0.8f);
		hudIcon(eventIcon, bx + 20, by + 8, 30, 1, 0.9f, 0.5f);
		hudText(buf, bx + 20 + 36 + 10, by + 33, 28, 1, 1, 1);
	}

	// bottom left: which car the camera is on
	float bx = 14, by = H - 16.0f;
	if (tw->trainCam->value()) {
		int seat = (std::min)(game.cameraSeat, (int)game.seats.size());
		const char* person = forcedCamera == CAM_SIDE  ? "側邊鏡頭" :
							 forcedCamera == CAM_ABOVE ? "俯瞰鏡頭" :
							 (thirdPerson && forcedCamera != CAM_FIRST) ? "第三人稱" : "第一人稱";
		if (drone)
			snprintf(buf, sizeof(buf), "無人機 | WASD 移動  Q/E 升降  右鍵轉向  滾輪前後  T 俯瞰全圖  V 切換");
		else if (seat == 0)
			snprintf(buf, sizeof(buf), "%s | 車頭   W/S 換座位  V 切換", person);
		else
			snprintf(buf, sizeof(buf), "%s | 座位 %d   W/S 換座位  V 切換", person, seat);
		float tw_ = hudWidth(buf, 16);
		hudRect(bx - 8, by - 24, tw_ + 16, 32, 0.05f, 0.12f, 0.22f, 0.62f);
		hudText(buf, bx, by, 16, 0.85f, 0.92f, 1);
	}

	// ---- "+5" over where points were made, floating up and fading ----
	for (size_t i = 0; i < game.popups.size(); ++i) {
		const ScorePopup& p = game.popups[i];
		float sx, sy;
		if (p.onScreen) {
			sx = 60;
			sy = 46 + 30 + 30;			// under the mission line
		} else {
			double wx, wy, wz;
			if (!gluProject(p.pos.x, p.pos.y, p.pos.z, viewModel, viewProjection, viewport3d, &wx, &wy, &wz) ||
				wz < 0 || wz > 1)
				continue;				// behind the camera
			sx = (float)wx / uiScale;		// window pixels -> HUD units
			sy = (float)(H - wy / uiScale);
		}
		snprintf(buf, sizeof(buf), p.amount > 0 ? "+%d" : "%d", p.amount);
		float a = 1 - p.age / 1.2f;
		int size = p.amount >= 10 ? 32 : 26;
		sy -= 45 * p.age;
		if (p.amount > 0)
			hudText(buf, sx - hudWidth(buf, size) / 2, sy, size, 1, 0.88f, 0.3f, a, true);
		else
			hudText(buf, sx - hudWidth(buf, size) / 2, sy, size, 1, 0.35f, 0.3f, a, true);
	}

	// ---- water on the lens just after the splash (riding views) ----
	float wet = 1 - (game.gameTime - game.splashTime) / 0.6f;
	if (wet > 0 && tw->trainCam->value() && !drone) {
		for (int k = 0; k < 16; ++k) {
			// around the edges of the screen
			float a = k * 2.399f, r = 0.32f + 0.15f * ((k * 37) % 10) / 10.0f;
			float cx = W * (0.5f + r * cosf(a) * 1.1f), cy = H * (0.5f + r * sinf(a) * 1.3f);
			float rad = 10.0f + 14.0f * ((k * 13) % 7) / 7.0f;
			glBegin(GL_TRIANGLE_FAN);
			glColor4f(0.85f, 0.93f, 1.0f, 0.55f * wet);
			glVertex2f(cx, cy);
			glColor4f(0.7f, 0.85f, 1.0f, 0.15f * wet);
			for (int q = 0; q <= 16; ++q)
				glVertex2f(cx + rad * cosf(q * 0.3927f), cy + rad * sinf(q * 0.3927f));
			glEnd();
		}
	}

	// ---- message in the middle ----
	if (game.messageTime > 0 && !game.message.empty()) {
		float a = (std::min)(1.0f, game.messageTime * 2);
		float tw_ = hudWidth(game.message.c_str(), 34);
		hudText(game.message.c_str(), (W - tw_) / 2, H * 0.3f, 34, 1, 1, 1, a, true);
	}

	// ---- paused ----
	if (!tw->runButton->value() && !game.over) {
		const char* hint = game.gameTime > 0 ? "已暫停 - 空白鍵 繼續   |   H 按鍵說明"
											 : "空白鍵 開始   |   H 按鍵說明";
		float tw_ = hudWidth(hint, 22);
		hudRect((W - tw_) / 2 - 16, H * 0.8f - 30, tw_ + 32, 44, 0.05f, 0.12f, 0.22f, 0.62f);
		hudText(hint, (W - tw_) / 2, H * 0.8f, 22, 1, 1, 1);
	}

	// ---- time is up: results and play again ----
	retryW = retryH = 0;
	if (game.over) {
		hudRect(0, 0, (float)W, (float)H, 0, 0, 0, 0.45f);
		float pw = 420, ph = 470, px = (W - pw) / 2, py = (H - ph) / 2;
		hudRect(px, py, pw, ph, 0.06f, 0.14f, 0.25f, 0.92f);
		hudRect(px, py, pw, 4, 0.45f, 0.78f, 1.0f, 1);

		const char* title = "時間到!";
		hudText(title, (W - hudWidth(title, 40)) / 2, py + 56, 40, 1, 1, 1);

		// what was done
		struct Line { int icon; const char* format; int value; float r, g, b; };
		Line lines[5] = {
			{ ICON_HOUSE, "送達 %d 隻", game.numDelivered(), 1, 1, 1 },
			{ ICON_FISH, "吃魚 %d 條", game.fishEaten, 0.75f, 0.85f, 0.95f },
			{ ICON_FLAME, "撞飛椰子蟹 %d 次", game.snowmenHit, 0.6f, 0.85f, 1 },
			{ ICON_TARGET, "完成任務 %d 個", game.missionsDone, 1, 0.75f, 0.4f },
			{ ICON_BIRD, "撞到企鵝 %d 次", game.hitPenguins, 1, 0.6f, 0.6f } };
		float lx = px + 50, ly = py + 100;
		for (int i = 0; i < 5; ++i) {
			hudIcon(lines[i].icon, lx, ly + 34 * i - 20, 24, lines[i].r, lines[i].g, lines[i].b);
			snprintf(buf, sizeof(buf), lines[i].format, lines[i].value);
			hudText(buf, lx + 34, ly + 34 * i, 21, lines[i].r, lines[i].g, lines[i].b);
		}

		// the rank, big, and the score
		char rank[2] = { CGame::rank(game.score()), 0 };
		const float rc[4][3] = { { 1, 0.84f, 0.3f }, { 0.45f, 0.85f, 1 }, { 0.6f, 0.95f, 0.6f }, { 0.85f, 0.85f, 0.85f } };
		const float* c = rc[rank[0] == 'S' ? 0 : rank[0] == 'A' ? 1 : rank[0] == 'B' ? 2 : 3];
		hudText(rank, px + pw - 50 - hudWidth(rank, 110), py + 210, 110, c[0], c[1], c[2], 1, true);

		float sy = ly + 34 * 5 + 18;
		hudIcon(ICON_TROPHY, lx, sy - 24, 30, 1, 0.84f, 0.3f);
		snprintf(buf, sizeof(buf), "分數 %d", game.score());
		hudText(buf, lx + 40, sy, 28, 1, 0.84f, 0.3f);
		if (game.newRecord)
			hudText("新紀錄!", lx + 40 + hudWidth(buf, 28) + 16, sy, 24, 1, 0.5f, 0.4f, 0.7f + 0.3f * sinf(game.gameTime + (float)clock() / 150));
		snprintf(buf, sizeof(buf), "最高分 %d", game.bestScore);
		hudText(buf, lx + 40, sy + 32, 18, 0.8f, 0.85f, 0.9f);

		retryW = 290;
		retryH = 46;
		retryX = (int)(px + (pw - retryW) / 2);
		retryY = (int)(py + ph - retryH - 20);
		hudRect((float)retryX, (float)retryY, (float)retryW, (float)retryH, 0.32f, 0.72f, 1.0f, 1);
		const char* again = "再玩一次 (空白鍵 / R)";
		hudText(again, retryX + (retryW - hudWidth(again, 22)) / 2, retryY + 31.0f, 22, 0.04f, 0.1f, 0.2f);
	}

	// the keys go to the game only after getting into it
	if (!captured && !game.over) {
		const char* click = "點一下畫面（或按 Esc）進入遊戲";
		float tw_ = hudWidth(click, 24);
		hudRect((W - tw_) / 2 - 20, H * 0.5f - 34, tw_ + 40, 50, 0.05f, 0.12f, 0.22f, 0.75f);
		hudText(click, (W - tw_) / 2, H * 0.5f, 24, 1, 1, 1);
	}

	if (showKeys)
		drawKeys();

	glDisable(GL_BLEND);
	glEnable(GL_DEPTH_TEST);
}

//************************************************************************
//
// * The guided tour and the key help. Their words come from
//   assets/text/guide.txt, which is read again every time the tour
//   starts, so it can be edited without building the program again.
//   Format: "[key] title" starts a section, the lines after it are its
//   text, lines starting with # are comments.
//
//************************************************************************

typedef std::map<std::string, std::pair<std::string, std::string> > Guide;

static Guide loadGuide()
{
	Guide guide;
	std::string dirs[4] = { assetBase() + "/assets/text/", std::string(PROJECT_DIR) + "/assets/text/",
							"RollerCoasters/assets/text/", "assets/text/" };
	FILE* file = 0;
	for (int d = 0; d < 4 && !file; ++d)
		file = fopen((dirs[d] + "guide.txt").c_str(), "rb");
	if (!file)
		return guide;

	std::string all;
	char buf[4096];
	size_t n;
	while ((n = fread(buf, 1, sizeof(buf), file)) > 0)
		all.append(buf, n);
	fclose(file);
	if (all.compare(0, 3, "\xEF\xBB\xBF") == 0)		// UTF-8 byte order mark
		all.erase(0, 3);

	std::string key;
	size_t pos = 0;
	while (pos <= all.size()) {
		size_t end = all.find('\n', pos);
		if (end == std::string::npos)
			end = all.size();
		std::string line = all.substr(pos, end - pos);
		pos = end + 1;
		if (!line.empty() && line[line.size() - 1] == '\r')
			line.erase(line.size() - 1);

		if (!line.empty() && line[0] == '#')
			continue;
		if (!line.empty() && line[0] == '[') {
			size_t close = line.find(']');
			if (close != std::string::npos) {
				key = line.substr(1, close - 1);
				size_t t = line.find_first_not_of(" \t", close + 1);
				guide[key].first = t == std::string::npos ? key : line.substr(t);
				continue;
			}
		}
		if (key.empty())
			continue;
		std::string& text = guide[key].second;
		if (!text.empty() || !line.empty())
			text += (text.empty() ? "" : "\n") + line;
	}

	// no blank lines at the end of a section
	for (Guide::iterator it = guide.begin(); it != guide.end(); ++it) {
		std::string& text = it->second.second;
		while (!text.empty() && text[text.size() - 1] == '\n')
			text.erase(text.size() - 1);
	}
	return guide;
}

// the guide as it was when the key help was opened
static Guide keyGuide;

static double now()
{
	return (double)clock() / CLOCKS_PER_SEC;
}

//************************************************************************
//
// * build the list of stops from where things are in this game
//========================================================================
void TrainView::
startTour()
//========================================================================
{
	CGame& game = tw->m_Game;
	Guide guide = loadGuide();
	m_pTrack->buildArcTable();

	tourStops.clear();
	const Pnt3f overviewEye(0, 330, 430), overviewTarget(0, 0, 0);

	// a stop looks at its target from outside (away from the middle of
	// the map), a little from above
	auto add = [&](const char* key, const Pnt3f& target, bool overview) {
		TourStop stop;
		stop.key = key;
		Guide::iterator it = guide.find(key);
		stop.title = it != guide.end() ? it->second.first : key;
		stop.text = it != guide.end() ? it->second.second : "(guide.txt 裡沒有這一段)";
		stop.marker = !overview;
		if (overview) {
			stop.eye = overviewEye;
			stop.target = overviewTarget;
		} else {
			float dx = target.x, dz = target.z, d = sqrtf(dx * dx + dz * dz);
			if (d < 1) { dx = 0; dz = 1; d = 1; }
			stop.target = target;
			stop.eye = target + Pnt3f(45 * dx / d, 28, 45 * dz / d);
		}
		tourStops.push_back(stop);
	};

	add("story", overviewTarget, true);

	TrackFrame engine = m_pTrack->frameAtU(m_pTrack->trainU);
	add("train", engine.pos + Pnt3f(0, 2, 0), false);

	for (size_t i = 0; i < game.penguins.size(); ++i)
		if (game.penguins[i].state == Penguin::TIED) {
			const Penguin& p = game.penguins[i];
			TrackFrame f = m_pTrack->frameAtS(p.s);
			add("tied", f.pos + (p.lane * LANE_HALF_WIDTH) * f.right + Pnt3f(0, 2, 0), false);
			break;
		}

	if (!game.houses.empty()) {
		const House& house = game.houses[0];
		TrackFrame f = levelFrame(m_pTrack->frameAtS(house.s));
		add("igloo", f.pos + (house.side * 16.0f) * f.right + Pnt3f(0, 4, 0), false);
		TrackFrame sf = levelFrame(m_pTrack->frameAtS(house.stationS));
		add("station", sf.pos + (house.side * (LANE_HALF_WIDTH + RAIL_GAUGE + 4.0f)) * sf.right + Pnt3f(0, 6, 0), false);
		add("pond", house.pond, false);
	}

	const char* snowmanKeys[3] = { "thrower", "kidnapper", "blocker" };
	for (int type = 0; type < 3; ++type)
		for (size_t i = 0; i < game.snowmen.size(); ++i)
			if (game.snowmen[i].type == type) {
				const Snowman& sm = game.snowmen[i];
				Pnt3f at = sm.pos + Pnt3f(0, 7, 0);
				if (sm.state == Snowman::ON_TRACK) {
					TrackFrame f = m_pTrack->frameAtS(sm.s);
					at = f.pos + (sm.lane * LANE_HALF_WIDTH) * f.right + Pnt3f(0, 6, 0);
				}
				add(snowmanKeys[type], at, false);
				break;
			}

	for (size_t r = 0; r < game.fishRuns.size(); ++r)
		if (game.fishRuns[r].active) {
			const Fish& f = game.fishRuns[r].fish[FISH_PER_RUN / 2];
			TrackFrame ff = m_pTrack->frameAtS(f.s);
			add("fish", ff.pos + (f.lane * LANE_HALF_WIDTH) * ff.right + Pnt3f(0, 3, 0), false);
			break;
		}

	add("combo", overviewTarget, true);
	add("mission", overviewTarget, true);
	add("events", overviewTarget, true);
	add("keys", overviewTarget, true);

	tourStep = 0;
	tourStart = now() - 10;		// no flight to the first stop
	tourFromEye = overviewEye;
	tourFromTarget = overviewTarget;
	showKeys = false;
	setCaptured(false);
	take_focus();
	damage(1);
}

void TrainView::
startDrone()
{
	drone = true;
	TrackFrame f = levelFrame(m_pTrack->frameAtU(m_pTrack->trainU));
	dronePos = f.pos + Pnt3f(0, 60, 0) + (-80.0f) * f.forward;
	droneYaw = radiansToDegrees(atan2f(f.forward.x, f.forward.z));
	dronePitch = -30;
}

void TrainView::
setCaptured(bool on)
{
	captured = on;
	cursor(on ? FL_CURSOR_NONE : FL_CURSOR_DEFAULT);
	if (on)
		take_focus();
	confineMouse();
	damage(1);
}

// while in the game, the mouse can't leave the view (Esc lets it go)
void TrainView::
confineMouse()
{
	if (!captured || !shown()) {
		ClipCursor(0);
		return;
	}
	RECT r;
	GetWindowRect(fl_xid(this), &r);
	ClipCursor(&r);
}

// fly the camera from where it is now to another stop; past the end
// finishes the tour
void TrainView::
tourGo(int step)
{
	tourCamera(tourFromEye, tourFromTarget);
	if (step < 0)
		step = 0;
	if (step >= (int)tourStops.size()) {
		tourStep = -1;
		camValid = false;
		setCaptured(true);
	} else {
		tourStep = step;
		tourStart = now();
	}
	damage(1);
}

// where the tour camera is right now (eased flight between stops)
void TrainView::
tourCamera(Pnt3f& eye, Pnt3f& target) const
{
	const TourStop& stop = tourStops[tourStep];
	float t = (float)((now() - tourStart) / 1.2);
	t = (std::min)((std::max)(t, 0.0f), 1.0f);
	t = t * t * (3 - 2 * t);
	eye = (1 - t) * tourFromEye + t * stop.eye;
	target = (1 - t) * tourFromTarget + t * stop.target;
}

bool TrainView::
needsAnimation() const
{
	bool flying = drone && (droneHome || Fl::event_key('w') || Fl::event_key('a') || Fl::event_key('s') ||
							Fl::event_key('d') || Fl::event_key('q') || Fl::event_key('e'));
	return touring() || flying || (!looking && fabsf(lookQ[0]) < 0.99999f);
}

//************************************************************************
//
// * game input: the tour, keys, clicking into the view, and looking
//   around with the right mouse button. Returns 1 if it used the event
//========================================================================
int TrainView::
handleGame(int event)
//========================================================================
{
	CGame& game = tw->m_Game;
	bool key = event == FL_KEYBOARD;
	int k = key ? Fl::event_key() : 0;

	// clicking somewhere else (the panel) gets out of the game; the cursor
	// is only hidden while it is over the view
	if (event == FL_UNFOCUS && captured)
		setCaptured(false);
	if (event == FL_ENTER || event == FL_LEAVE)
		cursor(event == FL_ENTER && captured ? FL_CURSOR_NONE : FL_CURSOR_DEFAULT);

	if (touring()) {
		if (key) {
			if (k == ' ' || k == FL_Enter || k == FL_KP_Enter || k == FL_Right)
				tourGo(tourStep + 1);
			else if (k == FL_Left)
				tourGo(tourStep - 1);
			else if (k == FL_Escape)
				tourGo((int)tourStops.size());
			return 1;
		}
		if (event == FL_PUSH && Fl::event_button() == FL_LEFT_MOUSE) {
			tourGo(tourStep + 1);
			return 1;
		}
		// no other mouse use during the tour
		if (event == FL_PUSH || event == FL_DRAG || event == FL_RELEASE || event == FL_MOUSEWHEEL)
			return 1;
		return 0;
	}

	// Esc: in and out of the game (and it doesn't close the window)
	if (key && k == FL_Escape) {
		if (showKeys)
			showKeys = false;
		else
			setCaptured(!captured);
		damage(1);
		return 1;
	}

	// not in the game: a left click gets in; the game keys do nothing
	// (except playing again when the time is up)
	if (!captured) {
		if (event == FL_PUSH && Fl::event_button() == FL_LEFT_MOUSE && !game.over) {
			setCaptured(true);
			return 1;
		}
		if (key && !game.over)
			return 1;
	}

	if (key) {
		// space: start / pause, or play again when the time is up
		if (k == ' ') {
			if (game.over)
				tw->restartGame();
			else
				tw->runButton->value(!tw->runButton->value());
			damage(1);
			return 1;
		}
		if (k == 'h') {
			showKeys = !showKeys;
			if (showKeys)
				keyGuide = loadGuide();
			damage(1);
			return 1;
		}
		if (drone && tw->trainCam->value() && (k == 'w' || k == 'a' || k == 's' || k == 'd')) {
			damage(1);				// they fly the drone (in setProjection)
			return 1;
		}
		if (drone && tw->trainCam->value() && k == 't') {
			if (droneOverview) {
				// second press: fly to near the train
				droneOverview = false;
				TrackFrame tf = levelFrame(m_pTrack->frameAtU(m_pTrack->trainU));
				droneHomePos = tf.pos + Pnt3f(0, 65, 0) + (-40.0f) * tf.forward;
				droneHomePitch = -35;
				droneYaw = radiansToDegrees(atan2f(tf.forward.x, tf.forward.z));
				droneHome = true;
			} else {
				// first press: fly to bird's-eye overview of the whole map
				droneOverview = true;
				float minX = 1e9f, maxX = -1e9f, minZ = 1e9f, maxZ = -1e9f;
				for (size_t i = 0; i < m_pTrack->points.size(); ++i) {
					const Pnt3f& p = m_pTrack->points[i].pos;
					minX = (std::min)(minX, p.x); maxX = (std::max)(maxX, p.x);
					minZ = (std::min)(minZ, p.z); maxZ = (std::max)(maxZ, p.z);
				}
				float size = (std::max)(maxX - minX, maxZ - minZ);
				droneHomePos = Pnt3f((minX + maxX) / 2, size * 0.75f, (minZ + maxZ) / 2);
				droneHomePitch = -89;
				droneHome = true;
			}
			damage(1);
			return 1;
		}
		if (k == 'a' || k == 'd') {
			// when the train is stopped there is no animation, so jump there
			game.setLane(k == 'a' ? -1 : 1, !tw->runButton->value());
			damage(1);
			return 1;
		}
		if (k == 'v') {
			// the ride has the camera right now (a side view, a tunnel)
			if (forcedCamera != CAM_FREE)
				return 1;
			if (drone) {
				drone = false;
				thirdPerson = true;
			} else if (thirdPerson)
				thirdPerson = false;
			else
				startDrone();
			camValid = false;
			damage(1);
			return 1;
		}
		if (k == 'w' || k == 's') {
			game.cycleSeat(k == 'w' ? -1 : 1);
			damage(1);
			return 1;
		}
		if (k == 'r' && game.over) {
			tw->restartGame();
			return 1;
		}
	}

	if (event == FL_PUSH && game.over &&
		Fl::event_x() / uiScale >= retryX && Fl::event_x() / uiScale < retryX + retryW &&
		Fl::event_y() / uiScale >= retryY && Fl::event_y() / uiScale < retryY + retryH) {
		tw->restartGame();
		return 1;
	}

	// the drone: right mouse turns it, the wheel flies forward / back
	if (tw->trainCam->value() && drone) {
		if (event == FL_PUSH && Fl::event_button() == FL_RIGHT_MOUSE) {
			looking = true;
			lookX = Fl::event_x();
			lookY = Fl::event_y();
			return 1;
		}
		if (event == FL_DRAG && looking) {
			droneYaw -= (Fl::event_x() - lookX) * 0.3f;
			dronePitch -= (Fl::event_y() - lookY) * 0.3f;
			dronePitch = (std::min)((std::max)(dronePitch, -85.0f), 85.0f);
			lookX = Fl::event_x();
			lookY = Fl::event_y();
			damage(1);
			return 1;
		}
		if (event == FL_RELEASE && looking) {
			looking = false;
			return 1;
		}
		if (event == FL_MOUSEWHEEL) {
			float yaw = droneYaw * 3.14159265f / 180, pitch = dronePitch * 3.14159265f / 180;
			Pnt3f dir(cosf(pitch) * sinf(yaw), sinf(pitch), cosf(pitch) * cosf(yaw));
			dronePos = dronePos + (-12.0f * Fl::event_dy()) * dir;
			damage(1);
			return 1;
		}
	}

	// seat view: hold the right mouse button and drag to look around
	if (tw->trainCam->value()) {
		if (event == FL_PUSH && Fl::event_button() == FL_RIGHT_MOUSE) {
			looking = true;
			lookX = Fl::event_x();
			lookY = Fl::event_y();
			return 1;
		}
		if (event == FL_DRAG && looking) {
			// yaw about the car's up (keeps the horizon), pitch about the
			// camera's own side: turn as far as you like, any way
			const float degree = 3.14159265f / 180;
			float yawQ[4], pitchQ[4];
			quatAxis(yawQ, 0, 1, 0, -(Fl::event_x() - lookX) * 0.3f * degree);
			quatAxis(pitchQ, 1, 0, 0, -(Fl::event_y() - lookY) * 0.3f * degree);
			quatMul(yawQ, lookQ, lookQ);
			quatMul(lookQ, pitchQ, lookQ);
			lookX = Fl::event_x();
			lookY = Fl::event_y();
			damage(1);
			return 1;
		}
		if (event == FL_RELEASE && looking && Fl::event_button() == FL_RIGHT_MOUSE) {
			looking = false;		// it springs back in setProjection
			damage(1);
			return 1;
		}
	}
	return 0;
}

//************************************************************************
//
// * a yellow arrow bobbing over what the tour is showing
//========================================================================
void TrainView::
drawTourMarker()
//========================================================================
{
	const TourStop& stop = tourStops[tourStep];
	if (!stop.marker)
		return;
	float bob = 1.5f * sinf((float)now() * 4);
	glDisable(GL_LIGHTING);
	glColor3ub(255, 215, 40);
	glPushMatrix();
	glTranslatef(stop.target.x, stop.target.y + 9 + bob, stop.target.z);
	glRotatef(-90, 1, 0, 0);
	gluCylinder(quadric(), 0, 2.5, 5, 16, 1);
	glTranslatef(0, 0, 5);
	gluDisk(quadric(), 0, 2.5, 16, 1);
	glColor3ub(255, 235, 120);
	gluCylinder(quadric(), 0.9, 0.9, 5, 12, 1);
	glPopMatrix();
	glEnable(GL_LIGHTING);
}

// a text panel: title and wrapped text in a box; centered on the screen,
// or along the bottom. Returns the box (x, y, w, h)
static void textPanel(const std::string& title, const std::string& text, const char* footer,
					  const char* counter, int W, int H, bool centered)
{
	const int titleSize = centered ? 30 : 26, textSize = centered ? 20 : 19;
	const float lineH = centered ? 32.0f : 30.0f;
	float pw = centered ? (std::min)(W - 60.0f, 820.0f) : W - 40.0f;
	vector<std::string> lines = wrapText(text, textSize, pw - 60);
	float ph = 76 + lines.size() * lineH + 50;
	float px = (W - pw) / 2;
	float py = centered ? (H - ph) / 2 : H - ph - 20;

	if (centered)
		hudRect(0, 0, (float)W, (float)H, 0, 0, 0, 0.35f);
	hudRect(px, py, pw, ph, 0.06f, 0.14f, 0.25f, 0.92f);
	hudRect(px, py, pw, 4, 0.45f, 0.78f, 1.0f, 1);		// an accent line on top

	hudText(title.c_str(), px + 30, py + 50, titleSize, 0.75f, 0.9f, 1);
	for (size_t i = 0; i < lines.size(); ++i)
		if (!lines[i].empty())
			hudText(lines[i].c_str(), px + 30, py + 92 + i * lineH, textSize, 1, 1, 1);

	if (footer)
		hudText(footer, px + 30, py + ph - 18, 15, 0.7f, 0.8f, 0.9f);
	if (counter)		// on the title line, at the right
		hudText(counter, px + pw - 30 - hudWidth(counter, 15), py + 48, 15, 0.7f, 0.8f, 0.9f);
}

void TrainView::
drawTour()
//========================================================================
{
	const TourStop& stop = tourStops[tourStep];
	char counter[32];
	snprintf(counter, sizeof(counter), "%d / %d", tourStep + 1, (int)tourStops.size());
	bool last = tourStep + 1 == (int)tourStops.size();
	const char* footer = last ? "空白鍵 / 點一下：開始遊戲   ←：上一步"
							  : "空白鍵 / 點一下：下一步   ←：上一步   Esc：跳過";
	// HUD units (see uiScale), not window pixels
	textPanel(stop.title, stop.text, footer, counter, (int)(w() / uiScale), (int)(h() / uiScale), !stop.marker);
}

void TrainView::
drawKeys()
//========================================================================
{
	Guide::iterator it = keyGuide.find("keys");
	std::string title = it != keyGuide.end() ? it->second.first : "keys";
	std::string text = it != keyGuide.end() ? it->second.second : "(guide.txt 裡沒有 [keys] 這一段)";
	textPanel(title, text, "H / Esc 關閉", 0, (int)(w() / uiScale), (int)(h() / uiScale), true);
}

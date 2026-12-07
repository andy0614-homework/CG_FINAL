/************************************************************************
     File:        TrainView.H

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

#pragma once

// Preclarify for preventing the compiler error
class TrainWindow;
class CTrack;


//#######################################################################
// TODO
// You might change the TrainView in order to add different objects to
// be drawn, or adjust the lighting, or ...
//#######################################################################


// The TrainView also needs to handle its user interface events.
// since this is an FLTk Window, we need to include FlTk Headers
// the pragmas turn off the warnings from FlTk - our code should have no warnings,
// but their code doesn't meet that standard
#pragma warning(push)
#pragma warning(disable:4312)
#pragma warning(disable:4311)
#include <Fl/Fl_Gl_Window.h>
#pragma warning(pop)

// this uses the old ArcBall Code
#include "Utilities/ArcBallCam.H"
#include "Utilities/Pnt3f.H"
#include "Track.H"
#include "Terrain.H"
#include "Renderer.H"

#include <vector>
#include <string>

class TrainView : public Fl_Gl_Window
{
	public:
		// note that we keep the "standard widget" constructor arguments
		TrainView(int x, int y, int w, int h, const char* l = 0);

		// overrides of important window things
		virtual int handle(int);
		virtual void draw();

		// all of the actual drawing happens in this routine
		// it has to be encapsulated, since we draw differently if
		// we're drawing shadows (no colors, for example)
		void drawStuff(bool doingShadows=false);

		// pieces of the world, called from drawStuff
		void drawTrack(bool doingShadows);
		bool tiltPiece(Pnt3f& pivot, Pnt3f& axis, float& angle, float& u0, float& u1) const;
		TrackFrame shownFrame(float s) const;
		void drawTrain(bool doingShadows);
		void drawRiders(bool doingShadows);
		void drawPenguins(bool doingShadows);
		void drawHouses(bool doingShadows);
		void drawScenery(bool doingShadows);
		void drawGasCans(bool doingShadows);
		void drawSnowmen(bool doingShadows);
		void drawStairways(bool doingShadows);
		void drawFishRuns(bool doingShadows);
		void drawCrates(bool doingShadows);
		void drawBunting(bool doingShadows);
		void drawElements(bool doingShadows);
		void adaptiveSamples(vector<float>& us) const;
		bool headlight(Pnt3f& pos, Pnt3f& dir) const;
		void setupHeadlight();
		void drawHeadlightPool();
		void drawSmoke();
		void rideLookAt(float fov, float aspect, Pnt3f eye, Pnt3f at, Pnt3f up);
		float viewClock() const;
		void drawArch(bool doingShadows, float u0, float u1, float R, const unsigned char* c0, const unsigned char* c1);
		void drawEffects();
		void drawSky();
		void drawGround();
		// the height of the ground at (x, z): hills, or 0 when flat
		// the island / lagoon ground of the new renderer
		float groundY(float x, float z) const { return Renderer::groundHeight(x, z); }
		void drawHUD();

		// setup the projection - assuming that the projection stack has been
		// cleared for you
		void setProjection();

		// Reset the Arc ball control
		void resetArcball();

		// pick a point (for when the mouse goes down)
		void doPick();

		// the guided tour when the game starts: the story, then the camera
		// visits each kind of thing in the world, then the keys
		void startTour();
		bool touring() const { return tourStep >= 0; }

		// "in" the game: the view has the keyboard and the mouse cursor is
		// hidden over it. A click gets in, Esc gets in and out
		void setCaptured(bool on);
		void confineMouse();
		void startDrone();

		// keep redrawing even though the train is stopped (tour, look-around
		// springing back)
		bool needsAnimation() const;

	private:
		int handleGame(int event);
		void tourGo(int step);
		void tourCamera(Pnt3f& eye, Pnt3f& target) const;
		void drawTourMarker();
		void drawTour();
		void drawKeys();

	public:
		struct TourStop {
			std::string key;		// section in guide.txt
			std::string title;
			std::string text;
			Pnt3f eye;
			Pnt3f target;
			bool marker;			// point at the target with an arrow
		};
		std::vector<TourStop>	tourStops;
		int				tourStep;		// -1 = no tour
		double			tourStart;		// when the camera started moving there (s)
		Pnt3f			tourFromEye, tourFromTarget;

		// the 3D camera of the last frame, for things the HUD puts over the world
		double			viewModel[16], viewProjection[16];
		int				viewport3d[4];

		bool			showKeys;		// H: the key help
		bool			captured;		// in the game (see setCaptured)

		// hold the right mouse button to look around; springs back on release
		float			lookQ[4];				// right mouse look-around (quaternion w, x, y, z)
		bool			looking;
		int				lookX, lookY;

		ArcBallCam		arcball;			// keep an ArcBall for the UI
		int				selectedCube;  // simple - just remember which cube is selected

		// the ride camera is smoothed over a few frames
		Pnt3f			camLook;
		Pnt3f			camUp;
		float			camCar;			// the car the game camera is on (smoothed)
		float			camPull;		// third person: pulled back for a long train
		float			camLoop;		// third person: how much we are in the loop
		bool			camValid;
		bool			thirdPerson;	// game seat camera: behind & above, or in the seat

		// the drone camera (V after first person): flies anywhere
		bool			drone;
		Pnt3f			dronePos;
		float			droneYaw, dronePitch;	// degrees
		bool			droneHome;				// T: gliding to droneHomePos
		bool			droneOverview;			// T toggle state: true = at/going to bird's-eye overview
		float			droneHomePitch;			// target pitch while gliding to home position
		int				forcedCamera;			// ForcedCamera: what the ride shows now
		Pnt3f			sideTarget;				// the side view follows this (smoothed)
		// smoke from the chimney
		struct Puff { Pnt3f pos; Pnt3f drift; float born; };
		vector<Puff>	puffs;
		float			lastPuff;
		// the tilting piece's cameras (the camera test tries other values)
		float			camBlendTime;			// seconds to glide between cameras
		float			sideScale;				// side camera further out / higher
		int				aboveMode;				// 0: no overhead shot, 1: straight down, 2: slanted
		// the riding camera of the last frame, and the one a glide starts from
		bool			lastCamValid;
		Pnt3f			lastEye, lastAt, lastUp;
		float			lastFov;
		Pnt3f			blendEye, blendAt, blendUp;
		float			blendFov;
		float			blendStart;				// clock time, -1: not gliding
		Pnt3f			droneHomePos;

		// the "play again" button on the results screen (pixels)
		int				retryX, retryY, retryW, retryH;

		TrainWindow*	tw;				// The parent of this display window
		// sketch interface: draw a rough closed shape with the mouse, it becomes
		// control points and a smooth (interpolating C2) track
		std::vector<Pnt3f>	stroke;
		// when the computer is slow, draw less: 0 everything, 1 no shadows and
		// half the scenery, 2 a quarter of the scenery, no smoke
		int				perfLevel;
		double			perfLast, perfAvg;
		int				perfCount;
		void measureSpeed();
		std::string		caption;		// demo video: what is being shown
		void drawCaption();
		bool			sketching;
		void sketchPoint();
		void finishSketch();
		void drawSketch();
		// direct manipulation of the interpolating C2 curve: grab the curve
		// anywhere and drag it
		bool			grabbing;
		float			grabU;
		Terrain			terrain;		// the hills
		unsigned int	groundList;		// the ground, as an OpenGL display list
		CTrack*			m_pTrack;		// The track of the entire scene

		// the shader-based renderer draws the world; the old fixed-function
		// code draws the game objects through it
		Renderer		renderer;
		std::vector<glm::vec4>	pendingDrops;
		bool			fixedLook = false;		// --look
		bool			lookChase = false;		// --chase
		glm::vec3		lookEye, lookAt;	// Shift + click on the water (x, z, radius, height)
		bool			glReady = false;

		// --shot: save a frame to this .bmp after a short warm-up, then quit
		const char*		shotPath = nullptr;
		int				shotFrames = 90;
		int				frameCount = 0;
		void			saveBMP(const char* path, int W, int H);
		void			pickQuality();
		float			lastFrameMs = 0;
};
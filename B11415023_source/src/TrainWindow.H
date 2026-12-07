/************************************************************************
     File:        TrainWindow.H

     Author:     
                  Michael Gleicher, gleicher@cs.wisc.edu

     Modifier
                  Yu-Chi Lai, yu-chi@cs.wisc.edu
     
     Comment:     
						this class defines the window in which the project 
						runs - its the outer windows that contain all of 
						the widgets, including the "TrainView" which has the 
						actual OpenGL window in which the train is drawn

						You might want to modify this class to add new widgets
						for controlling	your train

						This takes care of lots of things - including installing 
						itself into the FlTk "idle" loop so that we get periodic 
						updates (if we're running the train).


     Platform:    Visio Studio.Net 2003/2005

*************************************************************************/
#pragma once

#pragma warning(push)
#pragma warning(disable:4312)
#pragma warning(disable:4311)
#include <Fl/Fl_Double_Window.h>
#include <Fl/Fl_Button.h>
#include <Fl/Fl_Group.H>
#include <Fl/Fl_Value_Slider.H>
#include <Fl/Fl_Browser.H>
#include <Fl/Fl_Box.H>
#pragma warning(pop)

// we need to know what is in the world to show
#include "Track.H"
#include "Game.H"

// other things we just deal with as pointers, to avoid circular references
class TrainView;

// if we're also making the sample solution, then we need to know 
// about the stuff we don't tell students
#ifdef EXAMPLE_SOLUTION
#include "TrainExample/TrainExample.H"
#endif

class TrainWindow : public Fl_Double_Window {
	public:
		TrainWindow(const int x=50, const int y=50);

	public:
		// call this method when things change
		void damageMe();

		// this moves the train forward on the track - its up to you to do this
		// correctly. it gets called from the idle callback loop
		// it should handle forward and backwards
		void advanceTrain(float dir = 1);

		// simple helper function to set up a button
		void togglify(Fl_Button*, int state=0);

		// switch between the track editor and the "save the penguins" game
		void setGameMode(bool on);
		void restartGame();
		void swapElements();

		// camera test (command line --camtest): rides over the tilting piece
		// on its own and records every frame to a video through ffmpeg
		void startCamTest(int variant, const char* video, const char* ffmpeg);
		void captureFrame(int width, int height);
		// the demo video (RollerCoasters --demo video.mp4 ffmpeg.exe): a scripted
		// tour of the features, one step per recorded frame, with captions
		bool				demoMode;
		size_t				demoNext;
		int					demoStroke;
		int					demoFrames;		// how long (a shorter one for trying)
		void startDemo(const char* video, const char* ffmpeg);
		void demoTick();
		int					camTestVariant;		// -1: not testing
		int					camTestFrame;
		bool				camTestDrawn;		// the last step was drawn (and recorded)
		FILE*				camTestPipe;

		// compare the finished game with the best score in the save file
		void recordScore();

	public:
		// keep track of the stuff in the world
		CTrack				m_Track;

		// a branch in the track (editor): between two control points there are
		// two ways, the straight one and a detour. The track in m_Track is the
		// one the train runs on, m_Alt the other (drawn too). The Switch
		// button chooses the way for the next time the train comes up to the
		// junction: the points are swapped a bit before it, where the two
		// curves are still the same.
		CTrack				m_Alt;
		bool				hasBranch;
		int					branchAt;			// the detour leaves after this control point
		bool				branchOnMain;		// the train's track is the straight one
		bool				switchPending;
		size_t				branchBaseN;		// points of the straight track
		Fl_Button*			branchButton;
		Fl_Button*			switchButton;
		void makeBranch();
		void requestSwitch();
		void branchCheck();					// drop the branch when the points were edited
		void branchStep(float prevU);		// swap at the junction
		CGame				m_Game;
		bool				gameMode;	// playing the penguin game?

		// the widgets that make up the Window
		TrainView*			trainView;

		Fl_Group*			widgets;	// all widgets, grouped for resizing ease

		// utility buttons
		Fl_Button*			resetButton;

		// which viewpoint are we drawing from
		Fl_Button*			worldCam;
		Fl_Button*			trainCam;
		Fl_Button*			topCam;

		// the type of the spline (use its value to determine)
		Fl_Browser*			splineBrowser;

		// are we animating the train?
		Fl_Button*			runButton;
		// if we're animating it, how fast should it go?
		Fl_Value_Slider*	speed;
		Fl_Button*			arcLength;		// do we use arc length for speed?
		Fl_Button*			physicsButton;	// roller coaster physics (editor)
		Fl_Button*			adaptiveButton;	// adaptive sampling of the curve
		Fl_Button*			headlightButton;
		Fl_Button*			sketchButton;	// draw the track with the mouse
		Fl_Button*			terrainButton;	// hills (on) or flat ground

		// P4 water: how the surface is made, and how it is rendered
		Fl_Button*			waterSine;		// sum of sine (Gerstner) waves
		Fl_Button*			waterHeight;	// animated height maps
		Fl_Button*			waterWave;		// wave equation
		Fl_Button*			waterScene;		// multi-pass scene reflection / refraction (off: sky mapping only)
		Fl_Button*			waterCaustics;	// caustics on the lagoon floor
		Fl_Value_Slider*	waveHeight;		// wave amplitude factor
		Fl_Button*			qualLow;		// rendering quality
		Fl_Button*			qualMed;
		Fl_Button*			qualHigh;
		Fl_Button*			qualAuto;		// lower the quality when frames get slow
		Fl_Box*				sampleInfo;		// how many pieces the adaptive sampling uses
		float				coasterEnergy;	// physics: kinetic + potential energy per mass, < 0: not started

		// the game has its own panel that replaces the editor widgets
		Fl_Group*			gamePanel;
		Fl_Button*			gameChase;
		Fl_Button*			gameRide;
		Fl_Button*			gameTop;
		Fl_Value_Slider*	gameSpeed;

		// we have other widgets as part of the sample solution
		// this is not for 559 students to know about
#ifdef EXAMPLE_SOLUTION
	ExampleWidgets ew;
#endif
};

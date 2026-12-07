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

#include <windows.h>
#include <glad/glad.h>
#include <vector>
#include <FL/fl.h>
#include <FL/Fl_Box.h>

// for using the real time clock
#include <time.h>
#include <stdio.h>
#include <math.h>
#include <direct.h>
#include <errno.h>
#include <algorithm>
#include <string>

#include "TrainWindow.H"
#include "AssetPath.H"
#include "TrainView.H"
#include "CallBacks.H"
#include "Sound.H"



//************************************************************************
//
// * Constructor
//========================================================================
TrainWindow::
TrainWindow(const int x, const int y) 
	: Fl_Double_Window(x,y,800,600,"Train and Roller Coaster"), gameMode(false), demoMode(false), demoNext(0), demoStroke(0), demoFrames(30 * 118), hasBranch(false), branchAt(0),
	  branchOnMain(true), switchPending(false), branchBaseN(0)
//========================================================================
{
	// make all of the widgets
	begin();	// add to this widget
	{
		int pty=5;			// where the last widgets were drawn

		trainView = new TrainView(5,5,590,590);
		trainView->tw = this;
		trainView->m_pTrack = &m_Track;
		this->resizable(trainView);

		// to make resizing work better, put all the widgets in a group
		widgets = new Fl_Group(600,5,190,590);
		widgets->begin();

		runButton = new Fl_Button(605,pty,60,20,"Run");
		togglify(runButton);

		Fl_Button* fb = new Fl_Button(700,pty,25,20,"@>>");
		fb->callback((Fl_Callback*)forwCB,this);
		Fl_Button* rb = new Fl_Button(670,pty,25,20,"@<<");
		rb->callback((Fl_Callback*)backCB,this);
		
		arcLength = new Fl_Button(730,pty,65,20,"ArcLength");
		togglify(arcLength,1);
  
		pty+=25;
		speed = new Fl_Value_Slider(655,pty,140,20,"speed");
		speed->range(0,5);
		speed->value(1);
		speed->align(FL_ALIGN_LEFT);
		speed->type(FL_HORIZONTAL);

		pty += 30;

		// camera buttons - in a radio button group
		Fl_Group* camGroup = new Fl_Group(600,pty,195,20);
		camGroup->begin();
		worldCam = new Fl_Button(605, pty, 60, 20, "World");
        worldCam->type(FL_RADIO_BUTTON);		// radio button
        worldCam->value(1);			// turned on
        worldCam->selection_color((Fl_Color)3); // yellow when pressed
		worldCam->callback((Fl_Callback*)damageCB,this);
		trainCam = new Fl_Button(670, pty, 60, 20, "Train");
        trainCam->type(FL_RADIO_BUTTON);
        trainCam->value(0);
        trainCam->selection_color((Fl_Color)3);
		trainCam->callback((Fl_Callback*)damageCB,this);
		topCam = new Fl_Button(735, pty, 60, 20, "Top");
        topCam->type(FL_RADIO_BUTTON);
        topCam->value(0);
        topCam->selection_color((Fl_Color)3);
		topCam->callback((Fl_Callback*)damageCB,this);
		camGroup->end();

		pty += 30;

		// browser to select spline types
		// TODO: make sure these choices are the same as what the code supports
		splineBrowser = new Fl_Browser(605,pty,120,75,"Spline Type");
		splineBrowser->type(2);		// select
		splineBrowser->callback((Fl_Callback*)damageCB,this);
		splineBrowser->add("Linear");
		splineBrowser->add("Cardinal Cubic");
		splineBrowser->add("Cubic B-Spline");
		splineBrowser->add("Interpolating C2");
		splineBrowser->select(SPLINE_BSPLINE);

		pty += 110;

		// add and delete points
		Fl_Button* ap = new Fl_Button(605,pty,80,20,"Add Point");
		ap->callback((Fl_Callback*)addPointCB,this);
		Fl_Button* dp = new Fl_Button(690,pty,80,20,"Delete Point");
		dp->callback((Fl_Callback*)deletePointCB,this);

		pty += 25;
		// reset the points
		resetButton = new Fl_Button(735,pty,60,20,"Reset");
		resetButton->callback((Fl_Callback*)resetCB,this);
		Fl_Button* loadb = new Fl_Button(605,pty,60,20,"Load");
		loadb->callback((Fl_Callback*) loadCB, this);
		Fl_Button* saveb = new Fl_Button(670,pty,60,20,"Save");
		saveb->callback((Fl_Callback*) saveCB, this);

		pty += 25;
		// roll the points
		Fl_Button* rx = new Fl_Button(605,pty,30,20,"R+X");
		rx->callback((Fl_Callback*)rpxCB,this);
		Fl_Button* rxp = new Fl_Button(635,pty,30,20,"R-X");
		rxp->callback((Fl_Callback*)rmxCB,this);
		Fl_Button* rz = new Fl_Button(670,pty,30,20,"R+Z");
		rz->callback((Fl_Callback*)rpzCB,this);
		Fl_Button* rzp = new Fl_Button(700,pty,30,20,"R-Z");
		rzp->callback((Fl_Callback*)rmzCB,this);

		pty += 30;
		// roller coaster physics, adaptive sampling (shows its samples), headlight
		physicsButton = new Fl_Button(605, pty, 60, 20, "Physics");
		togglify(physicsButton);
		adaptiveButton = new Fl_Button(670, pty, 65, 20, "Adaptive");
		togglify(adaptiveButton);
		headlightButton = new Fl_Button(740, pty, 55, 20, "Light");
		togglify(headlightButton, 1);
		pty += 25;
		Fl_Button* loop = new Fl_Button(605, pty, 90, 20, "Insert Loop");
		loop->callback((Fl_Callback*)insertLoopCB, this);
		sampleInfo = new Fl_Box(700, pty, 95, 20, "");
		sampleInfo->labelsize(11);
		sampleInfo->align(FL_ALIGN_INSIDE | FL_ALIGN_LEFT);
		pty += 25;
		terrainButton = new Fl_Button(605, pty, 90, 20, "Terrain");
		togglify(terrainButton, 1);
		sketchButton = new Fl_Button(700, pty, 90, 20, "Sketch");
		togglify(sketchButton);
		pty += 25;
		branchButton = new Fl_Button(605, pty, 90, 20, "Branch");
		branchButton->callback((Fl_Callback*)branchCB, this);
		switchButton = new Fl_Button(700, pty, 90, 20, "Switch");
		switchButton->callback((Fl_Callback*)switchCB, this);
		coasterEnergy = -1;

		pty+=30;

		// P4 water surface: generation (one of three) and rendering effects
		Fl_Box* wl = new Fl_Box(605, pty, 45, 20, "Water");
		wl->align(FL_ALIGN_INSIDE | FL_ALIGN_LEFT);
		Fl_Group* waterGroup = new Fl_Group(650, pty, 145, 20);
		waterGroup->begin();
		waterSine = new Fl_Button(650, pty, 45, 20, "Sine");
		waterHeight = new Fl_Button(697, pty, 48, 20, "HMap");
		waterWave = new Fl_Button(747, pty, 48, 20, "Wave");
		Fl_Button* wb[3] = { waterSine, waterHeight, waterWave };
		for (int k = 0; k < 3; ++k) {
			wb[k]->type(FL_RADIO_BUTTON);
			wb[k]->value(k == 0);
			wb[k]->selection_color((Fl_Color)3);
			wb[k]->callback((Fl_Callback*)damageCB, this);
		}
		waterGroup->end();
		pty += 25;
		waterScene = new Fl_Button(605, pty, 90, 20, "Scene Refl");
		togglify(waterScene, 1);
		waterCaustics = new Fl_Button(700, pty, 95, 20, "Caustics");
		togglify(waterCaustics, 1);
		pty += 25;
		waveHeight = new Fl_Value_Slider(655, pty, 140, 20, "waves");
		waveHeight->range(0, 2);
		waveHeight->value(1);
		waveHeight->align(FL_ALIGN_LEFT);
		waveHeight->type(FL_HORIZONTAL);
		waveHeight->callback((Fl_Callback*)damageCB, this);
		pty += 25;
		Fl_Group* qualGroup = new Fl_Group(605, pty, 145, 20);
		qualGroup->begin();
		qualLow = new Fl_Button(605, pty, 45, 20, "Low");
		qualMed = new Fl_Button(652, pty, 45, 20, "Med");
		qualHigh = new Fl_Button(699, pty, 45, 20, "High");
		Fl_Button* qb[3] = { qualLow, qualMed, qualHigh };
		for (int k = 0; k < 3; ++k) {
			qb[k]->type(FL_RADIO_BUTTON);
			qb[k]->value(k == 2);
			qb[k]->selection_color((Fl_Color)3);
			qb[k]->callback((Fl_Callback*)damageCB, this);
		}
		qualGroup->end();
		qualAuto = new Fl_Button(748, pty, 47, 20, "Auto");
		togglify(qualAuto, 1);
		pty += 25;

		// switch to the penguin game
		Fl_Button* savePenguin = new Fl_Button(605,565,190,25,"savePenguin");
		savePenguin->callback((Fl_Callback*)savePenguinCB,this);

		// we need to make a little phantom widget to have things resize correctly
		Fl_Box* resizebox = new Fl_Box(600,595,200,5);
		widgets->resizable(resizebox);

		widgets->end();

		// the game panel sits in the same place, hidden until savePenguin
		gamePanel = new Fl_Group(600,5,195,590);
		gamePanel->begin();

		Fl_Box* title = new Fl_Box(605,10,185,30,"Save the Penguins!");
		title->labelfont(FL_BOLD);
		title->labelsize(18);

		// the help (in Chinese) is drawn in the 3D view: the Chinese
		// characters of this font come out wrongly spaced in FLTK widgets
		// (space starts and pauses the game)
		Fl_Button* restart = new Fl_Button(605,50,185,25,"Restart");
		restart->callback((Fl_Callback*)gameRestartCB,this);
		Fl_Button* tour = new Fl_Button(605,82,185,25,"Tour");
		tour->callback((Fl_Callback*)gameTourCB,this);

		Fl_Group* gameCams = new Fl_Group(600,120,195,25);
		gameCams->begin();
		Fl_Button** cams[3] = { &gameRide, &gameChase, &gameTop };
		const char* camNames[3] = { "Seat", "Chase", "Top" };
		for (int i = 0; i < 3; ++i) {
			*cams[i] = new Fl_Button(605 + 62 * i, 120, 58, 25, camNames[i]);
			(*cams[i])->type(FL_RADIO_BUTTON);
			(*cams[i])->selection_color((Fl_Color)3);
			(*cams[i])->callback((Fl_Callback*)gameCamCB,this);
		}
		gameCams->end();

		gameSpeed = new Fl_Value_Slider(655,155,135,20,"speed");
		gameSpeed->range(0,5);
		gameSpeed->align(FL_ALIGN_LEFT);
		gameSpeed->type(FL_HORIZONTAL);
		gameSpeed->callback((Fl_Callback*)gameSpeedCB,this);

		Fl_Box* hint = new Fl_Box(605,190,185,55,"Click the view to play\nSpace: start / pause\nEsc: mouse  H: keys");
		hint->labelsize(12);
		hint->align(FL_ALIGN_INSIDE | FL_ALIGN_LEFT | FL_ALIGN_TOP);

		Fl_Button* back = new Fl_Button(605,565,185,25,"Back to Editor");
		back->callback((Fl_Callback*)backToEditorCB,this);

		Fl_Box* gameResizebox = new Fl_Box(600,595,200,5);
		gamePanel->resizable(gameResizebox);
		gamePanel->end();
		gamePanel->hide();
	}
	end();	// done adding to this widget

	// FLTK closes a window on Escape; only close it from the title bar
	callback([](Fl_Widget* w, void*) {
		if (Fl::event() == FL_SHORTCUT && Fl::event_key() == FL_Escape)
			return;
		w->hide();
	});

	camTestVariant = -1;
	camTestFrame = 0;
	camTestDrawn = true;
	camTestPipe = 0;

	// set up callback on idle
	Fl::add_idle((void (*)(void*))runButtonCB,this);
}

//************************************************************************
//
// * handy utility to make a button into a toggle
//========================================================================
void TrainWindow::
togglify(Fl_Button* b, int val)
//========================================================================
{
	b->type(FL_TOGGLE_BUTTON);		// toggle
	b->value(val);		// turned off
	b->selection_color((Fl_Color)3); // yellow when pressed	
	b->callback((Fl_Callback*)damageCB,this);
}

//************************************************************************
//
// *
//========================================================================
void TrainWindow::
damageMe()
//========================================================================
{
	if (trainView->selectedCube >= ((int)m_Track.points.size()))
		trainView->selectedCube = 0;
	trainView->damage(1);
}

//************************************************************************
//
// * swap the editor widgets for the game panel (or back)
//========================================================================
void TrainWindow::
setGameMode(bool on)
//========================================================================
{
	gameMode = on;
	runButton->value(0);

	if (on) {
		widgets->hide();
		gamePanel->show();
		Sound::init();
		restartGame();
		trainView->selectedCube = -1;
		// the game runs faster than the editor
		speed->value(GAME_SPEED);
		gameSpeed->value(GAME_SPEED);
		// ride in the seats by default
		worldCam->value(0);
		trainCam->value(1);
		topCam->value(0);
		gameChase->value(0);
		gameRide->value(1);
		gameTop->value(0);
		trainView->startTour();
	} else {
		gamePanel->hide();
		widgets->show();
		trainView->setCaptured(false);
	}
	damageMe();
}

//************************************************************************
//
// * the best score lives in save/highscore.txt next to the sources (or
//   next to where the program runs if the sources aren't there)
//========================================================================
void TrainWindow::
recordScore()
//========================================================================
{
	std::string dir = assetBase() + "/save";
	if (_mkdir(dir.c_str()) != 0 && errno != EEXIST) {
		dir = "save";
		_mkdir(dir.c_str());
	}
	std::string file = dir + "/highscore.txt";

	int best = 0;
	FILE* in = fopen(file.c_str(), "r");
	if (in) {
		if (fscanf(in, "%d", &best) != 1)
			best = 0;
		fclose(in);
	}

	int score = m_Game.score();
	m_Game.newRecord = score > best;
	m_Game.bestScore = (std::max)(score, best);
	if (m_Game.newRecord) {
		FILE* out = fopen(file.c_str(), "w");
		if (out) {
			fprintf(out, "%d\n", score);
			fclose(out);
		}
	}
}

//************************************************************************
//
// * the game swaps elements in the slots (in a puff of snow, while the
//   train is on the other half): change the track, and move the train and
//   everything on the track along with it
//========================================================================
void TrainWindow::
swapElements()
//========================================================================
{
	bool due = false;
	for (size_t i = 0; i < m_Game.swaps.size(); ++i)
		due |= m_Game.gameTime >= m_Game.swaps[i].at;
	if (!due || !m_Track.hasSlots())
		return;

	bool any = false;
	CTrack before = m_Track;
	int types[NUM_SLOTS];
	for (int k = 0; k < NUM_SLOTS; ++k)
		types[k] = m_Track.slots[k].type;
	for (size_t i = 0; i < m_Game.swaps.size(); ) {
		if (m_Game.gameTime >= m_Game.swaps[i].at && m_Track.hasSlots()) {
			types[m_Game.swaps[i].slot] = m_Game.swaps[i].type;
			m_Game.swaps.erase(m_Game.swaps.begin() + i);
			any = true;
		} else
			++i;
	}
	if (!any)
		return;
	m_Track.setElements(types);
	m_Track.trainU = m_Track.remapU(before.trainU, before.slots);
	m_Game.trackChanged(before, m_Track);
}

//************************************************************************
//
// * a new game on the current track, paused
//========================================================================
void TrainWindow::
restartGame()
//========================================================================
{
	runButton->value(0);
	unsigned seed = (unsigned)time(0);
	if (m_Track.hasSlots()) {
		// five random elements to start with
		int types[NUM_SLOTS];
		CGame::randomElements(seed, types);
		m_Track.setElements(types);
	}
	m_Track.buildArcTable();
	m_Track.trainU = 0;
	m_Game.reset(m_Track, seed);
	trainView->take_focus();
	damageMe();
}

//************************************************************************
//
// * This will get called (approximately) 30 times per second
//   if the run button is pressed
//========================================================================
void TrainWindow::
advanceTrain(float dir)
//========================================================================
{
	if (splineBrowser->value())
		m_Track.splineType = splineBrowser->value();
	m_Track.buildArcTable();

	// the game is over: everything stops
	if (gameMode && m_Game.over)
		return;

	float v = (float)speed->value();
	if (gameMode)
		v *= m_Game.speedScale();		// a little faster as the game goes on

	float prevS = m_Track.uToS(m_Track.trainU);
	if (!gameMode && physicsButton->value()) {
		// roller coaster physics: kinetic + potential energy stays the same
		// (less a little friction). Where the train would be slower than the
		// speed slider (up the first hill), the chain pulls it up at that
		// speed; then it drops and runs on its own energy.
		// speed in world units per step; gravity in units per step^2
		const float g = 0.05f, friction = 0.0015f;
		float chain = (std::max)(0.2f, v);
		float y = m_Track.frameAtS(prevS).pos.y;
		if (coasterEnergy < 0)
			coasterEnergy = 0.5f * chain * chain + g * y;
		float fast = sqrtf((std::max)(0.0f, 2 * (coasterEnergy - g * y)));
		if (fast < chain) {
			fast = chain;
			coasterEnergy = 0.5f * chain * chain + g * y;
		}
		v = fast;
		coasterEnergy -= friction * v;
		m_Track.trainU = m_Track.sToU(prevS + dir * v);
	} else if (arcLength->value()) {
		coasterEnergy = -1;
		// speed is in world units per step
		m_Track.trainU = m_Track.sToU(prevS + dir * v);
	} else {
		coasterEnergy = -1;
		// speed is in parameter units per step
		m_Track.trainU = m_Track.wrapU(m_Track.trainU + dir * v * .02f);
	}
	branchStep(m_Track.sToU(prevS));
	float curS = m_Track.uToS(m_Track.trainU);

	// game time only runs while the train is running (~30 steps per second)
	if (gameMode) {
		float dt = runButton->value() ? 1.0f / 30.0f : 0.0f;
		m_Game.update(m_Track, prevS, curS, dt);
		swapElements();
		for (size_t i = 0; i < m_Game.sounds.size() && camTestVariant < 0; ++i)
			Sound::play(m_Game.sounds[i]);
		m_Game.sounds.clear();
		if (m_Game.over) {
			runButton->value(0);
			recordScore();
		}
	}
}
//************************************************************************
//
// * the camera test: the tilting piece in the first slot, the train a bit
//   before it, nothing else going on; it runs on its own, one game step per
//   drawn frame, and every frame goes to ffmpeg
//   variants: 0 now (side, straight down, first person; 0.9 s glides)
//             1 slower glides (1.6 s), the side camera further out
//             2 a slanted overhead shot from behind (1.2 s glides)
//             3 no overhead shot: side until the drop
//========================================================================
static const int CAM_TEST_FRAMES = 30 * 15;
static const int DEMO_FRAMES = 30 * 118;

void TrainWindow::
startCamTest(int variant, const char* video, const char* ffmpeg)
//========================================================================
{
	camTestVariant = variant;
	setGameMode(true);
	trainView->tourStep = -1;
	int types[NUM_SLOTS] = { EL_TILT, EL_LOOP, EL_ICE_CAVE, EL_TOWER, EL_CORKSCREW };
	m_Track.setElements(types);
	m_Game.reset(m_Track, 7);
	m_Game.snowmen.clear();
	m_Game.gasCans.clear();
	m_Game.keepPenguinsTied = false;
	m_Game.nextEvent = 1e9f;
	m_Track.trainU = m_Track.sToU(m_Track.uToS(m_Track.slots[0].u0()) - 40);

	const float blends[4] = { 0.9f, 1.6f, 1.2f, 0.9f };
	const float sides[4] = { 1, 1.4f, 1, 1 };
	const int above[4] = { 1, 1, 2, 0 };
	trainView->camBlendTime = blends[variant % 4];
	trainView->sideScale = sides[variant % 4];
	trainView->aboveMode = above[variant % 4];

	char cmd[1024];
	snprintf(cmd, sizeof(cmd), "\"\"%s\" -loglevel error -y -f rawvideo -pix_fmt rgb24 -s %dx%d -r 30 -i - "
			 "-vf vflip -c:v libx264 -pix_fmt yuv420p \"%s\"\"",
			 ffmpeg, trainView->w(), trainView->h(), video);
	camTestPipe = _popen(cmd, "wb");
	runButton->value(1);
}

void TrainWindow::
captureFrame(int width, int height)
//========================================================================
{
	if (!camTestPipe)
		return;
	std::vector<unsigned char> pixels((size_t)width * height * 3);
	glPixelStorei(GL_PACK_ALIGNMENT, 1);
	glReadBuffer(GL_BACK);
	glReadPixels(0, 0, width, height, GL_RGB, GL_UNSIGNED_BYTE, pixels.data());
	fwrite(pixels.data(), 1, pixels.size(), camTestPipe);
	camTestFrame++;
	camTestDrawn = true;
	if (camTestFrame >= (demoMode ? demoFrames : CAM_TEST_FRAMES)) {
		_pclose(camTestPipe);
		camTestPipe = 0;
		exit(0);
	}
}


//************************************************************************
//
// * the demo video: 118 seconds, 30 frames a second. Only the 3D view is
//   recorded (nothing else on the desktop), with a caption on every step
//========================================================================
void TrainWindow::
startDemo(const char* video, const char* ffmpeg)
{
	demoMode = true;
	camTestVariant = 1000;		// the camera test's way of stepping: one step per frame
	char cmd[1024];
	snprintf(cmd, sizeof(cmd), "\"\"%s\" -loglevel error -y -f rawvideo -pix_fmt rgb24 -s %dx%d -r 30 -i - "
			 "-vf \"vflip,scale=trunc(iw/2)*2:trunc(ih/2)*2\" -c:v libx264 -preset ultrafast -crf 20 -pix_fmt yuv420p \"%s\"\"",
			 ffmpeg, trainView->w(), trainView->h(), video);
	camTestPipe = _popen(cmd, "wb");
	m_Track.trainU = 0;
	runButton->value(1);
	trainView->caption = "";
}

void TrainWindow::
demoTick()
{
	struct Step { float at; int what; const char* caption; };
	enum { NONE, SPLINE_L, SPLINE_C, SPLINE_B, TOP, WORLD, ARC_OFF, ARC_ON, TRAIN, PHYS_ON, PHYS_OFF_ADAPT_ON,
		   ADAPT_OFF_TERRAIN_OFF, TERRAIN_ON, LOOP, RESET_BRANCH, SWITCH, UNBRANCH_C2, DRAG, SKETCH, WORLD_RUN,
		   GAME, FIRST_PERSON, THIRD_PERSON };
	static const Step steps[] = {
		{ 0,   NONE,        "Project 3：Trains and Roller Coasters — Save the Penguins" },
		{ 4,   NONE,        "Cubic B-Spline 軌道（封閉、逼近控制點），火車沿軌道行駛，車頭有煙、車燈" },
		{ 8,   SPLINE_L,    "Spline Type：Linear（通過控制點）" },
		{ 10.5f, SPLINE_C,  "Cardinal Cubic（C1，通過控制點）" },
		{ 13,  SPLINE_B,    "Cubic B-Spline（C2，逼近控制點）" },
		{ 15.5f, TOP,       "Top 視角（由上往下）" },
		{ 19,  ARC_OFF,     "World 視角、關掉 ArcLength：速度與枕木間距不均勻" },
		{ 22.5f, ARC_ON,    "開啟 ArcLength：等速前進、枕木等距" },
		{ 26,  TRAIN,       "Train view：從車頭往前看" },
		{ 30,  PHYS_ON,     "Physics：鏈條等速拉上坡，下坡加速、低處最快" },
		{ 36,  PHYS_OFF_ADAPT_ON, "Adaptive sampling：粉紅點是取樣點，直線少、彎道多" },
		{ 41,  ADAPT_OFF_TERRAIN_OFF, "非平坦地形：關掉 Terrain 是平地" },
		{ 43.5f, TERRAIN_ON, "開啟 Terrain：丘陵地面，軌道旁壓平、支撐柱貼地" },
		{ 47,  LOOP,        "Insert Loop：在控制點插入垂直 loop" },
		{ 51,  RESET_BRANCH, "分岔軌道（Branch）：直軌道與支線" },
		{ 55,  SWITCH,      "Switch：火車下次到岔口改走支線" },
		{ 60,  UNBRANCH_C2, "Interpolating C2：通過所有控制點的 C2 曲線" },
		{ 63,  DRAG,        "直接操作：拖曳曲線上任一點，曲線仍是 C2" },
		{ 69,  SKETCH,      "手繪 Sketch：畫一圈 → 平滑 → 等距取樣成控制點" },
		{ 74,  WORLD_RUN,   "畫出來的軌道：火車照樣跑" },
		{ 79,  GAME,        "遊戲 Save the Penguins：用車頭撞被綁的企鵝救上車（A / D 換車道）" },
		{ 94,  FIRST_PERSON, "第一人稱：坐在座位上" },
		{ 105, THIRD_PERSON, "救企鵝、閃開椰子，限時 3 分鐘" },
		{ 1e9f, NONE, "" } };

	float t = camTestFrame / 30.0f;
	while (steps[demoNext].at <= t) {
		const Step& s = steps[demoNext++];
		fprintf(stderr, "demo t=%.1f step %d what=%d\n", t, (int)demoNext - 1, s.what);
		trainView->caption = s.caption;
		switch (s.what) {
			case SPLINE_L: splineBrowser->select(SPLINE_LINEAR); break;
			case SPLINE_C: splineBrowser->select(SPLINE_CARDINAL); break;
			case SPLINE_B: splineBrowser->select(SPLINE_BSPLINE); break;
			case TOP: topCam->setonly(); break;
			case ARC_OFF: worldCam->setonly(); arcLength->value(0); break;
			case ARC_ON: arcLength->value(1); break;
			case TRAIN: trainCam->setonly(); break;
			case PHYS_ON: worldCam->setonly(); physicsButton->value(1); break;
			case PHYS_OFF_ADAPT_ON: physicsButton->value(0); coasterEnergy = -1; adaptiveButton->value(1); break;
			case ADAPT_OFF_TERRAIN_OFF: adaptiveButton->value(0); terrainButton->value(0); break;
			case TERRAIN_ON: terrainButton->value(1); break;
			case LOOP:
				trainView->selectedCube = 5;
				insertLoopCB(0, this);
				break;
			case RESET_BRANCH:
				m_Track.resetPoints();
				m_Track.trainU = 0;
				trainView->selectedCube = -1;
				makeBranch();
				break;
			case SWITCH: requestSwitch(); break;
			case UNBRANCH_C2:
				if (hasBranch)
					makeBranch();
				splineBrowser->select(SPLINE_C2);
				break;
			case SKETCH:
				m_Track.resetPoints();
				m_Track.trainU = 0;
				topCam->setonly();
				demoStroke = 0;
				break;
			case WORLD_RUN: worldCam->setonly(); break;
			case GAME:
				m_Track.resetPoints();
				splineBrowser->select(SPLINE_BSPLINE);
				m_Track.splineType = SPLINE_BSPLINE;
				m_Track.buildArcTable();
				trainView->stroke.clear();
				setGameMode(true);
				trainView->tourStep = -1;
				trainView->thirdPerson = true;
				gameSpeed->value(4.0);
				speed->value(4.0);
				runButton->value(1);
				break;
			case FIRST_PERSON: trainView->thirdPerson = false; break;
			case THIRD_PERSON: trainView->thirdPerson = true; break;
		}
	}

	// the curve grabbed and dragged, out and back
	if (t >= 63 && t < 69 && m_Track.splineType == SPLINE_C2) {
		float k = (t - 63) / 6;
		float dir = k < 0.5f ? 1.0f : -1.0f;
		m_Track.dragCurve(2.5f, Pnt3f(0.9f * dir, 0.25f * dir, 0.6f * dir));
	}
	// the stroke being drawn: a wobbly loop, 3 seconds, then it becomes the track
	if (t >= 70 && t < 73) {
		int n = (int)((t - 70) / 3 * 90);
		while (demoStroke < n) {
			float a = demoStroke * 2 * 3.14159f / 90;
			float r = 110 * (1 + 0.18f * sinf(3 * a) + 0.08f * sinf(5 * a + 1));
			trainView->stroke.push_back(Pnt3f(r * cosf(a) * 1.3f, 3, r * sinf(a)));
			++demoStroke;
		}
	} else if (t >= 73 && demoStroke > 0 && !trainView->stroke.empty()) {
		trainView->finishSketch();
		demoStroke = 0;
	}

	// in the game a very simple driver: go for the nearest tied penguin ahead,
	// stay off the lane a gas can is coming down
	if (gameMode && camTestFrame % 5 == 0) {
		float len = m_Track.totalLength;
		float head = m_Track.uToS(m_Track.trainU);
		int want = m_Game.targetLane;
		float bestD = 1e9f;
		for (size_t i = 0; i < m_Game.penguins.size(); ++i) {
			const Penguin& p = m_Game.penguins[i];
			if (p.state != Penguin::TIED)
				continue;
			float d = fmodf(p.s - head + len, len);
			if (d > 10 && d < 150 && d < bestD) {
				bestD = d;
				want = p.lane;
			}
		}
		for (size_t i = 0; i < m_Game.gasCans.size(); ++i) {
			const GasCan& g = m_Game.gasCans[i];
			float d = fmodf(g.s - head + len, len);
			if (!g.exploded && d > 5 && d < 80 && g.lane == want && d < bestD + 20)
				want = -want;
		}
		if (want != m_Game.targetLane)
			m_Game.setLane(want, false);
	}
	trainView->damage(1);
}

//************************************************************************
//
// * branch in the track
//========================================================================
static void setSwitchLabel(TrainWindow* tw)
{
	if (!tw->hasBranch) {
		tw->switchButton->label("Switch");
		return;
	}
	static char text[32];
	snprintf(text, sizeof(text), "%s%s", tw->branchOnMain ? "Main" : "Detour", tw->switchPending ? " ->" : "");
	tw->switchButton->copy_label(text);
}

void TrainWindow::
makeBranch()
{
	if (gameMode || m_Track.points.size() < 6)
		return;
	if (hasBranch) {		// again: take the branch away (keep the track the train is on)
		hasBranch = false;
		setSwitchLabel(this);
		return;
	}
	int n = (int)m_Track.points.size();
	int k = trainView->selectedCube;
	if (k < 2 || k > n - 3)
		k = n / 2;
	Pnt3f a = m_Track.points[k].pos, b = m_Track.points[k + 1].pos;
	Pnt3f f = b + (-1.0f) * a;
	Pnt3f side = Pnt3f(0, 1, 0) * f;
	side.normalize();
	float bulge = (std::max)(45.0f, 0.8f * sqrtf(f.x * f.x + f.y * f.y + f.z * f.z));
	m_Alt = m_Track;
	m_Alt.slotted = false;
	m_Alt.slots.clear();
	vector<ControlPoint> detour;
	detour.push_back(ControlPoint(a + 0.2f * f + (0.6f * bulge) * side, Pnt3f(0, 1, 0)));
	detour.push_back(ControlPoint(a + 0.5f * f + bulge * side + Pnt3f(0, 6, 0), Pnt3f(0, 1, 0)));
	detour.push_back(ControlPoint(a + 0.8f * f + (0.6f * bulge) * side, Pnt3f(0, 1, 0)));
	m_Alt.points.insert(m_Alt.points.begin() + k + 1, detour.begin(), detour.end());
	hasBranch = true;
	branchAt = k;
	branchOnMain = true;
	switchPending = false;
	branchBaseN = m_Track.points.size();
	m_Alt.splineType = m_Track.splineType;
	m_Alt.buildArcTable();
	setSwitchLabel(this);
	damageMe();
}

void TrainWindow::
requestSwitch()
{
	branchCheck();
	if (!hasBranch)
		return;
	switchPending = !switchPending;
	setSwitchLabel(this);
	damageMe();
}

void TrainWindow::
branchCheck()
{
	if (!hasBranch)
		return;
	size_t expected = branchOnMain ? branchBaseN : branchBaseN + 3;
	if (gameMode || m_Track.points.size() != expected) {
		hasBranch = false;
		switchPending = false;
		setSwitchLabel(this);
		return;
	}
	m_Alt.splineType = m_Track.splineType;
	m_Alt.buildArcTable();
}

void TrainWindow::
branchStep(float prevU)
{
	branchCheck();
	if (!hasBranch || !switchPending)
		return;
	// a bit before the junction, where both tracks are the same curve
	float n = (float)m_Track.points.size();
	float target = branchAt - 1.5f;
	float moved = m_Track.wrapU(m_Track.trainU - prevU);
	float to = m_Track.wrapU(target - prevU);
	if (moved > n / 2 || to > moved)
		return;		// not there yet (or it ran backwards)
	std::swap(m_Track.points, m_Alt.points);
	branchOnMain = !branchOnMain;
	switchPending = false;
	trainView->selectedCube = -1;
	m_Track.buildArcTable();
	m_Alt.buildArcTable();
	setSwitchLabel(this);
}

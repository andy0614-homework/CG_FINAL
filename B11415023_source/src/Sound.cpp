/************************************************************************
     File:        Sound.cpp

     Comment:     Sound effects and background music (see Sound.H)

*************************************************************************/

#include "Sound.H"
#include "AssetPath.H"
#include "Game.H"

#include <windows.h>
#include <mmsystem.h>
#include <string>
#include <stdio.h>

namespace Sound {

// the file names, in GameSound order
static const char* NAMES[NUM_GAME_SOUNDS] = {
	"fish", "pickup", "home", "boom", "snowman", "hit",
	"mission", "event", "combo", "tick", "gameover", "crate", "splash", "stream" };

// each sound is opened a few times, so it can overlap with itself
static const int COPIES = 3;
static bool opened[NUM_GAME_SOUNDS];
static int next[NUM_GAME_SOUNDS];
static bool haveMusic = false;
static bool musicOn = false;

static bool command(const std::string& text)
{
	return mciSendStringA(text.c_str(), 0, 0, 0) == 0;
}

// the file for a sound: next to the sources, or where the program runs;
// .mp3 or .wav. Empty if there is none
static std::string findFile(const char* name)
{
	const std::string dirs[4] = { assetBase() + "/assets/sounds/", std::string(PROJECT_DIR) + "/assets/sounds/",
								  "RollerCoasters/assets/sounds/", "assets/sounds/" };
	const char* types[2] = { ".mp3", ".wav" };
	for (int d = 0; d < 4; ++d)
		for (int t = 0; t < 2; ++t) {
			std::string path = dirs[d] + name + types[t];
			if (GetFileAttributesA(path.c_str()) != INVALID_FILE_ATTRIBUTES)
				return path;
		}
	return "";
}

void init()
{
	static bool done = false;
	if (done)
		return;
	done = true;

	char alias[32];
	for (int i = 0; i < NUM_GAME_SOUNDS; ++i) {
		std::string file = findFile(NAMES[i]);
		if (file.empty())
			continue;
		opened[i] = true;
		for (int k = 0; k < COPIES; ++k) {
			snprintf(alias, sizeof(alias), "sfx%d_%d", i, k);
			opened[i] &= command("open \"" + file + "\" type mpegvideo alias " + alias);
			command(std::string("setaudio ") + alias + " volume to 600");	// (of 1000)
		}
	}

	std::string music = findFile("bgm");
	if (!music.empty() && command("open \"" + music + "\" type mpegvideo alias bgm")) {
		haveMusic = true;
		command("setaudio bgm volume to 250");		// quieter than the effects
	}
}

void play(int sound)
{
	if (sound < 0 || sound >= NUM_GAME_SOUNDS || !opened[sound])
		return;
	char text[64];
	snprintf(text, sizeof(text), "play sfx%d_%d from 0", sound, next[sound]);
	next[sound] = (next[sound] + 1) % COPIES;
	command(text);
}

void music(bool on)
{
	if (!haveMusic || on == musicOn)
		return;
	musicOn = on;
	command(on ? "play bgm repeat" : "pause bgm");
}

}

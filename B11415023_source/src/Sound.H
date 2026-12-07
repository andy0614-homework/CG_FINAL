/************************************************************************
     File:        Sound.H

     Comment:     Sound effects and background music, played with the
						Windows MCI (mciSendString), so several sounds can play
						at the same time and both .wav and .mp3 work.

						The files are in assets/sounds/, one per sound, named
						after it: fish.wav (or fish.mp3), boom.wav, ... and
						bgm.wav for the music. Replace a file to change a sound.

*************************************************************************/
#pragma once

namespace Sound {
	// open the sound files (once, the first time); quietly does nothing
	// for sounds whose file isn't there
	void init();

	// play a GameSound (see Game.H)
	void play(int sound);

	// background music on (looping) or paused
	void music(bool on);
}

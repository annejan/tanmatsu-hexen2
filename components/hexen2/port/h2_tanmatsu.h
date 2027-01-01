// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Hexen II on the Tanmatsu: how the application starts the game and how the
// game gets back to the launcher.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

// Where the SD card is mounted, and the game's folder on it. The folder is
// the engine's base folder: data1/ (pak0.pak, pak1.pak, progs.dat,
// progs2.dat, strings.txt) is in it. The player sees it as /hexen2 on the
// card. Saved games and config.cfg go to data1/ too.
#define H2_SD_MOUNT "/sd"
#define H2_FOLDER   "/hexen2"
#define H2_DATA_DIR H2_SD_MOUNT H2_FOLDER

// The picture the engine draws: 400x240 is the panel's 800x480 at half
// size, so the PPA scales by exactly 2.
#define H2_WIDTH  400
#define H2_HEIGHT 240

// Starts the game on a task of its own and returns at once. The display, the
// audio codec and the SD card must be up, and the card mounted at
// H2_SD_MOUNT.
// `show_error` shows a text on the panel and waits until the player has
// read it. Sys_Error() calls it when the game has to stop.
void h2_tanmatsu_start(void (*show_error)(const char* message));

// Goes back to the launcher at once. Does not return.
void h2_tanmatsu_quit(void) __attribute__((noreturn));

// The power button. The first call asks the game to stop, so that it writes
// config.cfg. A second call goes back to the launcher at once, and so does
// a game that has not stopped after five seconds. Any task may call this.
void h2_tanmatsu_leave(void);

// The game stops with this message (Sys_Error()): shows it on the panel,
// then goes back to the launcher. Does not return.
void h2_tanmatsu_fatal(const char* message) __attribute__((noreturn));

// The frame rate in a corner of the picture, on or off (Fn+F).
void h2_vid_toggle_fps(void);

// The picture that was shown last, RGB565 (for port/autorun.c).
const uint16_t* h2_vid_picture(void);

// A USB gamepad (h2_pad.c): its buttons as the engine's keys, once a frame.
void h2_pad_frame(void (*key)(int key, bool down));

// Stop taking the badge's input events, so that somebody else can read
// them (the error screen).
void h2_input_stop(void);

// Stop the sound output (h2_snd.c).
void h2_snd_stop(void);

// Add the music to a block of the codec's frames (h2_midi.c). For the audio
// task; `frames` is even.
void h2_midi_mix(int16_t* out, int frames);

#ifdef __cplusplus
}
#endif

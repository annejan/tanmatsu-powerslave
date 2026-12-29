// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// The glue between main/ and the engine, and between the port's own files.

#pragma once

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef PS_SD_MOUNT  // tools/host has another one
#define PS_SD_MOUNT "/sd"
#endif
#define PS_FOLDER   "/powerslave"          // as the user sees it on the card
#define PS_GAME_DIR PS_SD_MOUNT PS_FOLDER  // data, settings, saves and log

/// Shows a message until a key goes down, then goes to the launcher.
typedef void (*ps_fatal_fn)(const char* message);

/// Start the engine on a task of its own. Returns at once.
void ps_tanmatsu_start(ps_fatal_fn fatal);

/// The engine cannot go on: show `message` and go to the launcher.
void ps_tanmatsu_fatal(const char* message) __attribute__((noreturn));

/// Stop the sound, the picture and USB, and go back to the launcher.
void ps_tanmatsu_quit(void) __attribute__((noreturn));

/// True once the power button asked the game to stop.
bool ps_tanmatsu_leaving(void);

/// The power button. The first press asks the game to stop; a second press,
/// or a game that does not stop in time, leaves at once.
void ps_tanmatsu_leave(void);

// ps_layer.cpp: the picture

/// Wait for the last picture, at most half a second.
// Takes the internal RAM for the picture: before anything else can.
void ps_video_reserve(void);
void ps_video_stop(void);
/// Show or hide the frame rate.
void ps_video_toggle_fps(void);

// ps_input.c: the badge's keys, a USB keyboard, mouse and gamepad

typedef enum {
    PS_BAR_NONE,   // an ordinary key
    PS_BAR_LEFT,   // the space bars: a key of their own in play, a space
    PS_BAR_RIGHT,  // in menus and text (ps_layer.cpp)
} ps_bar_t;

typedef struct {
    uint8_t code;  // the engine's scan code: PC set 1, with 0x80 for the extended keys
    uint8_t bar;   // ps_bar_t
    bool    down;
} ps_event_t;

typedef struct {
    int32_t  axis[6];   // SDL's order: left x, y, right x, y, left and right trigger; -32768 to 32767
    uint32_t buttons;   // SDL's order: A B X Y back guide start L3 R3 L1 R1 up down left right
    uint32_t pressed;   // went down since the last call, also when up again
} ps_pad_t;

void ps_input_start(void);
// After the game has its memory: the USB host takes internal RAM.
void ps_input_start_usb(void);
void ps_input_stop(void);
/// A key event that no key sent, and a gamepad in place of the real one
/// (ps_autorun.cpp).
void ps_input_inject(uint8_t code, bool down);
void ps_input_inject_pad(const ps_pad_t* pad);
/// The mouse moves by dx, dy, turns its wheel and holds `buttons`.
void ps_input_inject_mouse(int dx, int dy, int wheel, uint8_t buttons);
/// The next key event, or false.
bool ps_input_poll(ps_event_t* event);
/// True once after events were lost: a key may miss its release.
bool ps_input_overflowed(void);
/// What the mouse moved since the last call.
bool ps_mouse_move(int* dx, int* dy);
/// Bits 0 left, 1 right, 2 middle, 3 and 4 the side buttons. `clicked`: went
/// down since the last call. `wheel`: steps, up is positive.
bool ps_mouse_buttons(uint8_t* buttons, uint8_t* clicked, int* wheel);
/// False without a gamepad. One that was unplugged reads as let go.
bool ps_pad_poll(ps_pad_t* pad);

// ps_game.cpp: what the layer asks the game

/// True while keys play the game: no menu, no text.
bool ps_game_in_play(void);
/// End the game: does not come back.
void ps_game_quit(void);

// ps_audio.cpp

void ps_audio_stop(void);
/// Microseconds in the mixer, music included, since the last call.
uint32_t ps_audio_take_us(void);

// ps_music.c: the CD tracks, streamed from the card

void ps_music_init(void);
/// Play an Ogg Vorbis file from the game's folder or from music/ in it, in
/// place of the one that plays. False, and no change, when it cannot.
bool ps_music_play(const char* name, bool loop);
void ps_music_stop(void);
/// Until the last sound of a track that does not repeat.
bool ps_music_playing(void);
/// 0 to 255.
void ps_music_volume(int volume);
/// Add the track to 16-bit stereo frames at the codec's rate: the audio task.
void ps_music_mix(int16_t* out, int frames);
/// Microseconds in the decoder and the card since the last call, what the
/// ring holds, and how often it ran empty since the start.
uint32_t ps_music_take_us(uint32_t* ready_ms, uint32_t* empty);

// ps_autorun.cpp: a test run with nobody at the badge, not in releases

/// Reads the script and starts its clock. False: there is none.
bool ps_autorun_read(void);
bool ps_autorun_active(void);
/// Options for the engine, up to a null pointer.
const char* const* ps_autorun_arguments(void);
/// The engine's picture: 8 bits a pixel, with an RGB565 palette.
void ps_autorun_picture(const uint8_t* pixels, int width, int height, const uint16_t* palette);

// ps_files.c

/// Before the engine opens its first file.
void ps_files_start(void);

/// Read statistics for the heartbeat: calls, bytes and microseconds since
/// the last call.
void ps_files_take_stats(uint32_t* reads, uint32_t* bytes, uint32_t* us);

#ifdef __cplusplus
}
#endif

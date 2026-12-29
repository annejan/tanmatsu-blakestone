// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// What the files of port/ share. The first part is made twice: for the badge
// in port/badge/, for a PC in tools/host/.
#pragma once

#include <cstddef>
#include <cstdint>

#include "bstone_sys_keyboard_key.h"

using BsKey = bstone::sys::KeyboardKey;

enum : int { BS_WIDTH = 400, BS_HEIGHT = 200 };  // the picture; its pixels are 1.2 times as tall as wide

// ---- The machine -------------------------------------------------------------

struct BsEvent {
    enum Type : std::uint8_t { key, mouse_move, mouse_button, mouse_wheel } type;
    bool  down;
    BsKey code;
    int   x, y;  // movement; x: the mouse button, 1 left, 2 middle, 3 right; y: the wheel, 1 is up
};

struct BsPad {
    enum Button : std::uint8_t {
        a, b, x, y, l1, r1, l3, r3, select, start, up, down, left, right, l2, r2, count
    };
    bool  there;
    float lx, ly, rx, ry;  // -1 to 1; up is above 0
    bool  buttons[count];
};

std::int64_t   bs_now_us();
void           bs_sleep_us(std::int64_t us);
bool           bs_machine_event(BsEvent& event);  // the next one of the keys and the mouse
void           bs_machine_pad(BsPad& pad);
std::uint16_t* bs_picture();                      // a free one of BS_WIDTH x BS_HEIGHT, RGB565
void           bs_picture_show(std::uint16_t* picture);
bool           bs_leaving();                      // the player wants the launcher back
void           bs_log(const char* format, ...) __attribute__((format(printf, 1, 2)));
void           bs_message(const char* title, const char* text);  // on the screen, until a key
bool           bs_dump(const char* path);         // the last picture as a file
void           bs_memory(unsigned& internal_free, unsigned& psram_free);
const char*    bs_folder();                       // of the app on the card, without a slash at the end

// ---- The port ----------------------------------------------------------------

// bs_sys.cpp
void bs_in_play(bool is);   // around the game's own look at the keys: not in a menu
bool bs_is_in_play();
void bs_say(const char* text);  // for a line that bstone logs
void bs_run(const char* data_dir, const char* saves_dir, bool planet_strike);  // the whole game

// bs_pad.cpp
struct BsKeyChange {
    BsKey code;
    bool  down;
};
bool bs_pad_change(const BsPad& pad, bool in_play, BsKeyChange& change);  // call until it is false
void bs_pad_sticks(int tics, bool run, int& turn, int& forward, int& aside);  // adds to them, for one frame

// bs_mixer.cpp, on the audio task
constexpr int BS_RATE = 44100;
void bs_sound_fill(std::int16_t* stereo, int frames);

// bs_script.cpp; nothing in a release
bool bs_script_open(const char* path);
void bs_script_step(bool in_play);
bool bs_script_event(BsEvent& event);
void bs_script_pad(BsPad& pad);
int  bs_script_close();  // the game has ended; the number of failed checks
void bs_frame_shown(std::int64_t draw_us);
void bs_part(int part, std::int64_t us);  // a measured part of the frame

// bs_video.cpp
extern bool bs_show_speed;

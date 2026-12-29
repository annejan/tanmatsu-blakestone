// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// A gamepad as keys. In play the buttons are the game's default keys, in a
// menu they are the arrows, Enter and Escape. A button keeps the key that it
// had when it went down, so that no key stays down when a menu opens.

#include "bs_port.h"

namespace {

struct Map {
    BsPad::Button button;
    BsKey         play, menu;
};

constexpr Map maps[] = {
    {BsPad::a, BsKey::space, BsKey::enter},
    {BsPad::b, BsKey::left_shift, BsKey::esc},
    {BsPad::x, BsKey::left_ctrl, BsKey::none},
    {BsPad::y, BsKey::tab, BsKey::none},
    {BsPad::l1, BsKey::q, BsKey::page_up},
    {BsPad::r1, BsKey::e, BsKey::page_down},
    {BsPad::l3, BsKey::minus, BsKey::none},
    {BsPad::r3, BsKey::equals, BsKey::none},
    {BsPad::select, BsKey::tab, BsKey::esc},
    {BsPad::start, BsKey::esc, BsKey::enter},
    {BsPad::up, BsKey::w, BsKey::up},
    {BsPad::down, BsKey::s, BsKey::down},
    {BsPad::left, BsKey::left, BsKey::left},
    {BsPad::right, BsKey::right, BsKey::right},
    {BsPad::l2, BsKey::left_shift, BsKey::none},
    {BsPad::r2, BsKey::left_ctrl, BsKey::none},
};

// The left stick is also the arrows in a menu.
constexpr BsKey stick_keys[4] = {BsKey::up, BsKey::down, BsKey::left, BsKey::right};

constexpr int map_count = sizeof(maps) / sizeof(maps[0]);
BsKey         held[map_count + 4];  // none: up
BsPad         last;

bool change_one(BsKey& slot, bool down, BsKey code, BsKeyChange& change) {
    if (down == (slot != BsKey::none) || (down && code == BsKey::none)) {
        return false;
    }
    change = {down ? code : slot, down};
    slot   = down ? code : BsKey::none;
    if (!down) {
        // Two buttons can stand for one key.
        for (BsKey other : held) {
            if (other == change.code) {
                return false;
            }
        }
    }
    return true;
}

}  // namespace

bool bs_pad_change(const BsPad& pad, bool in_play, BsKeyChange& change) {
    last = pad;
    for (int i = 0; i < map_count; i++) {
        if (change_one(held[i], pad.there && pad.buttons[maps[i].button], in_play ? maps[i].play : maps[i].menu, change)) {
            return true;
        }
    }
    const bool stick[4] = {pad.ly > 0.6f, pad.ly < -0.6f, pad.lx < -0.6f, pad.lx > 0.6f};
    for (int i = 0; i < 4; i++) {
        if (change_one(held[map_count + i], pad.there && !in_play && stick[i], stick_keys[i], change)) {
            return true;
        }
    }
    return false;
}

// The game's own numbers for a key: 35 a tick, 70 when running.
void bs_pad_sticks(int tics, bool run, int& turn, int& forward, int& aside) {
    if (!last.there) {
        return;
    }
    const float walk = static_cast<float>(tics * (run ? 70 : 35));
    // Softer near the middle: a target is smaller than what a key turns.
    const float rx = last.rx * (last.rx < 0 ? -last.rx : last.rx);
    turn += static_cast<int>(rx * static_cast<float>(tics * 60));
    forward -= static_cast<int>(last.ly * walk);
    aside += static_cast<int>(last.lx * walk);
}

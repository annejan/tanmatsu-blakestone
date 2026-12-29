// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Read after bs_prefix.h before each of bstone's files: the port's functions
// that patches.cmake calls there.
#pragma once

#include <cstdint>
#include <memory>

std::int64_t bs_now_us();
void         bs_sleep_us(std::int64_t us);
void         bs_in_play(bool is);
void         bs_pad_sticks(int tics, bool run, int& turn, int& forward, int& aside);
const std::uint8_t* bs_fast_shades(const std::uint8_t* shades, std::size_t size);
std::intptr_t bs_read(int file, void* to, std::intptr_t size);
void         bs_wait_retrace(unsigned count);
void         bs_part(int part, std::int64_t us);

// The number of entries of the menu on the screen, for the script. The main
// menu has 12. 0: no menu.
#ifndef BS_RELEASE
extern int bs_menu_entries;
struct BsMenuShown {
    explicit BsMenuShown(int entries) { bs_menu_entries = entries; }
    ~BsMenuShown() { bs_menu_entries = 0; }
};
// The floor that the elevator or the teleporter has under its frame. -1: that
// screen is not there, or still counts its statistics and takes no choice.
extern int  bs_elevator;
inline void bs_elevator_shows(int floor) { bs_elevator = floor; }
#else
inline void bs_elevator_shows(int) {}
struct BsMenuShown {
    explicit BsMenuShown(int) {}
};
#endif

namespace bstone {
class Video;
class AudioMixer;
struct AudioMixerInitParam;
std::unique_ptr<Video>      make_port_video();
std::unique_ptr<AudioMixer> make_port_mixer(const AudioMixerInitParam& param);
}  // namespace bstone

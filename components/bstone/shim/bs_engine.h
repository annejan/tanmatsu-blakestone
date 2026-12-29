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
void         bs_part(int part, std::int64_t us);

namespace bstone {
class Video;
class AudioMixer;
struct AudioMixerInitParam;
std::unique_ptr<Video>      make_port_video();
std::unique_ptr<AudioMixer> make_port_mixer(const AudioMixerInitParam& param);
}  // namespace bstone

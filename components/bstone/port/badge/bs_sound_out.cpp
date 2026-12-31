// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The audio task (tpk_audio, second core) calls the game's mixer.

#include <algorithm>
#include <cstdio>

#include "bs_badge.h"
#include "bs_port.h"
#include "esp_timer.h"
#include "tpk_audio.h"

static_assert(TPK_AUDIO_SAMPLE_RATE == BS_RATE, "the mixer has one rate");

namespace {

volatile bool          running;
int                    volume = TPK_AUDIO_LAUNCHER_DEFAULT;
bool                   chosen;  // the player set the volume in this app
char                   volume_text[8] = "100";
volatile std::uint32_t total, longest;

void fill(std::int16_t* samples, int frames) {
    const std::int64_t start = esp_timer_get_time();
    bs_sound_fill(samples, frames);
    const auto spent = static_cast<std::uint32_t>(esp_timer_get_time() - start);
    total            = total + spent;
    if (spent > longest) {
        longest = spent;
    }
}

}  // namespace

bool bs_sound_out_start(void) {
    if (!running) {
        // Before the start: at 0 the amplifier then stays off.
        tpk_audio_set_volume(volume);
        running = tpk_audio_start(fill) == ESP_OK;
    }
    return running;
}

void bs_sound_out_stop(void) {
    if (running) {
        running = false;
        tpk_audio_stop();
    }
}

void bs_volume_set(int percent) {
    volume = std::clamp(percent, 0, 100);
    snprintf(volume_text, sizeof(volume_text), "%d", volume);
    if (running) {
        tpk_audio_set_volume(volume);
    }
}

void bs_volume_own(int percent) {
    chosen = true;
    bs_volume_set(percent);
}

void        bs_volume_step(int step) { bs_volume_own(volume + step * 5); }
bool        bs_volume_is_own(void) { return chosen; }
int         bs_volume(void) { return volume; }
const char* bs_volume_text(void) { return volume_text; }

void bs_sound_out_stats(uint32_t* total_us, uint32_t* longest_us) {
    *total_us   = total;
    *longest_us = longest;
    total       = 0;
    longest     = 0;
}

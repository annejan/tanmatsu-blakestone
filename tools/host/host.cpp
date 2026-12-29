// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The machine for tests on a PC: a clock that only moves when the game waits
// or draws, pictures and sound as files, and a script as the player.
//   blakestone <folder with aog/ and ps/> aog|ps <script> [sound.wav]
// Savegames and pictures go to the working folder.

#include <algorithm>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#include "bs_port.h"

extern bool bs_script_ended;

namespace {

std::int64_t               clock_us, sound_us;
std::vector<std::uint16_t> picture(BS_WIDTH* BS_HEIGHT), shown(BS_WIDTH* BS_HEIGHT);
std::FILE*                 wav;
std::uint32_t              wav_bytes;
int                        pictures;

// BS_SLOW=1: time as the first run on the badge measured it. A sleep ends with a
// tick of a millisecond, one late, and a picture outside of the 3D view takes 5.3 ms.
const bool slow = std::getenv("BS_SLOW") != nullptr;

void run_sound() {
    std::int16_t samples[2 * 441];
    while (sound_us + 10000 <= clock_us) {
        sound_us += 10000;
        bs_sound_fill(samples, 441);
        if (wav != nullptr) {
            wav_bytes += static_cast<std::uint32_t>(std::fwrite(samples, 1, sizeof(samples), wav));
        }
    }
}

void wav_header() {
    const std::uint32_t rate = BS_RATE, size = wav_bytes + 36, step = rate * 4, sixteen = 16;
    const std::uint16_t words[] = {1, 2, static_cast<std::uint16_t>(rate), 0, static_cast<std::uint16_t>(step & 0xffff),
                                   static_cast<std::uint16_t>(step >> 16), 4, 16};
    std::rewind(wav);
    std::fwrite("RIFF", 1, 4, wav);
    std::fwrite(&size, 4, 1, wav);
    std::fwrite("WAVEfmt ", 1, 8, wav);
    std::fwrite(&sixteen, 4, 1, wav);
    std::fwrite(words, 2, 8, wav);
    std::fwrite("data", 1, 4, wav);
    std::fwrite(&wav_bytes, 4, 1, wav);
}

}  // namespace

// Each look at the clock costs a microsecond: a loop that waits for a time
// without a pause still comes to its end.
std::int64_t bs_now_us() { return ++clock_us; }
void         bs_sleep_us(std::int64_t us) {
    if (slow) {
        us = (std::max<std::int64_t>(us / 1000, 1) + 1) * 1000;
    }
    clock_us += us > 0 ? us : 1;
    run_sound();
}
bool           bs_machine_event(BsEvent&) { return false; }
void           bs_machine_pad(BsPad& pad) { pad = {}; }
std::uint16_t* bs_picture() { return picture.data(); }
void           bs_picture_show(std::uint16_t*) {
    pictures++;
    shown = picture;
    clock_us += slow ? 5300 : 2000;
    run_sound();
}
bool bs_leaving() { return bs_script_ended; }
void bs_log(const char* format, ...) {
    va_list args;
    va_start(args, format);
    std::printf("%8.2f  ", static_cast<double>(clock_us) / 1e6);
    std::vprintf(format, args);
    std::printf("\n");
    std::fflush(stdout);
    va_end(args);
}
void bs_message(const char* title, const char* text) { bs_log("MESSAGE %s: %s", title, text); }
bool bs_dump(const char* path) {
    std::FILE* file = std::fopen(path, "wb");
    if (file == nullptr) {
        return false;
    }
    std::fprintf(file, "P6 %d %d 255\n", BS_WIDTH, BS_HEIGHT);
    for (const std::uint16_t p : shown) {
        const unsigned char rgb[3] = {static_cast<unsigned char>((p >> 11) * 255 / 31),
                                      static_cast<unsigned char>((p >> 5 & 63) * 255 / 63),
                                      static_cast<unsigned char>((p & 31) * 255 / 31)};
        std::fwrite(rgb, 1, 3, file);
    }
    return std::fclose(file) == 0;
}
void        bs_memory(unsigned& internal_free, unsigned& psram_free) { internal_free = psram_free = 0; }
const char* bs_folder() { return "."; }

int main(int argc, char* argv[]) {
    if (argc < 4) {
        std::fprintf(stderr, "blakestone <folder> aog|ps <script> [sound.wav]\n");
        return 2;
    }
    if (argc > 4) {
        wav = std::fopen(argv[4], "wb");
        if (wav != nullptr) {
            wav_header();
        }
    }
    if (!bs_script_open(argv[3])) {
        std::fprintf(stderr, "No script %s\n", argv[3]);
        return 2;
    }
    const std::string data = std::string(argv[1]) + "/" + argv[2];
    bs_run(data.c_str(), ".", std::strcmp(argv[2], "ps") == 0);
    const int failed = bs_script_close();
    bs_log("%d pictures", pictures);
    if (wav != nullptr) {
        wav_header();
        std::fclose(wav);
    }
    return failed != 0;
}

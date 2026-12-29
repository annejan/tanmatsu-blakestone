// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Runs the game on a task of its own and gives it a way out. The clock, the
// log and the memory for port/. After ol_tanmatsu.c of tanmatsu-outlaws.

#include <atomic>
#include <cstdarg>
#include <cstdio>

#include "bs_badge.h"
#include "bs_port.h"
#include "bsp/device.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"
#include "tpk_crashlog.h"
#include "tpk_heartbeat.h"
#include "tpk_profiler.h"
#include "tpk_sdlog.h"

extern bool bs_script_ended;

namespace {

constexpr char         tag[]          = "blakestone";
constexpr int          game_stack     = 256 * 1024;  // in PSRAM
constexpr int          leave_timeout  = 4000;        // ms for the game to stop
constexpr std::int64_t no_answer_us   = 5000000;     // without a look at the keys

std::atomic<bool> leaving;
std::atomic<int>  looked_ms;  // when the game asked for keys the last time

int now_ms() { return static_cast<int>(esp_timer_get_time() / 1000); }

[[noreturn]] void quit_to_launcher() {
    static std::atomic_flag quitting = ATOMIC_FLAG_INIT;
    if (quitting.test_and_set()) {
        for (;;) {
            vTaskDelay(portMAX_DELAY);
        }
    }
    tpk_crashlog_pause(true);
    ESP_LOGI(tag, "Quitting to the launcher");
#ifndef BS_RELEASE
    tpk_profiler_stop(BS_GAME_DIR "/blakestone-profile.bin");
#endif
    // Nothing may run on that could hold the badge on a blank screen.
    bs_sound_out_stop();
    bs_screen_stop();
    bs_input_stop();
    tpk_sdlog_flush();
    tpk_sdlog_stop();
    bsp_device_restart_to_launcher();
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}

void leave_task(void*) {
    vTaskDelay(pdMS_TO_TICKS(leave_timeout));
    ESP_LOGW(tag, "Leaving without waiting for the game");
    quit_to_launcher();
}

void game_task(void* card) {
    bs_app_run(card != nullptr);
    quit_to_launcher();
}

// A failed allocation is logged at once, at most 5 lines a second.
void alloc_failed(size_t size, uint32_t caps, const char* function) {
    static int64_t window;
    static int     lines;
    const int64_t  now = esp_timer_get_time();
    if (now - window > 1000000) {
        window = now;
        lines  = 0;
    }
    if (++lines <= 5) {
        ESP_LOGW(tag, "Allocation of %u bytes (caps 0x%x) failed in %s; internal %u free, PSRAM %u free", (unsigned)size,
                 (unsigned)caps, function ? function : "?", (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
    }
}

#ifndef BS_RELEASE
void sound_line(char* text, size_t size) {
    static std::int64_t  before;
    const std::int64_t   now = esp_timer_get_time();
    std::uint32_t        total, longest;
    bs_sound_out_stats(&total, &longest);
    snprintf(text, size, "sound %.1f%% of its core, longest fill %u us",
             static_cast<double>(total) * 100.0 / static_cast<double>(now - before), static_cast<unsigned>(longest));
    before = now;
}
#endif

}  // namespace

void bs_leave(void) {
    if (!leaving.exchange(true)) {
        // 8 KB: the quit flushes files and stops USB on this stack.
        xTaskCreatePinnedToCore(leave_task, "bs-leave", 8192, nullptr, 7, nullptr, 1);
    }
}

void bs_game_looks(void) {
    looked_ms = now_ms();
    // Not only with each picture: a message or a pause shows no new ones.
    tpk_crashlog_progress();
}

void bs_power_button(void) {
    if (now_ms() - looked_ms > no_answer_us / 1000) {
        ESP_LOGW(tag, "Power button: the game does not answer");
        bs_leave();
    } else {
        bs_input_escape();
    }
}

void bs_tanmatsu_start(bool card) {
    static TaskHandle_t task;
    heap_caps_register_failed_alloc_callback(alloc_failed);
    bs_game_looks();
    bs_input_start();
    if (xTaskCreatePinnedToCoreWithCaps(game_task, "bs-game", game_stack, card ? &task : nullptr, 5, &task, 0,
                                        MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT) != pdPASS) {
        ESP_LOGE(tag, "Not enough memory to start the game");
        quit_to_launcher();
    }
#ifndef BS_RELEASE
    tpk_profiler_start(task, 0);
    tpk_heartbeat_watch_stack(task);
    tpk_heartbeat_set_extra(sound_line);
    tpk_heartbeat_start(5);
#endif
    tpk_crashlog_watch();
}

// ---- bs_port.h ---------------------------------------------------------------

std::int64_t bs_now_us() { return esp_timer_get_time(); }

void bs_sleep_us(std::int64_t us) {
    const TickType_t ticks = pdMS_TO_TICKS(us / 1000);
    vTaskDelay(ticks > 0 ? ticks : 1);
}

bool bs_leaving() {
#ifndef BS_RELEASE
    if (bs_script_ended) {
        return true;
    }
#endif
    return leaving;
}

void bs_log(const char* format, ...) {
    char    line[320];
    va_list args;
    va_start(args, format);
    vsnprintf(line, sizeof(line), format, args);
    va_end(args);
    ESP_LOGI("game", "%s", line);
}

void bs_memory(unsigned& internal_free, unsigned& psram_free) {
    internal_free = heap_caps_get_free_size(MALLOC_CAP_INTERNAL);
    psram_free    = heap_caps_get_free_size(MALLOC_CAP_SPIRAM);
}

const char* bs_folder() { return BS_GAME_DIR; }

// bstone locks the files that it writes. Nothing else runs here.
extern "C" int flock(int, int) { return 0; }

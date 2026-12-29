// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The game's picture on the panel: tpk_display scales and turns it on the
// second core while the game goes on. Three pictures: one is read by the
// scaler, one may wait, one is drawn. The port kit's menu has two pictures of
// the panel's size while it is open. After ol_video.c of tanmatsu-outlaws.

#include <cstring>

#include "bs_badge.h"
#include "bs_port.h"
#include "esp_heap_caps.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tpk_crashlog.h"
#include "tpk_display.h"
#include "tpk_heartbeat.h"

namespace {

std::uint16_t* pictures[3];
std::uint16_t* pages[2];
unsigned       next_picture;

std::uint16_t* free_picture(std::uint16_t** list, unsigned count) {
    for (;;) {
        for (unsigned i = 0; i < count; i++) {
            const unsigned k = (next_picture + i) % count;
            if (!tpk_display_picture_busy(list[k])) {
                next_picture = (k + 1) % count;
                return list[k];
            }
        }
        vTaskDelay(1);
    }
}

std::uint16_t* page() { return free_picture(pages, 2); }
void           show_page(const std::uint16_t* picture) { tpk_display_present_async(picture); }

void idle() {
    tpk_crashlog_progress();
    bs_game_looks();
}

constexpr tpk_key_row_t key_rows[] = {
    {"Walk", "Arrows, W and S", "Left stick, d-pad"},
    {"Turn", "Arrows, mouse", "Right stick, d-pad"},
    {"Step aside", "A and D", "Left stick"},
    {"Slower, or run", "Shift", "B, left trigger"},
    {"Fire", "Left space bar, Ctrl", "X, right trigger"},
    {"Open, talk, use", "Middle or right space bar", "A"},
    {"Weapon", "1 to 6, Q and E", "L1 and R1"},
    {"Map and results", "Tab", "Y, Select"},
    {"Zoom of the radar", "- and =", "L3 and R3"},
    {"Save, load", "F2 and F3", "In the menu"},
    {"Quick save, quick load", "F5 and F6", "In the menu"},
    {"Menu", "Esc, power button", "Start"},
    {"Leave the game", "Menu, LOGOFF", "Menu, LOGOFF"},
};

tpk_menu_config_t make_config() {
    tpk_menu_config_t c{};
    c.machine   = BS_TITLE;
    c.picture   = page;
    c.show      = show_page;
    c.volume    = bs_volume_step;
    c.idle      = idle;
    c.keys      = key_rows;
    c.key_count = sizeof(key_rows) / sizeof(key_rows[0]);
    c.accent    = 0x4E8FD0;
    return c;
}
tpk_menu_config_t config = make_config();

bool set_size(int width, int height, float aspect) {
    tpk_display_present_wait_ms(500);
    tpk_display_set_pixel_aspect(aspect);
    return tpk_display_set_picture_size(static_cast<size_t>(width), static_cast<size_t>(height)) == ESP_OK;
}

}  // namespace

bool bs_screen_start(void) {
    for (auto& picture : pictures) {
        picture = tpk_display_alloc_buffer(BS_WIDTH, BS_HEIGHT);
        if (picture == nullptr) {
            return false;
        }
    }
    // 200 lines were made for pixels that are 1.2 times as tall as wide.
    tpk_display_set_pixel_aspect(1.2F);
    if (tpk_display_init(BS_WIDTH, BS_HEIGHT) != ESP_OK) {
        return false;
    }
    // One picture now: the task that shows them is made with the first, while
    // internal memory is free.
    std::memset(pictures[0], 0, BS_WIDTH * BS_HEIGHT * 2);
    tpk_display_present_async(pictures[0]);
    return true;
}

void bs_screen_stop(void) { tpk_display_present_wait_ms(500); }

bool bs_pages_open(void) {
    if (pages[0] != nullptr) {
        return true;
    }
    // The menu takes a break of 250 ms for a new menu. Before that it believes
    // that its pictures still hold the last page.
    static std::int64_t opened_at = -1000000;
    if (esp_timer_get_time() - opened_at < 260000) {
        vTaskDelay(pdMS_TO_TICKS(260));
    }
    for (auto& p : pages) {
        p = tpk_display_alloc_buffer(TPK_MENU_W, TPK_MENU_H);
    }
    if (pages[0] == nullptr || pages[1] == nullptr) {
        heap_caps_free(pages[0]);
        heap_caps_free(pages[1]);
        pages[0] = pages[1] = nullptr;
        return false;
    }
    opened_at = esp_timer_get_time();
    set_size(TPK_MENU_W, TPK_MENU_H, 1.0F);
    tpk_menu_init(&config);
    bs_input_menu(true);
    return true;
}

void bs_pages_close(void) {
    if (pages[0] == nullptr) {
        return;
    }
    bs_input_menu(false);
    set_size(BS_WIDTH, BS_HEIGHT, 1.2F);  // waits until the panel has the last page
    for (auto& p : pages) {
        while (tpk_display_picture_busy(p)) {
            vTaskDelay(1);
        }
        heap_caps_free(p);
        p = nullptr;
    }
}

// ---- bs_port.h ---------------------------------------------------------------

std::uint16_t* bs_picture() { return free_picture(pictures, 3); }

void bs_picture_show(std::uint16_t* picture) {
    tpk_display_present_async(picture);
    tpk_crashlog_progress();
    tpk_heartbeat_frame();
}

bool bs_dump(const char* path) { return tpk_display_dump(path, false) == ESP_OK; }

void bs_message(const char* title, const char* text) {
    bs_log("MESSAGE %s: %s", title, text);
    if (bs_pages_open()) {
        tpk_menu_ask(BS_TITLE, title, text, nullptr);
        bs_pages_close();
    }
}

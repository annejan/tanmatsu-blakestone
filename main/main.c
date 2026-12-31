// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Blake Stone for the Tanmatsu: brings up the badge, reports a crash of the
// previous run, mounts the SD card and hands over to the game
// (components/bstone), which checks its files itself. After main.c of
// tanmatsu-outlaws.
//
// The order is the port kit's (examples/minimal/main/main.c): the crash
// record first, then the SD log, the build stamp and the report. A run after
// a crash only reports it and goes back to the launcher. A release build has
// no log: there only the report goes to the card, to a file of its own.

#include <stdlib.h>
#include <sys/stat.h>
#include <time.h>

#include "bsp/device.h"
#include "bsp/display.h"
#include "bsp/storage.h"
#include "esp_app_desc.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs.h"
#include "nvs_flash.h"
#include "bs_badge.h"
#include "start.h"
#include "tpk_audio.h"
#include "tpk_crashlog.h"
#include "tpk_sdlog.h"

static const char TAG[] = "main";

// A card that was busy in the launcher a moment ago can need a second try.
// The game keeps three files open.
static esp_err_t mount_sd_card(void) {
    esp_err_t err = ESP_FAIL;
    for (int attempt = 0; attempt < 3; attempt++) {
        bs_start_step(BS_STEP_CARD);
        err = bsp_storage_mount_advanced(BSP_STORAGE_TYPE_SDCARD, BS_SD_MOUNT, 20, false);
        if (err == ESP_OK) {
            return ESP_OK;
        }
        ESP_LOGW(TAG, "SD mount attempt %d failed: %s", attempt + 1, esp_err_to_name(err));
        vTaskDelay(pdMS_TO_TICKS(300));
    }
    return err;
}

// The time of a file on the card is that of the launcher's time zone.
static void set_time_zone(void) {
    char         zone[64];
    size_t       size = sizeof(zone);
    nvs_handle_t nvs;
    if (nvs_open("system", NVS_READONLY, &nvs) != ESP_OK) {
        return;
    }
    if (nvs_get_str(nvs, "tz", zone, &size) == ESP_OK && zone[0] != '\0') {
        setenv("TZ", zone, 1);
        tzset();
    }
    nvs_close(nvs);
}

void app_main(void) {
    const bool hung    = bs_start_begin();
    const bool crashed = tpk_crashlog_pending() || hung;
    if (crashed) {
        bs_start_reporting();
    }
    bs_start_step(BS_STEP_SETTINGS);

    // Never erase NVS here: the launcher's settings (WiFi) live in it.
    nvs_flash_init();
    set_time_zone();

    const bsp_configuration_t bsp_configuration = {
        .display =
            {
                .requested_color_format = BSP_DISPLAY_COLOR_FORMAT_16_565RGB,
                .num_fbs                = 2,  // the PPA draws into one while the other is on screen
            },
    };
    const int64_t before_badge = esp_timer_get_time();
    bs_start_step(BS_STEP_BADGE);
#if BS_START_TEST == 1
    if (!crashed) {
        for (;;) {
        }
    }
#endif
    if (bsp_device_initialize(&bsp_configuration) != ESP_OK) {
        bsp_device_restart_to_launcher();
        return;
    }

    // The settings on the card can have one that the player set in this app.
    bs_volume_set(tpk_audio_launcher_volume());

    const int64_t before_card = esp_timer_get_time();
    const bool    card        = mount_sd_card() == ESP_OK;
    const int64_t after_card  = esp_timer_get_time();
    if (card) {
        mkdir(BS_GAME_DIR, 0777);
#ifndef BS_RELEASE
        // No serial console on the Tanmatsu: the log goes to the card.
        tpk_sdlog_start(BS_GAME_DIR "/blakestone-log.txt", BS_GAME_DIR "/blakestone-log.old.txt");
#else
        if (crashed) {
            tpk_sdlog_start(BS_GAME_DIR "/blakestone-crash.txt", BS_GAME_DIR "/blakestone-crash.old.txt");
            esp_log_level_set("*", ESP_LOG_WARN);
        }
#endif
    }
#ifdef BS_TEST
    esp_log_level_set("*", ESP_LOG_INFO);
#endif
    esp_log_level_set("BADGE_HID_HOST", ESP_LOG_WARN);

    bs_start_step(BS_STEP_REPORT);
    // The build stamp changes at every link: it names the build of this log.
    const esp_app_desc_t* app = esp_app_get_description();
    char                  elf[17];
    esp_app_get_elf_sha256(elf, sizeof(elf));
    ESP_LOGI(TAG, "Blake Stone for Tanmatsu %s, ELF %s", app->version, elf);

    ESP_LOGI(TAG, "Start: %d ms before app_main, badge %d ms, card %d ms", (int)(before_badge / 1000),
             (int)((before_card - before_badge) / 1000), (int)((after_card - before_card) / 1000));

    if (crashed) {
        ESP_LOGW(TAG, "Blake Stone for Tanmatsu %s, ELF %s, reports what ended its last start:", app->version, elf);
    }
    // A crash early in start-up must not take its own report with it.
    tpk_crashlog_report();
    tpk_crashlog_report_stall();
    bs_start_report();
    tpk_sdlog_flush();
    if (crashed) {
        // This run only reports the crash of the previous one.
        tpk_sdlog_stop();
        bsp_device_restart_to_launcher();
        return;
    }
#if BS_START_TEST == 2
    *(volatile int*)0 = 0;
#endif
    bs_start_step(BS_STEP_SCREEN);
    if (!bs_screen_start()) {
        ESP_LOGE(TAG, "The display did not start");
        tpk_sdlog_stop();
        bsp_device_restart_to_launcher();
        return;
    }
    bs_start_step(BS_STEP_TASKS);
    bs_tanmatsu_start(card);
    bs_start_step(BS_STEP_RUNNING);
}

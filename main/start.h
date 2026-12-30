// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Marks for each step of the start, in RTC memory, and a limit on how long a
// step may take. The drivers of the panel and of the I2C bus have waits
// without an end, no watchdog looks at them, and until the first picture the
// panel keeps the launcher's blue: a start that hangs there looks like a crash
// and leaves nothing behind.
#pragma once

#include <stdbool.h>
#include <stdint.h>

enum {
    BS_STEP_ENTRY = 1,  // the first instruction of the app, before ESP-IDF's start
    BS_STEP_MAIN,       // app_main() runs
    BS_STEP_SETTINGS,   // the launcher's settings in flash
    BS_STEP_BADGE,      // bsp_device_initialize(): I2C, panel, keys, sound, sensors
    BS_STEP_CARD,       // the SD card
    BS_STEP_REPORT,     // writes what the last run left
    BS_STEP_SCREEN,     // the picture's buffers, the first black picture
    BS_STEP_TASKS,      // the tasks of keys and game
    BS_STEP_RUNNING,    // the start is over
};

// At its address in RTC memory a debugger can read it while the badge hangs.
// Without the magic number no instruction of this app ran since the launcher.
typedef struct {
    uint32_t magic;  // BS_START_MAGIC
    uint32_t step;   // the step that runs, or ran last
    uint32_t hung;   // BS_START_HUNG: the limit ended the last start in `step`
    uint32_t app;    // the first four bytes of the ELF's SHA-256
    uint32_t mepc, ra, state;  // of the main task when the limit came
    uint32_t code[16];         // code addresses on its stack
} bs_start_t;

#define BS_START_MAGIC 0x54535342u  // "BSST"
#define BS_START_HUNG  0x474e5548u  // "HUNG"

extern bs_start_t bs_start;

// First thing in app_main(). True when the last start hung: this one is only
// for the report.
bool bs_start_begin(void);

// The next step begins. The limit counts from here, 20 seconds.
void bs_start_step(uint32_t step);

// This start only reports: if it hangs too the badge goes to the launcher.
void bs_start_reporting(void);

// Logs where the last start hung, if it did.
void bs_start_report(void);

// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Blake Stone on the Tanmatsu: what main/ and the files of port/badge/ share.
#pragma once
#include <stdbool.h>
#include <stdint.h>
#include "tpk_menu.h"
#ifdef __cplusplus
extern "C" {
#endif

#ifndef BS_SD_MOUNT  // tests/menu has a folder on the PC
#define BS_SD_MOUNT "/sd"
#endif
#define BS_FOLDER   "/blakestone"  // as the player sees it on the card
#define BS_GAME_DIR BS_SD_MOUNT BS_FOLDER
#ifdef BS_RELEASE
#define BS_TITLE "Blake Stone"
#else
#define BS_TITLE "Blake Stone TEST"
#endif

// bs_tanmatsu.cpp
void bs_tanmatsu_start(bool card);  // the game on a task of its own; returns at once
void bs_power_button(void);         // the menu, or the launcher when the game does not answer
void bs_leave(void);                // ask the game to stop
void bs_game_looks(void);           // the game's task asked for keys

// bs_app.cpp, on the game's task; returns when the player leaves
void                       bs_app_run(bool card);
extern const tpk_key_row_t bs_key_rows[];  // for the menu's page of keys
extern const int           bs_key_row_count;

// bs_screen.cpp
bool      bs_screen_start(void);
void      bs_screen_stop(void);
bool      bs_pages_open(void);  // the port kit's menu has the panel; false: no memory
void      bs_pages_close(void);

// bs_input.cpp
void bs_input_start(void);
void bs_input_stop(void);
void bs_input_menu(bool open);  // the keys go to the port kit's menu
void bs_input_escape(void);     // as if Esc was pressed

// bs_sound_out.cpp
bool        bs_sound_out_start(void);
void        bs_sound_out_stop(void);
void        bs_sound_out_stats(uint32_t* total_us, uint32_t* longest_us);  // since the last call
void        bs_volume_set(int percent);  // the launcher's, or a test's: not for the settings
void        bs_volume_own(int percent);  // the player's
bool        bs_volume_is_own(void);
void        bs_volume_step(int step);  // a volume key: 1 or -1
int         bs_volume(void);
const char* bs_volume_text(void);

#ifdef __cplusplus
}
#endif

// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// Before the game: which of the two is on the card, the menu that chooses
// one, the settings, and in a test build a script as the player.

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

#include <sys/stat.h>

#include "bs_badge.h"
#include "bs_port.h"

namespace {

constexpr char settings_path[] = BS_GAME_DIR "/settings.txt";
constexpr char saves_folder[]  = BS_GAME_DIR "/saves";

struct Game {
    const char* name;
    const char* folder;  // in BS_GAME_DIR
    const char* ending;
    const char* files;   // without the ending
    const char* help;
    std::string missing;  // the first file that is not there
};

Game games[2] = {
    {"Aliens of Gold", "aog", "BS6",
     "AUDIOHED AUDIOT EANIM GANIM IANIM MAPHEAD MAPTEMP SANIM VGADICT VGAGRAPH VGAHEAD VSWAP",
     "Six missions, 1993", {}},
    {"Planet Strike", "ps", "VSI", "AUDIOHED AUDIOT EANIM IANIM MAPHEAD MAPTEMP VGADICT VGAGRAPH VGAHEAD VSWAP",
     "The second game, 1994", {}},
};

int last_game;

bool is_file(const std::string& path) {
    struct stat info;
    return stat(path.c_str(), &info) == 0 && S_ISREG(info.st_mode) && info.st_size > 0;
}

std::string folder_of(const Game& game) { return std::string(BS_GAME_DIR "/") + game.folder; }

void look_for(Game& game) {
    game.missing.clear();
    const std::string names = game.files;
    for (std::size_t start = 0; start < names.size();) {
        const std::size_t end  = std::min(names.find(' ', start), names.size());
        const std::string file = names.substr(start, end - start) + "." + game.ending;
        if (!is_file(folder_of(game) + "/" + file)) {
            game.missing = file;
            break;
        }
        start = end + 1;
    }
    bs_log("%s: %s%s", game.name, game.missing.empty() ? "all files are there" : "no file ", game.missing.c_str());
}

// ---- Settings ----------------------------------------------------------------

// "format 2" has a volume only when the player set one here. Up to 0.1.1 there
// was always one, 80 when nobody had touched it.
constexpr int old_default_volume = 80;

std::string settings_text() {
    char text[96], volume[16] = "";
    if (bs_volume_is_own()) {
        snprintf(volume, sizeof(volume), "volume %d\n", bs_volume());
    }
    snprintf(text, sizeof(text), "format 2\n%sgame %d\nspeed %d\n", volume, last_game, bs_show_speed ? 1 : 0);
    return text;
}

std::string saved_settings;

void load_settings() {
    if (std::FILE* file = std::fopen(settings_path, "r")) {
        char name[16];
        int  value, format = 1;
        while (std::fscanf(file, "%15s %d", name, &value) == 2) {
            if (std::strcmp(name, "format") == 0) { format = value; }
            if (std::strcmp(name, "volume") == 0 && (format > 1 || value != old_default_volume)) { bs_volume_own(value); }
            if (std::strcmp(name, "game") == 0) { last_game = value == 1; }
            if (std::strcmp(name, "speed") == 0) { bs_show_speed = value != 0; }
        }
        std::fclose(file);
    }
    saved_settings = settings_text();
}

void save_settings() {
    const std::string text = settings_text();
    if (text == saved_settings) {
        return;
    }
    if (std::FILE* file = std::fopen(settings_path, "w")) {
        std::fputs(text.c_str(), file);
        std::fclose(file);
        saved_settings = text;
    }
}

// ---- The menu ----------------------------------------------------------------

// The game that was chosen, or -1: back to the launcher.
int choose() {
    enum { row_volume = 2, row_speed, row_keys, row_leave, row_count };
    int row = !games[last_game].missing.empty() ? 1 - last_game : last_game;
    for (;;) {
        tpk_row_t rows[row_count] = {};
        for (int i = 0; i < 2; i++) {
            const bool there = games[i].missing.empty();
            rows[i]          = {games[i].name, there ? nullptr : "no files", false, !there, games[i].help};
        }
        rows[row_volume] = {"Sound", bs_volume_text(), true, bs_volume() == 0, "The volume keys do the same"};
        rows[row_speed]  = {"Pictures a second", bs_show_speed ? "shown" : "off", true, !bs_show_speed, nullptr};
        rows[row_keys]   = {"Keys", nullptr, false, false, "What the keys and the buttons do"};
        rows[row_leave]  = {"Leave", nullptr, false, false, "Back to the launcher"};
        const tpk_did_t did = tpk_menu_list("Choose a game", rows, row_count, &row);
        if (did == TPK_BACK || did == TPK_CLOSE || bs_leaving() || (did == TPK_CHOOSE && row == row_leave)) {
            return -1;
        }
        if (row == row_volume) {
            bs_volume_step(did == TPK_LEFT ? -1 : 1);
        } else if (row == row_speed) {
            bs_show_speed = !bs_show_speed;
        } else if (did == TPK_CHOOSE && row == row_keys) {
            tpk_menu_keys();
        } else if (did == TPK_CHOOSE && games[row].missing.empty()) {
            return row;
        } else if (did == TPK_CHOOSE) {
            const std::string text = std::string("Copy the *.") + games[row].ending + " files of your own copy of the game\nto the folder " BS_FOLDER "/" +
                                     games[row].folder + " on the SD card.\n \nNot found: " + games[row].missing;
            tpk_menu_ask(games[row].name, "The files of this game are not on the card", text.c_str(), nullptr);
        }
    }
}

void no_games(bool card) {
    tpk_menu_ask("No game", card ? "No game files on the SD card" : "No SD card",
                 "This app plays Blake Stone: Aliens of Gold and Blake Stone: Planet\n"
                 "Strike. It needs the files of your own copy. One game is enough.\n"
                 " \n"
                 "Aliens of Gold: copy its *.BS6 files to " BS_FOLDER "/aog\n"
                 "Planet Strike: copy its *.VSI files to " BS_FOLDER "/ps",
                 nullptr);
}

#ifndef BS_RELEASE
// A script on the card plays the game with nobody there. It gets another name
// first: the start after it is a normal one.
int open_script() {
    for (int i = 0; i < 2; i++) {
        const std::string path = std::string(BS_GAME_DIR "/run-") + games[i].folder + ".txt";
        const std::string done = std::string(BS_GAME_DIR "/ran-") + games[i].folder + ".txt";
        if (games[i].missing.empty() && is_file(path)) {
            std::remove(done.c_str());
            if (std::rename(path.c_str(), done.c_str()) == 0 && bs_script_open(done.c_str())) {
                return i;
            }
        }
    }
    return -1;
}
#endif

}  // namespace

const tpk_key_row_t bs_key_rows[] = {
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
const int bs_key_row_count = sizeof(bs_key_rows) / sizeof(bs_key_rows[0]);

void bs_app_run(bool card) {
    if (card) {
        load_settings();
    }
    bs_log("Volume %d, %s", bs_volume(), bs_volume_is_own() ? "set in this app" : "the launcher's");
    for (Game& game : games) {
        look_for(game);
    }
    const bool any  = games[0].missing.empty() || games[1].missing.empty();
    int        game = -1;
#ifndef BS_RELEASE
    game = open_script();
#endif
    const bool by_script = game >= 0;
    if (by_script) {
        bs_volume_set(30);  // nobody is there
    } else {
        if (!bs_pages_open()) {
            return;
        }
        if (any) {
            bs_sound_out_start();
            game = choose();
        } else {
            no_games(card);
        }
        bs_pages_close();
        if (game >= 0) {
            last_game = game;
        }
        if (card) {
            save_settings();
        }
    }
    if (game < 0) {
        return;
    }
    bs_sound_out_start();
    mkdir(saves_folder, 0777);
    bs_log("Starting %s", games[game].name);
    bs_run(folder_of(games[game]).c_str(), saves_folder, game == 1);
    bs_script_close();
    if (!by_script) {
        save_settings();
    }
}

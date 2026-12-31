// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The app's own menu (port/badge/bs_app.cpp) on a PC, through the badge's
// input structures: test/script.h of the port kit's tpk_menu.
//   test_menu <folder for pictures>      (run.sh makes the card's folder)

#include <cstdint>
#include <string>
#include <sys/stat.h>
extern "C" {
#include "script.h"
}
#include "bs_badge.h"
#include "bs_port.h"

static int  failed;
static int  runs, ran_ps, volume = 70;  // the launcher's
static bool own_volume;
static char volume_text[8] = "70";
bool        bs_show_speed;

#define CHECK(what)                                                               \
    do {                                                                          \
        if (!(what)) {                                                            \
            printf("FAILED %s, line %d: %s\n", script_test, __LINE__, #what);     \
            failed++;                                                             \
        }                                                                         \
    } while (0)

// ---- The rest of the app -------------------------------------------------------

bool bs_pages_open(void) {
    static tpk_menu_config_t c;
    c           = {};
    c.machine   = BS_TITLE;
    c.picture   = script_picture;
    c.show      = script_show;
    c.volume    = bs_volume_step;
    c.keys      = bs_key_rows;
    c.key_count = bs_key_row_count;
    c.accent    = 0x4E8FD0;
    tpk_menu_init(&c);
    return true;
}
void        bs_pages_close(void) {}
bool        bs_sound_out_start(void) { return true; }
void        bs_volume_set(int percent) { volume = percent; snprintf(volume_text, sizeof(volume_text), "%d", volume); }
void        bs_volume_own(int percent) { own_volume = true; bs_volume_set(percent); }
bool        bs_volume_is_own(void) { return own_volume; }
void        bs_volume_step(int step) { bs_volume_own(volume + 5 * step); }
int         bs_volume(void) { return volume; }
const char* bs_volume_text(void) { return volume_text; }
bool        bs_leaving() { return false; }
void        bs_log(const char*, ...) {}
bool        bs_script_open(const char*) { return false; }
int         bs_script_close() { return 0; }
void        bs_run(const char*, const char*, bool ps) { runs++; ran_ps = ps; }

// ---- A card --------------------------------------------------------------------

static void file(const std::string& name) {
    std::FILE* f = std::fopen((BS_GAME_DIR "/" + name).c_str(), "w");
    std::fputs("x", f);
    std::fclose(f);
}

static void files(const char* folder, const char* ending, const std::string& names) {
    mkdir((std::string(BS_GAME_DIR "/") + folder).c_str(), 0777);
    for (size_t i = 0; i < names.size();) {
        const size_t end = std::min(names.find(' ', i), names.size());
        file(std::string(folder) + "/" + names.substr(i, end - i) + "." + ending);
        i = end + 1;
    }
}

static std::string settings(const char* text = nullptr) {
    const char* path = BS_GAME_DIR "/settings.txt";
    if (text != nullptr) {
        std::FILE* f = std::fopen(path, "w");
        std::fputs(text, f);
        std::fclose(f);
    }
    char       now[200] = "";
    std::FILE* f        = std::fopen(path, "r");
    if (f != nullptr) {
        now[std::fread(now, 1, sizeof(now) - 1, f)] = 0;
        std::fclose(f);
    }
    return now;
}

// A start of the app at the launcher's volume, with these settings on the card.
static void start_at(int launcher, const char* text) {
    own_volume = false;
    bs_volume_set(launcher);
    settings(text);
}

static void nav(bsp_input_navigation_key_t k) { wait_ms(60); key(k); }

static void press(const char* buttons) { wait_ms(60); pad(buttons); }

int main(int, char** arguments) {
    script_shots = arguments[1];
    script_begin("no card");
    wait_ms(600);  // a question takes no key at once
    shot("1-no-card");
    nav(BSP_INPUT_NAVIGATION_KEY_RETURN);
    bs_app_run(false);
    CHECK(runs == 0);

    mkdir(BS_GAME_DIR, 0777);
    script_begin("no files");
    wait_ms(600);
    shot("2-no-files");
    nav(BSP_INPUT_NAVIGATION_KEY_RETURN);
    bs_app_run(true);
    CHECK(runs == 0);

    files("ps", "VSI", "AUDIOHED AUDIOT EANIM IANIM MAPHEAD MAPTEMP VGADICT VGAGRAPH VGAHEAD VSWAP");
    script_begin("only Planet Strike");
    wait_ms(100);
    shot("3-one-game");
    nav(BSP_INPUT_NAVIGATION_KEY_UP);
    nav(BSP_INPUT_NAVIGATION_KEY_RETURN);
    wait_ms(600);
    shot("4-files-missing");
    nav(BSP_INPUT_NAVIGATION_KEY_RETURN);
    nav(BSP_INPUT_NAVIGATION_KEY_DOWN);
    nav(BSP_INPUT_NAVIGATION_KEY_RETURN);
    bs_app_run(true);
    CHECK(runs == 1 && ran_ps == 1);
    CHECK(volume == 70 && settings() == "format 2\ngame 1\nspeed 0\n");

    files("aog", "BS6", "AUDIOHED AUDIOT EANIM GANIM IANIM MAPHEAD MAPTEMP SANIM VGADICT VGAGRAPH VGAHEAD VSWAP");
    script_begin("the menu goes back to the last game; settings");
    nav(BSP_INPUT_NAVIGATION_KEY_DOWN);
    nav(BSP_INPUT_NAVIGATION_KEY_LEFT);
    nav(BSP_INPUT_NAVIGATION_KEY_DOWN);
    nav(BSP_INPUT_NAVIGATION_KEY_RETURN);
    wait_ms(100);
    shot("5-both");
    nav(BSP_INPUT_NAVIGATION_KEY_DOWN);
    nav(BSP_INPUT_NAVIGATION_KEY_RETURN);
    wait_ms(100);
    shot("6-keys");
    nav(BSP_INPUT_NAVIGATION_KEY_ESC);
    nav(BSP_INPUT_NAVIGATION_KEY_ESC);
    bs_app_run(true);
    CHECK(runs == 1 && volume == 65 && bs_show_speed);
    CHECK(settings() == "format 2\nvolume 65\ngame 1\nspeed 1\n");

    own_volume    = false;
    volume        = 0;
    bs_show_speed = false;
    script_begin("a gamepad; the settings come from the card");
    pad_hold("");  // it is there, with nothing pressed
    press("d");
    press("d");
    press("d");
    press("d");
    press("d");  // round to the first game
    press("a");
    bs_app_run(true);
    CHECK(runs == 2 && ran_ps == 0 && volume == 65 && bs_show_speed);

    script_begin("a mouse: the row under the pointer");
    wait_ms(60);
    mouse_to(200, 114);
    wait_ms(60);
    click(1);
    bs_app_run(true);
    CHECK(runs == 3 && ran_ps == 1);

    script_begin("the power button leaves");
    power();
    bs_app_run(true);
    CHECK(runs == 3);

    script_begin("a gamepad leaves");
    pad_hold("");
    press("b");
    bs_app_run(true);
    CHECK(runs == 3);

    const auto leave = [] {
        nav(BSP_INPUT_NAVIGATION_KEY_ESC);
        bs_app_run(true);
    };
    script_begin("0.1.1's default is nobody's choice");
    start_at(70, "volume 80\ngame 1\nspeed 0\n");
    leave();
    CHECK(volume == 70 && !own_volume);

    script_begin("0.1.1 with a volume of the player");
    start_at(70, "volume 55\ngame 1\nspeed 0\n");
    leave();
    CHECK(volume == 55 && own_volume);

    script_begin("80 by the player, after the update");
    start_at(75, "volume 80\ngame 1\nspeed 0\n");
    nav(BSP_INPUT_NAVIGATION_KEY_DOWN);
    nav(BSP_INPUT_NAVIGATION_KEY_RIGHT);
    leave();
    CHECK(volume == 80 && settings() == "format 2\nvolume 80\ngame 1\nspeed 0\n");
    script_begin("and the next start");
    start_at(70, nullptr);
    leave();
    CHECK(volume == 80 && own_volume);

    script_begin("silence is a volume");
    start_at(70, "format 2\nvolume 0\ngame 1\nspeed 0\n");
    leave();
    CHECK(volume == 0 && own_volume);
    start_at(0, "format 2\ngame 1\nspeed 0\n");
    script_begin("silence in the launcher");
    leave();
    CHECK(volume == 0 && !own_volume);
    printf("menu: %s\n", failed ? "FAILED" : "passed");
    return failed != 0;
}

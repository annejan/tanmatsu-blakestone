// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A script plays the game: for the tests on a PC and for a run on the badge
// with nobody there. It runs inside the game's own look at the keys. One
// command a line:
//
//   wait <ms>                      key <name> [ms]        down <name>   up <name>
//   pad <button> [ms]              stick <lx> <ly> <rx> <ry>            the stick stays
//   mouse <dx> <dy>                click left|right [ms]  wheel <n>
//   until play|menu <ms>           until floor <n> <ms>   until x|y|angle|ammo|... <op> <n> <ms>
//   expect <what> <op> <number>    a failure is logged and counted
//   press key|pad|click <name> until <what> <op> <number> <ms>          once a second
//   goto <x> <y> <angle>           state                  say <words>
//   shot <file>                    set <what> <number>    bench <ms>
//   door                           a closed door near the player: goes there and looks at it
//   informant                      the same for an informant
//   elevator                       the same for an elevator or teleporter
//   quits <ms>                     the game must leave by itself
//   sounds                         how many started since the last time, and the longest start
//   monkey <seed> <ms>             plays at random, on all floors, in all menus
//   end                            leaves the game
#ifndef BS_RELEASE

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <deque>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>

#include "3d_def.h"
#include "bs_port.h"
#include "bstone_door.h"
#include "id_ca.h"
#include "id_sd.h"

void ConnectAreas();  // 3d_act1.cpp
void GiveWeapon(int weapon);  // 3d_agent.cpp
void NewGame(std::int16_t difficulty, std::int16_t episode);  // 3d_main.cpp

extern bool bs_script_ended;
extern std::int64_t bs_read_bytes, bs_read_us;  // bs_sys.cpp
extern unsigned     bs_sound_starts, bs_sounds_lost;  // bs_mixer.cpp
extern std::int64_t bs_sound_start_longest;
extern std::int16_t SaveGamesAvail[10];
bool        bs_script_ended;
int         bs_menu_entries;
int         bs_elevator = -1;

namespace {

std::vector<std::string> lines;
std::size_t              at;
bool                     active;
std::int64_t             next_at, line_start;
constexpr std::size_t    no_line = ~std::size_t{0};
std::size_t              bench_line = no_line, monkey_line = no_line;
int                      failures, checks;
std::deque<BsEvent>      events;
BsPad                    pad;

struct Release {
    std::int64_t when;
    BsEvent      event;
    int          button;  // of the pad, or -1
};
std::vector<Release> releases;

// ---- Speed -------------------------------------------------------------------

struct Speed {
    std::int64_t start, last, longest, parts[8];
    int          frames;
} speed;

struct Name {
    const char* name;
    BsKey       key;
};
constexpr Name names[] = {
    {"enter", BsKey::enter}, {"esc", BsKey::esc}, {"space", BsKey::space}, {"tab", BsKey::tab},
    {"up", BsKey::up}, {"down", BsKey::down}, {"left", BsKey::left}, {"right", BsKey::right},
    {"ctrl", BsKey::left_ctrl}, {"shift", BsKey::left_shift}, {"alt", BsKey::left_alt},
    {"backspace", BsKey::backspace}, {"equals", BsKey::equals}, {"minus", BsKey::minus},
    {"f1", BsKey::f1}, {"f2", BsKey::f2}, {"f3", BsKey::f3}, {"f4", BsKey::f4}, {"f5", BsKey::f5}, {"f6", BsKey::f6}, {"f7", BsKey::f7},
    {"f8", BsKey::f8}, {"f9", BsKey::f9}, {"f10", BsKey::f10},
};
constexpr const char* buttons[BsPad::count] = {"a",  "b",      "x",     "y",  "l1",   "r1",   "l3",    "r3",
                                               "select", "start", "up", "down", "left", "right", "l2", "r2"};

BsKey key_of(const std::string& name) {
    if (name.size() == 1 && name[0] >= 'a' && name[0] <= 'z') {
        return static_cast<BsKey>(static_cast<int>(BsKey::a) + name[0] - 'a');
    }
    if (name.size() == 1 && name[0] >= '0' && name[0] <= '9') {
        return static_cast<BsKey>(static_cast<int>(BsKey::n0) + name[0] - '0');
    }
    for (const Name& n : names) {
        if (name == n.name) {
            return n.key;
        }
    }
    bs_log("Script: no key '%s'", name.c_str());
    failures++;
    return BsKey::none;
}

int count_actors(bool alive) {
    int n = 0;
    for (const objtype* o = player ? player->next : nullptr; o != nullptr; o = o->next) {
        n += !alive || (o->flags & FL_SHOOTABLE) != 0;
    }
    return n;
}

int doors_open() {
    int n = 0;
    for (int i = 0; i < doornum; i++) {
        n += doorobjlist[i].action != dr_closed;
    }
    return n;
}

int saves() {
    int n = 0;
    for (int i = 0; i < 10; i++) {
        n += SaveGamesAvail[i] != 0;
    }
    return n;
}

float value_of(const std::string& what) {
    if (what == "health") { return gamestate.health; }
    if (what == "ammo") { return gamestate.ammo; }
    if (what == "score") { return static_cast<float>(gamestate.score); }
    if (what == "tokens") { return gamestate.tokens; }
    if (what == "floor") { return gamestate.mapon; }
    if (what == "episode") { return gamestate.episode; }
    if (what == "weapon") { return static_cast<float>(gamestate.weapon); }
    if (what == "x") { return player ? static_cast<float>(player->x) : 0; }
    if (what == "y") { return player ? static_cast<float>(player->y) : 0; }
    if (what == "angle") { return player ? player->angle : 0; }
    if (what == "actors") { return static_cast<float>(count_actors(false)); }
    if (what == "alive") { return static_cast<float>(count_actors(true)); }
    if (what == "doors_open") { return static_cast<float>(doors_open()); }
    if (what == "saves") { return static_cast<float>(saves()); }
    if (what == "play") { return bs_is_in_play(); }
    if (what == "music") { return sd_is_music_playing(); }
    if (what == "entries") { return static_cast<float>(bs_menu_entries); }
    if (what == "elevator") { return static_cast<float>(bs_elevator); }
    if (what == "message") { return LastMsgPri; }
    bs_log("Script: no value '%s'", what.c_str());
    failures++;
    return -1;
}

bool holds(float value, const std::string& op, float number) {
    return op == "="    ? value == number
           : op == "!=" ? value != number
           : op == "<"  ? value < number
           : op == ">"  ? value > number
           : op == ">=" ? value >= number
                        : value <= number;
}

void log_state() {
    if (player == nullptr) {
        bs_log("State: no player");
        return;
    }
    unsigned internal_free, psram_free;
    bs_memory(internal_free, psram_free);
    bs_log("State: %s, episode %d floor %d, x %.3f y %.3f angle %d, health %d ammo %d weapon %d score %d tokens %d, "
           "actors %d alive %d, doors open %d, saves %d, free %u and %u",
           bs_is_in_play() ? "play" : "menu", gamestate.episode, gamestate.mapon, static_cast<double>(player->x),
           static_cast<double>(player->y), player->angle, gamestate.health, gamestate.ammo,
           static_cast<int>(gamestate.weapon), static_cast<int>(gamestate.score), gamestate.tokens, count_actors(false),
           count_actors(true), doors_open(), saves(), internal_free, psram_free);
}

void place(float x, float y, int angle) {
    player->x          = x;
    player->y          = y;
    player->tilex      = static_cast<std::uint8_t>(x);
    player->tiley      = static_cast<std::uint8_t>(y);
    player->angle      = static_cast<std::int16_t>(angle);
    player->areanumber = static_cast<std::uint8_t>(GetAreaNumber(player->tilex, player->tiley));
    if (player->areanumber < NUMAREAS) {
        areabyplayer                     = {};
        areabyplayer[player->areanumber] = true;
        ConnectAreas();
    }
}

bool is_free(int x, int y) {
    return x > 0 && y > 0 && x < 63 && y < 63 && tilemap[x][y] == 0 && actorat[x][y] == nullptr;
}

// 0 east, 90 north, 180 west, 270 south.
constexpr struct {
    int dx, dy, angle;
} sides[4] = {{-1, 0, 0}, {0, 1, 90}, {1, 0, 180}, {0, -1, 270}};

bool go_beside(int x, int y) {
    for (const auto& side : sides) {
        if (is_free(x + side.dx, y + side.dy)) {
            place(static_cast<float>(x + side.dx) + 0.5F, static_cast<float>(y + side.dy) + 0.5F, side.angle);
            return true;
        }
    }
    return false;
}

bool go_to_door() {
    for (int i = 0; i < doornum; i++) {
        const auto& door = doorobjlist[i];
        if (door.action != dr_closed || door.lock != kt_none || door.type == dr_oneway_left ||
            door.type == dr_oneway_up || door.type == dr_oneway_right || door.type == dr_oneway_down) {
            continue;
        }
        const int dx = door.vertical ? 1 : 0, dy = door.vertical ? 0 : 1;
        if (is_free(door.tilex - dx, door.tiley + dy) && is_free(door.tilex + dx, door.tiley - dy)) {
            place(static_cast<float>(door.tilex - dx) + 0.5F, static_cast<float>(door.tiley + dy) + 0.5F,
                  door.vertical ? 0 : 90);
            return true;
        }
    }
    return false;
}

bool go_to_informant() {
    for (const objtype* o = player->next; o != nullptr; o = o->next) {
        if (o->obclass == gen_scientistobj && (o->flags & FL_INFORMANT) != 0 && (o->flags & FL_DEADGUY) == 0 &&
            go_beside(static_cast<int>(o->x), static_cast<int>(o->y))) {
            bs_log("The informant is at %.2f %.2f, flags %x", static_cast<double>(o->x), static_cast<double>(o->y),
                   static_cast<unsigned>(o->flags));
            return true;
        }
    }
    return false;
}

// In front of an elevator (Aliens of Gold: only from its east or west side).
bool go_to_elevator() {
    for (int x = 0; x < 64; x++) {
        for (int y = 0; y < 64; y++) {
            if ((tilemap[x][y] & 63) != TRANSPORTERTILE || (tilemap[x][y] & 0xC0) == 0x80) {
                continue;
            }
            for (int i = 0; i < 4; i++) {
                if ((i % 2 == 0 || get_assets_info().is_ps()) && is_free(x + sides[i].dx, y + sides[i].dy)) {
                    place(static_cast<float>(x + sides[i].dx) + 0.5F, static_cast<float>(y + sides[i].dy) + 0.5F, sides[i].angle);
                    return true;
                }
            }
        }
    }
    return false;
}

void log_speed() {
    const float s = static_cast<float>(bs_now_us() - speed.start) / 1e6F;
    const float n = static_cast<float>(std::max(speed.frames, 1));
    bs_log("Speed: %d pictures in %.2f s, %.1f a second, longest %.1f ms; each: walls %.2f ms, floors %.2f, things %.2f, "
           "picture %.2f, wait for the panel %.2f, all of the drawing %.2f",
           speed.frames, static_cast<double>(s), static_cast<double>(static_cast<float>(speed.frames) / s),
           static_cast<double>(speed.longest) / 1000.0, static_cast<double>(static_cast<float>(speed.parts[3]) / n) / 1000.0,
           static_cast<double>(static_cast<float>(speed.parts[4]) / n) / 1000.0,
           static_cast<double>(static_cast<float>(speed.parts[5]) / n) / 1000.0,
           static_cast<double>(static_cast<float>(speed.parts[2]) / n) / 1000.0,
           static_cast<double>(static_cast<float>(speed.parts[1]) / n) / 1000.0,
           static_cast<double>(static_cast<float>(speed.parts[6]) / n) / 1000.0);
}

void press(const BsEvent& down, int button, std::int64_t ms) {
    BsEvent up = down;
    up.down    = false;
    if (button >= 0) {
        pad.there           = true;
        pad.buttons[button] = true;
    } else {
        events.push_back(down);
    }
    releases.push_back({bs_now_us() + ms * 1000, up, button});
    next_at = bs_now_us() + ms * 1000 + 60000;
}

// ---- The monkey --------------------------------------------------------------

struct Monkey {
    std::uint32_t seed;
    std::int64_t  next, next_place, next_floor;
    bool          held[8];
    int           floors, places;
} monkey;

int dice(int n) {
    monkey.seed = monkey.seed * 1664525 + 1013904223;
    return static_cast<int>((monkey.seed >> 8) % static_cast<std::uint32_t>(n));
}

void monkey_place() {
    const int kind = dice(8);
    monkey.places++;
    if ((kind == 0 && go_to_door()) || (kind == 1 && go_to_informant()) || (kind == 2 && go_to_elevator())) {
        press({BsEvent::key, true, BsKey::space, 0, 0}, -1, 60);
        return;
    }
    // Beside somebody, or anywhere that is free.
    if (kind < 5) {
        int skip = dice(std::max(count_actors(true), 1));
        for (const objtype* o = player->next; o != nullptr; o = o->next) {
            if ((o->flags & FL_SHOOTABLE) != 0 && skip-- == 0) {
                go_beside(static_cast<int>(o->x), static_cast<int>(o->y));
                return;
            }
        }
    }
    for (int i = 0; i < 400; i++) {
        const int x = dice(62) + 1, y = dice(62) + 1;
        if (is_free(x, y) && GetAreaNumber(static_cast<std::int8_t>(x), static_cast<std::int8_t>(y)) < NUMAREAS) {
            place(static_cast<float>(x) + static_cast<float>(dice(98) + 1) / 100, static_cast<float>(y) + static_cast<float>(dice(98) + 1) / 100, dice(360));
            return;
        }
    }
}

void monkey_step(std::int64_t now) {
    static constexpr BsKey walk[8] = {BsKey::up, BsKey::down, BsKey::left, BsKey::right,
                                      BsKey::a,  BsKey::d,    BsKey::left_ctrl, BsKey::left_shift};
    static constexpr BsKey taps[]  = {BsKey::space, BsKey::space, BsKey::space, BsKey::n1, BsKey::n2, BsKey::n3, BsKey::n4,
                                      BsKey::n5,    BsKey::n6,    BsKey::n7, BsKey::q, BsKey::e, BsKey::tab, BsKey::minus,
                                      BsKey::equals, BsKey::f5, BsKey::enter};
    static constexpr BsKey opens[] = {BsKey::esc, BsKey::f1, BsKey::f2, BsKey::f3, BsKey::f4, BsKey::f6, BsKey::f7, BsKey::f8, BsKey::p};
    static constexpr BsKey menu[]  = {BsKey::up, BsKey::down, BsKey::down, BsKey::left, BsKey::right, BsKey::enter, BsKey::enter,
                                      BsKey::space, BsKey::esc, BsKey::esc, BsKey::y, BsKey::n, BsKey::x, BsKey::n2, BsKey::n5};
    if (now < monkey.next) {
        return;
    }
    const auto tap = [](BsKey key, int ms) { press({BsEvent::key, true, key, 0, 0}, -1, ms); };
    if (!bs_is_in_play() || player == nullptr) {
        monkey.next = now + 90000 + dice(4) * 60000;
        tap(menu[dice(static_cast<int>(sizeof(menu) / sizeof(menu[0])))], 60);
        return;
    }
    monkey.next = now + 60000 + dice(6) * 60000;
    if (now > monkey.next_floor) {
        monkey.next_floor = now + (10 + dice(40)) * 1000000LL;
        monkey.next_place = now + 2000000;
        monkey.floors++;
        const int floors = get_assets_info().get_levels_per_episode();
        if (dice(4) == 0) {
            bs_log("Monkey: a new game");
            NewGame(static_cast<std::int16_t>(dice(4)), static_cast<std::int16_t>(get_assets_info().is_ps() ? 0 : dice(6)));
        } else {
            const int floor     = dice(floors);
            gamestate.lastmapon = gamestate.mapon;
            gamestate.mapon     = static_cast<std::int16_t>(floor);
            playstate           = ex_warped;
        }
        bs_log("Monkey: episode %d floor %d", gamestate.episode, gamestate.mapon);
        return;
    }
    if (playstate != ex_stillplaying || startgame) {
        return;
    }
    if (now > monkey.next_place) {
        monkey.next_place = now + (1 + dice(5)) * 1000000LL;
        gamestate.ammo    = 100;
        gamestate.health  = static_cast<std::int16_t>(dice(12) == 0 ? 1 : 100);
        godmode           = dice(3) == 0;
        gamestate.tokens  = 10;
        gamestate.plasma_detonators = 3;
        for (auto& key : gamestate.numkeys) { key = 1; }
        for (int i = 0; i < 6; i++) { gamestate.weapons |= static_cast<std::int8_t>(1 << i); }
        if (dice(3) == 0) {
            gamestate.lives = 3;
        }
        monkey_place();
    }
    const int what = dice(20);
    if (what < 11) {
        const int i     = dice(8);
        monkey.held[i] = !monkey.held[i];
        events.push_back({BsEvent::key, monkey.held[i], walk[i], 0, 0});
    } else if (what < 13) {
        events.push_back({BsEvent::mouse_move, false, BsKey::none, dice(200) - 100, dice(40) - 20});
    } else if (what < 19 || dice(6) != 0) {
        tap(taps[dice(static_cast<int>(sizeof(taps) / sizeof(taps[0])))], 60);
    } else {
        tap(opens[dice(static_cast<int>(sizeof(opens) / sizeof(opens[0])))], 60);
    }
}

// False: the same line again at the next look.
bool run_line(const std::string& line) {
    std::istringstream in(line);
    std::string        word, name, op;
    in >> word;
    const std::int64_t now = bs_now_us();
    if (word.empty() || word[0] == '#') {
        return true;
    }
    if (word == "wait") {
        int ms = 0;
        in >> ms;
        next_at = now + ms * 1000LL;
    } else if (word == "key" || word == "down" || word == "up") {
        int ms = 80;
        in >> name >> ms;
        const BsKey key = key_of(name);
        if (word == "key") {
            press({BsEvent::key, true, key, 0, 0}, -1, ms);
        } else {
            events.push_back({BsEvent::key, word == "down", key, 0, 0});
        }
    } else if (word == "pad") {
        int ms = 100;
        in >> name >> ms;
        for (int i = 0; i < BsPad::count; i++) {
            if (name == buttons[i]) {
                press({}, i, ms);
                return true;
            }
        }
        bs_log("Script: no button '%s'", name.c_str());
        failures++;
    } else if (word == "stick") {
        in >> pad.lx >> pad.ly >> pad.rx >> pad.ry;
        pad.there = true;
    } else if (word == "mouse") {
        BsEvent e{BsEvent::mouse_move, false, BsKey::none, 0, 0};
        in >> e.x >> e.y;
        events.push_back(e);
    } else if (word == "wheel") {
        BsEvent e{BsEvent::mouse_wheel, false, BsKey::none, 0, 0};
        in >> e.y;
        events.push_back(e);
    } else if (word == "click") {
        int ms = 100;
        in >> name >> ms;
        press({BsEvent::mouse_button, true, BsKey::none, name == "left" ? 1 : 3, 0}, -1, ms);
    } else if (word == "until" || word == "expect") {
        float number = 0;
        int   ms     = 0;
        in >> name;
        if (word == "until" && (name == "play" || name == "menu")) {
            op     = "=";
            number = name == "play";
            name   = "play";
            in >> ms;
        } else {
            in >> op >> number >> ms;
        }
        const float value = value_of(name);
        const bool  ok    = holds(value, op, number);
        if (word == "until" && !ok && now - line_start < ms * 1000LL) {
            next_at = now;
            return false;
        }
        checks++;
        failures += !ok;
        bs_log("%s: %s (%s is %g)", ok ? "OK" : "FAILED", line.c_str(), name.c_str(), static_cast<double>(value));
    } else if (word == "press") {
        // press <key|pad|click> <name> until <what> <op> <number> <ms>: once a second.
        std::string how, button, until;
        float       number = 0;
        int         ms     = 0;
        in >> how >> button >> until >> name >> op >> number >> ms;
        const bool ok = holds(value_of(name), op, number);
        if (!ok && now - line_start < ms * 1000LL) {
            run_line(how + " " + button);
            next_at = now + 1000000;
            return false;
        }
        checks++;
        failures += !ok;
        bs_log("%s: %s", ok ? "OK" : "FAILED", line.c_str());
    } else if (word == "goto") {
        float x = 0, y = 0;
        int   angle = 0;
        in >> x >> y >> angle;
        place(x, y, angle);
    } else if (word == "door" || word == "informant" || word == "elevator") {
        const bool ok = word == "door" ? go_to_door() : word == "informant" ? go_to_informant() : go_to_elevator();
        checks++;
        failures += !ok;
        bs_log("%s: %s at %.1f %.1f", ok ? "OK" : "FAILED", word.c_str(), static_cast<double>(player->x),
               static_cast<double>(player->y));
    } else if (word == "set") {
        int number = 0;
        in >> name >> number;
        if (name == "health") { gamestate.health = static_cast<std::int16_t>(number); }
        else if (name == "ammo") { gamestate.ammo = static_cast<std::int16_t>(number); }
        else if (name == "god") { godmode = number != 0; }
        else if (name == "speed") { bs_show_speed = number != 0; }
        else if (name == "weapon") { GiveWeapon(number); }
        else if (name == "redkey") { gamestate.numkeys[kt_red] = static_cast<std::int8_t>(number); }
        else if (name == "unlock") { for (auto& level : gamestuff.level) { level.locked = false; } }
        else { bs_log("Script: cannot set '%s'", name.c_str()); failures++; }
    } else if (word == "state") {
        log_state();
    } else if (word == "reads") {
        bs_log("Read from the card so far: %d KB in %d ms", static_cast<int>(bs_read_bytes / 1024),
               static_cast<int>(bs_read_us / 1000));
    } else if (word == "monkey") {
        std::uint32_t seed = 1;
        int           ms   = 0;
        in >> seed >> ms;
        if (monkey_line != at) {
            monkey_line = at;
            monkey      = {};
            monkey.seed = seed * 7919;
        }
        if (now - line_start < ms * 1000LL) {
            monkey_step(now);
            next_at = now;
            return false;
        }
        monkey_line = no_line;
        bs_log("Monkey: %d floors, %d places", monkey.floors, monkey.places);
    } else if (word == "sounds") {
        bs_log("Sounds: %u started, %u lost, the longest start %d us", bs_sound_starts, bs_sounds_lost,
               static_cast<int>(bs_sound_start_longest));
        bs_sound_starts = bs_sounds_lost = 0;
        bs_sound_start_longest           = 0;
    } else if (word == "say") {
        bs_log("%s", line.c_str() + 4);
    } else if (word == "shot") {
        in >> name;
        const std::string path = name[0] == '/' ? name : std::string(bs_folder()) + "/" + name;
        bs_log("Picture %s %s", path.c_str(), bs_dump(path.c_str()) ? "written" : "NOT written");
    } else if (word == "bench") {
        int ms = 0;
        in >> ms;
        if (bench_line != at) {
            bench_line  = at;
            speed       = {};
            speed.start = speed.last = now;
        }
        if (now - line_start < ms * 1000LL) {
            next_at = now;
            return false;
        }
        log_speed();
        bench_line = no_line;
    } else if (word == "quits") {
        // bs_script_close() counts it as passed.
        int ms = 0;
        in >> ms;
        if (now - line_start < ms * 1000LL) {
            next_at = now;
            return false;
        }
        checks++;
        failures++;
        bs_log("FAILED: the game did not leave");
    } else if (word == "end") {
        at = lines.size();
    } else {
        bs_log("Script: no command '%s'", line.c_str());
        failures++;
    }
    return true;
}

void finish() {
    active = false;
    pad    = {};
    bs_log("The script ended: %d checks, %d failed", checks, failures);
    bs_script_ended = true;
}

}  // namespace

int bs_script_close() {
    if (!active) {
        return failures;
    }
    const bool leaving = at < lines.size() && (lines[at].rfind("quits", 0) == 0 || lines[at].rfind("monkey", 0) == 0);
    checks++;
    failures += !leaving;
    bs_log("%s: the game left at line %u", leaving ? "OK" : "FAILED", static_cast<unsigned>(at + 1));
    finish();
    return failures;
}

bool bs_script_open(const char* path) {
    std::ifstream file(path);
    if (!file) {
        return false;
    }
    lines.clear();
    for (std::string line; std::getline(file, line);) {
        while (!line.empty() && (line.back() == '\r' || line.back() == ' ')) {
            line.pop_back();
        }
        lines.push_back(line);
    }
    at           = 0;
    failures     = checks = 0;
    bs_script_ended = false;
    active       = true;
    line_start   = next_at = bs_now_us();
    bs_log("Script %s: %u lines", path, static_cast<unsigned>(lines.size()));
    return true;
}

void bs_script_step(bool) {
    if (!active) {
        return;
    }
    const std::int64_t now = bs_now_us();
    for (std::size_t i = 0; i < releases.size();) {
        if (now < releases[i].when) {
            i++;
            continue;
        }
        if (releases[i].button >= 0) {
            pad.buttons[releases[i].button] = false;
        } else {
            events.push_back(releases[i].event);
        }
        releases.erase(releases.begin() + static_cast<std::ptrdiff_t>(i));
    }
    while (now >= next_at) {
        if (at >= lines.size()) {
            log_state();
            finish();
            return;
        }
        if (line_start == 0) {
            line_start = now;
        }
        if (!run_line(lines[at])) {
            return;
        }
        at++;
        line_start = 0;
    }
}

bool bs_script_event(BsEvent& event) {
    if (events.empty()) {
        return false;
    }
    event = events.front();
    events.pop_front();
    return true;
}

void bs_script_pad(BsPad& out) {
    if (active && pad.there) {
        out = pad;
    }
}

void bs_part(int part, std::int64_t us) { speed.parts[part] += us; }

void bs_frame_shown(std::int64_t) {
    const std::int64_t now = bs_now_us();
    speed.longest          = std::max(speed.longest, now - speed.last);
    speed.last             = now;
    speed.frames++;
}

#else  // BS_RELEASE

#include "bs_port.h"

bool bs_script_open(const char*) { return false; }
void bs_script_step(bool) {}
bool bs_script_event(BsEvent&) { return false; }
void bs_script_pad(BsPad&) {}
int  bs_script_close() { return 0; }
void bs_part(int, std::int64_t) {}
void bs_frame_shown(std::int64_t) {}

#endif  // BS_RELEASE

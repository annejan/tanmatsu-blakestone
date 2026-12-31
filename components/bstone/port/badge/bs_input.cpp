// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// The badge's keys, a USB keyboard, a USB mouse and a USB gamepad. The BSP's
// queue has 32 places and loses what does not fit: a task empties it at
// once, also while a level loads. While the port kit's menu is open the events
// go on to it. The pad and the mouse come from tpk_badge_hid, asked once in a
// look at the keys. After ol_input.c of tanmatsu-outlaws.

#include <atomic>
#include <cstring>

#include "bs_badge.h"
#include "bs_port.h"
#include "bsp/input.h"
#include "bsp/power.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
extern "C" {
#include "badge_hid_host.h"
#include "tpk_menu_port.h"
}

namespace {

constexpr char tag[] = "bs-input";

#define KEY(code, key) {BSP_INPUT_SCANCODE_##code, BsKey::key}
constexpr struct {
    std::uint16_t code;
    BsKey         key;
} keys[] = {
    KEY(0, n0), KEY(1, n1), KEY(2, n2), KEY(3, n3), KEY(4, n4), KEY(5, n5), KEY(6, n6), KEY(7, n7), KEY(8, n8), KEY(9, n9),
    KEY(A, a), KEY(B, b), KEY(C, c), KEY(D, d), KEY(E, e), KEY(F, f), KEY(G, g), KEY(H, h), KEY(I, i), KEY(J, j), KEY(K, k),
    KEY(L, l), KEY(M, m), KEY(N, n), KEY(O, o), KEY(P, p), KEY(Q, q), KEY(R, r), KEY(S, s), KEY(T, t), KEY(U, u), KEY(V, v),
    KEY(W, w), KEY(X, x), KEY(Y, y), KEY(Z, z),
    KEY(F1, f1), KEY(F2, f2), KEY(F3, f3), KEY(F4, f4), KEY(F5, f5), KEY(F6, f6), KEY(F7, f7), KEY(F8, f8), KEY(F9, f9),
    KEY(F10, f10), KEY(F11, f11), KEY(F12, f12),
    KEY(ESC, esc), KEY(ENTER, enter), KEY(ESCAPED_KPENTER, kp_enter), KEY(BACKSPACE, backspace), KEY(TAB, tab),
    KEY(MINUS, minus), KEY(EQUAL, equals), KEY(LEFTBRACE, left_bracket), KEY(RIGHTBRACE, right_bracket),
    KEY(SEMICOLON, semicolon), KEY(APOSTROPHE, quote), KEY(GRAVE, backtick), KEY(BACKSLASH, backslash), KEY(COMMA, comma),
    KEY(DOT, period), KEY(SLASH, slash), KEY(CAPSLOCK, caps_lock),
    KEY(LEFTSHIFT, left_shift), KEY(RIGHTSHIFT, left_shift), KEY(LEFTCTRL, left_ctrl), KEY(ESCAPED_RCTRL, left_ctrl),
    KEY(LEFTALT, left_alt), KEY(ESCAPED_RALT, right_alt),
    KEY(ESCAPED_GREY_UP, up), KEY(ESCAPED_GREY_DOWN, down), KEY(ESCAPED_GREY_LEFT, left), KEY(ESCAPED_GREY_RIGHT, right),
    KEY(ESCAPED_GREY_PGUP, page_up), KEY(ESCAPED_GREY_PGDN, page_down), KEY(ESCAPED_GREY_HOME, home),
    KEY(ESCAPED_GREY_END, end), KEY(ESCAPED_GREY_INSERT, insert), KEY(ESCAPED_GREY_DEL, del),
};
#undef KEY
constexpr int key_count = sizeof(keys) / sizeof(keys[0]);

enum Bar : std::int8_t { no_bar = -1, left_bar, middle_bar, right_bar };

// From the drain task to the game's task.
struct KeyEvent {
    BsKey key;
    bool  down;
    Bar   bar;
};

QueueHandle_t     bsp_queue, menu_queue, game_queue;
TaskHandle_t      drain;
std::atomic<bool> in_menu;
bool              held[key_count + 3];  // by the drain task only
std::atomic<bool> usb_started;

void send(int slot, KeyEvent event) {
    if (held[slot] == event.down) {
        return;  // the keyboard's own repeat
    }
    // Full only when the game does not look: then a press may be lost, a
    // release not.
    if (xQueueSend(game_queue, &event, event.down ? 0 : pdMS_TO_TICKS(50)) == pdTRUE || !event.down) {
        held[slot] = event.down;
    }
}

void on_event(const bsp_input_event_t& event) {
    if (event.type == INPUT_EVENT_TYPE_SCANCODE) {
        std::uint32_t code = event.args_scancode.scancode;
        const bool    down = (code & BSP_INPUT_SCANCODE_RELEASE_MODIFIER) == 0;
        code &= ~static_cast<std::uint32_t>(BSP_INPUT_SCANCODE_RELEASE_MODIFIER);
        for (int i = 0; i < key_count; i++) {
            if (keys[i].code == code) {
                send(i, {keys[i].key, down, no_bar});
            }
        }
    } else if (event.type == INPUT_EVENT_TYPE_NAVIGATION) {
        // The three space bars have one scancode together: only here they
        // differ. A USB keyboard sends the middle one.
        const bool down = event.args_navigation.state;
        switch (event.args_navigation.key) {
            case BSP_INPUT_NAVIGATION_KEY_SPACE_L: send(key_count, {BsKey::space, down, left_bar}); break;
            case BSP_INPUT_NAVIGATION_KEY_SPACE_M: send(key_count + 1, {BsKey::space, down, middle_bar}); break;
            case BSP_INPUT_NAVIGATION_KEY_SPACE_R: send(key_count + 2, {BsKey::space, down, right_bar}); break;
            case BSP_INPUT_NAVIGATION_KEY_VOLUME_UP:
            case BSP_INPUT_NAVIGATION_KEY_VOLUME_DOWN:
                if (down) {
                    bs_volume_step(event.args_navigation.key == BSP_INPUT_NAVIGATION_KEY_VOLUME_UP ? 1 : -1);
                }
                break;
            default: break;
        }
    } else if (event.type == INPUT_EVENT_TYPE_ACTION && event.args_action.type == BSP_INPUT_ACTION_TYPE_POWER_BUTTON &&
               event.args_action.state) {
        bs_power_button();
    }
}

void drain_task(void*) {
    bsp_input_event_t event;
    for (;;) {
        if (xQueueReceive(bsp_queue, &event, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        const bool press = event.type == INPUT_EVENT_TYPE_SCANCODE
                               ? (event.args_scancode.scancode & BSP_INPUT_SCANCODE_RELEASE_MODIFIER) == 0
                               : event.type != INPUT_EVENT_TYPE_NAVIGATION || event.args_navigation.state;
        if (in_menu) {
            xQueueSend(menu_queue, &event, 0);
            if (press) {
                continue;  // a release also counts here: the key may have gone down in the game
            }
        }
        on_event(event);
    }
}

void usb_task(void*) {
    // Let the app get through its start first.
    vTaskDelay(pdMS_TO_TICKS(1000));
    esp_err_t err = bsp_power_set_usb_host_boost_enabled(true);
    if (err == ESP_OK) {
        err = badge_hid_init(bsp_queue);
        if (err != ESP_OK) {
            bsp_power_set_usb_host_boost_enabled(false);
        }
    }
    if (err == ESP_OK) {
        usb_started = true;
        ESP_LOGI(tag, "USB host started");
    } else {
        ESP_LOGW(tag, "USB host failed: %s", esp_err_to_name(err));
    }
    vTaskDelete(nullptr);
}

// ---- USB, asked by the game's task or by the menu on it ----------------------

badge_hid_state_t state;
int               mouse_x, mouse_y, mouse_scroll;

// For a menu, the port kit's and the game's own, each short press of the pad
// comes out, also when a page took long to draw. In play only what is down now
// counts.
void ask(int& dx, int& dy, int& wheel, bool menu) {
    dx = dy = wheel = 0;
    if (!usb_started) {
        return;
    }
    const bool seen = state.mouse_seen;
    if (menu) {
        badge_hid_look(&state);
    } else {
        badge_hid_take_state(&state, true, true);
    }
    if (state.mouse_seen) {
        if (seen) {
            dx    = state.mouse_x - mouse_x;
            dy    = state.mouse_y - mouse_y;
            wheel = state.mouse_scroll - mouse_scroll;
        }
        mouse_x      = state.mouse_x;
        mouse_y      = state.mouse_y;
        mouse_scroll = state.mouse_scroll;
    }
}

float axis(std::uint8_t value) {
    const float f    = (static_cast<float>(value) - 128.0F) / 127.0F;
    const float size = f < 0 ? -f : f;
    if (size < 0.15F) {
        return 0;
    }
    const float out = ((size > 1 ? 1 : size) - 0.15F) / 0.85F;
    return f < 0 ? -out : out;
}

}  // namespace

void bs_input_start(void) {
    menu_queue = xQueueCreate(32, sizeof(bsp_input_event_t));
    game_queue = xQueueCreate(64, sizeof(KeyEvent));
    if (menu_queue == nullptr || game_queue == nullptr || bsp_input_get_queue(&bsp_queue) != ESP_OK || bsp_queue == nullptr) {
        ESP_LOGE(tag, "No keys");
        return;
    }
    // The BSP reads the keyboard on a task of a low priority. Beside a game that
    // never sleeps for long the keys, the power button too, would come late.
    char name[configMAX_TASK_NAME_LEN];
    strlcpy(name, "Tanmatsu coprocessor interrupt task", sizeof(name));
    if (const TaskHandle_t keyboard = xTaskGetHandle(name)) {
        vTaskPrioritySet(keyboard, 7);
        ESP_LOGI(tag, "Keyboard task raised");
    } else {
        ESP_LOGW(tag, "No keyboard task to raise");
    }
    xTaskCreatePinnedToCore(drain_task, "bs-keys", 4096, nullptr, 6, &drain, 1);
    xTaskCreatePinnedToCore(usb_task, "bs-usb", 4096, nullptr, 4, nullptr, 1);
}

void bs_input_stop(void) {
    if (drain != nullptr && drain != xTaskGetCurrentTaskHandle()) {
        vTaskDelete(drain);
        drain = nullptr;
    }
    if (usb_started.exchange(false)) {
        // With a device still in, the deinit refuses and the power stays on:
        // the restart that follows resets the host.
        if (badge_hid_deinit() == ESP_OK) {
            bsp_power_set_usb_host_boost_enabled(false);
        }
    }
}

void bs_input_menu(bool open) {
    if (open) {
        xQueueReset(menu_queue);
    } else {
        // What chose a row does not also press a key in the game.
        xQueueReset(game_queue);
    }
    in_menu = open;
}

void bs_input_escape(void) {
    const KeyEvent press{BsKey::esc, true, no_bar}, release{BsKey::esc, false, no_bar};
    xQueueSend(game_queue, &press, 0);
    xQueueSend(game_queue, &release, 0);
}

// ---- bs_port.h, on the game's task -------------------------------------------

bool bs_machine_event(BsEvent& event) {
    static BsKey        bar_keys[3];      // what each space bar was when it went down
    static bool         asked;            // the mouse, in this look at the keys
    static std::uint8_t buttons, wanted;  // of the mouse: told to the game, and now
    static bool         was_play;
    static int          dx, dy, wheel;

    KeyEvent key;
    if (xQueueReceive(game_queue, &key, 0) == pdTRUE) {
        if (key.bar != no_bar) {
            // The left space bar fires, under the left thumb. In a menu and in
            // a name it is a space.
            if (key.down) {
                bar_keys[key.bar] = key.bar == left_bar && bs_is_in_play() ? BsKey::left_ctrl : BsKey::space;
            }
            key.key = bar_keys[key.bar];
        }
        event = {BsEvent::key, key.down, key.key, 0, 0};
        return true;
    }
    if (!asked) {
        asked = true;
        bs_game_looks();
        const bool play = bs_is_in_play();
        ask(dx, dy, wheel, !play);
        wanted = state.mouse_seen ? state.mouse.buttons.val & 7 : 0;
        // A click that began and ended since the last look: one half now, the
        // other at the next look, or the game never sees the button. One from
        // before the play began, while a floor loads, is no shot.
        if (!play || was_play) {
            const unsigned missed = ((~buttons & state.mouse_pressed) | (buttons & state.mouse_released)) & 7U;
            wanted                = static_cast<std::uint8_t>((wanted & ~missed) | (~buttons & missed));
        }
        was_play = play;
    }
    if (dx != 0 || dy != 0) {
        event = {BsEvent::mouse_move, false, BsKey::none, dx, dy};
        dx = dy = 0;
        return true;
    }
    if (wheel != 0) {
        event = {BsEvent::mouse_wheel, false, BsKey::none, 0, wheel > 0 ? 1 : -1};
        wheel = 0;
        return true;
    }
    static constexpr int numbers[3] = {1, 3, 2};  // left, right, middle
    for (int i = 0; i < 3; i++) {
        if (((buttons ^ wanted) >> i & 1) != 0) {
            buttons ^= static_cast<std::uint8_t>(1 << i);
            event = {BsEvent::mouse_button, (buttons >> i & 1) != 0, BsKey::none, numbers[i], 0};
            return true;
        }
    }
    asked = false;
    return false;
}

void bs_machine_pad(BsPad& pad) {
    pad = {};
    // Not device_connected: that is false after any device was unplugged.
    if (!state.gamepad_seen || !state.gamepad.valid) {
        return;
    }
    const gamepad_report_t& g = state.gamepad;
    pad.there                 = true;
    pad.lx                    = axis(g.lx);
    pad.ly                    = -axis(g.ly);
    pad.rx                    = axis(g.rx);
    pad.ry                    = -axis(g.ry);
    pad.buttons[BsPad::a]      = g.buttons.a;
    pad.buttons[BsPad::b]      = g.buttons.b;
    pad.buttons[BsPad::x]      = g.buttons.x;
    pad.buttons[BsPad::y]      = g.buttons.y;
    pad.buttons[BsPad::l1]     = g.buttons.l1;
    pad.buttons[BsPad::r1]     = g.buttons.r1;
    pad.buttons[BsPad::l3]     = g.buttons.l3;
    pad.buttons[BsPad::r3]     = g.buttons.r3;
    pad.buttons[BsPad::select] = g.buttons.select;
    pad.buttons[BsPad::start]  = g.buttons.start;
    pad.buttons[BsPad::up]     = g.dpad_up;
    pad.buttons[BsPad::down]   = g.dpad_down;
    pad.buttons[BsPad::left]   = g.dpad_left;
    pad.buttons[BsPad::right]  = g.dpad_right;
    pad.buttons[BsPad::l2]     = g.lt > 100 || (g.buttons.l2 && g.lt == 0);
    pad.buttons[BsPad::r2]     = g.rt > 100 || (g.buttons.r2 && g.rt == 0);
}

// ---- What the port kit's menu asks (tpk_menu_port.h) -------------------------

bool tpk_menu_port_event(bsp_input_event_t* event) {
    return menu_queue != nullptr && xQueueReceive(menu_queue, event, 0) == pdTRUE;
}

void tpk_menu_port_usb(tpk_menu_usb_t* usb) {
    std::memset(usb, 0, sizeof(*usb));
    ask(usb->dx, usb->dy, usb->wheel, true);
    usb->pad    = state.gamepad_seen;
    usb->report = state.gamepad;
    if (state.mouse_seen) {
        usb->buttons = state.mouse.buttons.val & 3;
        usb->pressed = state.mouse_pressed & 3;
    }
}

uint32_t tpk_menu_port_ms(void) { return static_cast<uint32_t>(esp_timer_get_time() / 1000); }
void     tpk_menu_port_wait(void) { vTaskDelay(pdMS_TO_TICKS(10)); }

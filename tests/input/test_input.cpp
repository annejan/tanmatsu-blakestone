// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// port/badge/bs_input.cpp and port/bs_pad.cpp with the port kit's USB code on
// a PC: does a press that is shorter than the time between two looks reach the
// game?
#include <string>

extern "C" {  // the stubs are for C
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
}
#define configMAX_TASK_NAME_LEN 16
static inline void         xQueueReset(QueueHandle_t) {}
static inline TaskHandle_t xTaskGetHandle(const char*) { return nullptr; }
static inline void         vTaskPrioritySet(TaskHandle_t, int) {}
#include "bs_input.cpp"

extern "C" {
void pad_report(bool a, bool down);
void mouse_report(int buttons);
}

static int  clock_ms = 10000, failed;
static bool play;

extern "C" {
int64_t       esp_timer_get_time(void) { return clock_ms * 1000LL; }
QueueHandle_t xQueueCreate(UBaseType_t, UBaseType_t) { return nullptr; }
BaseType_t    xQueueReceive(QueueHandle_t, void*, TickType_t) { return 0; }
BaseType_t    xQueueSend(QueueHandle_t, const void*, TickType_t) { return 0; }
void          vTaskDelay(TickType_t) {}
TaskHandle_t  xTaskGetCurrentTaskHandle(void) { return nullptr; }
esp_err_t     bsp_input_get_queue(QueueHandle_t*) { return ESP_FAIL; }
esp_err_t     bsp_power_set_usb_host_boost_enabled(bool) { return ESP_OK; }
}
bool bs_is_in_play() { return play; }
void bs_volume_step(int) {}
void bs_power_button(void) {}
void bs_game_looks(void) {}

// One look of the game, as PortEventMgr::collect() has it.
static std::string look(int later) {
    clock_ms += later;
    std::string seen;
    BsEvent     event;
    while (bs_machine_event(event)) {
        if (event.type == BsEvent::mouse_button) {
            seen += (event.down ? "+m" : "-m") + std::to_string(event.x) + " ";
        }
    }
    BsPad pad;
    bs_machine_pad(pad);
    BsKeyChange change;
    while (bs_pad_change(pad, play, change)) {
        seen += change.down ? "+" : "-";
        seen += change.code == BsKey::enter ? "enter " : change.code == BsKey::down ? "down " : change.code == BsKey::space ? "space " : "? ";
    }
    return seen;
}

// n looks in a row, with a / between them.
static std::string looks(int n, int later = 20) {
    std::string seen = look(later);
    while (--n > 0) {
        seen += "/" + look(20);
    }
    return seen;
}

static void check(const char* what, const std::string& seen, const char* wanted) {
    if (seen != wanted) {
        printf("FAILED %s: '%s', not '%s'\n", what, seen.c_str(), wanted);
        failed++;
    }
}

int main() {
    usb_started = true;
    look(0);
    pad_report(false, false);
    mouse_report(0);
    check("nothing", looks(2), "/");

    // A page takes 700 ms to draw, and the player taps in it.
    pad_report(false, true);
    pad_report(false, false);
    pad_report(true, false);
    pad_report(false, false);
    check("pad, the late look", look(700), "");
    check("pad, 1", look(20), "+down ");
    check("pad, 2", look(20), "-down ");
    check("pad, 3", look(20), "+enter ");
    check("pad, 4", look(20), "-enter ");
    check("pad, after", looks(2), "/");
    mouse_report(1);
    mouse_report(0);
    check("mouse, the late look", look(700), "");
    check("mouse, 1", look(20), "+m1 ");
    check("mouse, 2", look(20), "-m1 ");
    check("mouse, after", looks(2), "/");
    mouse_report(1);
    mouse_report(0);
    check("a click between two quick looks", looks(3), "+m1 /-m1 /");

    // A floor loads: what was pressed in it is no shot.
    mouse_report(1);
    mouse_report(0);
    pad_report(true, false);
    pad_report(false, false);
    play = true;
    check("the play begins", looks(3, 900), "//");
    mouse_report(1);
    mouse_report(0);
    check("a click in play", looks(3), "+m1 /-m1 /");
    mouse_report(1);
    check("held", looks(2), "+m1 /");
    mouse_report(0);
    mouse_report(1);
    check("let go and pressed again", looks(3), "-m1 /+m1 /");
    mouse_report(0);
    check("up", look(20), "-m1 ");
    pad_report(true, false);
    check("pad in play", look(20), "+space ");

    // Held when a menu opens: up as the key that it was, once it is let go.
    play = false;
    check("a menu opens", looks(2), "/");
    pad_report(false, false);
    check("then up", looks(2), "-space /");
    printf("input: %s\n", failed ? "FAILED" : "passed");
    return failed != 0;
}

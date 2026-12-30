// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
//
// main/start.c on a PC: start_test <case> <file>. The file is the RTC memory
// between two processes, one for each start of the badge.
#include <setjmp.h>
#include <stdlib.h>
#include <string.h>

#include "all.h"
#include "start.h"

static struct {
    RvExcFrame frame;
    uint32_t   words[1100];
} stack;
static struct { void* top; } task = {&stack};
static void (*tick)(void*);
static jmp_buf     ended;
static const char* how;

const esp_app_desc_t* esp_app_get_description(void) {
    static const esp_app_desc_t desc = {{0x12, 0x34, 0x56, 0x78}};
    return &desc;
}
TaskHandle_t xTaskGetCurrentTaskHandle(void) { return &task; }
int          eTaskGetState(TaskHandle_t t) { return t == &task ? 2 : -1; }
bool         esp_ptr_byte_accessible(const void* p) {
    return (const char*)p >= (const char*)&stack && (const char*)p < (const char*)(&stack + 1);
}
int esp_timer_create(const esp_timer_create_args_t* args, esp_timer_handle_t* timer) {
    tick   = args->callback;
    *timer = &tick;
    return ESP_OK;
}
int  esp_timer_start_periodic(esp_timer_handle_t timer, uint64_t us) { return timer == &tick && us == 1000000 ? 0 : 1; }
int  esp_timer_stop(esp_timer_handle_t timer) { return timer != &tick; }
int  esp_timer_delete(esp_timer_handle_t timer) { tick = NULL; return timer == NULL; }
void esp_restart(void) { how = "restart"; longjmp(ended, 1); }
void bsp_device_restart_to_launcher(void) { how = "launcher"; longjmp(ended, 1); }

static void seconds(int n) {
    while (n-- > 0 && tick != NULL) {
        tick(NULL);
    }
}

int main(int argc, char** argv) {
    if (argc != 3) {
        return 2;
    }
    FILE* f = fopen(argv[2], "rb");
    if (f != NULL) {
        if (fread(&bs_start, 1, sizeof(bs_start), f) != sizeof(bs_start)) {
            return 2;
        }
        fclose(f);
    }
    stack.frame.mepc = 0x40001234;
    stack.frame.ra   = 0x40005678;
    for (int i = 0; i < 1100; i += 50) {
        stack.words[i] = 0x40010000u + (uint32_t)i;
    }
    if (setjmp(ended) == 0) {
        const bool hung = bs_start_begin();
        printf("hung %d\n", hung);
        if (hung) {
            bs_start_reporting();
        }
        bs_start_step(BS_STEP_SETTINGS);
        seconds(20);  // the first look only sees that the step is new
        bs_start_step(BS_STEP_BADGE);
        seconds(strcmp(argv[1], "hang") == 0 ? 30 : 19);
        bs_start_step(BS_STEP_REPORT);
        bs_start_report();
        bs_start_step(BS_STEP_RUNNING);
        seconds(100);
        how = "running";
    }
    printf("ended: %s in step %lu\n", how, (unsigned long)bs_start.step);
    f = fopen(argv[2], "wb");
    if (f == NULL || fwrite(&bs_start, 1, sizeof(bs_start), f) != sizeof(bs_start) || fclose(f) != 0) {
        return 2;
    }
    return 0;
}

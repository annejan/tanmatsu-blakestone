// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: MIT
#pragma once
// What main/start.c needs of ESP-IDF, for tests/start on a PC.
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#define RTC_NOINIT_ATTR
#define SOC_IROM_LOW 0x40000000u
#define ESP_OK       0
#define ESP_LOGW(tag, ...) (printf("W %s: ", tag), printf(__VA_ARGS__), printf("\n"))
typedef struct { uint32_t mepc, ra; } RvExcFrame;
typedef void* TaskHandle_t;
typedef void* esp_timer_handle_t;
typedef struct { void (*callback)(void*); const char* name; } esp_timer_create_args_t;
typedef struct { uint8_t app_elf_sha256[32]; } esp_app_desc_t;
const esp_app_desc_t* esp_app_get_description(void);
TaskHandle_t xTaskGetCurrentTaskHandle(void);
int  eTaskGetState(TaskHandle_t task);
bool esp_ptr_byte_accessible(const void* p);
int  esp_timer_create(const esp_timer_create_args_t* args, esp_timer_handle_t* timer);
int  esp_timer_start_periodic(esp_timer_handle_t timer, uint64_t us);
int  esp_timer_stop(esp_timer_handle_t timer);
int  esp_timer_delete(esp_timer_handle_t timer);
void esp_restart(void);
void bsp_device_restart_to_launcher(void);

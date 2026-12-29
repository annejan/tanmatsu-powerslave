// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// What the port's files (components/exhumed/port) take from ESP-IDF and from
// the port kit, for a PC. The headers next to this one only include it.
// host.cpp has the functions.

#pragma once

#include <malloc.h>
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __cplusplus
extern "C" {
#endif

typedef int esp_err_t;
#define ESP_OK 0
static inline const char* esp_err_to_name(esp_err_t e) { return e == ESP_OK ? "ESP_OK" : "an error"; }

#define IRAM_ATTR

#define ESP_LOGI(tag, format, ...) host_log('I', tag, format, ##__VA_ARGS__)
#define ESP_LOGW(tag, format, ...) host_log('W', tag, format, ##__VA_ARGS__)
#define ESP_LOGE(tag, format, ...) host_log('E', tag, format, ##__VA_ARGS__)
void host_log(char level, const char* tag, const char* format, ...) __attribute__((format(printf, 3, 4)));

#define MALLOC_CAP_INTERNAL 1
#define MALLOC_CAP_SPIRAM   2
#define MALLOC_CAP_8BIT     4
#define MALLOC_CAP_DMA      8
static inline void* heap_caps_malloc(size_t n, uint32_t caps) { (void)caps; return malloc(n); }
static inline void* heap_caps_realloc(void* p, size_t n, uint32_t caps) { (void)caps; return realloc(p, n); }
static inline void* heap_caps_aligned_alloc(size_t a, size_t n, uint32_t caps) { (void)caps; return memalign(a, n); }
static inline void* heap_caps_aligned_calloc(size_t a, size_t n, size_t s, uint32_t caps)
{
    (void)caps;
    void* p = memalign(a, n * s);
    return p != NULL ? memset(p, 0, n * s) : NULL;
}
static inline void heap_caps_free(void* p) { free(p); }
static inline size_t heap_caps_get_free_size(uint32_t caps) { (void)caps; return 16u << 20; }

// Tasks: coroutines on one thread, with a clock of their own that stands
// still while the code runs, but for a few microseconds at each look at it.
typedef int      BaseType_t;
typedef uint32_t TickType_t;
typedef struct host_task* TaskHandle_t;
typedef struct host_lock* SemaphoreHandle_t;
#define pdPASS          1
#define pdTRUE          1
#define portMAX_DELAY   0xffffffffu
#define pdMS_TO_TICKS(ms) ((TickType_t)(ms))
int64_t           esp_timer_get_time(void);
void              vTaskDelay(TickType_t ticks);
void              vTaskDelete(TaskHandle_t task);
BaseType_t        xTaskCreatePinnedToCore(void (*code)(void*), const char* name, uint32_t stack, void* arg, int priority,
                                          TaskHandle_t* out, int core);
uint32_t          ulTaskNotifyTake(BaseType_t clear, TickType_t ticks);
void              xTaskNotifyGive(TaskHandle_t task);
SemaphoreHandle_t xSemaphoreCreateRecursiveMutex(void);
#define xSemaphoreCreateMutex          xSemaphoreCreateRecursiveMutex
#define xSemaphoreTakeRecursive        xSemaphoreTake
#define xSemaphoreGiveRecursive        xSemaphoreGive
BaseType_t        xSemaphoreTake(SemaphoreHandle_t lock, TickType_t ticks);
void              xSemaphoreGive(SemaphoreHandle_t lock);

void bsp_device_restart_to_launcher(void);

// The port kit
#define TPK_AUDIO_SAMPLE_RATE 44100
typedef void (*tpk_audio_fill_cb_t)(int16_t* samples, int frames);
esp_err_t tpk_audio_start(tpk_audio_fill_cb_t fill);
void      tpk_audio_stop(void);
void      tpk_audio_set_volume(int percent);

static inline void tpk_crashlog_progress(void) {}
static inline void tpk_sdlog_stop(void) {}

esp_err_t tpk_display_init(size_t width, size_t height);
esp_err_t tpk_display_set_picture_size(size_t width, size_t height);
uint16_t* tpk_display_alloc_buffer(size_t width, size_t height);
void      tpk_display_present_async(const uint16_t* picture);
bool      tpk_display_picture_busy(const uint16_t* picture);
void      tpk_display_present_wait(void);
bool      tpk_display_present_wait_ms(uint32_t ms);

#ifdef __cplusplus
}
#endif

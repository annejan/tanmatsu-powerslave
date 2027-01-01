// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// PowerSlave (PCExhumed) for the Tanmatsu: brings up the badge, reports a
// crash of the previous run, looks for the game data on the SD card and hands
// over to the engine (components/exhumed). From tanmatsu-blood's main.c.
//
// The order is the port kit's (examples/minimal/main/main.c): the crash
// record first, then the SD log, the build stamp and the report. A run after
// a crash only reports it and goes back to the launcher.

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "bsp/device.h"
#include "bsp/display.h"
#include "bsp/input.h"
#include "bsp/storage.h"
#include "esp_app_desc.h"
#include "esp_heap_caps.h"
#include "esp_lcd_mipi_dsi.h"
#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "ps_tanmatsu.h"
#include "nvs_flash.h"
#include "pax_gfx.h"
#include "tpk_audio.h"
#include "tpk_crashlog.h"
#include "tpk_sdlog.h"
#include "unscii_16.h"

static const char TAG[] = "main";

#define MARGIN 32  // 46 letters on a line

// The letters twice as large: 16 dots wide, 32 high.
static void draw_text(pax_buf_t* fb, pax_col_t color, int x, int y, const char* text) {
    int left = x;
    for (; *text != 0; text++) {
        if (*text == '\n') {
            left = x;
            y += 32;
            continue;
        }
        const unsigned letter = (unsigned char)*text - 32u;
        for (int row = 0; letter < 95 && row < 16; row++) {
            for (int col = 0; col < 8; col++) {
                if (unscii_16[letter][row] & (0x80 >> col)) {
                    pax_simple_rect(fb, color, left + col * 2, y + row * 2, 2, 2);
                }
            }
        }
        left += 16;
    }
}

static bool panel_pixels;  // screen_begin() draws in the driver's memory

// A picture as large as the panel, turned the way the panel is, with the
// title on it. Only before the game owns the display.
static bool screen_begin(pax_buf_t* fb, size_t* h_res, size_t* v_res) {
    bsp_display_color_format_t format = 0;
    bsp_display_endianness_t   endian = 0;
    if (bsp_display_get_parameters(h_res, v_res, &format, &endian) != ESP_OK) {
        return false;
    }
    // Our own memory: when pax finds none, it frees the pax_buf_t itself,
    // which is on the stack here.
    const size_t bytes  = (*h_res * *v_res * 2 + 63) & ~(size_t)63;
    void*        pixels = heap_caps_aligned_calloc(64, 1, bytes, MALLOC_CAP_SPIRAM);
    if (pixels == NULL) {
        // The game ran out of memory: draw in the panel's own picture.
        esp_lcd_panel_handle_t panel = NULL;
        if (bsp_display_get_panel(&panel) != ESP_OK || esp_lcd_dpi_panel_get_frame_buffer(panel, 1, &pixels) != ESP_OK) {
            return false;
        }
        panel_pixels = true;
    }
    pax_buf_init(fb, pixels, *h_res, *v_res, PAX_BUF_16_565RGB);
    pax_buf_reversed(fb, endian == BSP_DISPLAY_ENDIAN_BIG);
    switch (bsp_display_get_default_rotation()) {
        case BSP_DISPLAY_ROTATION_90:
            pax_buf_set_orientation(fb, PAX_O_ROT_CCW);
            break;
        case BSP_DISPLAY_ROTATION_180:
            pax_buf_set_orientation(fb, PAX_O_ROT_HALF);
            break;
        case BSP_DISPLAY_ROTATION_270:
            pax_buf_set_orientation(fb, PAX_O_ROT_CW);
            break;
        default:
            break;
    }
    pax_background(fb, 0xFF000000);
    draw_text(fb, 0xFFE0B040, MARGIN, 32, "PowerSlave");
    return true;
}

static void screen_end(pax_buf_t* fb, size_t h_res, size_t v_res, const char* footer) {
    draw_text(fb, 0xFFA0A0A0, MARGIN, (int)pax_buf_get_height(fb) - 64, footer);
    bsp_display_blit(0, 0, h_res, v_res, pax_buf_get_pixels(fb));
    bsp_display_wait(UINT32_MAX);
    void* pixels = (void*)pax_buf_get_pixels(fb);
    pax_buf_destroy(fb);
    if (!panel_pixels) {
        heap_caps_free(pixels);
    }
    panel_pixels = false;
}

static void show_screen(const char* message, const char* footer) {
    pax_buf_t fb    = {0};
    size_t    h_res = 0, v_res = 0;
    if (screen_begin(&fb, &h_res, &v_res)) {
        draw_text(&fb, 0xFFFFFFFF, MARGIN, 96, message);
        screen_end(&fb, h_res, v_res, footer);
    }
}

// A test run has nobody to press the key.
#ifdef PS_RELEASE
#define MESSAGE_TIME portMAX_DELAY
#else
#define MESSAGE_TIME pdMS_TO_TICKS(60000)
#endif

// Shows a message until a key goes down, then returns to the launcher.
static void fatal_message(const char* message) {
    ESP_LOGE(TAG, "%s", message);
    tpk_sdlog_flush();
    show_screen(message, "Press a key to go back to the launcher");
    QueueHandle_t queue = NULL;
    if (bsp_input_get_queue(&queue) == ESP_OK) {
        // A key that was down when the game stopped is released about now:
        // that is not an answer. A mouse sends no scancodes.
        vTaskDelay(pdMS_TO_TICKS(500));
        xQueueReset(queue);
        bsp_input_event_t event;
        while (xQueueReceive(queue, &event, MESSAGE_TIME) == pdTRUE) {
            if (event.type == INPUT_EVENT_TYPE_SCANCODE &&
                (event.args_scancode.scancode & BSP_INPUT_SCANCODE_RELEASE_MODIFIER) == 0) {
                break;
            }
        }
    }
    tpk_sdlog_stop();
    bsp_device_restart_to_launcher();
}

// The BSP owns the SD card. A card that was busy in the launcher a moment ago
// can need a second try.
static esp_err_t mount_sd_card(void) {
    esp_err_t err = ESP_FAIL;
    for (int attempt = 0; attempt < 3; attempt++) {
        // The engine keeps STUFF.DAT open, next to it a track, the film, a save
        // and the log.
        err = bsp_storage_mount_advanced(BSP_STORAGE_TYPE_SDCARD, PS_SD_MOUNT, 32, false);
        if (err == ESP_OK) {
            return ESP_OK;
        }
        ESP_LOGW(TAG, "SD mount attempt %d failed: %s", attempt + 1, esp_err_to_name(err));
        vTaskDelay(pdMS_TO_TICKS(300));
    }
    return err;
}

static bool exists(const char* path) {
    struct stat st;
    return stat(path, &st) == 0;
}

void app_main(void) {
    const bool crashed = tpk_crashlog_pending();

    // Never erase NVS here: the launcher's settings (WiFi) live in it.
    nvs_flash_init();

    const bsp_configuration_t bsp_configuration = {
        .display =
            {
                .requested_color_format = BSP_DISPLAY_COLOR_FORMAT_16_565RGB,
                .num_fbs                = 2,  // the PPA draws into one while the other is on screen
            },
    };
    esp_err_t res = bsp_device_initialize(&bsp_configuration);
    if (res != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize the BSP: %s", esp_err_to_name(res));
        bsp_device_restart_to_launcher();
        return;
    }

    // The volume that the player set in the launcher. The keys change it for
    // as long as the game runs.
    tpk_audio_set_volume(tpk_audio_launcher_volume());

    if (mount_sd_card() != ESP_OK) {
        if (crashed) {
            bsp_device_restart_to_launcher();
        }
        fatal_message("No SD card found.\n\n"
                      "Copy the files of the DOS game PowerSlave to\n"
                      "the folder " PS_FOLDER " on the SD card.");
        return;
    }

    mkdir(PS_GAME_DIR, 0777);
#ifndef PS_RELEASE
    // No serial console on the Tanmatsu: the log goes to the card.
    tpk_sdlog_start(PS_GAME_DIR "/powerslave-log.txt", PS_GAME_DIR "/powerslave-log.old.txt");
#endif
    esp_log_level_set("BADGE_HID_HOST", ESP_LOG_WARN);

    // The build stamp changes at every link: it names the build of this log.
    const esp_app_desc_t* app = esp_app_get_description();
    char                  elf[17];
    esp_app_get_elf_sha256(elf, sizeof(elf));
    ESP_LOGI(TAG, "PowerSlave for Tanmatsu %s, ELF %s", app->version, elf);

    // A crash early in start-up must not take its own report with it. The
    // release build has no log: there the file is all that is left.
    tpk_crashlog_report_file(PS_GAME_DIR "/crash.txt");
    tpk_sdlog_flush();
    if (crashed) {
        // This run only reports the crash of the previous one.
        tpk_sdlog_stop();
        bsp_device_restart_to_launcher();
        return;
    }

#ifndef PS_RELEASE
    // Before anything that waits for a key.
    ps_autorun_read();
#endif

    // The one file that the game cannot do without. FAT does not tell upper
    // case from lower case.
    if (!exists(PS_GAME_DIR "/STUFF.DAT")) {
        fatal_message("Not found: STUFF.DAT\n\n"
                      "Copy the files of the DOS game PowerSlave to\n"
                      "the folder " PS_FOLDER " on the SD card.\n\n"
                      "In the Steam release they are in the folder\n"
                      "PowerslaveCE/PWRSLAVE.");
        return;
    }

    show_screen("Loading...", "Power button: leave the game");
    tpk_sdlog_flush();
    ps_tanmatsu_start(fatal_message);
}

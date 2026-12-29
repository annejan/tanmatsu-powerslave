// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A test run with nobody at the badge (debug builds only). The file
// /sd/powerslave/autorun.txt holds:
//
//   line 1   options for the engine, such as "-1" (the first level, without
//            the title), or "-" for none; "crc" only logs the CRC-32 of
//            the game's files, to compare them after an upload
//   line 2   the seconds until the app leaves, counted from its start
//   others   "<seconds> <what>", counted from the engine's first picture:
//            a key's name     tap it (0.1 s)
//            <key> down, up   hold it, let it go
//            pad-<button>     the same on a gamepad: pad-a, pad-start ...
//            lx, ly, rx, ry <-100 to 100>, lt, rt <0 or 100>
//                             its sticks and triggers, until the next one
//            mouse-left, mouse-right, mouse-middle
//                             the same with a button of a mouse
//            mousex, mousey <steps>, wheel <steps>
//            type <text>      a key for each character, "_" for a space
//            power            the power button
//            shot             write the engine's picture to shotNN.bmp
//            volume <0-100>
//
// The file is renamed before the run, so a crash cannot start it again.
// The console then says "AUTORUN done" when everything is on the card.

#ifndef PS_RELEASE

#include <atomic>
#include <ctype.h>
#include <dirent.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "ps_tanmatsu.h"
#include "bsp/device.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "tpk_audio.h"
#include "tpk_sdlog.h"

static char const TAG[] = "autorun";

#define SCRIPT   PS_GAME_DIR "/autorun.txt"
#define DONE     PS_GAME_DIR "/autorun-done.txt"
#define GRACE_MS 20000  // for the way out, before the badge is restarted without it

struct step_t
{
    float   at;
    uint8_t code;  // 0: not a key
    int8_t  action;  // 0 tap, 1 down, 2 up, 3 shot, 4 volume, 5 stick, 6 power, 7 mouse, 8 text
    int8_t  pad;     // the bit of a gamepad button (32 and up: of the mouse), or the axis; -1: a key
    int8_t  value;
    char    text[16];
};

static struct
{
    char const* name;
    uint8_t     code;
} const keys[] = {
    {"esc", 0x01},   {"enter", 0x1c}, {"space", 0x39}, {"tab", 0x0f},   {"up", 0xc8},    {"down", 0xd0}, {"left", 0xcb},
    {"right", 0xcd}, {"ctrl", 0x1d},  {"fire", 0x9d},  {"alt", 0x38},   {"shift", 0x2a}, {"f1", 0x3b},   {"f2", 0x3c},
    {"f3", 0x3d},    {"f4", 0x3e},    {"f5", 0x3f},    {"f6", 0x40},    {"f9", 0x43},    {"a", 0x1e},    {"c", 0x2e},
    {"d", 0x20},     {"s", 0x1f},     {"w", 0x11},     {"y", 0x15},     {"n", 0x31},     {"1", 0x02},    {"2", 0x03},
    {"3", 0x04},     {"4", 0x05},   {"e", 0x12},     {"x", 0x2d},     {"l", 0x26},     {"v", 0x2f},    {"m", 0x32},
    {"q", 0x10},     {"5", 0x06},   {"pgup", 0xc9},  {"back", 0x0e},
};

#define MAX_STEPS 192
#define MAX_ARGS  8

static step_t              steps[MAX_STEPS];
static int                 step_count;
static unsigned            run_seconds;
static char                options[96];
static char const*         arguments[MAX_ARGS + 1];
static bool                active;
static std::atomic<int64_t> first_picture{0};
static std::atomic_bool    shot_wanted{false};

// SDL's order, as ps_pad_t
static char const* const pad_buttons[15] = {"a",  "b",  "x",  "y",  "back", "guide", "start", "l3",
                                            "r3", "l1", "r1", "up", "down", "left",  "right"};
static char const* const pad_axes[6]     = {"lx", "ly", "rx", "ry", "lt", "rt"};
static char const* const mouse_names[3]  = {"left", "right", "middle"};
static ps_pad_t          pad;

static void press(step_t const& s, bool down)
{
    if (s.pad < 0)
        return ps_input_inject(s.code, down);
    if (s.pad >= 32)
    {
        static uint8_t held;
        held = down ? held | 1u << (s.pad - 32) : held & ~(1u << (s.pad - 32));
        return ps_input_inject_mouse(0, 0, 0, held);
    }
    if (down)
        pad.buttons |= 1u << s.pad;
    else
        pad.buttons &= ~(1u << s.pad);
    ps_input_inject_pad(&pad);
}

static void parse_step(char* line)
{
    char  what[16] = "", how[16] = "";
    float at;
    if (step_count >= MAX_STEPS || sscanf(line, "%f %15s %15s", &at, what, how) < 2)
        return;
    step_t step = {at, 0, 0, -1, 0, ""};
    if (strcasecmp(what, "shot") == 0)
        step.action = 3;
    else if (strcasecmp(what, "volume") == 0)
    {
        step.action = 4;
        step.value  = (int8_t)atoi(how);
    }
    else if (strcasecmp(what, "type") == 0)
    {
        step.action = 8;
        memcpy(step.text, how, sizeof(step.text));
    }
    else if (strcasecmp(what, "power") == 0)
        step.action = 6;
    else if (strcasecmp(what, "mousex") == 0 || strcasecmp(what, "mousey") == 0 || strcasecmp(what, "wheel") == 0)
    {
        step.action = 7;
        step.pad    = what[0] == 'w' ? 2 : what[5] == 'y' ? 1 : 0;
        step.value  = (int8_t)atoi(how);
    }
    else
    {
        for (int i = 0; i < 6; i++)
            if (strcasecmp(pad_axes[i], what) == 0)
            {
                step.action = 5;
                step.pad    = (int8_t)i;
                step.value  = (int8_t)atoi(how);
                steps[step_count++] = step;
                return;
            }
        for (int i = 0; i < 15; i++)
            if (strncasecmp(what, "pad-", 4) == 0 && strcasecmp(pad_buttons[i], what + 4) == 0)
                step.pad = (int8_t)i;
        for (int i = 0; i < 3; i++)
            if (strncasecmp(what, "mouse-", 6) == 0 && strcasecmp(mouse_names[i], what + 6) == 0)
                step.pad = (int8_t)(32 + i);
        for (auto const& k : keys)
            if (strcasecmp(k.name, what) == 0)
                step.code = k.code;
        if (step.code == 0 && step.pad < 0)
        {
            ESP_LOGW(TAG, "Unknown step: %s", what);
            return;
        }
        step.action = strcasecmp(how, "down") == 0 ? 1 : strcasecmp(how, "up") == 0 ? 2 : 0;
    }
    steps[step_count++] = step;
}

// The clock is a task of its own, so that a hang in the engine or a message
// that waits for a key does not keep the badge.
static void clock_task(void*)
{
    vTaskDelay(pdMS_TO_TICKS(run_seconds * 1000));
    ESP_LOGI(TAG, "AUTORUN time is over");
    ps_tanmatsu_leave();
    vTaskDelay(pdMS_TO_TICKS(GRACE_MS));
    ESP_LOGE(TAG, "AUTORUN the way out hangs");
    vTaskDelay(pdMS_TO_TICKS(1500));  // for the log's own task
    bsp_device_restart_to_launcher();
    for (;;)
        vTaskDelay(portMAX_DELAY);
}

static void type(char const* text)
{
    static char const    letters[] = "1234567890-=\1\1qwertyuiop[]\1\1asdfghjkl;'`\1\1zxcvbnm,./";
    for (; *text != 0; text++)
    {
        char const*   at   = strchr(letters, tolower(*text));
        uint8_t const code = *text == '_' ? 0x39 : at != nullptr ? (uint8_t)(at - letters + 2) : 0;
        ps_input_inject(code, true);
        vTaskDelay(pdMS_TO_TICKS(60));
        ps_input_inject(code, false);
        vTaskDelay(pdMS_TO_TICKS(60));
    }
}

static void script_task(void*)
{
    while (first_picture == 0)
        vTaskDelay(pdMS_TO_TICKS(20));
    for (int i = 0; i < step_count; i++)
    {
        step_t const& s    = steps[i];
        int64_t const wait = first_picture + (int64_t)(s.at * 1000000) - esp_timer_get_time();
        if (wait > 0)
            vTaskDelay(pdMS_TO_TICKS(wait / 1000));
        ESP_LOGI(TAG, "AUTORUN %.1f s: code 0x%02x, pad %d, action %d, value %d", (double)s.at, s.code, s.pad, s.action, s.value);
        switch (s.action)
        {
            case 0:
                press(s, true);
                vTaskDelay(pdMS_TO_TICKS(100));
                press(s, false);
                break;
            case 1: press(s, true); break;
            case 2: press(s, false); break;
            case 3: shot_wanted = true; break;
            case 4: tpk_audio_set_volume(s.value); break;
            case 5:
                pad.axis[s.pad] = s.value * 32767 / 100;
                ps_input_inject_pad(&pad);
                break;
            case 6: ps_tanmatsu_leave(); break;
            case 8: type(s.text); break;
            case 7: ps_input_inject_mouse(s.pad == 0 ? s.value : 0, s.pad == 1 ? s.value : 0, s.pad == 2 ? s.value : 0, 0); break;
        }
    }
    vTaskDelete(nullptr);
}

// There is a script, so there may be nobody to end a normal game.
[[noreturn]] static void give_up(char const* why)
{
    ESP_LOGE(TAG, "AUTORUN failed: %s", why);
    tpk_sdlog_stop();
    vTaskDelay(pdMS_TO_TICKS(200));
    bsp_device_restart_to_launcher();
    for (;;)
        vTaskDelay(portMAX_DELAY);
}

static uint32_t crc32(uint32_t crc, uint8_t const* p, size_t n)
{
    static uint32_t table[256];
    if (table[1] == 0)
        for (uint32_t i = 0; i < 256; i++)
        {
            uint32_t v = i;
            for (int bit = 0; bit < 8; bit++)
                v = v >> 1 ^ (v & 1 ? 0xEDB88320u : 0);
            table[i] = v;
        }
    for (crc = ~crc; n > 0; n--)
        crc = crc >> 8 ^ table[(crc ^ *p++) & 0xff];
    return ~crc;
}

static void log_checksums(char const* folder)
{
    static uint8_t block[16384];
    DIR* const     dir = opendir(folder);
    if (dir == nullptr)
        return;
    while (dirent const* entry = readdir(dir))
    {
        char path[320];
        snprintf(path, sizeof(path), "%s/%s", folder, entry->d_name);
        FILE* f = entry->d_type == DT_REG ? fopen(path, "rb") : nullptr;
        if (f == nullptr)
            continue;
        uint32_t crc = 0, bytes = 0;
        while (size_t const n = fread(block, 1, sizeof(block), f))
        {
            crc = crc32(crc, block, n);
            bytes += n;
            vTaskDelay(1);
        }
        bool const failed = ferror(f);
        fclose(f);
        ESP_LOGI(TAG, "AUTORUN crc32 %08x, %u bytes: %s%s", (unsigned)crc, (unsigned)bytes, entry->d_name, failed ? ", read error" : "");
    }
    closedir(dir);
}

extern "C" bool ps_autorun_read(void)
{
    FILE* f = fopen(SCRIPT, "r");
    if (f == nullptr)
        return false;
    char line[96];
    bool ok = fgets(options, sizeof(options), f) != nullptr && fgets(line, sizeof(line), f) != nullptr
              && sscanf(line, "%u", &run_seconds) == 1 && run_seconds > 0;
    while (ok && fgets(line, sizeof(line), f) != nullptr)
        parse_step(line);
    fclose(f);
    remove(DONE);
    // Without the rename a crash would start the same run for ever.
    if (rename(SCRIPT, DONE) != 0)
        ok = false;
    if (!ok)
        give_up("the script cannot be used");
    options[strcspn(options, "\r\n")] = 0;
    ESP_LOGI(TAG, "AUTORUN start: \"%s\", %u s, %d steps", options, run_seconds, step_count);
    int   count = 0;
    char* rest  = nullptr;
    for (char* word = strtok_r(options, " ", &rest); word != nullptr && count < MAX_ARGS; word = strtok_r(nullptr, " ", &rest))
    {
        if (strcmp(word, "-") != 0)
            arguments[count++] = word;
    }
    if (count > 0 && strcmp(arguments[0], "crc") == 0)
    {
        log_checksums(PS_GAME_DIR);
        log_checksums(PS_GAME_DIR "/music");
        ESP_LOGI(TAG, "AUTORUN done");
        give_up("only checksums were asked for");
    }
    if (xTaskCreatePinnedToCore(clock_task, "ps-autoclock", 4096, nullptr, 8, nullptr, 1) != pdPASS)
        give_up("no memory for its clock");
    active = true;
    xTaskCreatePinnedToCore(script_task, "ps-autorun", 4096, nullptr, 3, nullptr, 1);
    return true;
}

extern "C" bool ps_autorun_active(void) { return active; }

extern "C" char const* const* ps_autorun_arguments(void) { return arguments; }

static void put32(uint8_t* p, uint32_t v)
{
    p[0] = (uint8_t)v;
    p[1] = (uint8_t)(v >> 8);
    p[2] = (uint8_t)(v >> 16);
    p[3] = (uint8_t)(v >> 24);
}

// On the game's task, for every picture.
extern "C" void ps_autorun_picture(uint8_t const* pixels, int width, int height, uint16_t const* palette)
{
    if (!active)
        return;
    if (first_picture == 0)
    {
        first_picture = esp_timer_get_time();
        ESP_LOGI(TAG, "AUTORUN first picture, %u ms after the boot", (unsigned)(first_picture / 1000));
    }
    if (!shot_wanted.exchange(false))
        return;
    static int     number;
    static uint8_t header[54 + 1024];
    memset(header, 0, sizeof(header));
    header[0] = 'B';
    header[1] = 'M';
    put32(header + 2, sizeof(header) + width * height);
    put32(header + 10, sizeof(header));
    put32(header + 14, 40);
    put32(header + 18, width);
    put32(header + 22, (uint32_t)-height);  // from the top down
    header[26] = 1;
    header[28] = 8;
    for (int i = 0; i < 256; i++)
    {
        header[54 + i * 4]     = (uint8_t)((palette[i] & 31) << 3);
        header[54 + i * 4 + 1] = (uint8_t)(((palette[i] >> 5) & 63) << 2);
        header[54 + i * 4 + 2] = (uint8_t)((palette[i] >> 11) << 3);
    }
    char name[192];
    snprintf(name, sizeof(name), PS_GAME_DIR "/shot%02d.bmp", number++);
    FILE*      f  = fopen(name, "wb");
    bool const ok = f != nullptr && fwrite(header, sizeof(header), 1, f) == 1 && fwrite(pixels, width * height, 1, f) == 1;
    if (f != nullptr)
        fclose(f);
    ESP_LOGI(TAG, "AUTORUN %s %s", name, ok ? "written" : "failed");
}

#endif

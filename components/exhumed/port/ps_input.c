// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Keys, a USB mouse and a USB gamepad for the engine (ps_layer.cpp).
//
// The BSP's queue holds 32 events, and one key press is up to three. A
// level load would lose some, and a lost release is a key that stays down.
// A task moves them into a larger queue.
//
// The badge has no F7 to F12, Page Up and Down, Home, End, Delete, Insert,
// Pause, Caps Lock and Scroll Lock: Fn with another key sends them.

#include <string.h>

#include "badge_hid_host.h"
#include "ps_tanmatsu.h"
#include "bsp/input.h"
#include "bsp/power.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"
#include "tpk_audio.h"

static const char TAG[] = "input";

#define QUEUE_LENGTH 256

static QueueHandle_t bsp_queue, events;
static TaskHandle_t  drain_task, usb_task;
static volatile bool stopping;
static volatile bool overflowed;

// Engine scan codes that the badge's keys send with Fn.
static const struct {
    uint8_t key, with_fn;
} fn_keys[] = {
    {0x3b, 0x41},  // F1: F7
    {0x3c, 0x42},  // F2: F8
    {0x3d, 0x43},  // F3: F9
    {0x3e, 0x44},  // F4: F10
    {0x3f, 0x57},  // F5: F11
    {0x40, 0x58},  // F6: F12, a screenshot
    {0xc8, 0xc9},  // Up: Page Up, look up
    {0xd0, 0xd1},  // Down: Page Down, look down
    {0xcb, 0xc7},  // Left: Home, look straight ahead
    {0xcd, 0xcf},  // Right: End
    {0x0c, 0x4a},  // -: keypad -, a smaller view
    {0x0d, 0x4e},  // =: keypad +, a larger view
    {0x0e, 0xd3},  // Backspace: Delete, aim down
    {0x0f, 0xd2},  // Tab: Insert, aim up
    {0x19, 0x59},  // P: Pause
    {0x2e, 0x3a},  // C: Caps Lock, always run
};

#define KEY_F     0x21
#define KEY_FN    0x55
#define KEY_SPACE 0x39

// The codes that the left and right space bars play as: Right Ctrl (fire)
// and E (open) in the engine's default keys.
#define KEY_LEFT_BAR  0x9d
#define KEY_RIGHT_BAR 0x12

static bool    fn_held;
static uint8_t sent[256];  // what a key sent when it went down

static void send(uint8_t code, bool down, ps_bar_t bar)
{
    const ps_event_t ev = {.code = code, .bar = (uint8_t)bar, .down = down};
    if (xQueueSend(events, &ev, 0) != pdTRUE) {
        overflowed = true;
    }
}

// A BSP scan code as the engine counts them. 0: not for the engine.
static uint8_t engine_code(uint32_t sc)
{
    if ((sc & 0xff00) == 0xe000) {
        switch (sc) {
            case BSP_INPUT_SCANCODE_ESCAPED_KPMINUS:  // the BSP's name for the keypad's slash
            case BSP_INPUT_SCANCODE_ESCAPED_GREY_KPSLASH:
                return 0xb5;
            case BSP_INPUT_SCANCODE_ESCAPED_KPENTER:
            case BSP_INPUT_SCANCODE_ESCAPED_RCTRL:
            case BSP_INPUT_SCANCODE_ESCAPED_RALT:
            case BSP_INPUT_SCANCODE_ESCAPED_GREY_HOME:
            case BSP_INPUT_SCANCODE_ESCAPED_GREY_UP:
            case BSP_INPUT_SCANCODE_ESCAPED_GREY_PGUP:
            case BSP_INPUT_SCANCODE_ESCAPED_GREY_LEFT:
            case BSP_INPUT_SCANCODE_ESCAPED_GREY_RIGHT:
            case BSP_INPUT_SCANCODE_ESCAPED_GREY_END:
            case BSP_INPUT_SCANCODE_ESCAPED_GREY_DOWN:
            case BSP_INPUT_SCANCODE_ESCAPED_GREY_PGDN:
            case BSP_INPUT_SCANCODE_ESCAPED_GREY_INSERT:
            case BSP_INPUT_SCANCODE_ESCAPED_GREY_DEL:
                return (uint8_t)((sc & 0x7f) | 0x80);
            default:
                return 0;
        }
    }
    return sc < 0x59 ? (uint8_t)sc : 0;
}

static void handle_scancode(uint32_t raw)
{
    const bool    down = (raw & BSP_INPUT_SCANCODE_RELEASE_MODIFIER) == 0;
    const uint8_t code = engine_code(raw & ~(uint32_t)BSP_INPUT_SCANCODE_RELEASE_MODIFIER);
    if (code == KEY_FN) {
        fn_held = down;
        return;
    }
    // The three space bars share one scan code: handle_navigation().
    if (code == 0 || code == KEY_SPACE) {
        return;
    }
    if (!down) {
        if (sent[code] != 0) {
            send(sent[code], false, PS_BAR_NONE);
            sent[code] = 0;
        }
        return;
    }
    uint8_t out = code;
    if (fn_held) {
        if (code == KEY_F) {
            ps_video_toggle_fps();
            return;
        }
        for (size_t i = 0; i < sizeof(fn_keys) / sizeof(fn_keys[0]); i++) {
            if (fn_keys[i].key == code) {
                out = fn_keys[i].with_fn;
                break;
            }
        }
    }
    if (sent[code] != 0 && sent[code] != out) {
        send(sent[code], false, PS_BAR_NONE);
    }
    sent[code] = out;
    send(out, true, PS_BAR_NONE);
}

static void handle_navigation(const bsp_input_event_args_navigation_t* nav)
{
    switch (nav->key) {
        case BSP_INPUT_NAVIGATION_KEY_SPACE_L:
            send(KEY_LEFT_BAR, nav->state, PS_BAR_LEFT);
            break;
        case BSP_INPUT_NAVIGATION_KEY_SPACE_M:
            send(KEY_SPACE, nav->state, PS_BAR_NONE);
            break;
        case BSP_INPUT_NAVIGATION_KEY_SPACE_R:
            send(KEY_RIGHT_BAR, nav->state, PS_BAR_RIGHT);
            break;
        case BSP_INPUT_NAVIGATION_KEY_VOLUME_UP:
            if (nav->state) {
                tpk_audio_set_volume(tpk_audio_get_volume() + 5);
            }
            break;
        case BSP_INPUT_NAVIGATION_KEY_VOLUME_DOWN:
            if (nav->state) {
                tpk_audio_set_volume(tpk_audio_get_volume() - 5);
            }
            break;
        default:
            break;
    }
}

// The gamepad

static portMUX_TYPE  pad_lock = portMUX_INITIALIZER_UNLOCKED;
static volatile bool pad_seen;
static ps_pad_t      pad_now;

// A trigger is a switch for the engine: its default settings have no dead
// zone for these two axes, so any other value than 0 fires.
#define TRIGGER_ON 64

static void take_pad(ps_pad_t now)
{
    taskENTER_CRITICAL(&pad_lock);
    now.pressed = pad_now.pressed | (now.buttons & ~pad_now.buttons);
    pad_now     = now;
    pad_seen    = true;
    taskEXIT_CRITICAL(&pad_lock);
}

static void sample_pad(void)
{
    static uint32_t   last_sequence;
    badge_hid_state_t st;
    badge_hid_get_state(&st);
    if (st.sequence == last_sequence) {
        return;
    }
    last_sequence = st.sequence;

    ps_pad_t now = {0};
    // Not st.device_connected: it goes when any one of the devices goes.
    if (st.gamepad_seen && st.gamepad.valid) {
        const gamepad_report_t* g = &st.gamepad;
        now.axis[0]               = (g->lx - 128) * 256;
        now.axis[1]               = (g->ly - 128) * 256;
        now.axis[2]               = (g->rx - 128) * 256;
        now.axis[3]               = (g->ry - 128) * 256;
        now.axis[4]               = g->lt >= TRIGGER_ON || g->buttons.l2 ? 32767 : 0;
        now.axis[5]               = g->rt >= TRIGGER_ON || g->buttons.r2 ? 32767 : 0;
        const bool on[]           = {g->buttons.a,      g->buttons.b,    g->buttons.x,     g->buttons.y,  g->buttons.select,
                                     g->buttons.home,   g->buttons.start, g->buttons.l3,   g->buttons.r3, g->buttons.l1,
                                     g->buttons.r1,     g->dpad_up,      g->dpad_down,     g->dpad_left,  g->dpad_right};
        for (size_t i = 0; i < sizeof(on) / sizeof(on[0]); i++) {
            now.buttons |= on[i] ? 1u << i : 0;
        }
    } else if (!pad_seen) {
        return;
    }
    take_pad(now);
}

void ps_input_inject_pad(const ps_pad_t* pad) { take_pad(*pad); }

bool ps_pad_poll(ps_pad_t* pad)
{
    if (!pad_seen) {
        return false;
    }
    taskENTER_CRITICAL(&pad_lock);
    *pad            = pad_now;
    pad_now.pressed = 0;
    taskEXIT_CRITICAL(&pad_lock);
    return true;
}

// The mouse

#ifndef PS_RELEASE
static volatile int     fake_dx, fake_dy, fake_wheel;
static volatile uint8_t fake_buttons, fake_clicked;
static volatile bool    fake_mouse;

void ps_input_inject_mouse(int dx, int dy, int wheel, uint8_t buttons)
{
    fake_dx += dx;
    fake_dy += dy;
    fake_wheel += wheel;
    fake_clicked |= buttons & ~fake_buttons;
    fake_buttons = buttons;
    fake_mouse   = true;
}
#endif

bool ps_mouse_move(int* dx, int* dy)
{
#ifndef PS_RELEASE
    if (fake_mouse) {
        *dx     = fake_dx;
        *dy     = fake_dy;
        fake_dx = fake_dy = 0;
        return *dx != 0 || *dy != 0;
    }
#endif
    static int     last_x, last_y;
    static int64_t last_call;
    badge_hid_state_t st;
    badge_hid_get_state(&st);
    if (!st.mouse_seen) {
        return false;
    }
    const int64_t now = esp_timer_get_time();
    *dx               = st.mouse_x - last_x;
    *dy               = st.mouse_y - last_y;
    last_x            = st.mouse_x;
    last_y            = st.mouse_y;
    // What the hand did during a level load must not turn the player.
    if (now - last_call > 250000) {
        *dx = *dy = 0;
    }
    last_call = now;
    return *dx != 0 || *dy != 0;
}

bool ps_mouse_buttons(uint8_t* buttons, uint8_t* clicked, int* wheel)
{
#ifndef PS_RELEASE
    if (fake_mouse) {
        *buttons     = fake_buttons;
        *clicked     = fake_clicked;
        *wheel       = fake_wheel;
        fake_clicked = 0;
        fake_wheel   = 0;
        return true;
    }
#endif
    static int        last_scroll;
    badge_hid_state_t st;
    badge_hid_take_state(&st, true, false);
    if (!st.mouse_seen) {
        return false;
    }
    *buttons    = st.mouse.buttons.val & 0x1f;
    *clicked    = st.mouse_pressed & 0x1f;
    *wheel      = st.mouse_scroll - last_scroll;
    last_scroll = st.mouse_scroll;
    return true;
}

// The tasks

static void drain(void* arg)
{
    (void)arg;
    bsp_input_event_t ev;
    while (!stopping) {
        const bool got = xQueueReceive(bsp_queue, &ev, pdMS_TO_TICKS(10)) == pdTRUE;
        sample_pad();
        if (!got) {
            continue;
        }
        switch (ev.type) {
            case INPUT_EVENT_TYPE_SCANCODE:
                handle_scancode(ev.args_scancode.scancode);
                break;
            case INPUT_EVENT_TYPE_NAVIGATION:
                handle_navigation(&ev.args_navigation);
                break;
            case INPUT_EVENT_TYPE_ACTION:
                if (ev.args_action.type == BSP_INPUT_ACTION_TYPE_POWER_BUTTON && ev.args_action.state) {
                    ps_tanmatsu_leave();
                }
                break;
            default:
                break;
        }
    }
    drain_task = NULL;
    vTaskDelete(NULL);
}

// The USB host waits for the game's first seconds: it takes internal RAM
// and time that the start needs.
static void start_usb(void* arg)
{
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(3000));
    if (!stopping) {
        esp_log_level_set("BADGE_HID_HOST", ESP_LOG_WARN);  // it logs every report of a gamepad
        const esp_err_t boost = bsp_power_set_usb_host_boost_enabled(true);
        const esp_err_t res   = badge_hid_init(bsp_queue);
        ESP_LOGI(TAG, "USB keyboard, mouse and gamepad: power %s, host %s", esp_err_to_name(boost), esp_err_to_name(res));
    }
    usb_task = NULL;
    vTaskDelete(NULL);
}

void ps_input_start(void)
{
    if (events != NULL) {
        return;
    }
    events = xQueueCreate(QUEUE_LENGTH, sizeof(ps_event_t));
    if (events == NULL || bsp_input_get_queue(&bsp_queue) != ESP_OK) {
        ESP_LOGE(TAG, "No input queue");
        return;
    }
    // The BSP reads the keyboard on a task of a low priority: with a game
    // that never waits on the same core, keys come late.
    char name[configMAX_TASK_NAME_LEN];
    strlcpy(name, "Tanmatsu coprocessor interrupt task", sizeof(name));
    TaskHandle_t keyboard = xTaskGetHandle(name);
    if (keyboard != NULL) {
        vTaskPrioritySet(keyboard, 7);
    } else {
        ESP_LOGW(TAG, "The keyboard's task was not found");
    }
    xQueueReset(bsp_queue);
    xTaskCreatePinnedToCore(drain, "ps-input", 4096, NULL, 6, &drain_task, 1);
}

void ps_input_start_usb(void)
{
    static bool done;
    if (!done && bsp_queue != NULL) {
        done = true;
        xTaskCreatePinnedToCore(start_usb, "ps-usb", 4096, NULL, 3, &usb_task, 1);
    }
}

void ps_input_stop(void)
{
    stopping = true;
    for (int i = 0; i < 50 && drain_task != NULL; i++) {
        vTaskDelay(pdMS_TO_TICKS(10));
    }
    if (badge_hid_deinit() == ESP_OK) {
        bsp_power_set_usb_host_boost_enabled(false);
    }
}

bool ps_input_poll(ps_event_t* event) { return events != NULL && xQueueReceive(events, event, 0) == pdTRUE; }

void ps_input_inject(uint8_t code, bool down)
{
    if (events != NULL) {
        send(code, down, PS_BAR_NONE);
    }
}

bool ps_input_overflowed(void)
{
    const bool was = overflowed;
    overflowed     = false;
    return was;
}

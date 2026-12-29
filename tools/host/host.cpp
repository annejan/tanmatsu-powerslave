// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// PowerSlave on a PC with the badge's own sources, no window and no speaker.
// The test script is the badge's (port/ps_autorun.cpp): autorun.txt in the
// data folder, pictures as shotNN.bmp, the sound in sound.wav.
//
// A second of the game takes as long as the PC needs for it: the clock is
// counted here, so a run is the same every time.

#include <stdarg.h>
#include <time.h>
#include <ucontext.h>
#include <unistd.h>

#include "compat.h"
#include "baselayer.h"
#include "log.h"

#include "host.h"
#include "ps_tanmatsu.h"

#include <deque>
#include <vector>

// Tasks and the clock

struct host_task
{
    ucontext_t context;
    int64_t    wake;  // INT64_MAX: only a notification wakes it
    void (*code)(void*);
    void*       arg;
    char const* name;
    uint32_t    notified;
    bool        done;
};
struct host_lock
{
    host_task* owner;
    int        depth;
};

static int64_t                  now;
static std::vector<host_task*>* tasks;
static host_task                game;
static host_task*               current = &game;

static std::vector<host_task*>& all(void)
{
    if (tasks == nullptr)
    {
        tasks = new std::vector<host_task*>;
        tasks->push_back(&game);
    }
    return *tasks;
}

// On to the task that is due first.
static void run_next(void)
{
    host_task* best = nullptr;
    for (auto t : all())
        if (!t->done && (best == nullptr || t->wake < best->wake))
            best = t;
    if (best->wake == INT64_MAX)
    {
        fprintf(stderr, "host: every task waits\n");
        _exit(3);
    }
    if (best->wake > now)
        now = best->wake;
    host_task* const from = current;
    if (best == from)
        return;
    current = best;
    swapcontext(&from->context, &best->context);
}

static void wait_until(int64_t when)
{
    current->wake = when;
    run_next();
}

extern "C" int64_t esp_timer_get_time(void)
{
    now += 2;
    for (auto t : all())
        if (t != current && !t->done && t->wake <= now)
        {
            wait_until(now);
            break;
        }
    return now;
}

extern "C" void vTaskDelay(TickType_t ticks) { wait_until(ticks == portMAX_DELAY ? INT64_MAX : now + ticks * 1000LL); }

extern "C" void vTaskDelete(TaskHandle_t)
{
    current->done = true;
    current->wake = INT64_MAX;
    run_next();
}

static void task_main(void)
{
    current->code(current->arg);
    vTaskDelete(nullptr);
}

extern "C" BaseType_t xTaskCreatePinnedToCore(void (*code)(void*), char const* name, uint32_t, void* arg, int, TaskHandle_t* out, int)
{
    auto t = new host_task{};
    getcontext(&t->context);
    t->context.uc_stack.ss_size = 1 << 20;
    t->context.uc_stack.ss_sp   = malloc(1 << 20);
    t->code                     = code;
    t->arg                      = arg;
    t->name                     = name;
    t->wake                     = now;
    makecontext(&t->context, task_main, 0);
    all().push_back(t);
    if (out != nullptr)
        *out = t;
    return pdPASS;
}

extern "C" uint32_t ulTaskNotifyTake(BaseType_t, TickType_t ticks)
{
    if (current->notified == 0)
        vTaskDelay(ticks);
    uint32_t const n  = current->notified;
    current->notified = 0;
    return n;
}

extern "C" void xTaskNotifyGive(TaskHandle_t t)
{
    t->notified++;
    if (t->wake > now)
        t->wake = now;
}

extern "C" SemaphoreHandle_t xSemaphoreCreateRecursiveMutex(void) { return new host_lock{}; }
extern "C" BaseType_t        xSemaphoreTake(SemaphoreHandle_t l, TickType_t)
{
    while (l->owner != nullptr && l->owner != current)
        vTaskDelay(1);
    l->owner = current;
    l->depth++;
    return pdTRUE;
}
extern "C" void xSemaphoreGive(SemaphoreHandle_t l)
{
    if (--l->depth == 0)
        l->owner = nullptr;
}

extern "C" void ps_gettime(struct timespec* ts)
{
    int64_t const t = esp_timer_get_time();
    ts->tv_sec      = t / 1000000;
    ts->tv_nsec     = t % 1000000 * 1000;
}

extern "C" void host_log(char level, char const* tag, char const* format, ...)
{
    va_list va;
    va_start(va, format);
    printf("%c (%lld) %s: ", level, (long long)(now / 1000), tag);
    vprintf(format, va);
    printf("\n");
    fflush(stdout);
    va_end(va);
}

// Sound: 10 ms at a time, all of it in a WAV file

static tpk_audio_fill_cb_t fill;
static FILE*               wav;
static uint32_t            wav_bytes;

static void write_header(void)
{
    uint32_t const h[11] = {0x46464952, 36 + wav_bytes, 0x45564157, 0x20746d66, 16, 0x00020001, 44100, 176400, 0x00100004, 0x61746164, wav_bytes};
    fseek(wav, 0, SEEK_SET);
    fwrite(h, sizeof(h), 1, wav);
    fseek(wav, 0, SEEK_END);
}

static void audio_task(void*)
{
    for (;;)
    {
        static int16_t block[2 * 441];
        if (fill != nullptr)
        {
            // An even number of frames: 440, then 442.
            static int turn;
            static int16_t rest[2 * 442];
            int const n = (turn ^= 1) ? 440 : 442;
            fill(rest, n);
            wav_bytes += (uint32_t)fwrite(rest, 1, n * 4, wav);
        }
        (void)block;
        vTaskDelay(10);
    }
}

extern "C" esp_err_t tpk_audio_start(tpk_audio_fill_cb_t f)
{
    fill = f;
    wav  = fopen("sound.wav", "wb");
    write_header();
    return xTaskCreatePinnedToCore(audio_task, "audio", 0, nullptr, 0, nullptr, 0) == pdPASS ? ESP_OK : -1;
}
extern "C" void tpk_audio_stop(void) { fill = nullptr; }
extern "C" void tpk_audio_set_volume(int) {}

// The picture: 8 ms of work, and the panel takes it at once

extern "C" esp_err_t tpk_display_init(size_t, size_t) { return ESP_OK; }
extern "C" esp_err_t tpk_display_set_picture_size(size_t, size_t) { return ESP_OK; }
extern "C" uint16_t* tpk_display_alloc_buffer(size_t w, size_t h) { return (uint16_t*)memalign(128, w * h * 2); }
extern "C" void      tpk_display_present_async(uint16_t const*) { wait_until(now + 8000); }
extern "C" bool      tpk_display_picture_busy(uint16_t const*) { return false; }
extern "C" void      tpk_display_present_wait(void) {}
extern "C" bool      tpk_display_present_wait_ms(uint32_t) { return true; }

// Input: only what the script sends

static std::deque<ps_event_t>* events;
static ps_pad_t                pad;
static bool                    pad_seen, mouse_seen;
static int                     mouse_dx, mouse_dy, mouse_wheel;
static uint8_t                 mouse_down, mouse_clicked;

extern "C" void ps_input_start(void) {}
extern "C" void ps_input_start_usb(void) {}
extern "C" void ps_input_inject(uint8_t code, bool down)
{
    if (events == nullptr)
        events = new std::deque<ps_event_t>;
    events->push_back({code, PS_BAR_NONE, down});
}
extern "C" bool ps_input_poll(ps_event_t* ev)
{
    if (events == nullptr || events->empty())
        return false;
    *ev = events->front();
    events->pop_front();
    return true;
}
extern "C" bool ps_input_overflowed(void) { return false; }
extern "C" void ps_input_inject_pad(ps_pad_t const* p)
{
    uint32_t const pressed = pad.pressed | (p->buttons & ~pad.buttons);
    pad                    = *p;
    pad.pressed            = pressed;
    pad_seen               = true;
}
extern "C" bool ps_pad_poll(ps_pad_t* p)
{
    *p          = pad;
    pad.pressed = 0;
    return pad_seen;
}
extern "C" void ps_input_inject_mouse(int dx, int dy, int wheel, uint8_t buttons)
{
    mouse_dx += dx;
    mouse_dy += dy;
    mouse_wheel += wheel;
    mouse_clicked |= buttons & ~mouse_down;
    mouse_down = buttons;
    mouse_seen = true;
}
extern "C" bool ps_mouse_move(int* dx, int* dy)
{
    *dx      = mouse_dx;
    *dy      = mouse_dy;
    mouse_dx = mouse_dy = 0;
    return *dx != 0 || *dy != 0;
}
extern "C" bool ps_mouse_buttons(uint8_t* down, uint8_t* clicked, int* wheel)
{
    *down         = mouse_down;
    *clicked      = mouse_clicked;
    *wheel        = mouse_wheel;
    mouse_clicked = 0;
    mouse_wheel   = 0;
    return mouse_seen;
}

// The way in and out (port/ps_tanmatsu.cpp)

static bool leaving;

[[noreturn]] static void finish(int status)
{
    fill = nullptr;
    if (wav != nullptr)
    {
        write_header();
        fclose(wav);
    }
    printf("host: the end after %.1f s\n", (double)now / 1e6);
    fflush(nullptr);
    _exit(status);
}

extern "C" void ps_tanmatsu_quit(void) { finish(0); }
extern "C" void ps_tanmatsu_fatal(char const* message)
{
    printf("host: fatal: %s\n", message);
    finish(2);
}
extern "C" bool ps_tanmatsu_leaving(void) { return leaving; }
extern "C" void ps_tanmatsu_leave(void) { leaving = true; }
extern "C" void bsp_device_restart_to_launcher(void)
{
    printf("host: the way out hangs\n");
    finish(4);
}
extern "C" void __wrap_exit(int status)
{
    printf("host: exit(%d)\n", status);
    finish(status);
}

int app_main(int argc, char const* const* argv);

#undef main
int main(void)
{
    if (chdir(PS_GAME_DIR) != 0 || !ps_autorun_read())
    {
        fprintf(stderr, "host: no autorun.txt in " PS_GAME_DIR "\n");
        return 1;
    }
    char const* argv[16] = {"pcexhumed", "-usecwd", "-nosetup"};
    int         argc     = 3;
    for (char const* const* a = ps_autorun_arguments(); *a != nullptr; ++a)
        argv[argc++] = *a;
    ps_video_reserve();
    engineSetupAllocator();
    char** log_argv = const_cast<char**>(argv);
    int    log_argc = argc;
    engineSetupLogging(log_argc, log_argv);
    app_main(argc, argv);
    finish(0);
}

// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Starts Hexen II on its own task and gives it a way out: the main() of the
// engine's sys_unix.c, as a task.

#include "quakedef.h"
#include "bgmusic.h"
#include "debuglog.h"

#include "h2_tanmatsu.h"

#include "h2_files.h"

#include <stdarg.h>
#include <stdatomic.h>
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "bsp/device.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_pm.h"
#include "esp_system.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/idf_additions.h"
#include "freertos/task.h"
#include "sdkconfig.h"

#include "tpk_crashlog.h"
#include "tpk_display.h"
#include "tpk_sdlog.h"
#include "usb_mouse.h"


static const char TAG[] = "hexen2";

// As the Quake port. The stack lives in PSRAM.
#define GAME_STACK_SIZE (256 * 1024)

// How long the game gets to stop after the power button.
#define LEAVE_TIMEOUT_MS 5000

static TaskHandle_t game_handle;
static void (*show_error)(const char* message);

// Set by the power button, seen by the game task between two frames.
static atomic_bool leave_asked;
// True from the moment the game is on its way out.
static atomic_bool exiting;

static void alloc_failed(size_t size, uint32_t caps, const char* function) {
    static int64_t window_start;
    static int     lines;
    const int64_t  now = esp_timer_get_time();
    if (now - window_start > 1000000) {
        window_start = now;
        lines        = 0;
    }
    if (++lines > 5) {
        return;  // at most 5 lines a second
    }
    ESP_LOGW(TAG, "Allocation of %u bytes (caps 0x%x) failed in %s; internal %u free (largest %u), PSRAM %u free",
             (unsigned)size, (unsigned)caps, function ? function : "?",
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
             (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM));
}

#ifndef H2_RELEASE
static void heartbeat_task(void* arg) {
    (void)arg;
    for (;;) {
        vTaskDelay(pdMS_TO_TICKS(2000));
        ESP_LOGI(TAG, "alive: internal %u free (largest %u), PSRAM %u free (largest %u), game stack %u bytes left",
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_INTERNAL),
                 (unsigned)heap_caps_get_free_size(MALLOC_CAP_SPIRAM),
                 (unsigned)heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM),
                 game_handle ? (unsigned)uxTaskGetStackHighWaterMark(game_handle) : 0u);
        h2_files_log();
        tpk_sdlog_sync();
    }
}
#endif

// The player asked to leave: as the console's "quit" does, without the
// question. Host_Shutdown() in Sys_Quit() writes config.cfg.
static void leave_now(void) {
    ESP_LOGI(TAG, "Leaving: writing config.cfg");
    atomic_store(&exiting, true);
    CL_Disconnect();
    Host_ShutdownServer(false);
    Sys_Quit();
}

// The engine's heap: the hunk, the zone and the cache are all in it. On the
// PC the engine asks for 32 MB; the largest levels load in 14 MB there, with
// 64-bit pointers (SCOUT.md). The badge has 32 MB of PSRAM for everything.
#define HEAP_WANTED  (20 * 1024 * 1024)
#define HEAP_MINIMUM (12 * 1024 * 1024)
// What stays free in PSRAM next to the heap: the three pictures, the 8-bit
// picture, the FAT's buffers and what the BSP asks for later (USB).
#define HEAP_LEAVE (2 * 1024 * 1024)

static quakeparms_t parms;
static char         basedir[] = H2_DATA_DIR;

// A test with nobody at the badge: H2_DATA_DIR/autorun.txt holds a number of
// seconds and arguments for the engine ("90 +timedemo bench"). The game
// leaves as with the power button after that time. The file is removed when
// it is read, so a test that crashes does not run twice. Debug builds only.
#ifndef H2_RELEASE
static char autorun[256];
static int  autorun_seconds;

static void autorun_task(void* arg) {
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(autorun_seconds * 1000));
    ESP_LOGI(TAG, "AUTORUN done after %d s", autorun_seconds);
    h2_tanmatsu_leave();
    vTaskDelete(NULL);
}

static int read_autorun(char** argv, int argc, int max) {
    FILE* f = fopen(H2_DATA_DIR "/autorun.txt", "r");
    if (f == NULL) {
        return argc;
    }
    const size_t n = fread(autorun, 1, sizeof(autorun) - 1, f);
    autorun[n]     = '\0';
    fclose(f);
    remove(H2_DATA_DIR "/autorun.txt");
    ESP_LOGI(TAG, "AUTORUN %s", autorun);
    char* save  = NULL;
    char* token = strtok_r(autorun, " \r\n", &save);
    if (token != NULL) {
        autorun_seconds = atoi(token);
        while ((token = strtok_r(NULL, " \r\n", &save)) != NULL && argc < max) {
            argv[argc++] = token;
        }
    }
    if (autorun_seconds > 0) {
        xTaskCreatePinnedToCore(autorun_task, "h2-autorun", 4096, NULL, 3, NULL, 1);
    }
    return argc;
}
#endif

static void game_task(void* arg) {
    (void)arg;
    static char* argv[24];
    int          argc = 0;
    argv[argc++]      = "hexen2";
#ifndef H2_RELEASE
    argc = read_autorun(argv, argc, 23);
#endif
    argv[argc]        = NULL;

    memset(&parms, 0, sizeof(parms));
    // One folder for the game's files and the player's: config.cfg and the
    // saved games go to data1/, next to the PAK files.
    parms.basedir = basedir;
    parms.userdir = basedir;
    parms.argc    = argc;
    parms.argv    = argv;
    host_parms    = &parms;

    const size_t largest = heap_caps_get_largest_free_block(MALLOC_CAP_SPIRAM);
    size_t       size    = largest > HEAP_LEAVE ? largest - HEAP_LEAVE : 0;
    if (size > HEAP_WANTED) {
        size = HEAP_WANTED;
    }
    size &= ~(size_t)0xffff;
    ESP_LOGI(TAG, "Starting Hexen II, data in %s, heap %u KB (largest free PSRAM block %u KB)", H2_DATA_DIR,
             (unsigned)(size / 1024), (unsigned)(largest / 1024));
    if (size < HEAP_MINIMUM) {
        h2_tanmatsu_fatal("Not enough memory for the game.");
    }
    parms.memsize = (int)size;
    parms.membase = heap_caps_malloc(size, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (parms.membase == NULL) {
        h2_tanmatsu_fatal("Not enough memory for the game.");
    }
    tpk_sdlog_flush();

    LOG_Init(&parms);
    COM_ValidateByteorder();
    isDedicated = false;

    const int64_t start = esp_timer_get_time();
    Host_Init();
    ESP_LOGI(TAG, "Host_Init took %lld ms", (esp_timer_get_time() - start) / 1000);
    tpk_crashlog_watch();

    bool   music_chosen = false;
    struct stat st;
    const bool  first_start = stat(H2_DATA_DIR "/data1/config.cfg", &st) != 0;
    double oldtime      = Sys_DoubleTime();
    for (;;) {
        if (atomic_load(&leave_asked)) {
            leave_now();
        }
        const double newtime = Sys_DoubleTime();
        Host_Frame((float)(newtime - oldtime));
        oldtime = newtime;
        if (!music_chosen) {
            // The first frame has run hexen.rc and config.cfg. The engine's
            // default music is the CD, which the badge does not have: the
            // MIDI music takes its place, once at each start. "none" in the
            // Options menu stays.
            music_chosen = true;
            if (q_strcasecmp(bgmtype.string, "cd") == 0) {
                Cvar_Set("bgmtype", "midi");
                if (cl.midi_name[0] != '\0') {
                    BGM_PlayMIDIorMusic(cl.midi_name);
                }
            }
            // The game's default.cfg has the music volume at 0. On a card
            // with no settings of its own yet, the music is on.
            if (first_start) {
                Cvar_Set("bgmvolume", "1");
            }
        }
    }
}

void h2_tanmatsu_start(void (*show_error_function)(const char* message)) {
    show_error = show_error_function;
#if CONFIG_PM_ENABLE
    // A game wants the CPU at full speed all the time, not scaled down
    // whenever a core idles.
    static esp_pm_lock_handle_t pm_lock;
    if (esp_pm_lock_create(ESP_PM_CPU_FREQ_MAX, 0, "hexen2", &pm_lock) == ESP_OK) {
        esp_pm_lock_acquire(pm_lock);
    }
#endif
    heap_caps_register_failed_alloc_callback(alloc_failed);
    BaseType_t res = xTaskCreatePinnedToCoreWithCaps(game_task, "h2-game", GAME_STACK_SIZE, NULL, 5, &game_handle, 0,
                                                     MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (res != pdPASS) {
        h2_tanmatsu_fatal("Not enough memory to start the game.");
    }
    usb_mouse_start();
#ifndef H2_RELEASE
    xTaskCreatePinnedToCore(heartbeat_task, "h2-heartbeat", 3072, NULL, 2, NULL, 1);
#endif
}

void h2_tanmatsu_quit(void) {
    // Two tasks can get here at the same moment: the game that stops, and
    // the power button's timer. Only the first one does the work.
    static atomic_flag quitting = ATOMIC_FLAG_INIT;
    if (atomic_flag_test_and_set(&quitting)) {
        for (;;) {
            vTaskDelay(portMAX_DELAY);
        }
    }
    ESP_LOGI(TAG, "Quitting to the launcher");
    // No sound while the launcher starts, and the last picture on the
    // panel before the restart.
    h2_snd_stop();
    tpk_display_present_wait_ms(500);
    tpk_sdlog_stop();
    bsp_device_restart_to_launcher();
    for (;;) {
        vTaskDelay(portMAX_DELAY);
    }
}

void h2_tanmatsu_fatal(const char* message) {
    static atomic_flag once = ATOMIC_FLAG_INIT;
    if (atomic_flag_test_and_set(&once)) {
        h2_tanmatsu_quit();  // an error while showing an error
    }
    atomic_store(&exiting, true);
    ESP_LOGE(TAG, "The game stops: %s", message);
    h2_snd_stop();
    tpk_sdlog_flush();
    // Let the picture that is on its way to the panel get there first.
    tpk_display_present_wait_ms(500);
    vTaskDelay(pdMS_TO_TICKS(100));
    if (show_error != NULL) {
        // show_error reads the BSP's queue and waits for a key itself. The
        // player may read for longer than the stall detector's 30 s.
        tpk_crashlog_pause(true);
        h2_input_stop();
        show_error(message);
    }
    h2_tanmatsu_quit();
}

static void leave_task(void* arg) {
    (void)arg;
    vTaskDelay(pdMS_TO_TICKS(LEAVE_TIMEOUT_MS));
    if (!atomic_load(&exiting)) {
        ESP_LOGW(TAG, "The game did not stop in %d ms", LEAVE_TIMEOUT_MS);
        h2_tanmatsu_quit();
    }
    vTaskDelete(NULL);
}

void h2_tanmatsu_leave(void) {
    static atomic_flag asked = ATOMIC_FLAG_INIT;
    if (atomic_flag_test_and_set(&asked)) {
        h2_tanmatsu_quit();
    }
    ESP_LOGI(TAG, "Power button: asking the game to stop");
    atomic_store(&leave_asked, true);
    // Without the task a second press still works.
    xTaskCreatePinnedToCore(leave_task, "h2-leave", 4096, NULL, 7, NULL, 1);
}

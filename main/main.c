// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Hexen II for Tanmatsu: brings up the badge, finds the game data on the SD
// card and hands over to the game (components/hexen2).

#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include "autorun.h"
#include "bsp/device.h"
#include "bsp/display.h"
#include "bsp/input.h"
#include "bsp/storage.h"
#include "tpk_crashlog.h"
#include "esp_log.h"
#include "esp_system.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "nvs_flash.h"
#include "pax_fonts.h"
#include "pax_gfx.h"
#include "pax_text.h"
#include "tpk_audio.h"
#include "tpk_sdlog.h"
#include "h2_tanmatsu.h"
#include "usb_mouse.h"
#include "usb_pad.h"

static char const TAG[] = "main";

// Makes a picture as large as the panel, turned the way the panel is, with
// the title on it. Only used before the engine owns the display.
static bool screen_begin(pax_buf_t* fb, size_t* h_res, size_t* v_res) {
    bsp_display_color_format_t format = 0;
    bsp_display_endianness_t   endian = 0;
    if (bsp_display_get_parameters(h_res, v_res, &format, &endian) != ESP_OK) {
        return false;
    }
    if (!pax_buf_init(fb, NULL, *h_res, *v_res, PAX_BUF_16_565RGB)) {
        return false;
    }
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
    pax_draw_text(fb, 0xFFFFA020, pax_font_sky_mono, 24, 48, 40, "Hexen II");
    return true;
}

// Puts the picture on the panel. The engine does not clear the panel, so
// the screen stays up until the game draws its first picture.
static void screen_end(pax_buf_t* fb, size_t h_res, size_t v_res, const char* footer) {
    pax_draw_text(fb, 0xFFA0A0A0, pax_font_sky_mono, 16, 48, pax_buf_get_height(fb) - 56, footer);
    bsp_display_blit(0, 0, h_res, v_res, pax_buf_get_pixels(fb));
    // The panel driver copies the picture after the call: wait for that
    // before the picture goes away.
    bsp_display_wait(UINT32_MAX);
    pax_buf_destroy(fb);
}

// Draws a screen with the title, a message and a footer.
static void show_screen(const char* message, const char* footer) {
    pax_buf_t fb    = {0};
    size_t    h_res = 0, v_res = 0;
    if (screen_begin(&fb, &h_res, &v_res)) {
        pax_draw_text(&fb, 0xFFFFFFFF, pax_font_sky_mono, 16, 48, 80, message);
        screen_end(&fb, h_res, v_res, footer);
    }
}

static bool button;
static void any_button(int key, bool down) {
    (void)key;
    button |= down;
}

// Shows a message on the panel until a key of the badge or of a USB keyboard
// is pressed, or a button of a gamepad, then returns to the launcher.
static void fatal_message(const char* message) {
    ESP_LOGE(TAG, "%s", message);
    show_screen(message, "Press any key or button to return to the launcher");

    QueueHandle_t queue = NULL;
    if (bsp_input_get_queue(&queue) == ESP_OK) {
        static const int any[PAD_BUTTONS] = {
            [PAD_A] = 1, [PAD_B] = 1, [PAD_X] = 1, [PAD_Y] = 1, [PAD_BACK] = 1, [PAD_START] = 1,
        };
        autorun_screen("message");
        // A key that was down when the game stopped is released about now:
        // that is not an answer. Every key sends a scancode when it goes down.
        vTaskDelay(pdMS_TO_TICKS(500));
        xQueueReset(queue);
        usb_pad_poll();
        usb_pad_forget();
        button = false;
        while (!button) {
            bsp_input_event_t event;
            if (xQueueReceive(queue, &event, pdMS_TO_TICKS(20)) == pdTRUE && event.type == INPUT_EVENT_TYPE_SCANCODE &&
                (event.args_scancode.scancode & BSP_INPUT_SCANCODE_RELEASE_MODIFIER) == 0) {
                break;
            }
            usb_pad_poll();
            autorun_step();
            usb_pad_keys(any, false, any_button);
        }
    }
    bsp_device_restart_to_launcher();
}

// The BSP owns the SD card. A card that was busy in the launcher a moment ago
// can need a second try.
static esp_err_t mount_sd_card(void) {
    esp_err_t err = ESP_FAIL;
    for (int attempt = 0; attempt < 3; attempt++) {
        err = bsp_storage_mount(BSP_STORAGE_TYPE_SDCARD, H2_SD_MOUNT);
        if (err == ESP_OK) {
            return ESP_OK;
        }
        ESP_LOGW(TAG, "SD mount attempt %d failed: %s", attempt + 1, esp_err_to_name(err));
        vTaskDelay(pdMS_TO_TICKS(300));
    }
    return err;
}

static bool file_exists(const char* path) {
    struct stat st;
    return stat(path, &st) == 0 && !S_ISDIR(st.st_mode);
}

void app_main(void) {
    const bool crashed = tpk_crashlog_pending();
    esp_err_t res = nvs_flash_init();
    if (res == ESP_ERR_NVS_NO_FREE_PAGES || res == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        nvs_flash_erase();
        nvs_flash_init();
    }

    const bsp_configuration_t bsp_configuration = {
        .display =
            {
                .requested_color_format = BSP_DISPLAY_COLOR_FORMAT_16_565RGB,
                .num_fbs                = 2,  // the PPA draws into one while the other is on screen
            },
    };
    res = bsp_device_initialize(&bsp_configuration);
    if (res != ESP_OK) {
        ESP_LOGE(TAG, "Failed to initialize BSP: %s", esp_err_to_name(res));
        bsp_device_restart_to_launcher();
        return;
    }

    // Each game starts as loud as the launcher is.
    tpk_audio_set_volume(tpk_audio_launcher_volume());
    // Before the first screen: a gamepad can answer that one too.
    usb_mouse_start();

    if (mount_sd_card() != ESP_OK) {
        fatal_message("No SD card found.\n\nCopy the folder data1 of Hexen II to\n" H2_FOLDER " on the SD card.");
        return;
    }

    mkdir(H2_DATA_DIR, 0777);
#ifndef H2_RELEASE
    // The P4 has no serial console on the Tanmatsu: keep the log on the card.
    tpk_sdlog_start(H2_DATA_DIR "/log.txt", H2_DATA_DIR "/log.old.txt");
    ESP_LOGI(TAG, "Hexen II for Tanmatsu starting");
#endif
    // After a crash or a stall this run only writes the report of it, to
    // crash.txt (and the log).
    tpk_crashlog_report_file(H2_DATA_DIR "/crash.txt");
    if (crashed) {
#ifndef H2_RELEASE
        tpk_sdlog_stop();
#endif
        bsp_device_restart_to_launcher();
        return;
    }
    autorun_start(H2_DATA_DIR);

    // The 1.11 game: two PAK files, and the progs that the 1.11 patch put
    // next to them.
    static const char* const needed[] = {"pak0.pak", "pak1.pak", "progs.dat", "progs2.dat", "strings.txt"};
    bool                     demo     = false;
    for (size_t i = 0; i < sizeof(needed) / sizeof(needed[0]); i++) {
        char path[96];
        snprintf(path, sizeof(path), H2_DATA_DIR "/data1/%s", needed[i]);
        if (!file_exists(path)) {
            ESP_LOGW(TAG, "%s is not on the card", path);
            if (i == 0) {
                fatal_message("Game data not found.\n\n"
                              "Copy the folder data1 of Hexen II (1.11:\n"
                              "pak0.pak, pak1.pak, progs.dat, progs2.dat\n"
                              "and strings.txt) to the folder\n" H2_FOLDER " on the SD card.");
                return;
            }
            demo = true;  // the engine says what it misses
        }
    }
    (void)demo;
    show_screen("Loading...", "Leave the game with the power button");
    ESP_LOGI(TAG, "Starting Hexen II");
#ifndef H2_RELEASE
    tpk_sdlog_flush();
#endif
    h2_tanmatsu_start(fatal_message);
}

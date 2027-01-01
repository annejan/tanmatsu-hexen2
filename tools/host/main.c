// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Hexen II on a PC with the badge's own keys, gamepad, video and script code,
// and without a window or sound: tools/host/run.sh. Each picture takes 33 ms
// on a clock of its own.

#include "quakedef.h"
#include "bgmusic.h"
#include "debuglog.h"
#include "snd_sys.h"

#include <stdbool.h>
#include <unistd.h>

#include "autorun.h"
#include "badge_hid_host.h"
#include "bsp/input.h"
#include "esp.h"
#include "h2_tanmatsu.h"
#include "tpk_display.h"
#include "usb_mouse.h"
#include "usb_pad.h"

// The clock, and what the input task does meanwhile
static int64_t now_us;
// A little more each time: NET_Connect() waits 1.5 s in a loop of its own.
int64_t esp_timer_get_time(void) { return now_us += 2; }
void    host_wait(int ms) {
    now_us += (ms < 1 ? 1 : ms) * 1000;
    usb_pad_poll();
    if (now_us > 3600 * 1000000LL) {
        printf("AUTORUN BAD: an hour went by\n");
        exit(2);
    }
}

// The BSP's queue
static bsp_input_event_t queue[64];
static int               queue_from, queue_to;
BaseType_t xQueueReceive(QueueHandle_t q, void* event, TickType_t wait) {
    (void)q, (void)wait;
    if (queue_from == queue_to) return pdFALSE;
    memcpy(event, &queue[queue_from++ % 64], sizeof queue[0]);
    return pdTRUE;
}
BaseType_t host_queue_send(const void* event) {
    memcpy(&queue[queue_to++ % 64], event, sizeof queue[0]);
    return pdTRUE;
}
esp_err_t bsp_input_get_queue(QueueHandle_t* q) { *q = (QueueHandle_t)1; return ESP_OK; }

// The panel
uint16_t* tpk_display_alloc_buffer(size_t w, size_t h) { return calloc(w * h, 2); }
esp_err_t tpk_display_init(size_t w, size_t h) { (void)w, (void)h; return ESP_OK; }
bool      tpk_display_picture_busy(const uint16_t* picture) { (void)picture; return false; }
void      tpk_display_present_async(const uint16_t* picture) { (void)picture; }
void      tpk_display_present_wait(void) {}
bool      tpk_display_present_wait_ms(uint32_t ms) { (void)ms; return true; }
void      tpk_crashlog_progress(void) {}

// No sound, no mouse, and a pad only from the script
static qboolean no_sound(dma_t* dma) { (void)dma; return false; }
static int      no_position(void) { return 0; }
static void     nothing(void) {}
static char         name[] = "none";
static snd_driver_t none = {no_sound, nothing, no_position, nothing, nothing, nothing, nothing, name, SNDDRV_ID_NULL, false, NULL};
void     S_DriversInit(void) {}
void     S_GetDriverList(snd_driver_t** p) { *p = &none; }
void     S_GetNullDriver(snd_driver_t** p) { *p = &none; }
qboolean MIDI_Init(void) { return false; }
void     MIDI_Cleanup(void) {}
void     tpk_audio_set_volume(int percent) { (void)percent; }
int      tpk_audio_get_volume(void) { return 0; }
bool     usb_mouse_poll(int* dx, int* dy, int* wheel, uint8_t* buttons) { (void)dx, (void)dy, (void)wheel, (void)buttons; return false; }
void     badge_hid_get_state(badge_hid_state_t* out) { memset(out, 0, sizeof *out); }

// The ways out
static bool leave;
void h2_tanmatsu_leave(void) { leave = true; }
void h2_tanmatsu_quit(void) { autorun_done(); exit(0); }
void h2_tanmatsu_fatal(const char* message) { printf("AUTORUN BAD: the game stops: %s\n", message); exit(1); }

int main(int argc, char** argv) {
    static quakeparms_t parms;
    static char*        args[24] = {"hexen2"};
    int                 n = 1;
    for (int i = 2; i < argc && n < 23; i++) args[n++] = argv[i];
    setvbuf(stdout, NULL, _IOLBF, 0);
    host_wait(1000);
    autorun_start(argv[1]);
    parms.basedir = parms.userdir = argv[1];
    parms.argc    = n;
    parms.argv    = args;
    parms.memsize = 20 * 1024 * 1024;
    parms.membase = malloc(parms.memsize);
    host_parms    = &parms;
    LOG_Init(&parms);
    COM_ValidateByteorder();
    Host_Init();
    while (!leave) {
        host_wait(33);
        Host_Frame(0.033f);
    }
    CL_Disconnect();
    Host_ShutdownServer(false);
    Sys_Quit();
}

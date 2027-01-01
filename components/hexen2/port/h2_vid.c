// SPDX-FileCopyrightText: 1996-1997 Id Software, Inc.
// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Hexen II's video driver for the Tanmatsu. It takes the place of the
// engine's vid_sdl.c: the engine draws 8-bit pictures of H2_WIDTH x
// H2_HEIGHT, and this file turns each into RGB565 through the palette and
// hands it to the port kit's tpk_display, which scales it by 2 with the PPA
// and puts it on the panel.
//
// The engine draws into one 8-bit buffer. The conversion is done at once in
// VID_Update(), into one of three RGB565 pictures: the present task can hold
// one that it scales and one that waits in its mailbox, so a third is always
// free and the engine never waits for the panel.

#include "quakedef.h"
#include "d_local.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"

#include "h2_tanmatsu.h"
#include "tpk_crashlog.h"
#include "tpk_display.h"

static const char TAG[] = "h2_vid";

// What the engine's other files read from the video driver.
viddef_t       vid;  // global video state
unsigned short d_8to16table[256];
unsigned int   d_8to24table[256];
byte           globalcolormap[VID_GRADES * 256], lastglobalcolor = 0;
byte*          lastsourcecolormap = NULL;
qboolean       in_mode_set;
modestate_t    modestate     = MS_FULLDIB;
cvar_t         _enable_mouse = {"_enable_mouse", "1", CVAR_ARCHIVE};

static byte*     frame;        // what the engine draws, 8 bits a pixel
#define PICTURES 3
static uint16_t* pictures[PICTURES];  // RGB565, for the panel
static int       back;                // the picture to try first
static uint16_t* shown;               // the last one
static uint16_t* lut;          // the palette as RGB565, in internal RAM
static bool      display_ready;
static bool      show_fps;
static int       fps_now, fps_count;
static int64_t   fps_second_start;

#ifndef H2_RELEASE
static int64_t stat_start;
static int     stat_frames;
static int64_t stat_convert_us, stat_present_us;
#endif

void h2_vid_toggle_fps(void) {
    show_fps = !show_fps;
}

const uint16_t* h2_vid_picture(void) {
    return shown;
}

void VID_SetPalette(const unsigned char* palette) {
    if (lut == NULL) {
        return;
    }
    for (int i = 0; i < 256; i++) {
        const unsigned r = palette[i * 3], g = palette[i * 3 + 1], b = palette[i * 3 + 2];
        lut[i]           = (uint16_t)(((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3));
    }
}

// The engine calls this for the flashes of colour: damage, a power-up,
// under water.
void VID_ShiftPalette(const unsigned char* palette) {
    VID_SetPalette(palette);
}

// The Video item of the options menu: one mode, nothing to choose.
static void menu_draw(void) {
    M_Print(8 * 8, 60, "400 x 240, scaled to the panel");
}

static void menu_key(int key) {
    (void)key;
    Cbuf_AddText("menu_options\n");
}

void VID_Init(const unsigned char* palette) {
    Cvar_RegisterVariable(&_enable_mouse);

    lut   = heap_caps_calloc(256, sizeof(uint16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    frame = heap_caps_calloc(1, H2_WIDTH * H2_HEIGHT, MALLOC_CAP_SPIRAM | MALLOC_CAP_8BIT);
    if (lut == NULL || frame == NULL) {
        Sys_Error("Not enough memory for the video buffers");
    }

    vid.maxwarpwidth  = WARP_WIDTH;
    vid.maxwarpheight = WARP_HEIGHT;
    vid.colormap      = host_colormap;
    vid.fullbright    = 256 - LittleLong(*((int*)vid.colormap + 2048));
    vid.width = vid.conwidth = H2_WIDTH;
    vid.height = vid.conheight = H2_HEIGHT;
    // The panel's pixels are square: 800x480 shows 400x240 with square
    // pixels, where a 4:3 monitor showed 320x240 that way.
    vid.aspect   = ((float)vid.height / (float)vid.width) * (400.0f / 240.0f);
    vid.numpages = 1;
    vid.buffer = vid.conbuffer = vid.direct = frame;
    vid.rowbytes = vid.conrowbytes = H2_WIDTH;

    // The z-buffer and the surface cache come from the top of the engine's
    // own heap, as in vid_sdl.c.
    const int zsize          = H2_WIDTH * H2_HEIGHT * (int)sizeof(*d_pzbuffer);
    const int surfcache_size = D_SurfaceCacheForRes(H2_WIDTH, H2_HEIGHT);
    d_pzbuffer               = (short*)Hunk_HighAllocName(zsize + surfcache_size, "video");
    D_InitCaches((byte*)d_pzbuffer + zsize, surfcache_size);

    for (int i = 0; i < PICTURES; i++) {
        pictures[i] = tpk_display_alloc_buffer(H2_WIDTH, H2_HEIGHT);
        if (pictures[i] == NULL) {
            Sys_Error("Not enough memory for the pictures");
        }
    }
    const esp_err_t res = tpk_display_init(H2_WIDTH, H2_HEIGHT);
    if (res != ESP_OK) {
        Sys_Error("The display did not start: %s", esp_err_to_name(res));
    }
    VID_SetPalette(palette);
    display_ready     = true;
    vid.recalc_refdef = 1;
    vid_menudrawfn    = menu_draw;
    vid_menukeyfn     = menu_key;
    Con_SafePrintf("Video Mode: %dx%dx8, %d KB surface cache\n", H2_WIDTH, H2_HEIGHT, surfcache_size / 1024);
    ESP_LOGI(TAG, "%dx%d, surface cache %d KB", H2_WIDTH, H2_HEIGHT, surfcache_size / 1024);
}

void VID_Shutdown(void) {
    if (display_ready) {
        tpk_display_present_wait_ms(500);
    }
}

void VID_LockBuffer(void) {
    if (r_dowarp) {
        d_viewbuffer = r_warpbuffer;
        screenwidth  = WARP_WIDTH;
    } else {
        d_viewbuffer = vid.buffer;
        screenwidth  = vid.rowbytes;
    }
}

void VID_UnlockBuffer(void) {
}

// In internal RAM, so that the loop does not wait for code from the flash
// chip while the pictures push everything else out of the cache. Not inline:
// as a part of VID_Update() it would be in flash with the rest of it.
static IRAM_ATTR __attribute__((noinline)) void convert(uint16_t* out, const uint8_t* in, const uint16_t* table,
                                                        int count) {
    // Four pixels at a time: one 32-bit read and two 32-bit writes instead
    // of four of each. Both buffers are in PSRAM and start on a multiple of 4.
    for (int x = 0; x + 4 <= count; x += 4) {
        const uint32_t p = *(const uint32_t*)(in + x);
        uint32_t*      q = (uint32_t*)(out + x);
        q[0]             = table[p & 0xFF] | ((uint32_t)table[(p >> 8) & 0xFF] << 16);
        q[1]             = table[(p >> 16) & 0xFF] | ((uint32_t)table[p >> 24] << 16);
    }
}

// A 3x5 digit font for the frame rate, one bit for each pixel, top row first.
static const uint16_t digit_font[10] = {
    075557, 022222, 071747, 071717, 055711, 074717, 074757, 071111, 075757, 075717,
};

// Drawn into the RGB565 picture, so that it is not in the game's
// screenshots.
static void draw_fps(uint16_t* picture) {
    const int s = 2;
    char      text[8];
    int       len = snprintf(text, sizeof(text), "%d", fps_now);
    if (len > 4) {
        len = 4;
    }
    for (int c = 0; c < len; c++) {
        const uint16_t glyph = digit_font[text[c] - '0'];
        for (int y = 0; y < 5; y++) {
            for (int x = 0; x < 3; x++) {
                const bool     on     = (glyph >> (14 - (y * 3 + x))) & 1;
                const uint16_t colour = on ? 0xFFFF : 0;
                for (int sy = 0; sy < s; sy++) {
                    uint16_t* p = picture + (s + y * s + sy) * H2_WIDTH + s + c * 4 * s + x * s;
                    for (int sx = 0; sx < s; sx++) {
                        p[sx] = colour;
                    }
                }
            }
        }
    }
}

static void present(void) {
#ifndef H2_RELEASE
    const int64_t t0 = esp_timer_get_time();
#endif
    // A picture that the present task does not hold
    uint16_t* picture = NULL;
    for (int i = 0; i < PICTURES && picture == NULL; i++) {
        uint16_t* candidate = pictures[(back + i) % PICTURES];
        if (!tpk_display_picture_busy(candidate)) {
            picture = candidate;
            back    = (back + i + 1) % PICTURES;
        }
    }
    if (picture == NULL) {
        tpk_display_present_wait();
        picture = pictures[back];
        back    = (back + 1) % PICTURES;
    }
    convert(picture, frame, lut, H2_WIDTH * H2_HEIGHT);
    if (show_fps) {
        draw_fps(picture);
    }
#ifndef H2_RELEASE
    const int64_t t1 = esp_timer_get_time();
#endif
    // Returns at once: the newest picture wins in the present task's mailbox.
    tpk_display_present_async(picture);
    shown = picture;
    tpk_crashlog_progress();

    const int64_t now = esp_timer_get_time();
    fps_count++;
    if (now - fps_second_start >= 1000000) {
        fps_now          = (int)((fps_count * 1000000LL + 500000) / (now - fps_second_start));
        fps_count        = 0;
        fps_second_start = now;
    }
#ifndef H2_RELEASE
    // The frame rate in the log every 5 s, and where a frame's time goes.
    stat_frames++;
    stat_convert_us += t1 - t0;
    stat_present_us += now - t1;
    if (stat_start == 0) {
        stat_start      = now;
        stat_frames     = 0;
        stat_convert_us = 0;
        stat_present_us = 0;
    } else if (now - stat_start >= 5000000) {
        const double frame_ms = (now - stat_start) / 1000.0 / stat_frames;
        ESP_LOGI(TAG, "%.1f fps: %.1f ms a frame, %.1f game, %.1f colour conversion, %.1f waiting for the panel",
                 1000.0 / frame_ms, frame_ms, frame_ms - (stat_convert_us + stat_present_us) / 1000.0 / stat_frames,
                 stat_convert_us / 1000.0 / stat_frames, stat_present_us / 1000.0 / stat_frames);
        stat_start      = now;
        stat_frames     = 0;
        stat_convert_us = 0;
        stat_present_us = 0;
    }
#endif
}

void VID_Update(vrect_t* rects) {
    (void)rects;
    if (display_ready) {
        present();
    }
}

// The disc icon while the game loads: not drawn.
void D_BeginDirectRect(int x, int y, byte* pbitmap, int width, int height) {
    (void)x;
    (void)y;
    (void)pbitmap;
    (void)width;
    (void)height;
}

void D_EndDirectRect(int x, int y, int width, int height) {
    (void)x;
    (void)y;
    (void)width;
    (void)height;
}

// The progress bars while a level loads. The engine calls this many times
// for one level: a picture goes to the panel when the percentage changed.
void D_ShowLoadingSize(void) {
    static int prev_perc;
    if (!display_ready) {
        return;
    }
    int cur_perc = loading_stage * 100;
    if (total_loading_size) {
        cur_perc += current_loading_size * 100 / total_loading_size;
    }
    if (cur_perc == prev_perc) {
        return;
    }
    prev_perc = cur_perc;
    SCR_DrawLoading();
    present();
}

void VID_HandlePause(qboolean paused) {
    (void)paused;
}

void VID_ToggleFullscreen(void) {
}

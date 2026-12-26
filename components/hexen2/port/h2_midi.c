// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Hexen II's music on an emulated OPL3, as on a Sound Blaster 16 under
// Windows 95 in 1997.
//
// The music is 16 MIDI files in the PAK files (midi/*.mid). The engine's
// music code (bgmusic.c) hands a file name to a MIDI driver; this is that
// driver, in the place of midi_nul.c. libADLMIDI (components/adlmidi) reads
// the file and renders it with the DOSBox OPL3 emulator and the bank
// "The Fat Man 2op set; Win9x", the instruments of the Windows 95 FM driver.
// No files on the card for it.
//
// The port kit's audio task (core 1) asks for the music after the engine's
// sound is in its block: h2_midi_mix(), from h2_snd.c.

#include "quakedef.h"
#include "bgmusic.h"
#include "midi_drv.h"

#include <adlmidi.h>
#include <stdint.h>
#include <stdlib.h>

#include "esp_attr.h"
#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "h2_tanmatsu.h"
#include "tpk_audio.h"

static const char TAG[] = "h2_midi";

// libADLMIDI's number of the bank (banks.ini). The top-level CMakeLists.txt
// embeds only this one.
#define BANK 58

// The emulated chip renders at half the codec's rate, which halves its
// work; each frame is then doubled with interpolation.
#define SYNTH_RATE   (TPK_AUDIO_SAMPLE_RATE / 2)
#define SYNTH_FRAMES 256

// The songs peak at 4400 to 10200 of 32767 (measured on the PC), and most
// of their level is below 250 Hz, which the badge's speaker hardly plays:
// 2.5 times that at the menu's full music volume. The loudest song then
// peaks at 25500 (13573 measured on the badge in the first level's song),
// and this is the level the owner played with and called great.
#define FULL_GAIN 640  // 256 is 1.0

static SemaphoreHandle_t      lock;    // guards player
static struct ADL_MIDIPlayer* player;  // the song that plays, or NULL
static volatile bool          paused;
static volatile int           gain = FULL_GAIN;
static int16_t*               synth;  // SYNTH_FRAMES stereo frames, internal RAM
static int                    prev_l, prev_r;

#ifndef H2_RELEASE
static int64_t stat_us;
static int     stat_frames;
static int     stat_peak;  // the loudest sample that went into the mix
#endif

static inline int16_t clamp16(int v) {
    return (int16_t)(v > 32767 ? 32767 : v < -32768 ? -32768 : v);
}

// Called by the audio task with an even number of frames at the codec's
// rate: adds the music to what is in `out`.
void IRAM_ATTR h2_midi_mix(int16_t* out, int frames) {
    if (lock == NULL || paused || player == NULL) {
        return;
    }
    const int g = gain;
    xSemaphoreTake(lock, portMAX_DELAY);
    if (player != NULL) {
#ifndef H2_RELEASE
        const int64_t t0  = esp_timer_get_time();
        stat_frames      += frames;
#endif
        while (frames > 0) {
            int n = frames / 2;
            if (n > SYNTH_FRAMES) {
                n = SYNTH_FRAMES;
            }
            const int got = adl_play(player, n * 2, synth) / 2;
            if (got <= 0) {
                break;  // the song has ended (not repeating)
            }
            for (int j = 0; j < got; j++) {
                const int l = synth[2 * j], r = synth[2 * j + 1];
#ifndef H2_RELEASE
                const int a = abs((l * g) >> 8);
                if (a > stat_peak) {
                    stat_peak = a;
                }
#endif
                out[0]  = clamp16(out[0] + ((((prev_l + l) / 2) * g) >> 8));
                out[1]  = clamp16(out[1] + ((((prev_r + r) / 2) * g) >> 8));
                out[2]  = clamp16(out[2] + ((l * g) >> 8));
                out[3]  = clamp16(out[3] + ((r * g) >> 8));
                out    += 4;
                prev_l  = l;
                prev_r  = r;
            }
            frames -= got * 2;
        }
#ifndef H2_RELEASE
        stat_us += esp_timer_get_time() - t0;
        if (stat_frames >= 10 * TPK_AUDIO_SAMPLE_RATE) {
            ESP_LOGI(TAG, "OPL3 music: %d.%d%% of core 1, peak %d of 32767 in the mix",
                     (int)(stat_us * TPK_AUDIO_SAMPLE_RATE / 10000 / stat_frames),
                     (int)(stat_us * TPK_AUDIO_SAMPLE_RATE / 1000 / stat_frames % 10), stat_peak);
            stat_peak   = 0;
            stat_us     = 0;
            stat_frames = 0;
        }
#endif
    }
    xSemaphoreGive(lock);
}

static void MIDI_Stop(void** handle) {
    (void)handle;
    if (lock == NULL) {
        return;
    }
    xSemaphoreTake(lock, portMAX_DELAY);
    struct ADL_MIDIPlayer* old = player;
    player                     = NULL;
    xSemaphoreGive(lock);
    if (old != NULL) {
        adl_close(old);
    }
}

static void* MIDI_Play(const char* filename) {
    if (lock == NULL || filename == NULL || filename[0] == '\0') {
        return NULL;
    }
    MIDI_Stop(NULL);

    byte* data = FS_LoadMallocFile(filename, NULL);
    if (data == NULL) {
        Con_DPrintf("Couldn't open %s\n", filename);
        return NULL;
    }
    const size_t           size = fs_filesize;
    struct ADL_MIDIPlayer* p    = adl_init(SYNTH_RATE);
    if (p == NULL) {
        free(data);
        Con_Printf("MIDI: no memory for the synthesiser\n");
        return NULL;
    }
    // One OPL3, at the synthesiser's rate instead of the chip's own
    // 49716 Hz: less than half the work, and no resampling.
    adl_setNumChips(p, 1);
    adl_setRunAtPcmRate(p, 1);
    if (adl_setBank(p, BANK) < 0 || adl_openData(p, data, size) < 0) {
        Con_Printf("MIDI: %s: %s\n", filename, adl_errorInfo(p));
        adl_close(p);
        free(data);
        return NULL;
    }
    free(data);  // libADLMIDI keeps its own copy
    adl_setLoopEnabled(p, bgmloop ? 1 : 0);
    Con_Printf("Started midi music %s\n", filename);
    ESP_LOGI(TAG, "%s: %u bytes, %d s%s", filename, (unsigned)size, (int)adl_totalTimeLength(p),
             bgmloop ? ", repeating" : "");

    paused = false;
    xSemaphoreTake(lock, portMAX_DELAY);
    prev_l = prev_r = 0;
    player          = p;
    xSemaphoreGive(lock);
    return p;
}

// The audio task plays the song by itself.
static void MIDI_Update(void** handle) {
    (void)handle;
}

static void MIDI_Rewind(void** handle) {
    (void)handle;
    xSemaphoreTake(lock, portMAX_DELAY);
    if (player != NULL) {
        adl_positionRewind(player);
    }
    xSemaphoreGive(lock);
}

static void MIDI_Pause(void** handle) {
    (void)handle;
    paused = true;
}

static void MIDI_Resume(void** handle) {
    (void)handle;
    paused = false;
}

static void MIDI_SetVolume(void** handle, float value) {
    (void)handle;
    const float v = value < 0 ? 0 : value > 1 ? 1 : value;
    gain          = (int)(v * FULL_GAIN);
}

static qboolean MIDI_DriverInit(void);

static midi_driver_t midi_tanmatsu = {
    false,     "OPL3 (libADLMIDI) for Tanmatsu", MIDI_DriverInit, MIDI_Cleanup, MIDI_Play,
    MIDI_Update, MIDI_Rewind,                    MIDI_Stop,       MIDI_Pause,   MIDI_Resume,
    MIDI_SetVolume, NULL,
};

static qboolean MIDI_DriverInit(void) {
    return midi_tanmatsu.available;
}

qboolean MIDI_Init(void) {
    if (midi_tanmatsu.available) {
        return true;
    }
    if (safemode || COM_CheckParm("-nomidi")) {
        return false;
    }
    synth = heap_caps_malloc(SYNTH_FRAMES * 2 * sizeof(int16_t), MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
    lock  = xSemaphoreCreateMutex();
    if (synth == NULL || lock == NULL) {
        Con_Printf("MIDI_DRV: no memory\n");
        return false;
    }
    Con_Printf("MIDI_DRV: OPL3 synthesiser, %d Hz, bank %d\n", SYNTH_RATE, BANK);
    midi_tanmatsu.available = true;
    BGM_RegisterMidiDRV(&midi_tanmatsu);
    return true;
}

void MIDI_Cleanup(void) {
    MIDI_Stop(NULL);
}

// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Hexen II's sound driver for the Tanmatsu. It takes the place of the
// engine's snd_sys.c (the list of sound drivers) with a list of one.
//
// The engine mixes into a ring buffer, ahead of where the "DMA" reads
// (GetDMAPos). Here the reader is the port kit's audio task (tpk_audio):
// for each block it takes the next frames from the ring and sends them to
// the codec. 44100 Hz 16-bit stereo, the codec's own format, so the audio
// task only copies.

#include "quakedef.h"
#include "snd_sys.h"

#include <stdint.h>
#include <string.h>

#include "esp_attr.h"
#include "esp_log.h"

#include "h2_tanmatsu.h"
#include "tpk_audio.h"

static const char TAG[] = "h2_snd";

// 8192 frames is 186 ms at 44100 Hz. The engine mixes 100 ms ahead
// (_snd_mixahead), and the audio task reads 512 frames (11.6 ms) at a time.
#define RING_FRAMES 8192

// In internal RAM: the audio task reads it for every block, and the engine
// writes it every frame.
static DRAM_ATTR int16_t ring[RING_FRAMES * 2];
static volatile int      read_frame;  // where the audio task reads next
static qboolean          started;

static void fill(int16_t* out, int frames) {
    int pos = read_frame;
    for (int i = 0; i < frames; i++) {
        out[i * 2]     = ring[pos * 2];
        out[i * 2 + 1] = ring[pos * 2 + 1];
        // Played: silence, should the engine stop mixing for a while (a
        // level that loads). Otherwise the last lap of the ring plays on in
        // a loop. The engine only mixes ahead of this position.
        ring[pos * 2]     = 0;
        ring[pos * 2 + 1] = 0;
        pos               = (pos + 1) & (RING_FRAMES - 1);
    }
    read_frame = pos;
    h2_midi_mix(out, frames);
}

static qboolean S_TANMATSU_Init(dma_t* dma) {
    memset(ring, 0, sizeof(ring));
    read_frame = 0;

    memset(dma, 0, sizeof(*dma));
    shm                   = dma;
    shm->speed            = TPK_AUDIO_SAMPLE_RATE;
    shm->samplebits       = 16;
    shm->signed8          = 0;
    shm->channels         = 2;
    shm->samples          = RING_FRAMES * 2;  // in mono samples
    shm->samplepos        = 0;
    shm->submission_chunk = 1;
    shm->buffer           = (unsigned char*)ring;

    if (!started) {
        const esp_err_t res = tpk_audio_start(fill);
        if (res != ESP_OK) {
            ESP_LOGE(TAG, "No sound: %s", esp_err_to_name(res));
            shm = NULL;
            return false;
        }
        started = true;
    }
    return true;
}

// In mono samples, as the engine counts.
static int S_TANMATSU_GetDMAPos(void) {
    shm->samplepos = read_frame * 2;
    return shm->samplepos;
}

// The engine calls this when it shuts down. The audio task goes on, with
// silence, until the app stops: h2_snd_stop() ends it.
static void S_TANMATSU_Shutdown(void) {
    memset(ring, 0, sizeof(ring));
    if (shm != NULL) {
        shm->buffer = NULL;
        shm         = NULL;
    }
}

static void nothing(void) {
}

void h2_snd_stop(void) {
    if (started) {
        tpk_audio_stop();
        started = false;
    }
}

static qboolean S_NULL_Init(dma_t* dma) {
    (void)dma;
    Con_Printf("No sound\n");
    shm = NULL;
    return false;
}

static int S_NULL_GetDMAPos(void) {
    return 0;
}

static char name_null[]     = "NULL";
static char name_tanmatsu[] = "Tanmatsu I2S";

static snd_driver_t snddrv_null = {
    S_NULL_Init, nothing, S_NULL_GetDMAPos, nothing, nothing, nothing, nothing, name_null, SNDDRV_ID_NULL, false, NULL,
};

// The engine wants a known id: this driver takes SDL's.
static snd_driver_t snddrv_tanmatsu = {
    S_TANMATSU_Init, S_TANMATSU_Shutdown, S_TANMATSU_GetDMAPos, nothing, nothing, nothing,
    nothing,         name_tanmatsu,       SNDDRV_ID_SDL,        false,   &snddrv_null,
};

void S_DriversInit(void) {
    if (safemode || COM_CheckParm("-nosound") || COM_CheckParm("-s")) {
        snddrv_null.userpreferred = true;
    }
}

void S_GetDriverList(snd_driver_t** p) {
    *p = &snddrv_tanmatsu;
}

void S_GetNullDriver(snd_driver_t** p) {
    *p = &snddrv_null;
}

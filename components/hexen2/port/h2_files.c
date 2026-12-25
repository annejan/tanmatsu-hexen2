// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: BSD-2-Clause
//
// The SD card under the engine's file code, which is not changed: fopen(),
// fclose() and fread() are wrapped at the link (-Wl,--wrap, CMakeLists.txt).
//
// 1. A pool for the PAK files. The engine opens a PAK file again for every
//    file it reads from it (FS_OpenFile() in quakefs.c), a few hundred times
//    for one level. With fast seek, FatFs walks the whole cluster chain of
//    the 75 MB file at every read-only open. Here a PAK file that the engine
//    closes stays open, and the next fopen() of it gets that handle back.
//    From tanmatsu-fallout (fo_tanmatsu.cpp, __wrap_fclose()).
//
// 2. Faster big reads. The SD controller can only DMA into buffers aligned
//    to the cache line (128 bytes); for any other buffer the driver reads
//    through a 2 KB bounce buffer, four sectors per command. A read of
//    16 KB or more goes past stdio into an aligned buffer of our own, placed
//    so that the whole sectors FatFs transfers straight into it land
//    aligned, and is copied from there. From tanmatsu-lara (main/fastread.c).

#include <errno.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include <strings.h>
#include <unistd.h>

#include "esp_heap_caps.h"
#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/semphr.h"

#include "h2_files.h"

FILE*  __real_fopen(const char* path, const char* mode);
int    __real_fclose(FILE* f);
size_t __real_fread(void* ptr, size_t size, size_t count, FILE* stream);

static const char TAG[] = "h2_files";

// What the files cost, for the log (h2_files_log()).
static uint32_t stat_opens, stat_pooled, stat_big_reads;
static int64_t  stat_open_us, stat_read_us;
static uint64_t stat_read_bytes;

// The pool

#define POOL 4
static struct {
    FILE* f;
    bool  busy;
    char  path[64];
} pool[POOL];
static portMUX_TYPE pool_lock = portMUX_INITIALIZER_UNLOCKED;

static bool is_pak(const char* path, const char* mode) {
    const size_t len = strlen(path);
    return strcmp(mode, "rb") == 0 && len > 4 && len < sizeof(pool[0].path) && strcasecmp(path + len - 4, ".pak") == 0;
}

FILE* __wrap_fopen(const char* path, const char* mode) {
    const bool pak = path != NULL && mode != NULL && is_pak(path, mode);
    if (pak) {
        FILE* f = NULL;
        taskENTER_CRITICAL(&pool_lock);
        for (int i = 0; i < POOL && f == NULL; i++) {
            if (pool[i].f != NULL && !pool[i].busy && strcmp(pool[i].path, path) == 0) {
                pool[i].busy = true;
                f            = pool[i].f;
            }
        }
        taskEXIT_CRITICAL(&pool_lock);
        if (f != NULL) {
            clearerr(f);
            fseek(f, 0, SEEK_SET);
            stat_pooled++;
            return f;
        }
    }
    const int64_t t0 = esp_timer_get_time();
    FILE*         f  = __real_fopen(path, mode);
    stat_open_us += esp_timer_get_time() - t0;
    stat_opens++;
    if (f != NULL && pak) {
        // A place for it: an empty one, or that of an idle file.
        FILE* old = NULL;
        taskENTER_CRITICAL(&pool_lock);
        int place = -1;
        for (int i = 0; i < POOL && place < 0; i++) {
            if (pool[i].f == NULL) {
                place = i;
            }
        }
        for (int i = 0; i < POOL && place < 0; i++) {
            if (!pool[i].busy) {
                place = i;
                old   = pool[i].f;
            }
        }
        if (place >= 0) {
            pool[place].f    = f;
            pool[place].busy = true;
            strcpy(pool[place].path, path);
        }
        taskEXIT_CRITICAL(&pool_lock);
        if (old != NULL) {
            __real_fclose(old);
        }
    }
    return f;
}

int __wrap_fclose(FILE* f) {
    bool kept = false;
    taskENTER_CRITICAL(&pool_lock);
    for (int i = 0; i < POOL && !kept; i++) {
        if (pool[i].f == f && f != NULL) {
            pool[i].busy = false;
            kept         = true;
        }
    }
    taskEXIT_CRITICAL(&pool_lock);
    return kept ? 0 : __real_fclose(f);
}

// Big reads

#define BIG_READ     (16 * 1024)
#define BOUNCE_SIZE  (128 * 1024)
#define BOUNCE_ALIGN 128

static uint8_t*          bounce = NULL;
static SemaphoreHandle_t lock   = NULL;

// Returns SIZE_MAX when the read did not start: then stdio does it.
static size_t big_read(void* ptr, size_t want, FILE* stream) {
    long pos = ftell(stream);
    int  fd  = fileno(stream);
    if (pos < 0 || fd < 0) {
        return SIZE_MAX;
    }
    if (lseek(fd, pos, SEEK_SET) != pos) {
        ESP_LOGW(TAG, "seek to %ld for %u bytes failed (errno %d), using stdio", pos, (unsigned)want, errno);
        return SIZE_MAX;
    }
    size_t done = 0;
    while (done < want) {
        // FatFs reads up to the next sector boundary through its own cache,
        // and the whole sectors after that straight into the buffer. Sectors
        // are a multiple of 128 bytes, so starting the buffer at the file
        // position modulo 128 puts those sectors on an aligned address.
        size_t  shift = (size_t)(pos + done) % BOUNCE_ALIGN;
        size_t  n     = want - done < BOUNCE_SIZE - shift ? want - done : BOUNCE_SIZE - shift;
        ssize_t got   = read(fd, bounce + shift, n);
        if (got < 0) {
            ESP_LOGW(TAG, "read of %u bytes at %ld failed (errno %d), using stdio", (unsigned)n, pos + (long)done,
                     errno);
            fseek(stream, pos + (long)done, SEEK_SET);
            return done + __real_fread((uint8_t*)ptr + done, 1, want - done, stream);
        }
        if (got == 0) {
            break;
        }
        memcpy((uint8_t*)ptr + done, bounce + shift, got);
        done += got;
        if ((size_t)got < n) {
            break;
        }
    }
    // Put stdio where the file now is
    fseek(stream, pos + (long)done, SEEK_SET);
    return done;
}

size_t __wrap_fread(void* ptr, size_t size, size_t count, FILE* stream) {
    const int64_t t0  = esp_timer_get_time();
    size_t        res = SIZE_MAX;
    if (size != 0 && size * count >= BIG_READ) {
        if (lock == NULL) {
            // The first big read comes from the game while it starts.
            lock   = xSemaphoreCreateMutex();
            bounce = heap_caps_aligned_alloc(BOUNCE_ALIGN, BOUNCE_SIZE, MALLOC_CAP_SPIRAM | MALLOC_CAP_DMA);
        }
        if (lock != NULL && bounce != NULL && xSemaphoreTake(lock, portMAX_DELAY) == pdTRUE) {
            res = big_read(ptr, size * count, stream);
            xSemaphoreGive(lock);
        }
        if (res != SIZE_MAX) {
            stat_big_reads++;
            res /= size;
        }
    }
    if (res == SIZE_MAX) {
        res = __real_fread(ptr, size, count, stream);
    }
    stat_read_us    += esp_timer_get_time() - t0;
    stat_read_bytes += (uint64_t)res * size;
    return res;
}

void h2_files_log(void) {
    static uint32_t last_opens, last_pooled;
    static uint64_t last_bytes;
    if (stat_opens == last_opens && stat_pooled == last_pooled && stat_read_bytes == last_bytes) {
        return;
    }
    last_opens  = stat_opens;
    last_pooled = stat_pooled;
    last_bytes  = stat_read_bytes;
    ESP_LOGI(TAG, "files: %u opens in %u ms, %u from the pool; %u KB read in %u ms, %u big reads",
             (unsigned)stat_opens, (unsigned)(stat_open_us / 1000), (unsigned)stat_pooled,
             (unsigned)(stat_read_bytes / 1024), (unsigned)(stat_read_us / 1000), (unsigned)stat_big_reads);
}

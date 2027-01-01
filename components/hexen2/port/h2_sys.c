// SPDX-FileCopyrightText: 1996-1997 Id Software, Inc.
// SPDX-FileCopyrightText: 1997-1998 Raven Software Corp.
// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// Hexen II's system driver for the Tanmatsu. It takes the place of the
// engine's sys_unix.c: files on the SD card, the time from esp_timer, and
// the two ways out (Sys_Quit(), Sys_Error()) back to the launcher, with the
// reason on the panel for an error. The start of the engine and its frame
// loop are in h2_tanmatsu.c.

#include "quakedef.h"
#include "q_ctype.h"

#include <dirent.h>
#include <errno.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <time.h>
#include <unistd.h>

#include "esp_log.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "h2_tanmatsu.h"
#include "tpk_crashlog.h"

static const char TAG[] = "h2";

qboolean isDedicated;

// host.c registers these two cvars of sys_unix.c. Neither does anything
// here: the log is the terminal, and the frame loop does not sleep.
cvar_t sys_nostdout = {"sys_nostdout", "0", CVAR_NONE};
cvar_t sys_throttle = {"sys_throttle", "0.02", CVAR_ARCHIVE};

// Files

int Sys_mkdir(const char* path, qboolean crash) {
    int rc = mkdir(path, 0777);
    if (rc != 0) {
        // FAT says EEXIST for a folder that is there; a stat settles it.
        struct stat st;
        if (stat(path, &st) == 0 && S_ISDIR(st.st_mode)) {
            rc = 0;
        }
    }
    if (rc != 0 && crash) {
        rc = errno;
        Sys_Error("Unable to create directory %s: %s", path, strerror(rc));
    }
    return rc;
}

int Sys_rmdir(const char* path) {
    return rmdir(path);
}

int Sys_unlink(const char* path) {
    return unlink(path);
}

// FAT does not rename onto a file that exists.
int Sys_rename(const char* oldp, const char* newp) {
    unlink(newp);
    return rename(oldp, newp);
}

long Sys_filesize(const char* path) {
    struct stat st;
    if (stat(path, &st) != 0 || !S_ISREG(st.st_mode)) {
        return -1;
    }
    return (long)st.st_size;
}

int Sys_FileType(const char* path) {
    struct stat st;
    if (stat(path, &st) != 0) {
        return FS_ENT_NONE;
    }
    if (S_ISDIR(st.st_mode)) {
        return FS_ENT_DIRECTORY;
    }
    if (S_ISREG(st.st_mode)) {
        return FS_ENT_FILE;
    }
    return FS_ENT_NONE;
}

int Sys_CopyFile(const char* frompath, const char* topath) {
    static char buf[8192];
    FILE*       in = fopen(frompath, "rb");
    if (in == NULL) {
        Con_Printf("%s: unable to open %s\n", __thisfunc__, frompath);
        return 1;
    }
    FILE* out = fopen(topath, "wb");
    if (out == NULL) {
        Con_Printf("%s: unable to create %s\n", __thisfunc__, topath);
        fclose(in);
        return 1;
    }
    int    failed = 0;
    size_t count;
    while ((count = fread(buf, 1, sizeof(buf), in)) > 0) {
        if (fwrite(buf, 1, count, out) != count) {
            failed = 1;
            break;
        }
    }
    if (ferror(in)) {
        failed = 1;
    }
    fclose(in);
    if (fclose(out) != 0) {
        failed = 1;
    }
    return failed;
}

// Sys_FindFirstFile() and Sys_FindNextFile() return the names of the files
// in one folder that match a pattern. The engine's patterns are "*" with an
// ending ("*.gip", "*.bsp"): the match here knows '*' and '?', without
// regard to capitals, because FAT gives the names as they were written.
static DIR* finddir;
static char findpath[MAX_OSPATH];
static char findpattern[64];

static qboolean matches(const char* pattern, const char* name) {
    for (; *pattern != '\0'; pattern++, name++) {
        if (*pattern == '*') {
            pattern++;
            do {
                if (matches(pattern, name)) {
                    return true;
                }
            } while (*name++ != '\0');
            return false;
        }
        if (*name == '\0') {
            return false;
        }
        if (*pattern != '?' && q_tolower(*pattern) != q_tolower(*name)) {
            return false;
        }
    }
    return *name == '\0';
}

const char* Sys_FindNextFile(void) {
    static char    name[MAX_QPATH];
    struct dirent* entry;
    if (finddir == NULL) {
        return NULL;
    }
    while ((entry = readdir(finddir)) != NULL) {
        if (entry->d_type == DT_DIR || !matches(findpattern, entry->d_name)) {
            continue;
        }
        // The engine reads its files by small letters.
        q_strlcpy(name, entry->d_name, sizeof(name));
        q_strlwr(name);
        return name;
    }
    return NULL;
}

const char* Sys_FindFirstFile(const char* path, const char* pattern) {
    if (finddir != NULL) {
        Sys_Error("Sys_FindFirst without FindClose");
    }
    finddir = opendir(path);
    if (finddir == NULL) {
        return NULL;
    }
    q_strlcpy(findpath, path, sizeof(findpath));
    q_strlcpy(findpattern, pattern, sizeof(findpattern));
    return Sys_FindNextFile();
}

void Sys_FindClose(void) {
    if (finddir != NULL) {
        closedir(finddir);
        finddir = NULL;
    }
}

// System

void Sys_Error(const char* error, ...) {
    static char message[512];
    va_list     args;
    va_start(args, error);
    q_vsnprintf(message, sizeof(message), error, args);
    va_end(args);
    host_parms->errstate++;
    ESP_LOGE(TAG, "Sys_Error: %s", message);
    h2_tanmatsu_fatal(message);
}

// The engine's own messages (the console's text too): to the log, a line at
// a time. Capitals with the high bit are the console's coloured letters.
void Sys_PrintTerm(const char* msgtxt) {
#ifndef H2_RELEASE
    static char line[200];
    static int  len;
    for (const unsigned char* p = (const unsigned char*)msgtxt; *p != '\0'; p++) {
        const char c = (char)(*p & 0x7f);
        if (c == '\n' || len == (int)sizeof(line) - 1) {
            line[len] = '\0';
            if (len > 0) {
                ESP_LOGI(TAG, "%s", line);
            }
            len = 0;
            if (c == '\n') {
                continue;
            }
        }
        if (c >= ' ') {
            line[len++] = c;
        }
    }
#else
    (void)msgtxt;
#endif
}

void Sys_Quit(void) {
    Host_Shutdown();
    h2_tanmatsu_quit();
}

double Sys_DoubleTime(void) {
    static int64_t start;
    const int64_t  now = esp_timer_get_time();
    if (start == 0) {
        start = now;
    }
    return (double)(now - start) / 1000000.0;
}

// "mm/dd/yyyy hh:mm:ss", for the list of saved games.
char* Sys_DateTimeString(char* buf) {
    static char strbuf[24];
    if (buf == NULL) {
        buf = strbuf;
    }
    const time_t t = time(NULL);
    struct tm    l;
    localtime_r(&t, &l);
    strftime(buf, 20, "%m/%d/%Y %H:%M:%S", &l);
    return buf;
}

const char* Sys_ConsoleInput(void) {
    return NULL;
}

void Sys_Sleep(unsigned long msecs) {
    vTaskDelay(pdMS_TO_TICKS(msecs) ? pdMS_TO_TICKS(msecs) : 1);
}

void Sys_SendKeyEvents(void) {
    IN_SendKeyEvents();
    if (key_count < 0) {
        // A question with yes or no (SCR_ModalMessage()) calls this until it
        // has its answer, and shows no new pictures. The player may think for
        // longer than the stall detector waits.
        tpk_crashlog_progress();
        vTaskDelay(1);
    }
}

char* Sys_GetClipboardData(void) {
    return NULL;
}

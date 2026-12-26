// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-3.0-or-later
//
// Keyboard and mouse for Hexen II on the Tanmatsu. It takes the place of
// the engine's in_sdl.c: IN_SendKeyEvents() gives the engine the keys, and
// IN_Move() the distance a USB mouse moved.
//
// The BSP reports PC set 1 scancodes. The engine wants its own key codes:
// the small letter or sign of the key, or a K_ code. It makes capitals and
// shifted signs itself, in the console and in names.
//
// The three space bar keys, as the game's default keys:
//   left space    Ctrl: attack
//   middle space  space: jump, swim up
//   right space   Alt: strafe (the arrow keys then step sideways)
// All three can be bound to something else in Options, Customize controls.
//
// With Fn held: F1 to F6 are F7 to F12, the up and down arrows are Page Up
// and Page Down, left is Home and right is End, Backspace is Delete, Tab is
// Insert and P is Pause. Fn with F shows the frame rate. The backquote key
// opens the console, as on a PC. The volume keys change the speaker volume;
// the power button leaves the game.
//
// A USB keyboard in the USB-A port sends the same scancodes through the
// same queue. A USB mouse (usb_mouse.c) gives the distance moved, the
// buttons (MOUSE1 to MOUSE3) and the wheel (MWHEELUP, MWHEELDOWN).

#include "quakedef.h"

#include <stdbool.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>

#include "bsp/input.h"
#include "esp_timer.h"
#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "freertos/task.h"

#include "h2_tanmatsu.h"
#include "tpk_audio.h"
#include "usb_mouse.h"

// The engine's key codes for PC set 1 scancodes 0x00 to 0x58. 0: no key.
static const uint8_t set1_keys[0x59] = {
    [0x01] = K_ESCAPE,
    [0x02] = '1',
    [0x03] = '2',
    [0x04] = '3',
    [0x05] = '4',
    [0x06] = '5',
    [0x07] = '6',
    [0x08] = '7',
    [0x09] = '8',
    [0x0a] = '9',
    [0x0b] = '0',
    [0x0c] = '-',
    [0x0d] = '=',
    [0x0e] = K_BACKSPACE,
    [0x0f] = K_TAB,
    [0x10] = 'q',
    [0x11] = 'w',
    [0x12] = 'e',
    [0x13] = 'r',
    [0x14] = 't',
    [0x15] = 'y',
    [0x16] = 'u',
    [0x17] = 'i',
    [0x18] = 'o',
    [0x19] = 'p',
    [0x1a] = '[',
    [0x1b] = ']',
    [0x1c] = K_ENTER,
    [0x1d] = K_CTRL,
    [0x1e] = 'a',
    [0x1f] = 's',
    [0x20] = 'd',
    [0x21] = 'f',
    [0x22] = 'g',
    [0x23] = 'h',
    [0x24] = 'j',
    [0x25] = 'k',
    [0x26] = 'l',
    [0x27] = ';',
    [0x28] = '\'',
    [0x29] = '`',
    [0x2a] = K_SHIFT,
    [0x2b] = '\\',
    [0x2c] = 'z',
    [0x2d] = 'x',
    [0x2e] = 'c',
    [0x2f] = 'v',
    [0x30] = 'b',
    [0x31] = 'n',
    [0x32] = 'm',
    [0x33] = ',',
    [0x34] = '.',
    [0x35] = '/',
    [0x36] = K_SHIFT,
    [0x37] = '*',
    [0x38] = K_ALT,
    [0x39] = K_SPACE,
    [0x3b] = K_F1,
    [0x3c] = K_F2,
    [0x3d] = K_F3,
    [0x3e] = K_F4,
    [0x3f] = K_F5,
    [0x40] = K_F6,
    [0x41] = K_F7,
    [0x42] = K_F8,
    [0x43] = K_F9,
    [0x44] = K_F10,
    // The keypad, as its arrow keys: a USB keyboard without Num Lock.
    [0x47] = K_HOME,
    [0x48] = K_UPARROW,
    [0x49] = K_PGUP,
    [0x4a] = '-',
    [0x4b] = K_LEFTARROW,
    [0x4c] = '5',
    [0x4d] = K_RIGHTARROW,
    [0x4e] = '+',
    [0x4f] = K_END,
    [0x50] = K_DOWNARROW,
    [0x51] = K_PGDN,
    [0x52] = K_INS,
    [0x53] = K_DEL,
    [0x57] = K_F11,
    [0x58] = K_F12,
};

// The engine's key code for a BSP scancode without the release bit, or 0.
static int engine_key(uint32_t code) {
    if (code < sizeof(set1_keys)) {
        return code == BSP_INPUT_SCANCODE_FN ? 0 : set1_keys[code];
    }
    switch (code) {
        case BSP_INPUT_SCANCODE_ESCAPED_KPENTER: return K_ENTER;
        case BSP_INPUT_SCANCODE_ESCAPED_RCTRL: return K_CTRL;
        case BSP_INPUT_SCANCODE_ESCAPED_KPMINUS:  // the keypad's slash: E0 35 in set 1
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_KPSLASH: return '/';
        case BSP_INPUT_SCANCODE_ESCAPED_RALT: return K_ALT;
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_HOME: return K_HOME;
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_UP: return K_UPARROW;
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_PGUP: return K_PGUP;
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_LEFT: return K_LEFTARROW;
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_RIGHT: return K_RIGHTARROW;
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_END: return K_END;
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_DOWN: return K_DOWNARROW;
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_PGDN: return K_PGDN;
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_INSERT: return K_INS;
        case BSP_INPUT_SCANCODE_ESCAPED_GREY_DEL: return K_DEL;
        default: return 0;  // the volume keys, the media keys, the Windows keys
    }
}

// The keys that Fn changes into another.
static const struct {
    int key, with_fn;
} fn_keys[] = {
    {K_F1, K_F7},           {K_F2, K_F8},          {K_F3, K_F9},         {K_F4, K_F10},
    {K_F5, K_F11},          {K_F6, K_F12},         {K_UPARROW, K_PGUP},  {K_DOWNARROW, K_PGDN},
    {K_LEFTARROW, K_HOME},  {K_RIGHTARROW, K_END}, {K_BACKSPACE, K_DEL}, {K_TAB, K_INS},
    {'p', K_PAUSE},
};

// Key events for the engine, in the order they happened.
typedef struct {
    uint16_t key;
    bool     down;
} key_event_t;

#define PENDING_MAX 64
static key_event_t pending[PENDING_MAX];
static int         pending_head, pending_count;

static void push_key(int key, bool down) {
    if (key == 0 || pending_count == PENDING_MAX) {
        return;
    }
    pending[(pending_head + pending_count) % PENDING_MAX] = (key_event_t){(uint16_t)key, down};
    pending_count++;
}

static bool pop_key(int* down, int* key) {
    if (pending_count == 0) {
        return false;
    }
    *key         = pending[pending_head].key;
    *down        = pending[pending_head].down;
    pending_head = (pending_head + 1) % PENDING_MAX;
    pending_count--;
    return true;
}

static bool    fn_held;
static uint8_t badge_spaces;    // one bit for each of the badge's space keys that is down
static bool    usb_space_down;  // the space bar of a USB keyboard

// What each scancode sent when it went down: the release must send the same
// key, also when Fn was let go in between.
static uint16_t sent[0x100];

static uint8_t scancode_slot(uint32_t code) {
    // Set 1 codes are below 0x80; the escaped ones are 0xe0xx.
    return (uint8_t)(code < 0x80 ? code : 0x80 | (code & 0x7f));
}

static void handle_scancode(uint32_t code) {
    const bool release = (code & BSP_INPUT_SCANCODE_RELEASE_MODIFIER) != 0;
    code &= ~(uint32_t)BSP_INPUT_SCANCODE_RELEASE_MODIFIER;
    if (code == BSP_INPUT_SCANCODE_SPACE) {
        // The badge's three space keys come as navigation events, which are
        // in the queue before this scancode. A USB keyboard sends only the
        // scancode.
        if (!release && badge_spaces == 0 && !usb_space_down) {
            usb_space_down = true;
            push_key(K_SPACE, true);
        } else if (release && usb_space_down && badge_spaces == 0) {
            usb_space_down = false;
            push_key(K_SPACE, false);
        }
        return;
    }
    if (code == BSP_INPUT_SCANCODE_FN) {
        fn_held = !release;
        return;
    }
    const int key = engine_key(code);
    if (key == 0) {
        return;
    }
    const uint8_t slot = scancode_slot(code);
    if (release) {
        // A key that went down before the game started has sent nothing.
        const int out = sent[slot];
        sent[slot]    = 0;
        if (out != 0) {
            push_key(out, false);
        }
        return;
    }
    if (sent[slot] != 0) {
        return;  // key repeat: not passed on
    }
    int out = key;
    if (fn_held) {
        if (key == 'f') {
            h2_vid_toggle_fps();
            return;  // and the game does not get an F
        }
        for (size_t i = 0; i < sizeof(fn_keys) / sizeof(fn_keys[0]); i++) {
            if (fn_keys[i].key == key) {
                out = fn_keys[i].with_fn;
                break;
            }
        }
    }
    sent[slot] = (uint16_t)out;
    push_key(out, true);
}

static void badge_space(int bit, int key, bool down) {
    const bool was = (badge_spaces & bit) != 0;
    badge_spaces   = (uint8_t)(down ? (badge_spaces | bit) : (badge_spaces & ~bit));
    if (was != down) {
        push_key(key, down);
    }
}

static void handle_navigation(const bsp_input_event_args_navigation_t* nav) {
    switch (nav->key) {
        case BSP_INPUT_NAVIGATION_KEY_SPACE_L: badge_space(1, K_CTRL, nav->state); break;
        case BSP_INPUT_NAVIGATION_KEY_SPACE_M: badge_space(2, K_SPACE, nav->state); break;
        case BSP_INPUT_NAVIGATION_KEY_SPACE_R: badge_space(4, K_ALT, nav->state); break;
        case BSP_INPUT_NAVIGATION_KEY_VOLUME_UP:
        case BSP_INPUT_NAVIGATION_KEY_VOLUME_DOWN:
            if (nav->state) {
                tpk_audio_set_volume(tpk_audio_get_volume() + (nav->key == BSP_INPUT_NAVIGATION_KEY_VOLUME_UP ? 5 : -5));
            }
            break;
        default: break;  // everything else also arrives as a scancode
    }
}

// Lets go of every key. For when events were lost: the release of a key may
// be one of them.
static void release_all(void) {
    for (int slot = 0; slot < 0x100; slot++) {
        if (sent[slot] != 0) {
            push_key(sent[slot], false);
            sent[slot] = 0;
        }
    }
    if (badge_spaces & 1) push_key(K_CTRL, false);
    if (badge_spaces & 2) push_key(K_SPACE, false);
    if (badge_spaces & 4) push_key(K_ALT, false);
    if (usb_space_down) push_key(K_SPACE, false);
    badge_spaces   = 0;
    usb_space_down = false;
    fn_held        = false;
}

// The BSP's input queue has 32 places, and what does not fit is lost. The
// game only looks for input once a frame, and not at all while it loads a
// level. One key is three or four events. A lost key release is a key that
// stays down. So a task takes the events from the BSP at once, and keeps
// the ones the game wants in a queue with more room.
static QueueHandle_t bsp_queue, game_queue;
static TaskHandle_t  drain_handle;
static volatile bool stopped;
static volatile bool events_lost;

static bool power_button(const bsp_input_event_t* event) {
    return event->type == INPUT_EVENT_TYPE_ACTION &&
           event->args_action.type == BSP_INPUT_ACTION_TYPE_POWER_BUTTON && event->args_action.state;
}

static void drain_task(void* arg) {
    (void)arg;
    bsp_input_event_t event;
    for (;;) {
        if (xQueueReceive(bsp_queue, &event, portMAX_DELAY) != pdTRUE) {
            continue;
        }
        bool wanted = false;
        switch (event.type) {
            case INPUT_EVENT_TYPE_SCANCODE: wanted = true; break;
            case INPUT_EVENT_TYPE_ACTION:
                if (power_button(&event)) {
                    h2_tanmatsu_leave();
                }
                break;
            case INPUT_EVENT_TYPE_NAVIGATION:
                switch (event.args_navigation.key) {
                    case BSP_INPUT_NAVIGATION_KEY_SPACE_L:
                    case BSP_INPUT_NAVIGATION_KEY_SPACE_M:
                    case BSP_INPUT_NAVIGATION_KEY_SPACE_R:
                    case BSP_INPUT_NAVIGATION_KEY_VOLUME_UP:
                    case BSP_INPUT_NAVIGATION_KEY_VOLUME_DOWN: wanted = true; break;
                    default: break;
                }
                break;
            default: break;  // text: the engine makes it from the keys
        }
        if (wanted && xQueueSend(game_queue, &event, 0) != pdTRUE) {
            events_lost = true;
        }
    }
}

static void start_drain(void) {
    if (game_queue != NULL || stopped) {
        return;
    }
    if (bsp_input_get_queue(&bsp_queue) != ESP_OK || bsp_queue == NULL) {
        return;
    }
    xQueueReset(bsp_queue);
    game_queue = xQueueCreate(256, sizeof(bsp_input_event_t));
    if (game_queue == NULL) {
        game_queue = bsp_queue;  // no memory: read the BSP's queue
        return;
    }
    if (xTaskCreatePinnedToCore(drain_task, "h2-input", 4096, NULL, 6, &drain_handle, 1) != pdPASS) {
        drain_handle = NULL;
        vQueueDelete(game_queue);
        game_queue = bsp_queue;
    }
}

void h2_input_stop(void) {
    stopped = true;
    if (drain_handle != NULL && drain_handle != xTaskGetCurrentTaskHandle()) {
        vTaskDelete(drain_handle);
    }
    drain_handle = NULL;
}

// The mouse

static int     mouse_dx, mouse_dy;
static uint8_t mouse_buttons;  // as the engine last heard them

static void poll_mouse(void) {
    static int64_t last_us;
    const int64_t  now = esp_timer_get_time();
    // Movement from before a long pause (a level that loaded) is not the
    // player's: drop it.
    const bool stale = now - last_us > 250000;
    last_us          = now;

    int     dx, dy, wheel;
    uint8_t buttons;  // bit 0 left, bit 1 right, bit 2 middle
    if (!usb_mouse_poll(&dx, &dy, &wheel, &buttons)) {
        return;
    }
    if (!stale) {
        mouse_dx += dx;
        mouse_dy += dy;
    }
    for (int b = 0; b < 3; b++) {
        const bool down = (buttons >> b) & 1;
        if (down != ((mouse_buttons >> b) & 1)) {
            push_key(K_MOUSE1 + b, down);
        }
    }
    mouse_buttons = buttons & 7;
    if (wheel != 0) {
        const int key = wheel > 0 ? K_MWHEELUP : K_MWHEELDOWN;
        push_key(key, true);
        push_key(key, false);
    }
}

// The engine's input calls

static cvar_t m_filter = {"m_filter", "0", CVAR_NONE};

static void Force_CenterView_f(void) {
    cl.viewangles[PITCH] = 0;
}

#ifndef H2_RELEASE
// Three commands for tests with nobody at the badge, from a cfg file on the
// card (NOTES.md, "Unattended test"):
//   h2_key <name>             press and let go of a key, by its bind name
//   h2_volume <0-100>         the speaker volume
//   h2_later <seconds> <cmd>  run a command later. A menu puts its own
//                             commands ("map demo1") behind the rest of the
//                             script that pressed its key, so the script
//                             ends there and goes on with this.
static char    later_cmd[128];
static int64_t later_at;

// The engine's own table of key names is static in keys.c: the few names
// a script needs are here, and a single character is itself.
static int key_by_name(const char* name) {
    static const struct {
        const char* name;
        int         key;
    } names[] = {
        {"ENTER", K_ENTER},         {"ESCAPE", K_ESCAPE},       {"SPACE", K_SPACE},
        {"TAB", K_TAB},             {"UPARROW", K_UPARROW},     {"DOWNARROW", K_DOWNARROW},
        {"LEFTARROW", K_LEFTARROW}, {"RIGHTARROW", K_RIGHTARROW}, {"CTRL", K_CTRL},
        {"F2", K_F2},               {"F3", K_F3},
    };
    if (name[0] != '\0' && name[1] == '\0') {
        return (unsigned char)name[0];
    }
    for (size_t i = 0; i < sizeof(names) / sizeof(names[0]); i++) {
        if (q_strcasecmp(name, names[i].name) == 0) {
            return names[i].key;
        }
    }
    return -1;
}

static void H2_Key_f(void) {
    const int key = Cmd_Argc() == 2 ? key_by_name(Cmd_Argv(1)) : -1;
    if (key < 0) {
        Con_Printf("h2_key <key name>\n");
        return;
    }
    push_key(key, true);
    push_key(key, false);
}

static void H2_Volume_f(void) {
    if (Cmd_Argc() == 2) {
        tpk_audio_set_volume(atoi(Cmd_Argv(1)));
    }
    Con_Printf("volume %d\n", tpk_audio_get_volume());
}

static void H2_Later_f(void) {
    if (Cmd_Argc() < 3) {
        Con_Printf("h2_later <seconds> <command>\n");
        return;
    }
    later_cmd[0] = '\0';
    for (int i = 2; i < Cmd_Argc(); i++) {
        q_strlcat(later_cmd, Cmd_Argv(i), sizeof(later_cmd));
        q_strlcat(later_cmd, i + 1 < Cmd_Argc() ? " " : "\n", sizeof(later_cmd));
    }
    later_at = esp_timer_get_time() + (int64_t)atoi(Cmd_Argv(1)) * 1000000;
}

#endif  // H2_RELEASE

void IN_Init(void) {
    Cvar_RegisterVariable(&m_filter);
    Cmd_AddCommand("force_centerview", Force_CenterView_f);
#ifndef H2_RELEASE
    Cmd_AddCommand("h2_key", H2_Key_f);
    Cmd_AddCommand("h2_volume", H2_Volume_f);
    Cmd_AddCommand("h2_later", H2_Later_f);
#endif
    start_drain();
}

void IN_Shutdown(void) {
}

void IN_ClearStates(void) {
}

void IN_ActivateMouse(void) {
}

void IN_DeactivateMouse(void) {
}

void IN_ShowMouse(void) {
}

void IN_HideMouse(void) {
}

void IN_Commands(void) {
}

// Called at the start of every frame, and while the engine waits for a key.
void IN_SendKeyEvents(void) {
    start_drain();
    if (events_lost) {
        events_lost = false;
        release_all();
    }
    bsp_input_event_t event;
    while (game_queue != NULL && xQueueReceive(game_queue, &event, 0) == pdTRUE) {
        if (event.type == INPUT_EVENT_TYPE_SCANCODE) {
            handle_scancode(event.args_scancode.scancode);
        } else if (event.type == INPUT_EVENT_TYPE_NAVIGATION) {
            handle_navigation(&event.args_navigation);
        }
    }
    poll_mouse();
#ifndef H2_RELEASE
    if (later_cmd[0] != '\0' && esp_timer_get_time() >= later_at) {
        Cbuf_AddText(later_cmd);
        later_cmd[0] = '\0';
    }
#endif
    int down, key;
    while (pop_key(&down, &key)) {
        Key_Event(key, down ? true : false);
    }
}

// The mouse turns and looks, as IN_MouseMove() of the engine's in_sdl.c.
void IN_Move(usercmd_t* cmd) {
    static int old_mx, old_my;
    poll_mouse();
    const int mx = mouse_dx, my = mouse_dy;
    mouse_dx = 0;
    mouse_dy = 0;
    if (!_enable_mouse.integer || (mx == 0 && my == 0 && old_mx == 0 && old_my == 0)) {
        return;
    }
    float x = (float)mx, y = (float)my;
    if (m_filter.integer) {
        x = (mx + old_mx) * 0.5f;
        y = (my + old_my) * 0.5f;
    }
    old_mx = mx;
    old_my = my;
    x *= sensitivity.value;
    y *= sensitivity.value;

    if ((in_strafe.state & 1) || (lookstrafe.integer && (in_mlook.state & 1))) {
        cmd->sidemove += m_side.value * x;
    } else {
        cl.viewangles[YAW] -= m_yaw.value * x;
    }
    if ((in_mlook.state & 1) && (mx || my)) {
        V_StopPitchDrift();
    }
    if ((in_mlook.state & 1) && !(in_strafe.state & 1)) {
        cl.viewangles[PITCH] += m_pitch.value * y;
        if (cl.viewangles[PITCH] > 80) {
            cl.viewangles[PITCH] = 80;
        }
        if (cl.viewangles[PITCH] < -70) {
            cl.viewangles[PITCH] = -70;
        }
    } else if ((in_strafe.state & 1) && (cl.v.movetype == MOVETYPE_NOCLIP)) {
        cmd->upmove -= m_forward.value * y;
    } else {
        cmd->forwardmove -= m_forward.value * y;
    }
    if (cl.idealroll == 0 && cl.v.movetype == MOVETYPE_FLY) {
        if (x < 0) {
            cl.idealroll = -10;
        } else if (x > 0) {
            cl.idealroll = 10;
        }
    }
}

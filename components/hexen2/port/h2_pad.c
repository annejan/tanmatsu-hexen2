// SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
// SPDX-License-Identifier: GPL-2.0-or-later
//
// A USB gamepad in Hexen II. The buttons are the engine's own names for a
// joystick with many buttons (JOY1 to JOY4, AUX1 to AUX11), so Options,
// Customize controls shows them and can change them. The sticks go into the
// player's move in IN_Move(). The shape is tanmatsu-quake's q_pad.c.

#include "quakedef.h"

#include <stdbool.h>
#include <stdio.h>
#include <string.h>

#include "autorun.h"
#include "h2_tanmatsu.h"
#include "usb_pad.h"

static const int game_keys[PAD_BUTTONS] = {
    [PAD_A] = K_JOY1,    [PAD_B] = K_JOY2,    [PAD_X] = K_JOY3,      [PAD_Y] = K_JOY4,
    [PAD_L1] = K_AUX1,   [PAD_R1] = K_AUX2,   [PAD_L2] = K_AUX3,     [PAD_R2] = K_AUX4,
    [PAD_L3] = K_AUX5,   [PAD_R3] = K_AUX6,   [PAD_UP] = K_AUX7,     [PAD_DOWN] = K_AUX8,
    [PAD_LEFT] = K_AUX9, [PAD_RIGHT] = K_AUX10, [PAD_BACK] = K_AUX11, [PAD_START] = K_ESCAPE,
};

static const char* const commands[PAD_BUTTONS] = {
    [PAD_A]     = "+jump",       // and swim up
    [PAD_B]     = "+crouch",
    [PAD_X]     = "invuse",
    [PAD_Y]     = "impulse 101", // drink a quartz flask, chosen or not
    [PAD_L1]    = "impulse 12",  // the weapon before
    [PAD_R1]    = "impulse 10",  // the next one
    [PAD_L2]    = "+jump",
    [PAD_R2]    = "+attack",
    [PAD_L3]    = "+speed",      // for the arrow keys: a full stick runs already
    [PAD_R3]    = "centerview",
    [PAD_UP]    = "+moveup",     // swim and fly
    [PAD_DOWN]  = "+movedown",
    [PAD_LEFT]  = "invleft",
    [PAD_RIGHT] = "invright",
    [PAD_BACK]  = "+showinfo",   // the character, and all that it carries
};

// Degrees a second at full stick
#define YAW_SPEED   240.0f
#define PITCH_SPEED 150.0f

// An old config.cfg knows no pad: when none of its buttons does anything, they
// get the commands above. So a player who changed or cleared some of them
// keeps that, and without a pad nothing is added to config.cfg.
static void bind_buttons(void) {
    for (int i = 0; i < PAD_BUTTONS; i++) {
        const char* now = keybindings[game_keys[i]];
        if (i != PAD_START && now != NULL && now[0] != '\0') {
            return;
        }
    }
    for (int i = 0; i < PAD_BUTTONS; i++) {
        if (commands[i] != NULL) {
            Key_SetBinding(game_keys[i], commands[i]);
        }
    }
}

void h2_pad_frame(void (*key)(int key, bool down)) {
    const keydest_t dest = Key_GetDest();
    // key_count is negative while SCR_ModalMessage() waits for a yes or a no.
    const bool question = key_count < 0 || (dest == key_menu && m_state == m_quit);
    const bool play     = dest == key_game && !cls.demoplayback && !con_forcedup && !question;
    const bool grab     = (dest & key_bindbit) != 0;  // the controls menu waits for the key to bind
    // The menus for the class and the difficulty close on a key that they do
    // not know.
    const bool strict = dest == key_menu && (m_state == m_class || m_state == m_difficulty);
    // Without a menu, on a demo and on the console, A opens the menu.
    const int menu_keys[PAD_BUTTONS] = {
        [PAD_A]     = question ? 'y' : dest == key_menu ? K_ENTER : K_ESCAPE,
        [PAD_B]     = K_ESCAPE,
        [PAD_X]     = strict ? 0 : K_BACKSPACE,
        [PAD_BACK]  = K_ESCAPE,
        [PAD_START] = K_ESCAPE,
        [PAD_UP]    = K_UPARROW,
        [PAD_DOWN]  = K_DOWNARROW,
        [PAD_LEFT]  = K_LEFTARROW,
        [PAD_RIGHT] = K_RIGHTARROW,
    };
    if (usb_pad_there()) {
        bind_buttons();
    }
    usb_pad_keys(play || grab ? game_keys : menu_keys, !play && !grab, key);
}

void h2_pad_move(usercmd_t* cmd) {
    float s[4];
    usb_pad_sticks(s);
    if (Key_GetDest() != key_game || cl.v.cameramode || (s[0] == 0 && s[1] == 0 && s[2] == 0 && s[3] == 0)) {
        return;
    }
    // At full stick the speed that the run key gives the arrow keys
    // (CL_BaseMove()), which does more when the character is hasted.
    const float run = (cl.v.hasted <= 1 ? cl_movespeedkey.value : 1.0f) * (cl.v.hasted ? cl.v.hasted : 1.0f);
    cmd->sidemove += s[0] * 225.0f * run;
    cmd->forwardmove -= s[1] * 200.0f * run;
    cl.viewangles[YAW] -= s[2] * YAW_SPEED * (float)host_frametime;
    if (s[3] != 0) {
        // As "Invert Mouse" has it
        const float pitch = cl.viewangles[PITCH] + (m_pitch.value < 0 ? -s[3] : s[3]) * PITCH_SPEED * (float)host_frametime;
        cl.viewangles[PITCH] = pitch > 80 ? 80 : pitch < -70 ? -70 : pitch;
        V_StopPitchDrift();
    }
    // Walking does not bring the view back to the middle; a press of the right
    // stick does.
    if (cl.nodrift) {
        cl.driftmove = 0;
    }
}

#ifndef H2_RELEASE
// What a test run needs to know (port/autorun.c)

const char* autorun_state(void) {
    static const char* const menus[] = {
        [m_none] = "none",   [m_main] = "main",   [m_singleplayer] = "single", [m_load] = "load",   [m_save] = "save",
        [m_options] = "options", [m_keys] = "keys", [m_help] = "help",       [m_quit] = "quit",   [m_video] = "video",
        [m_class] = "class", [m_difficulty] = "difficulty", [m_multiplayer] = "multi", [m_msave] = NULL,
    };
    static char     state[80];
    const keydest_t dest = Key_GetDest();
    if (key_count < 0) {
        return "question";
    }
    if (dest & key_menu) {
        snprintf(state, sizeof(state), "menu %s%s", menus[m_state] != NULL ? menus[m_state] : "other", dest & key_bindbit ? " grab" : "");
    } else if (cls.demoplayback) {
        return "demo";
    } else if (dest == key_console || con_forcedup || cls.signon != SIGNONS) {
        return "console";
    } else {
        const char* kind = cl.intermission ? "intermission" : cl.v.health <= 0 ? "dead" : "play";
        snprintf(state, sizeof(state), "%s %s", kind, sv.active ? sv.name : "-");
    }
    return state;
}

void autorun_player(char* line, size_t size, float numbers[8]) {
    const float* origin = cl_entities[cl.viewentity].origin;
    for (int i = 0; i < 3; i++) {
        numbers[i] = origin[i];
    }
    numbers[3] = cl.v.health;
    numbers[4] = cl.v.weapon;
    numbers[5] = cl.v.bluemana;
    numbers[6] = cl.v.greenmana;
    numbers[7] = cl.inv_count;
    snprintf(line, size, "%s at %.0f %.0f %.0f, pitch %.0f yaw %.0f, height of the eyes %.0f, health %.0f, mana %.0f %.0f, weapon %.0f, item %d of %d",
             sv.name, (double)origin[0], (double)origin[1], (double)origin[2], (double)cl.viewangles[PITCH], (double)cl.viewangles[YAW],
             (double)cl.viewheight, (double)cl.v.health, (double)cl.v.bluemana, (double)cl.v.greenmana, (double)cl.v.weapon, cl.inv_selected, cl.inv_count);
}

const uint16_t* autorun_picture(int* width, int* height) {
    *width  = H2_WIDTH;
    *height = H2_HEIGHT;
    return h2_vid_picture();
}

void autorun_command(const char* command) {
    Cbuf_AddText(command);
    Cbuf_AddText("\n");
}

void autorun_leave(void) {
    h2_tanmatsu_leave();
}
#endif

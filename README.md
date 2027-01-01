# Hexen II for Tanmatsu

Hexen II (Raven Software, 1997) on the [Tanmatsu](https://tanmatsu.cloud), the
ESP32-P4 badge of badge.team: the software renderer at 400x240, scaled to the
800x480 panel, with sound.

The engine is [Hammer of Thyrion](https://github.com/sezero/uhexen2)
(uHexen2), as an unchanged git submodule. This repository adds the badge's
platform layer in `components/hexen2/port/`, on the components of
[tanmatsu-port-kit](https://github.com/annejan/tanmatsu-port-kit).

Status: playable. The owner played version 0.1.0 on a Tanmatsu with the
built-in keyboard and a USB mouse: picture, sound and controls are good.
Version 0.2.0 adds the USB gamepad (`CHANGELOG.md`).
Scripted tests cover a new game through the class and difficulty menus, the
first two levels, save and load, and the way back to the launcher. Measured
on the badge: 29.6 frames a second in a recorded walk through the first
level, 20 to 33 in play there, 72 in the menu. A level takes about 20 s to
load. Not tested: the levels after the second, the mission pack, network
play. See `NOTES.md` for the measurements and `SCOUT.md` for the scout on
the PC.

## Game data

This repository and the app do not include game data. Bring your own Hexen
II, version 1.11: the Steam edition is tested. The GOG edition has the same
version; it is not tested yet.

Copy the folder `data1` of your Hexen II to `/hexen2` on the SD card, so
that the card has:

| Path on the card | What |
|---|---|
| `/hexen2/data1/pak0.pak` | 22704056 bytes |
| `/hexen2/data1/pak1.pak` | 75601170 bytes |
| `/hexen2/data1/progs.dat`, `progs2.dat` | the game code of the 1.11 patch |
| `/hexen2/data1/strings.txt` | the game's texts |
| `/hexen2/data1/hexen.rc` | start-up script |

On Steam the folder is `steamapps/common/Hexen 2/data1`. The names can have
capitals, as there (`PROGS.DAT`). Without `pak1.pak` the engine takes the
game for the demo version. The saved games and `config.cfg` go to
`/hexen2/data1` too. Without the files the app says where to put them and
goes back to the launcher on a key or a button of the gamepad.

## Keys, gamepad and mouse

A USB keyboard, a USB mouse and a USB gamepad in the USB-A port work, also
when you plug them in during the game. Each part of the game works with the
badge's keys alone and with the gamepad alone.

| | Badge or USB keyboard | USB gamepad | USB mouse |
|---|---|---|---|
| Walk | Arrow up, down | Left stick | Right button: forward |
| Step aside | `,` and `.`, or right space (Alt) with an arrow | Left stick | |
| Turn | Arrow left, right | Right stick | Move |
| Look up, down | `a`, `z` | Right stick | Move with the wheel button held |
| Centre the view | Fn + right (End) | R3 | |
| Attack | Left space (Ctrl) | R2 | Left button |
| Jump, swim up | `/` | A or L2 | |
| Crouch | Middle space | B | |
| Swim or fly up, down | `d`, `c` | Up, down | |
| Run | Shift | Push the stick to its end | |
| Next weapon, weapon before | | R1, L1 | |
| One weapon | `1` to `4` | | |
| Choose an item | `[` and `]` | Left, right | |
| Use the item | Enter | X | |
| Drink a quartz flask, chosen or not | | Y | |
| The character and what it carries | Tab | Back | |
| Menu | Esc | Start | |
| Save, load | F2, F3 | In the menu | |
| Quick save, quick load | F6, Fn + F3 (F9) | | |
| In a menu: choose, change | Arrow keys | D-pad or left stick | |
| In a menu: yes | Enter, `y` at a question | A | |
| In a menu: back, no | Esc, `n` at a question | B | |
| In a menu: clear a key | Backspace | X | |

The gamepad's names are those of an Xbox pad: A is the lowest of the four
buttons. Every key and button can be changed in Options, Customize controls;
the game calls the pad's buttons JOY1 to JOY4 and AUX1 to AUX11 there. Your
settings of version 0.1.0 stay as they are: the gamepad's buttons are added
when a gamepad is there for the first time. "Mouse look" in the Options menu
makes the mouse look up and down without the button, and "Invert mouse" is
for the right stick too.

Only on the badge:

| Key | What |
|---|---|
| Fn + F1 to F6 | F7 to F12 |
| Fn + F | Frame rate on or off |
| Backquote | Console |
| Volume keys | Speaker volume; the game starts at the volume of the launcher |
| Power button | Save the settings and go back to the launcher |

## Music

The game's MIDI music plays on an emulated OPL3 sound chip, with the
instruments of the Windows 95 FM driver (libADLMIDI's bank 58). It needs no
files on the card. In the Options menu, "Music Type" is `midi` or `none`
(`cd` does nothing on the badge), and "Music Volume" sets how loud it is.

## Building

```
git submodule update --init
make build DEVICE=tanmatsu           # debug build: log in /hexen2/log.txt
make build DEVICE=tanmatsu RELEASE=1 # release build
make install DEVICE=tanmatsu         # upload over badgelink
make run DEVICE=tanmatsu
```

The app is built with ESP-IDF v6.1.1. After a crash, or when the game hangs
for a minute, the next start writes `/hexen2/crash.txt` on the card. Please
add it to a bug report.

`tools/host/run.sh` builds the game for a PC and plays a script with a
made-up gamepad; a debug build on the badge plays the same scripts from
`/hexen2/autorun.txt`. `components/hexen2/port/autorun.h` has the commands.

Never flash a Tanmatsu over a serial port: the app goes on the badge over
badgelink.

## How it works

The engine is unchanged. `components/hexen2/port/` takes the place of its
platform files: `h2_sys.c` and `h2_tanmatsu.c` (the game task on core 0, a
20 MB heap in PSRAM, the frame loop, the way out), `h2_vid.c` (the 8-bit
picture to RGB565, the port kit's display scales it), `h2_input.c`,
`usb_mouse.c`, `usb_pad.c` and `h2_pad.c` (keys, mouse, gamepad), `h2_snd.c` (a ring buffer that the port kit's audio task on
core 1 reads), `h2_midi.c` (the music), `h2_net.c` (loopback only) and
`h2_files.c` (the PAK files stay open, and big reads go through an aligned
buffer). `NOTES.md` has the decisions and what was measured.

## Licence

The app as a whole, and so the binary, is under the GNU General Public
License, version 3 or any later version: [LICENSE](LICENSE). Hammer of
Thyrion is under version 2 or any later version, libADLMIDI under version 3
or any later version, and together they go under version 3 or later.

| Part | Licence |
|---|---|
| Hammer of Thyrion (`components/hexen2/uhexen2`) | GPL-2.0-or-later; `strlcat.c` and `strlcpy.c` ISC |
| Tanmatsu port (`main/`, `components/hexen2/port/`) | GPL-3.0-or-later |
| libADLMIDI (`components/adlmidi/libADLMIDI`) | GPL-3.0-or-later, with parts under GPL-2.0-or-later, LGPL-2.1-or-later, MIT and BSL-1.0 |
| libADLMIDI component glue (`components/adlmidi`) | MIT |
| tanmatsu-port-kit (`port-kit`) | MIT and BSD-2-Clause; one file Unlicense OR CC0-1.0 |
| badge-bsp, pax-gfx, hid-host and the drivers they bring | MIT; the BMI270 driver BSD-3-Clause |
| ESP-IDF and its USB host components | Apache-2.0 |
| Build scaffolding from tanmatsu-template | CC0-1.0 |
| Icons (`metadata/icon*.png`, drawn by `tools/mkicon.py`) | CC0-1.0 |

The project follows the [REUSE](https://reuse.software/) specification. Run
`tools/reuse-check.sh` to check.

Hexen II is a trademark of its owners. This project is not affiliated with
or endorsed by Raven Software, id Software or Activision.

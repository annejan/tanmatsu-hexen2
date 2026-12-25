# Hexen II for Tanmatsu

Hexen II (Raven Software, 1997) on the [Tanmatsu](https://tanmatsu.cloud), the
ESP32-P4 badge of badge.team: the software renderer at 400x240, scaled to the
800x480 panel, with sound.

The engine is [Hammer of Thyrion](https://github.com/sezero/uhexen2)
(uHexen2), as an unchanged git submodule. This repository adds the badge's
platform layer in `components/hexen2/port/`, on the components of
[tanmatsu-port-kit](https://github.com/annejan/tanmatsu-port-kit).

Status: a first build. It starts on a Tanmatsu, loads a level and plays back
a recorded demo; nobody has played it yet. The MIDI music plays on an emulated OPL3. See `NOTES.md` for what
was measured and `SCOUT.md` for the scout on the PC.

## Game data

Bring your own: the app has no game data. It needs Hexen II version 1.11
(Steam and GOG have it). On the SD card, in the folder `/hexen2`:

| Path | What |
|---|---|
| `data1/pak0.pak` | 22704056 bytes |
| `data1/pak1.pak` | 75601170 bytes |
| `data1/progs.dat`, `data1/progs2.dat` | the game code of the 1.11 patch |
| `data1/strings.txt` | the game's texts |
| `data1/hexen.rc` | start-up script, optional |

The names can have capitals, as in the Steam folder (`PROGS.DAT`). The saved
games and `config.cfg` go to `data1` too.

## Keys

| Key | In the game |
|---|---|
| Arrow keys | Move and turn |
| Left space | Attack (Ctrl) |
| Middle space | Jump, swim up |
| Right space | Strafe (Alt) |
| Fn + up, down | Page Up, Page Down |
| Fn + left, right | Home, End |
| Fn + F1 to F6 | F7 to F12 |
| Fn + F | Frame rate on or off |
| Backquote | Console |
| Volume keys | Speaker volume |
| Power button | Save the settings and go back to the launcher |

A USB keyboard and a USB mouse in the USB-A port work too. Every key can be
changed in Options, Customize controls.

## Building

```
git submodule update --init
make build DEVICE=tanmatsu           # debug build: log in /hexen2/log.txt
make build DEVICE=tanmatsu RELEASE=1 # release build
make install DEVICE=tanmatsu         # upload over badgelink
make run DEVICE=tanmatsu
```

Never flash a Tanmatsu over a serial port: the app goes on the badge over
badgelink.

## Licence

GPL-3.0-or-later as a whole; the engine is GPL-2.0-or-later, the port kit MIT
and BSD-2-Clause, libADLMIDI (the music synthesiser) GPL-3.0-or-later with
LGPL-2.1-or-later, GPL-2.0-or-later, MIT and BSL-1.0 parts. Hexen II is a trademark of its owners; this is not an
official product.

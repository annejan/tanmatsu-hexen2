# Changes

## 0.2.0

- A USB gamepad plays the whole game: the left stick walks, the right stick
  looks, R2 attacks, and all menus and questions work with it. The table is
  in `README.md`. Settings of version 0.1.0 stay as they are, and the
  gamepad's buttons are added to them.
- The sound starts at the volume that you set in the launcher. The volume
  keys change it until you leave the game, as before.
- A question with yes or no ("Are you sure you want to start a new game?")
  can stay open as long as you like.
- A game that hangs for a minute goes back to the launcher. The next start
  writes what is known about that, or about a crash, to `/hexen2/crash.txt`.
- The buffers of the SD card are in the large memory, which prevents read
  errors (0x106) on some starts.
- Built with ESP-IDF v6.1.1.

## 0.1.0 (2026-12-26)

The first release.

- Hexen II on Hammer of Thyrion (uHexen2 1.5.10) with its software renderer
  at 400x240, scaled to the Tanmatsu's 800x480 panel: 29.6 frames a second
  in a recorded walk through the first level, 20 to 33 in play there.
- Sound effects at 44.1 kHz, and the game's MIDI music on an emulated OPL3
  chip (libADLMIDI) with the instruments of the Windows 95 FM driver. Music
  type and music volume are in the Options menu.
- The badge's keyboard, a USB keyboard and a USB mouse.
- Saved games and settings in `/hexen2/data1` on the SD card.

Known limits:

- Only the first two levels were played, by script; the owner played the
  start of the game by hand.
- A level takes about 20 seconds to load.
- No network play, no mission pack (Portal of Praevus was not tried).
- The picture size is fixed at 400x240.

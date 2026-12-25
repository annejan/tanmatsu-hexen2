# Hexen II for Tanmatsu: producer notes

## The human's answers

- "yes plz" to starting this port (2026-12-25). The owner is not watching;
  open questions are at the end of this file.
- Data: the owner's Steam install, `~/.local/share/Steam/steamapps/common/Hexen 2/data1`
  (`pak0.pak`, `pak1.pak`, `PROGS.DAT`, `PROGS2.DAT`, `Strings.txt`, `Hexen.rc`).
  `gamedata/data1` has symlinks to them with small letters (git-ignored).
- No push, no GitHub repository, no tag, no store pull request: the owner's.

## Decisions

- Engine: Hammer of Thyrion (sezero/uhexen2) at aa259cf, submodule
  `components/hexen2/uhexen2`, unchanged. GPL-2.0-or-later. Scout: `SCOUT.md`.
- Sibling: tanmatsu-quake (same renderer family, same picture size), on the
  port kit (submodule `port-kit`, ee1a3d2): `tpk_display`, `tpk_audio`,
  `tpk_sdlog`, `tpk_crashlog`, `tpk_badge_hid`. Scaffold (Makefile,
  sdkconfigs, partition table) from tanmatsu-dethrace, the first port on the kit.
- Replaced platform files (`components/hexen2/port/`):
  `sys_unix.c` -> `h2_sys.c` + `h2_tanmatsu.c` (task, heap, frame loop, leave),
  `vid_sdl.c` -> `h2_vid.c`, `in_sdl.c` -> `h2_input.c` + `usb_mouse.c`,
  `snd_sys.c` + `snd_sdl.c` -> `h2_snd.c`, `net_bsd.c` -> `h2_net.c` (loopback only).
  From the engine as they are: `bgmnull_none.c` (no music), `cd_null.c`, `midi_nul.c`.
- Defines: `PLATFORM_UNIX=1` (the toolchain has none of the macros that
  `arch_def.h` looks for), `NO_*_AUDIO`, `_NO_MIDIDRV`, `DRAW_PROGRESSBARS`.
- Picture: 400x240 8-bit, PPA x2 to 800x480, three RGB565 pictures and the
  kit's mailbox (the engine does not wait for the panel).
- Sound: 44100 Hz 16-bit stereo, ring of 8192 frames in internal RAM.
- Data folder: `/sd/hexen2`, the engine's base folder and user folder in one
  (`data1/` holds the PAK files, `config.cfg` and the saved games).
- Heap: 20 MB from PSRAM when it is there, else the largest block less 2 MB,
  12 MB at least (`h2_tanmatsu.c`).
- Unattended test: `/sd/hexen2/autorun.txt` holds seconds and engine
  arguments (`90 +timedemo bench`); the game leaves after that time as with
  the power button. The file is removed when read.

## Badge protocol

- MCP server: `badge_claim` with sd_folders `/sd/hexen2`. Seen 2026-12-25:
  "fodder-port" (Cannon Fodder) holds the badge; a third worker (RCT) queues.
- AppFS 2026-12-25 13:50: 80 pages free (com.annejan.fodder 1694K,
  at.cavac.graceloader 1278K). No other app is deleted.

## Builds

1. 9670860, debug build, 1153152 bytes (18 AppFS pages). On the badge
   2026-12-25, nobody at it, three timed runs from `autorun.txt`:
   - It started at the first boot. Steam's files accepted on the badge too
     ("Playing the registered version."). Heap 20480 KB; largest free PSRAM
     block before it 28672 KB.
   - Menu: 72.0 fps (the engine's own limit), 10.9 ms game, 3.0 ms colour
     conversion. Free with the menu up: internal 247 KB (largest 164 KB),
     PSRAM 7.8 MB.
   - `+map demo1` (Blackmarsh): standing at the start 22.3 fps (44.9 ms a
     frame). Free with the level loaded: internal 246 KB, PSRAM 7.8 MB
     (the level is inside the 20 MB heap). Game stack: 124 KB of 256 KB never used.
   - `+timedemo bench`: **1096 frames 37.3 seconds 29.4 fps**; the log's
     5 s windows read 25.9 to 32.4 fps.
   - Loading is slow: 30 s for the demo's level (client side only), about
     45 s for `+map demo1` (server 22 s, then client 20 s).
   - The timed leave (the power button's path) wrote config.cfg and came
     back to the launcher, all three times.
   - Not verified: the picture (the host's camera gave a black frame, also
     with the launcher up), the sound, any key.
2. 434dd1a: a pool for the PAK files and aligned big reads
   (`port/h2_files.c`, wraps of fopen, fclose, fread), with a line in the
   log for what the files cost.

## Open questions for the owner

- Music: Hexen II's music is MIDI. Options: the engine's Timidity with a GUS
  patch set on the card (free sets exist, 10 to 30 MB, and they must fit the
  memory next to the game), an OPL synthesiser as in other ports, or the CD
  tracks as OGG files (the engine plays `data1/music/*.ogg` when a Vorbis
  decoder is built in; the Steam install has no such files). Not started.
- The mission pack (Portal of Praevus, `portals/pak3.pak`): the engine has
  it behind `-portals`; not on this machine, not tested.

## Lessons for the skill


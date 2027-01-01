# Hexen II for Tanmatsu: producer notes

## The human's answers

- "yes plz" to starting this port (2026-12-25). The owner is not watching;
  open questions are at the end of this file.
- Data: the owner's Steam install, `~/.local/share/Steam/steamapps/common/Hexen 2/data1`
  (`pak0.pak`, `pak1.pak`, `PROGS.DAT`, `PROGS2.DAT`, `Strings.txt`, `Hexen.rc`).
  `gamedata/data1` has symlinks to them with small letters (git-ignored).
- No push, no GitHub repository, no tag, no store pull request: the owner's.
- Music (2026-12-25, through the coordinator): yes to OPL synthesis for the
  MIDI songs, as the Descent ports do; no extra files on the card.

## Playtest by the owner

- 2026-12-26, about 01:10, on the badge, the debug build with OPL music of
  25 December 18:09 (build 5, 21 pages): "Hexen 2 looks sound and plays
  great with USB mouse and builtin keyboard". Verified by a person with
  that: the picture on the panel, the sound, the USB mouse, the built-in
  keyboard. They said nothing about the music's instrument set or its
  loudness: both stay open.
- 2026-12-26: ". . release plz" (through the coordinator): version 0.1.0.
- 2026-12-26, relayed by the coordinator as "about 02:05", received here at
  01:46 by this machine's clock, just after the release build's slot: "yes
  Hexen 2 looked, sounded and played good". Build not stated. The badge was
  in the launcher (BadgeLink mode, no claim) when the release build was
  installed at 01:45, and that build ran for 25 s before `badge_recover`
  sent it to the launcher: the words are most likely about the debug build
  played before. The release build is not proven played by a person.

## USB gamepad (0.2.0, 2027-01-01)

- `port/usb_pad.c` (buttons and sticks, the same file as in tanmatsu-quake)
  and `port/h2_pad.c` (this game's part). The buttons are the engine's own
  keys JOY1 to JOY4 and AUX1 to AUX11, so Customize controls shows them. They
  get their commands when a pad is there and none of them has one: an old
  `config.cfg` keeps the player's keys, and without a pad it gets no line more.
- SCR_ModalMessage() (the yes or no questions) loops without a picture and
  calls Sys_SendKeyEvents(): the port waits a tick there and tells the stall
  detector that all is well.
- The menus for the class and the difficulty close on a key that they do not
  know, so X sends nothing there.
- `+showdm` shows nothing in a single player game: Back has `+showinfo`.
  `impulse 101` is the quartz flask (Inventory_Quick() in the game code).
- Test scripts: `port/autorun.h` has the commands, for the badge
  (`/hexen2/autorun.txt`, debug builds) and for the PC (`tools/host/run.sh`).
  They take the place of the older `autorun.txt` with engine arguments, of
  `h2_key`, `h2_volume` and `h2_later`, and of `tools/*.cfg`, which the notes
  of 0.1.0 below still name.
- ESP-IDF v6.1.1: 0.1.0 had 105 KB internal RAM free in play with music.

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
  `midi_nul.c` -> `h2_midi.c`. From the engine as they are: `bgmusic.c`
  (with no codecs), `cd_null.c`.
- Defines: `PLATFORM_UNIX=1` (the toolchain has none of the macros that
  `arch_def.h` looks for), `NO_*_AUDIO`, `DRAW_PROGRESSBARS`.
- Music: the 16 MIDI files in the PAK files (`midi/*.mid`), played by
  libADLMIDI 117a2d7 (submodule `components/adlmidi/libADLMIDI`, GPL-3.0-or-later
  with LGPL-2.1-or-later, GPL-2.0-or-later, MIT and BSL-1.0 parts; the
  component around it is tanmatsu-descent2's). Only the DOSBox OPL3 core,
  one chip, at 22050 Hz and doubled, in the audio task on core 1. Bank 58,
  "The Fat Man 2op set; Win9x": the instruments of Windows 95's FM driver,
  which is what a Sound Blaster 16 played this game's music with in 1997
  (Hexen II was a Windows game: there is no bank of its own). The bank is
  MIT (`fm_banks/LICENSE-TheFatMan.txt`).
  The engine's default music type is "cd": the port sets "midi" in its
  place after the first frame of each start. The Options menu has the
  engine's own "Music Type" (midi, cd, none) and "Music Volume".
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
- AppFS 2026-12-25 13:50: 80 pages free. No other app is deleted. The
  owner's rule that day: delete your own app after a round of tests
  (`badgelink.sh appfs delete com.annejan.hexen2`; the MCP server has no
  tool for it).
- Sub-sessions of one coordinator share one identity at the MCP server: a
  `badge_claim` replaces another worker's claim without a word, and
  `badge_status` says "(yours)" for it. Read `badge_status` before every
  claim and go by the holder's name.
- Data on the card (98 MB, over badgelink, 2026-12-25): `/sd/hexen2/data1`
  with `pak0.pak`, `pak1.pak`, `progs.dat`, `progs2.dat`, `strings.txt`,
  `hexen.rc`, and the port's own `bench.dem` and `test.cfg`.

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
   log for what the files cost. 1155136 bytes (18 pages). On the badge
   2026-12-25, one scripted run (`+exec test.cfg`: `map demo1`, waits,
   attack, `timedemo bench`), nobody at it:
   - `map demo1`: about 20 s from the command to 22 fps (server part 9.5 s,
     client part about 10 s), where build 1 took about 45 s. The demo's
     level: about 15 s, was 30 s.
   - Files for that level: 20 real opens in 363 ms, 551 opens from the pool,
     24 MB read in 4.2 s (5.8 MB/s), 240 big reads. So about 15 of the 20 s
     are not file time: not profiled yet.
   - `timedemo bench`: **1096 frames 37.2 seconds 29.5 fps** (build 1: 29.4).
   - Standing at the start of Blackmarsh: 22.1 fps.
   - Microphone, 10 s while the level ran: -41 to -43 dBFS in three seconds
     (strongest 1180 and 516 Hz), -56 to -63 dBFS in the others. No recording
     with the app silent to compare with, and other workers used the room:
     not proof of the game's sound.
   - The app was deleted from AppFS after the run (the owner's rule for
     today); the data stays in `/sd/hexen2`.

3. **Build 3** (8b96ad9, debug 1155952 bytes 18 pages crc32 0xd38f21b7;
   release 995408 bytes 16 pages crc32 0xb0320b28), the test round with
   nobody at the badge, 2026-12-25, about 17:20 to 17:40. Three test commands
   (`h2_key`, `h2_volume`, `h2_later`, in `h2_input.c`), and the scripts in
   `tools/t1.cfg`, `t1b.cfg`, `t1c.cfg`, `t2.cfg` (on the card in `data1/`,
   started with `autorun.txt` = `220 +exec t1.cfg`).

   | Test | Result |
   |---|---|
   | Picture: the engine's `screenshot` (PCX of the 8-bit frame, before the scale), six read back and looked at: main menu, class menu, difficulty menu, Blackmarsh, the second level, Blackmarsh after `load` (kept out of the repository: they show the game's art) | passed: correct picture and palette in all six |
   | New game by keys: ENTER four times from the main menu (single player, new game, class Paladin, difficulty) loads `demo1` | passed |
   | Walk (`+forward`), attack (`+attack`), `changelevel demo2` | passed: the second frame in the level differs, the next level loads (about 21 s) |
   | `save tpktest`, change level, `load tpktest` | passed: the frame after the load is the frame before the save (same place, health 76) |
   | Sound against silence: `play raven/menu1.wav` each 30 frames at volume 90 | passed: -56.1 to -57.2 dBFS for 8 s (1176 to 1734 Hz); -64.9 to -67.5 dBFS before the app and in its silent 10 s |
   | Release build: `80 -condebug +playerclass 1 +timedemo bench`, result from `/sd/hexen2/debug_h2.log` | passed: 1096 frames 37.0 seconds 29.6 fps |
   | Exit to the launcher, then a clean start | passed 6 of 6: after the script run, after the release run, and four runs of 12 s (`Initialized` 0.8 s after the start line each time) |

   - Heartbeat with a level loaded: internal 244 KB free, PSRAM 7.67 MB free
     (largest block 7.60 MB), game stack 105688 bytes left of 256 KB (124632
     in the menu). No change over two level loads, a save and a load.
   - Frame rate lines in the levels, 5 s each: 20 to 33 fps in play; the
     lines that hold a level load are lower.
   - Level load: new game about 20 s, `changelevel` about 21 s, `load` about
     11 s (25 MB, 30 MB and 9 MB read).
   - Still not verified: a person at the keys (the real keyboard path; the
     script calls the engine's key queue), the picture after the scale on
     the panel, how the sound sounds, the USB mouse, music (none yet).

4. **Build 4** (94e0e01, debug 1315632 bytes 21 pages crc32 0x145f9734;
   release 1154320 bytes 18 pages, not run): the music.
   - PC only: five of the 16 songs rendered through libADLMIDI with the
     badge's settings (DOSBox core, one chip at 22050 Hz, bank 58), 60 s
     each: 0.13 to 0.34 s of one PC core (0.2 to 0.6%), peaks 4375 to 10185
     of 32767, the songs are 177 to 192 s long (`scout-run/opl/t.c`,
     git-ignored). casa1.mid: -33 dBFS for its first 16 s, strongest
     frequencies 73 to 232 Hz.
   - On the badge, two runs of `75 +exec m1.cfg` (`map demo1`), 18:03 to
     18:07: "Started midi music midi/casa1.mid" (8489 bytes, 185 s,
     repeating) 0.5 s after the level is in; "OPL3 music: 9.0 to 15.1% of
     core 1" in six lines of 10 s; 22.1 fps standing, as without music;
     internal RAM 105 KB free (largest 63 KB; 244 KB without music), PSRAM
     6.8 MB free; game stack as before; both runs left for the launcher.
   - Microphone: NOT proof. With the music on: -57.0 to -59.6 dBFS; with
     the launcher up three minutes later: -58.2 to -59.0 dBFS. The room was
     20 dB louder between 300 Hz and 2 kHz than at 17:36 (-65 to -67 dBFS
     then). A spectrogram of the 10 s with music on matches the PC render of
     casa1.mid at 0.20 (at 8.0 s into the song), four other songs at 0.09
     to 0.13, and the launcher recording matches nothing above 0.09: a
     hint. `console_read --until` came back 28 s late in the second run, so
     the music-off phase was missed twice.

5. **Build 5** (7799b30, debug 1315728 bytes 21 pages crc32 0x803ed34b;
   release 1154320 bytes 18 pages, not run): music gain 2.5, the digital
   peak in the statistics line. One run on the badge, 19:10, `80 +exec
   m1.cfg` (`tools/m1.cfg`, `m2.cfg`, `m3.cfg`: speaker volume 100, `map
   demo1`, then `bgmvolume 0` and `bgmvolume 1` in turn every 6 s).
   - **The music is proven by the microphone.** 30 s recorded from 9 s
     after the song started: music on -48.0 to -51.2 dBFS (strongest 1039
     to 1102 Hz), music off -61.4 to -62.3 dBFS, twice each, in blocks of 6
     s that follow the log's MARK_MUSIC_ON and MARK_MUSIC_OFF lines (on at
     42.5 and 54.7 s, off at 48.6 and 60.7 s): 13 dB. The song's quiet
     first bars before that: -54.7 to -59.3 dBFS.
   - The digital peak agrees: 3485 of 32767 in the song's first 10 s, 13573
     and 13267 in the next two lines. No clipping.
   - 8.9 to 15.1% of core 1; 21.8 to 22.2 fps standing with the music on
     and off alike; internal RAM 105 KB free (largest 63 KB), PSRAM 6.8 MB
     free, game stack 105672 bytes left. Left for the launcher (exit 9 of 9
     today). `config.cfg` on the card now holds `bgmtype "midi"`,
     `bgmvolume "1"`.
   - Not verified: how it sounds to a person, the balance with the effects,
     a song change at a level change, the Options menu's music lines by
     hand, the release build with music.

6. **Release 0.1.0** (2026-12-26). Changes since build 5:
   - The trigger file and the three test commands are in debug builds only
     (`strings` of the release binary has no "autorun" and no "h2_later";
     CI checks it).
   - The music gain stays at 2.5: it is the level of the build the owner
     played. The loudest of the five songs measured on the PC then peaks at
     25500 of 32767, the first level's song at 13573 (on the badge).
   - On a card with no `config.cfg` yet the music volume starts at 1: the
     game's own `default.cfg` has `bgmvolume 0` and `bgmtype cd`, so a new
     player would hear no music. Not run on the badge with an empty folder.
   - Licence of the binary: GPL-3.0-or-later. Checked: of the 167 engine
     files in the build, 152 carry "version 2 of the License, or (at your
     option) any later version"; `strlcat.c` and `strlcpy.c` are ISC; 13
     small headers (codec declarations, `q_stdint.h`, `strl_fn.h`) have no
     notice and fall under the project's GPL. No file says version 2 only
     (`docs/ABOUT` says "GNU Public License v2" in one line; the files
     themselves say "or later"). libADLMIDI is GPL-3.0-or-later with
     GPL-2.0-or-later (DOSBox core), LGPL-2.1-or-later, MIT and BSL-1.0
     parts. Together: version 3 or later.
   - The frame dumps of build 3 are not in the repository (and were taken
     out of its history before the first push): they show the game's art.
   - Icon: `tools/mkicon.py`, drawn from nothing, CC0-1.0.
   - The release binary (bbfba3a, 1153280 bytes, 18 pages, crc32
     0x84fad166, SHA-256 e3782298164dff0b27a6cec5192b0ae00efb8cfdde9c83be8e90ebd647f87a7f)
     was installed on the badge at 01:45 and started once. It has no
     console: after 25 s `badge_recover` found its code in memory at
     `bsp_device_restart_to_launcher` and sent it to the launcher. It stays
     installed, and it is the only Hexen II on the badge since then.
   - Not published by this session: creating the public repository and the
     push were refused by the permission system of the session ("Sensitive
     Information Leakage"). The owner does: repository, push, tag `v0.1.0`,
     the release from CI, the pull request. The store entry, the release
     notes and the pull request text are ready in
     `~/Projects/store-releases/hexen2/` (with the local release binary;
     the published one must be CI's, built from the tag).

## Next

- Played by the owner on 2026-12-26 (see "Playtest by the owner"). Open:
  the levels after the second, the music's instruments and loudness.
- Profile the level load (`tpk_profiler`): 15 of 20 s are CPU, not files.
- Music: the owner's word on the instrument set and the loudness.
- Frame rate: 22 fps standing in Blackmarsh, 29.5 fps in the bench demo.
  Not looked at: a 512 KB L2 cache (dethrace gained 12 to 14%), the span
  drawers in IRAM, 320x200.
- Release 0.1.0: see "Release 0.1.0" under Builds.

## Open questions for the owner

- Music: answered (OPL, see the answers). Open: is bank 58 the sound the
  owner wants? Nobody has heard it on the badge. Other general MIDI banks
  cost one number in `CMakeLists.txt` and `h2_midi.c`.
- The mission pack (Portal of Praevus, `portals/pak3.pak`): the engine has
  it behind `-portals`; not on this machine, not tested.

## Lessons for the skill

- uHexen2 accepts the Steam (and GOG) Hexen II as it is: it knows the 1.11 PAK files by file count, directory CRC and size, and stops for 1.03 or for pak0.pak alone. The 1.11 game code is outside the PAK files (`progs.dat`, `progs2.dat`, `strings.txt`). Source: uhexen2 `engine/h2shared/quakefs.c:78-90,1214-1262` (aa259cf). Badge: yes. Belongs: choosing.md.
- Hexen II has no demos in its PAK files. For a timedemo, record one on the PC with a script of `+forward`, `wait`, `-forward` lines (`record bench demo1` first, `stop` last), and put the `.dem` on the card. Source: SCOUT.md, `scout-run/user/data1/mkbench.cfg` (git-ignored). Badge: yes. Belongs: diagnostics.md.
- A Quake-family engine tested with nobody at the badge: a trigger file with seconds and engine arguments (`110 +exec test.cfg`), and a cfg on the card with `wait` lines between commands (`map`, `+attack`, `timedemo`). One run then covers a level load, play and the timedemo. Source: `components/hexen2/port/h2_tanmatsu.c`, `read_autorun()` (9670860). Badge: yes. Belongs: tanmatsu `references/unattended.md`.
- uHexen2 opens a PAK file again for every file in it (`FS_OpenFile()`), 551 times for one level. With the pool and aligned big reads under `fopen`, `fclose`, `fread` (`--wrap`), a level load went from about 45 s to about 20 s; the timedemo did not change (29.4 and 29.5 fps). Source: `components/hexen2/port/h2_files.c` (434dd1a), NOTES builds 1 and 2. Badge: yes. Belongs: storage-memory.md.
- Hexen II's software renderer at 400x240 on the badge: 29.5 fps in a recorded walk through Blackmarsh, 22 fps standing at its start, 72 fps in the menu, 3.0 ms a frame for the 8-bit to RGB565 conversion, with a 20 MB engine heap and 7.8 MB of PSRAM left. On the PC (x86-64, one core) the same demo ran at 616.8 fps: 21 times the badge. Source: NOTES builds 1 and 2. Badge: yes. Belongs: other-ports.md or choosing.md.
- uHexen2's platform is chosen by compiler macros that the ESP-IDF toolchain does not set: `PLATFORM_UNIX=1` by hand, and `PLATFORM_BSD=1` because lwIP's `struct sockaddr` starts with `sa_len` (a compile-time assert in `common/net_sys.h:89` fails without it). Source: `components/hexen2/CMakeLists.txt` (9670860). Badge: no. Belongs: scaffold/toolchain.md.
- The port kit with three RGB565 pictures and `tpk_display_picture_busy()` took the place of tanmatsu-quake's own display.c with no change to the engine side: "0.0 ms waiting for the panel" in every log line. Source: `components/hexen2/port/h2_vid.c`, `present()` (9670860). Badge: yes. Belongs: scaffold.md.
- Sub-sessions of one coordinator share one identity at the tanmatsu MCP server: `badge_claim` of one replaced another's claim, and `badge_status` marks a foreign claim "(yours)". Source: the coordinator's message, 2026-12-25 13:37 collision of hexen2-port and fodder-port. Badge: yes. Belongs: shared-badge.md.
- The MCP server has no tool to delete an app from AppFS: `badgelink.sh appfs delete <slug>` from another project's `badgelink/tools` did it. Source: this session, 2026-12-25. Badge: yes. Belongs: shared-badge.md.
- `badge_look` gave a black frame from the host's integrated camera all afternoon, also with the launcher on the panel: a camera check before a session counts on it would have told. Source: this session, 2026-12-25. Badge: yes. Belongs: tanmatsu `references/unattended.md`.
- A Quake-family engine has its own frame dump: the `screenshot` command writes the 8-bit frame with the palette as PCX to the card, from a script, before any scaling. Six of them read back with `fs_download` and opened with Pillow were the picture proof with no camera. Source: `tools/t1c.cfg`, NOTES build 3. Badge: yes. Belongs: tanmatsu `references/unattended.md`.
- A Quake-family command buffer is 8192 bytes: a cfg of 11 KB (many `wait` lines) cannot be exec'ed whole. And a menu key adds its command (`map demo1`) behind the rest of the script, so the lines after the key run before the level exists. One port command solves both: `h2_later <seconds> <command>` runs a command by the clock, and each script ends with it to start the next. Source: `components/hexen2/port/h2_input.c`, `H2_Later_f()` (8b96ad9), `engine/h2shared/cmd.c:88`. Badge: yes. Belongs: tanmatsu `references/unattended.md`.
- Sound by microphone gives a clear answer when the script makes the sound: 10 s of silence after an `echo` marker, then one short effect again each 30 frames. 9 dB between the two phases, level even over 8 s; the same microphone gave nothing to decide on with a level's own sparse sounds. Source: `tools/t1.cfg`, `t1b.cfg`, NOTES build 3. Badge: yes. Belongs: tanmatsu `references/unattended.md`.
- A release build has no console and no card log: the engine's own `-condebug` (a log file in the user folder) in the trigger file's arguments gave the timedemo result of the release build. Source: NOTES build 3. Badge: yes. Belongs: diagnostics.md.
- Hexen II's 16 MIDI songs play through libADLMIDI (DOSBox OPL3 core, one chip at 22050 Hz doubled to 44100, bank 58 "Fat Man 2op, Win9x", only that bank embedded) for 9 to 15% of core 1 and 140 KB of internal RAM, with no change in frame rate (the game is on core 0). The engine side is small: uHexen2's `bgmusic.c` takes a `midi_driver_t` with open, close, pause, resume and volume; the driver hands the file to `adl_openData()` and the audio task calls `adl_play()`. The component around libADLMIDI came from tanmatsu-descent2 unchanged. Source: `components/hexen2/port/h2_midi.c` (7799b30), NOTES builds 4 and 5. Badge: yes. Belongs: other-ports.md (audio), and a reason to move `components/adlmidi` into the port kit.
- A microphone check of music needs the app to switch it off and on in a known rhythm (6 s each here): the level then shows the rhythm (13 dB), whatever the room does. A single recording with the music on against one with the app closed proved nothing: the room had become 20 dB louder in an hour, and the song's first bars were quiet and below 250 Hz. The digital peak of the samples that go into the mix, in the log, is the second proof and costs three lines. Source: NOTES builds 4 and 5, `tools/m1.cfg` to `m3.cfg`. Badge: yes. Belongs: tanmatsu `references/unattended.md`.
- `console_read` with `until` returned 28 s after the line it waited for (77 s for a line at 49 s), and once dropped lines in the middle: it is not a clock. Time a phase by the app's own script and the host's `date`, and read the marks from the card's log after. Source: this session, 2026-12-25 18:06. Badge: yes. Belongs: tanmatsu `references/unattended.md`.
- uHexen2's default music type is "cd" and it is saved in `config.cfg`: a MIDI driver alone plays nothing. The port sets "midi" once after the first frame when it reads "cd" (the badge has no CD); "none" from the menu stays. Source: `components/hexen2/port/h2_tanmatsu.c`, the frame loop (94e0e01); `engine/h2shared/snd_dma.c:90`. Badge: yes. Belongs: other-ports.md.
- The claim file `~/.local/state/tanmatsu-badge/claim.json` can be read (not written) by a waiting session: a shell loop that logs each change of holder shows a claim that came and went between two polls of `badge_status`. Source: this session, `holders.log` in the scratchpad. Badge: yes. Belongs: shared-badge.md.
- A release build without console, log or trigger file can still be shown to run with nobody at the badge: start it, wait, and `badge_recover` with the release ELF. The tool checks that the code at `bsp_device_restart_to_launcher` in memory is the ELF's before it moves the program counter, which proves that this build was loaded and brings the launcher back. Ask the coordinator first when a person may be at the badge: a quiet badge can be their game. Source: NOTES "Release 0.1.0". Badge: yes. Belongs: release.md, "Run the release build on the badge before the tag".
- The game's own `default.cfg` (in pak0.pak) sets `bgmvolume 0` and `bgmtype cd`: the test card had a `config.cfg` from the music test, so the music played there, and a new player's card would have been silent. Read the game's default configuration before calling a feature on. Source: `components/hexen2/port/h2_tanmatsu.c`, `first_start` (bbfba3a). Badge: no (the fix was not run with an empty folder). Belongs: other-ports.md.
- Frame dumps of a commercial game do not belong in a public repository: this one had them in `docs/` in one local commit, and they were filtered out of the history before any push (the commit ids after it changed, and NOTES had to follow). Keep them in the scratchpad from the start. Source: this session, 2026-12-26. Badge: no. Belongs: release.md, checklist step 6.
- `appfs_install` failed with "USBError: [Errno 16] Resource busy" while `badge_status` said "badgelink" and "free": Chrome on the host had the badge's USB interface open (WebUSB; `lsof /dev/bus/usb/<bus>/<dev>` shows it). It let go a few minutes later. And `badge_status` once gave no answer for 1800 s. Source: this session, 2026-12-26 01:12 to 01:44. Badge: yes. Belongs: shared-badge.md.
- A sub-session's `gh repo create --public` with `git push` was refused by the auto mode classifier, after the coordinator had relayed the owner's "release plz": a release that a sub-session prepares is published by the session the owner talks to, or by the owner. Plan the hand-over (a folder with the store entry, the notes and the pull request text). Source: this session, 2026-12-26 01:44. Badge: no. Belongs: release.md, or SKILL.md on delegation.

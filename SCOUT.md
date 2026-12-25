# Hexen II on the Tanmatsu: scout

2026-12-25. Verdict: **go**.

## Engine

Hammer of Thyrion (uHexen2), https://github.com/sezero/uhexen2 (the project's
own git mirror of its SourceForge tree), at aa259cf (2026-12-21, release
1.5.10). Licence: GPL-2.0-or-later (`docs/COPYING`, and the header of every
engine file). The software renderer is Quake's (`d_*.c`, `r_*.c`), with
Raven's translucency and model scaling added.

`engine/hexen2/Makefile`, target `h2`, is the software-renderer client.
Platform files are chosen by the Makefile, one per job: `sys_unix.c`,
`vid_sdl.c`, `in_sdl.c`, `snd_sys.c` with `snd_sdl.c`, `net_bsd.c` with
`net_udp.c`, `cd_*.c`, `midi_*.c`. A port replaces those and leaves the rest
unchanged.

## Game data

The owner's Steam install is accepted as it is. `quakefs.c:78-90` knows the
1.11 PAK files by number of files, directory CRC and size:

| File | Size | Files | CRC | In the Steam folder |
|---|---|---|---|---|
| `data1/pak0.pak` | 22704056 | 696 | 34289 | yes, the same |
| `data1/pak1.pak` | 75601170 | 523 | 2995 | yes, the same |

The engine printed "Playing the registered version." The 1.03 CD version
would stop with "You must patch your installation with Raven's 1.11 update".
Both PAK files are needed: with `pak0.pak` alone the engine stops ("no proper
Raven data").

The 1.11 patch put four files next to the PAK files, and they are not in
them: `progs.dat`, `progs2.dat`, `strings.txt`, `hexen.rc`. Steam has them as
`PROGS.DAT`, `PROGS2.DAT`, `Strings.txt`, `Hexen.rc`. Linux wants small
letters (symlinks in `gamedata/data1`); FAT on the card does not care.
`infolist.txt` is not there and is not needed (mission pack only).

There are **no demos** in the PAK files (`demo1` to `demo3` are levels, the
levels of the demo version). For a timedemo the scout recorded one:
`scout-run/user/data1/bench.dem`, 1096 frames in `demo1` (Blackmarsh), a
paladin that walks, turns, attacks and jumps by a script of `wait` commands
(`mkbench.cfg`).

The music is MIDI (16 files in the PAK files). The engine plays it through
a MIDI driver of the system or through its own Timidity with GUS patches;
neither is on the badge. See the open questions in `NOTES.md`.

## Measured on the PC

Host: x86-64, GCC, `-O2`, one core, SDL 1.2 (sdl12-compat) with the dummy
video driver, `USE_X86_ASM=no`, no sound.

| What | Result |
|---|---|
| `timedemo bench` at 400x240 | 1096 frames in 1.8 s, 616.8 fps (PC only) |
| Size of the client binary | 767640 bytes (PC only, x86-64, unstripped) |
| Heap the engine asks for | 32 MB (`sys_unix.c:53`, `STD_MEM_ALLOC`), `-heapsize <KB>` changes it |
| Heap that loads the largest levels | 14 MB: `egypt1`, `village2`, `tower` load with 2.0 MB left for the cache; 12 MB fails in `Hunk_AllocName` or `FS_LoadFile` (PC only, 64-bit pointers) |
| The same with 16 MB and 20 MB | 3.8 to 4.0 MB and 7.9 to 8.1 MB left for the cache |
| Zone | 256 KB main zone (`zone.c:36`) plus 256 KB for static textures, inside the heap |
| Z-buffer and surface cache at 400x240 | 1074464 bytes from the top of the hunk (surface cache 861 KB) |

For these numbers the scout changed two lines in a throw-away copy:
`Z_DEBUG_COMMANDS` to 1 in `zone.c` (for `sys_memory`), and the 12 MB floor
in `vid_sdl.c:191,237`, which refuses a video mode when the heap is smaller
than the buffers plus 13.5 MB. The port has its own video driver and no such
floor.

No 32-bit SDL is on this machine, so the heap numbers are for 64-bit
pointers. On the 32-bit badge the hunk needs less.

## What the badge must not have

- x86 assembly: 20 `.asm` files (`d_*.asm`, `r_*.asm`, `snd_mixa.asm`,
  `worlda.asm`, `math.asm`, `sys_ia32.asm`). `USE_INTEL_ASM` is only set by
  the Makefile for x86; without it `id386` is 0 (`sys.h:107-112`) and every
  routine has its C version.
- Unaligned access: `UNALIGNED_OK` is 0 for every CPU but x86 (`sys.h:149-153`).
- Byte order: found at run time (`COM_ValidateByteorder`).
- HexenC: the progs VM of Quake with Raven's extra opcodes (`pr_exec.c`).
  Offsets are 32-bit ints, as on the PC of 1997. `progs.dat` is 953 KB,
  `progs2.dat` 898 KB; the engine picks one per level by `maplist.txt`.
- `char`: unsigned on RISC-V, as on PowerPC and ARM, which the engine supports.

## Risks

- Memory: 32 MB of PSRAM for the heap, three RGB565 pictures, the panel's two
  framebuffers and the engine's static data. Quake runs with a 20 MB heap on
  the same badge.
- Speed: Quake's renderer runs `timedemo demo1` at 26.8 fps on the badge
  (tanmatsu-quake). Hexen II's levels have more polygons and its models are
  larger (up to 611 KB).
- Music: none without a MIDI synthesiser.

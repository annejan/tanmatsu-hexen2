# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-3.0-or-later
#
# Hexen II as an ESP-IDF component.
#
# The engine comes from the uhexen2/ submodule (Hammer of Thyrion,
# sezero/uhexen2), unchanged. This file lists the sources that the engine's
# own engine/hexen2/Makefile compiles for "make h2" (the software renderer)
# without x86 assembly, with these differences:
#  - port/h2_sys.c and h2_tanmatsu.c take the place of sys_unix.c,
#    port/h2_vid.c that of vid_sdl.c, port/h2_input.c that of in_sdl.c;
#  - port/h2_snd.c takes the place of snd_sys.c and the sound drivers;
#  - port/h2_net.c takes the place of net_bsd.c: the loopback driver only,
#    so net_dgrm.c and net_udp.c are not in the build;
#  - music: the engine's bgmusic.c with no codecs, the MIDI driver in
#    port/h2_midi.c (OPL3, components/adlmidi), and cd_null.c.

set(U ${CMAKE_CURRENT_LIST_DIR}/uhexen2)
set(G ${U}/engine/hexen2)
set(H ${U}/engine/h2shared)
set(C ${U}/common)

if(NOT EXISTS ${G}/host.c)
    message(FATAL_ERROR "The Hexen II engine is missing. Run: git submodule update --init --recursive")
endif()

# SOFTOBJS of the engine's Makefile
set(soft_srcs
    ${H}/d_edge.c ${H}/d_fill.c ${H}/d_init.c ${H}/d_modech.c ${H}/d_part.c
    ${H}/d_polyse.c ${H}/d_scan.c ${H}/d_sky.c ${H}/d_sprite.c ${H}/d_surf.c
    ${H}/d_vars.c ${H}/d_zpoint.c ${H}/r_aclip.c ${G}/r_alias.c ${H}/r_bsp.c
    ${H}/r_draw.c ${H}/r_edge.c ${H}/r_efrag.c ${H}/r_light.c ${G}/r_main.c
    ${G}/r_misc.c ${G}/r_part.c ${H}/r_sky.c ${H}/r_sprite.c ${H}/r_surf.c
    ${H}/r_vars.c ${H}/screen.c ${H}/draw.c ${H}/model.c
)

# COMMONOBJS of the engine's Makefile
set(common_srcs
    ${H}/snd_dma.c ${H}/snd_mix.c ${H}/snd_mem.c ${H}/snd_codec.c ${H}/bgmusic.c
    ${H}/cd_null.c
    ${G}/net_loop.c ${G}/net_main.c
    ${G}/chase.c ${G}/cl_demo.c ${G}/cl_effect.c ${G}/cl_inlude.c
    ${G}/cl_input.c ${G}/cl_main.c ${G}/cl_parse.c ${G}/cl_string.c
    ${G}/cl_tent.c ${G}/cl_cmd.c ${G}/console.c ${G}/keys.c ${G}/menu.c
    ${G}/sbar.c ${G}/view.c ${H}/wad.c ${H}/cmd.c ${C}/q_endian.c
    ${H}/link_ops.c ${H}/sizebuf.c ${C}/strlcat.c ${C}/strlcpy.c
    ${C}/qsnprint.c ${H}/msg_io.c ${H}/common.c ${H}/debuglog.c
    ${H}/quakefs.c ${C}/crc.c ${H}/cvar.c ${H}/cfgfile.c ${G}/host.c
    ${G}/host_cmd.c ${H}/host_string.c ${H}/mathlib.c ${H}/pr_cmds.c
    ${H}/pr_edict.c ${H}/pr_exec.c ${G}/sv_effect.c ${G}/sv_main.c
    ${G}/sv_move.c ${G}/sv_phys.c ${G}/sv_user.c ${G}/world.c ${H}/zone.c
    ${H}/hashindex.c
)
set(engine_srcs ${soft_srcs} ${common_srcs})

set(port_srcs
    port/h2_files.c
    port/h2_input.c
    port/h2_midi.c
    port/h2_net.c
    port/h2_pad.c
    port/h2_snd.c
    port/h2_sys.c
    port/h2_tanmatsu.c
    port/h2_vid.c
    port/usb_mouse.c
    port/usb_pad.c
)
if(NOT H2_RELEASE)
    # Test runs from a script on the card, with a made-up gamepad
    list(APPEND port_srcs port/autorun.c port/usb_pad_test.c)
endif()

idf_component_register(
    SRCS ${engine_srcs} ${port_srcs}
    INCLUDE_DIRS port
    PRIV_REQUIRES
        adlmidi
        badge-bsp
        esp_mm
        esp_pm
        esp_timer
        esp_system
        fatfs
        freertos
        lwip
        tpk_audio
        tpk_badge_hid
        tpk_crashlog
        tpk_display
        tpk_sdlog
    LDFRAGMENTS linker.lf
)

# Where the files find the engine's headers. Not in the component's own list
# of folders: the engine has a common.h, a net.h and more with names that
# other headers could mean too. -iquote is only for #include "...".
target_compile_options(${COMPONENT_LIB} PRIVATE "-iquote${G}" "-iquote${H}" "-iquote${C}")

# The engine knows its platforms by the compiler's own macros, and the
# ESP-IDF toolchain has none of them: a Unix without its sound and MIDI
# drivers is the nearest. PLATFORM_BSD is only read by net_sys.h, for a
# struct sockaddr that starts with sa_len, as lwIP's does. DRAW_PROGRESSBARS: the bars while a level loads
# (port/h2_vid.c, D_ShowLoadingSize()).
target_compile_definitions(${COMPONENT_LIB} PRIVATE
    PLATFORM_UNIX=1 PLATFORM_BSD=1 NO_ALSA_AUDIO NO_OSS_AUDIO NO_SUN_AUDIO NO_SDL_AUDIO
    DRAW_PROGRESSBARS NDEBUG=1)

# GCC 15 compiles C23 by default, where false and true are keywords and ()
# is (void): the engine is C89 with GNU additions.
target_compile_options(${COMPONENT_LIB} PRIVATE "-std=gnu11")

# port/h2_vid.c reads the 8-bit picture and writes the RGB565 one 32 bits at
# a time, and the engine is from 1997.
target_compile_options(${COMPONENT_LIB} PRIVATE "-fno-strict-aliasing")

# No warnings for the engine, and the old ways of C that newer compilers stop
# at are allowed.
set_source_files_properties(${engine_srcs} PROPERTIES COMPILE_OPTIONS
    "-w;-Wno-error=implicit-function-declaration;-Wno-error=int-conversion;-Wno-error=incompatible-pointer-types;-fno-strict-aliasing")

# The port's files include the engine's headers: quakedef.h defines
# __STRINGIFY again after newlib's sys/cdefs.h (a warning without a name, so
# it cannot be turned off by itself), and cvar_t is filled in the engine's
# way, with the first three fields only. Warnings stay warnings there.
set_source_files_properties(${port_srcs} PROPERTIES COMPILE_OPTIONS
    "-Wno-error;-Wno-missing-field-initializers")

# port/h2_files.c: a pool for the PAK files and aligned big reads, under the
# engine's own fopen(), fclose() and fread().
foreach(sym fopen fclose fread)
    target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=${sym}")
endforeach()

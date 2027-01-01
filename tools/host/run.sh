#!/usr/bin/env bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: GPL-2.0-or-later
#
# Plays Hexen II on a PC from a script (port/autorun.h), with a made-up
# gamepad whose reports go through the port kit's own decoder:
#
#   tools/host/run.sh <folder with data1/pak0.pak> <script> [the engine's arguments]
#
# The folder must be one to write in: config.cfg, the saved games and the
# pictures (shots/) go there. It needs managed_components/: build for the
# badge once. And gcc -m32, as the badge.
set -euo pipefail
root=$(cd "$(dirname "$0")/../.." && pwd)
data=$(cd "$1" && pwd)
script=$2
shift 2
out=$root/build/host
mkdir -p "$out"
U=$root/components/hexen2/uhexen2
G=$U/engine/hexen2
H=$U/engine/h2shared
C=$U/common
port=$root/components/hexen2/port
kit=$root/port-kit/components
managed=$root/managed_components
include=(-I "$root/tools/host/stubs" -I "$port" -I "$managed/badgeteam__badge-bsp" -I "$managed/badgeteam__hid-host/include"
    -I "$managed/espressif__usb_host_hid/include" -I "$kit/tpk_badge_hid/include" -I "$kit/tpk_crashlog/include" -I "$kit/tpk_audio/include"
    -I "$kit/tpk_display/include" -I "$root/port-kit/test/stubs" -iquote "$G" -iquote "$H" -iquote "$C")
flags=(-m32 -O1 -g -D_GNU_SOURCE -fno-strict-aliasing -std=gnu11 -DNO_ALSA_AUDIO -DNO_OSS_AUDIO -DNO_SUN_AUDIO -DNO_SDL_AUDIO
    -DDRAW_PROGRESSBARS -DNDEBUG=1 "${include[@]}")
objects=()
# The engine's lists of files, as the badge's build has them
for name in $(sed -n '/^set(\(soft\|common\)_srcs/,/^)/p' "$root/components/hexen2/CMakeLists.txt" | grep -o '{[GHC]}/[a-z_0-9]*\.c'); do
    case $name in
        "{G}"*) file=$G/${name#*/} ;;
        "{H}"*) file=$H/${name#*/} ;;
        *) file=$C/${name#*/} ;;
    esac
    object=$out/$(basename "$file").o
    objects+=("$object")
    [ "$object" -nt "$file" ] || gcc "${flags[@]}" -w -Wno-implicit-function-declaration -Wno-int-conversion \
        -Wno-incompatible-pointer-types -c "$file" -o "$object"
done
gcc "${flags[@]}" -Wall -Wno-unused -o "$out/hexen2" \
    "$root/tools/host/main.c" "$port"/{autorun,usb_pad,usb_pad_test,h2_pad,h2_input,h2_net,h2_sys,h2_vid}.c \
    "$kit/tpk_badge_hid/src/badge_hid_drivers.c" "$managed"/badgeteam__hid-host/src/hid_{gamepad,layout}.c "${objects[@]}" -lm
cp "$script" "$data/autorun.txt"
"$out/hexen2" "$data" "$@"

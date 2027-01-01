#!/bin/sh
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: CC0-1.0
#
# Writes metadata/LICENSE, the licence file that goes into the app store with
# the binary: the root LICENSE (the overview and the GPL version 3), then
# the full text of every other licence of a part of the binary
# (LICENSES/*.txt).
set -e
cd "$(dirname "$0")/.."
out=metadata/LICENSE
{
    cat LICENSE
    for f in LICENSES/*.txt; do
        id=$(basename "$f" .txt)
        [ "$id" = GPL-3.0-or-later ] && continue
        # Of a font in the port kit's menu, which the app does not build.
        [ "$id" = OFL-1.1 ] && continue
        echo
        echo "================================================================"
        echo "$id"
        echo "================================================================"
        echo
        cat "$f"
    done
} > "$out"
wc -c "$out"

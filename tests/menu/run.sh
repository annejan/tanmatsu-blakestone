#!/bin/bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# The app's own menu on a PC: tests/menu/run.sh <folder for pictures>. Needs
# managed_components (a badge build fetches them), for the BSP's headers.
set -e
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
menu=$repo/port-kit/components/tpk_menu
managed=$repo/managed_components
mkdir -p "$1"
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
mkdir "$out/card"
flags="-O1 -g -Wall -fsanitize=address,undefined -I $menu/test/stubs -I $managed/badgeteam__badge-bsp
    -I $managed/badgeteam__hid-host/include -I $repo/port-kit/components/tpk_badge_hid/include -I $menu/include
    -I $menu/src -I $menu/test -I $repo/components/bstone/port -I $repo/components/bstone/port/badge
    -I $repo/components/bstone/bstone/src/bstone/src"
for file in tpk_menu tpk_menu_draw tpk_menu_font; do
    gcc $flags -c "$menu/src/$file.c" -o "$out/$file.o"
done
g++ $flags "-DBS_SD_MOUNT=\"$out/card\"" -o "$out/test_menu" "$here/test_menu.cpp" \
    "$repo/components/bstone/port/badge/bs_app.cpp" "$out"/*.o
"$out/test_menu" "$1"

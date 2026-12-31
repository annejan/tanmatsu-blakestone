#!/bin/bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Short presses of a gamepad and a mouse, on a PC: tests/input/run.sh. Needs
# managed_components (a badge build fetches them), for the headers.
set -e
here=$(cd "$(dirname "$0")" && pwd)
repo=$(cd "$here/../.." && pwd)
kit=$repo/port-kit managed=$repo/managed_components
out=$(mktemp -d)
trap 'rm -rf "$out"' EXIT
flags="-O1 -g -Wall -Wno-unused-function -fsanitize=address,undefined -ffunction-sections -fdata-sections
    -I $here/stub -I $kit/test/stubs -I $managed/badgeteam__badge-bsp -I $managed/badgeteam__hid-host/include
    -iquote $managed/espressif__usb_host_hid/include -I $kit/components/tpk_badge_hid/include -I $kit/components/tpk_badge_hid/src
    -I $kit/components/tpk_menu/include -I $repo/components/bstone/port -I $repo/components/bstone/port/badge
    -I $repo/components/bstone/bstone/src/bstone/src"
gcc $flags -c "$here/usb.c" -o "$out/usb.o"
g++ -std=c++17 $flags -Wl,--gc-sections -Wl,--unresolved-symbols=ignore-all -o "$out/test_input" "$here/test_input.cpp" \
    "$repo/components/bstone/port/bs_pad.cpp" "$out/usb.o"
"$out/test_input"

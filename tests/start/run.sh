#!/bin/bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# The marks of the start (main/start.c) on a PC: tests/start/run.sh <folder>
set -eu
here=$(cd "$(dirname "$0")" && pwd)
out=${1:?folder for the program and the memory file}
mkdir -p "$out"
cc -std=gnu17 -g -Wall -Wextra -Werror -fsanitize=address,undefined -I"$here/stub" -I"$here/../../main" \
	"$here/start_test.c" "$here/../../main/start.c" -o "$out/start_test"
rtc=$out/rtc.bin
failed=0
start() { # case, then the lines that must be there
	local text
	text=$("$out/start_test" "$1" "$rtc")
	shift
	for want in "$@"; do
		if ! grep -qF -- "$want" <<<"$text"; then
			echo "FAILED: no '$want' in:"
			echo "$text"
			failed=1
		fi
	done
}
rm -f "$rtc"
start fine "hung 0" "ended: running in step 9"
start hang "hung 0" "ended: restart in step 4"
start fine "hung 1" "The last start (12345678) hung for 20 s in step 4, badge" "MEPC 0x40001234 RA 0x40005678" \
	"stack: 0x40010000 0x40010032" "ended: running in step 9"
start fine "hung 0" "ended: running"
# A start that only reports, and hangs too, goes to the launcher.
start hang "ended: restart"
start hang "hung 1" "ended: launcher"
start fine "hung 0" "ended: running"
# What the launcher leaves there.
for _ in 1 2 3 4 5 6 7 8; do
	head -c 92 /dev/urandom >"$rtc"
	start fine "hung 0" "ended: running"
done
[ $failed = 0 ] && echo "start: all passed"
exit $failed

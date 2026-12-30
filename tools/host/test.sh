#!/bin/bash
# SPDX-FileCopyrightText: 2026 Anne Jan Brouwer
# SPDX-License-Identifier: MIT
#
# Plays both games by script on a PC:
#   tools/host/test.sh <build folder> <folder with aog/ and ps/> <output folder> [test ...]
# Tests: play load pad mouse, and badge (the script for a badge with nobody
# at it), elevator (the same for the elevator alone), endgame (F7 at once).
# "load" needs the saved game of "play" before it.
set -u
here=$(cd "$(dirname "$0")/../.." && pwd)
build=$(realpath "$1") data=$(realpath "$2") out=$3
shift 3
[ $# -gt 0 ] || set -- play load pad mouse badge elevator endgame
failed=0
for game in aog ps; do
    for test in "$@"; do
        folder=$out/$game-$test
        [ "$test" = load ] && folder=$out/$game-play
        [ "$test" = load ] || rm -rf "$folder"
        mkdir -p "$folder"
        script=$here/tests/$test-$game.txt
        [ "$test" = elevator ] && script=$here/tests/badge/elevator-$game.txt
        [ "$test" = badge ] && script=$here/tests/badge/run-$game.txt
        (cd "$folder" && timeout "${LIMIT:-120}" "$build/blakestone" "$data" $game "$script" "$test.wav" >"$test.log" 2>&1)
        code=$?
        if [ $code -eq 0 ] && ! grep -q "FAILED\|runtime error\|Sanitizer" "$folder/$test.log"; then
            echo "$game $test: passed, $(grep -o '[0-9]* checks' "$folder/$test.log")"
        else
            failed=1
            echo "$game $test: FAILED, exit $code"
            grep "FAILED\|Script:\|runtime error\|ERROR" "$folder/$test.log" | cut -c1-200 | sort -u | head -12
        fi
    done
done
exit $failed

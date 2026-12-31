# Notes

`SCOUT.md` has the choice of the engine, the licences and the risks as they were before the first build.

## Decisions

- **One app, one game a start.** bstone keeps its state in globals and cannot start twice: after a game the app goes back to the
  launcher. A menu of the port kit chooses the game, also when only one is on the card, because it has the volume and the list of keys.
- **Upstream stays unchanged.** The build copies bstone's files and changes the copies by find and replace
  (`components/bstone/patches.cmake`). Each old text must be there exactly once, so an update of the submodule that moves
  something stops the build. A second `bs_patch` for one file is an error too: it would undo the first.
- **The picture is 400x200** with pixels 1.2 times as tall as wide: 800x480 on the panel. The view of the game uses the whole
  width; menus and status bar keep 320.
- **`double` is a `float`** in the engine (`shim/bs_prefix.h`), because the P4 has no `double` in hardware. The system's headers
  come first and keep theirs. DOSBox's sound chip is built without the change.
- **Own loops for walls, sprites and floors** (`port/bs_draw.cpp`) in fixed point, from bstone's: 8.24 for walls, 12.20
  for sprites.
- **Own mixer** (`port/bs_mixer.cpp`). It plays the digitised sounds where they lie in `VSWAP`. bstone's own keeps each as `float`
  at 44100 Hz: 25 MB or more.
- **Internal memory** (`linker.lf`): the picture the game draws on (80,000 bytes), a copy of the table of shades (16,896), the texture of
  floor and ceiling (8,192), the sound chip's waves (8,192); the code of the drawing loops, the mixer and the sound chip in IRAM. All
  other static data of bstone is in PSRAM.
- **The left space bar fires** in play and is a space in menus and names. The other two open doors. The three bars share one
  scancode; only the BSP's navigation events tell them apart.
- **The power button** opens the game's menu. When the game has not looked at the keys for 5 seconds it goes to the launcher.
- **Names of savegames** are proposed ("MISSION 1 FLOOR 2"), because a gamepad has no letters.
- **Out of the menus**: what this port does not have (window, renderer, texture filters, sound driver, OPL3 type).

## Numbers

| What | Number | How |
|---|---|---|
| Difference between bstone's drawing with `double` and this port's, on the same moments | 0 to 67 of 80,000 pixels in 40 pictures of both games | measured, PC |
| Test build, `application.bin` | about 1,395,200 bytes, 22 pages | measured |
| Release build, `application.bin` | 1,353,168 bytes in 0.1.0; 1,368,608 in 0.1.1; 1,371,056 in 0.1.2, 21 pages | measured |
| Static data in internal memory, 0.1.2 against 0.1.1 | 728 bytes more | measured, from the ELF files |
| Internal memory for static data (all of the app) | 159 KB, with 88 KB of code in IRAM beside it | measured, from the ELF file |
| bstone's static data in PSRAM | 0.23 MB | measured, from the ELF file |
| Files on the card | 9.7 MB for both games | measured |
| A savegame | 4 to 12 KB | measured, PC |
| Peak of the sound, music and effects at the game's own volumes | 27,300 of 32,767; nothing clipped in 3.4 minutes | measured, PC |
| Pictures a second in both games | 70.0, the engine's own limit; the longest took 16.9 ms | measured, badge, build e910653 |
| Of a picture: walls 2.0 to 2.7 ms, floors 0.1 to 1.3, things 0.0 to 0.2, menus and colours 3.6 | | measured, badge, build e910653 |
| Free while playing | 178 KB internal, 25.3 to 25.8 MB PSRAM | measured, badge, builds e910653 and 107cf57 |
| Start to the main menu, a script that presses a key each second | 18.5 s and 17.7 s, see "The start" | measured, badge, build 107cf57 |
| Reading the game's files up to the first look at the keys | 7725 KB in 745 ms, 8084 KB in 778 ms | measured, badge, build 107cf57 |
| Start of one AdLib effect, before | 550 ms | estimated from the statistics on the badge, build 107cf57 |
| The same, rounds of the loop that looks for the attack rates | 20,148,091 before, 10,215 now, the same 62 rates | measured, PC |
| Counting the statistics of a floor, with the fade before it | 28.5 s before (badge, build 107cf57); 5.9 s now (PC with the badge's times) | measured |

## Tests on the PC

`tools/host/test.sh` plays both games by script, with a clock of its own, so a run is always the same and takes seconds. `play` (keys alone):
a new game, walk, shoot, a door, an informant, the way to the next floor, save, quick save, the menu, leave. `load` in a new process.
`pad` with a gamepad alone, `mouse` the menus with a mouse alone. `badge` is the script for a badge with nobody at it.
`tests/menu/run.sh` plays the app's own menu with keys, a gamepad and a mouse, and the pages for missing files.
All pass, also with the address and undefined behaviour sanitizers.

The scripts move the player to a door, an informant and an elevator and unlock the next floor: they do not find the way
there.

## The first run on the badge

`tests/badge/run-aog.txt` and `run-ps.txt` go to `/blakestone` on the card, or `elevator-aog.txt` and `elevator-ps.txt` under those names. A test build renames such a file to `ran-….txt`, plays it at
volume 30 and leaves. If both are there it takes `run-aog.txt` first and the other at the next start.

What the log `/blakestone/blakestone-log.txt` should say:

- `Keyboard task raised`, `USB host started`, `Aliens of Gold: all files are there`, `Found "Blake Stone: Aliens Of Gold" v2.1`
- a line `Speed: … pictures in … s, … a second` for standing, turning, walking and turning on the next floor
- a heartbeat every 5 seconds with the pictures a second, free memory, the free stack, and the sound's part of its core
- `The script ended: 21 checks, 0 failed` (20 for Planet Strike; 16 and 20 for the two elevator scripts), then `Quitting to the launcher`

## The first run: the elevator

In the first run (build e910653) the elevator step failed in both games. The cause was the script, not the game. After the
floor's statistics came up it waited 4.5 seconds and then pressed the key for the next floor. While the statistics are still
counted, a key only ends the counting. On the PC, where a picture and a sleep cost nothing extra, 4.5 seconds were enough; on the badge
they were not. The key was lost, and the next one chose the floor where the player already was:

- Aliens of Gold does nothing then and stays on the elevator's panel ("Current floor: 1, Select a floor"). That was the "menu"
  that the script could not leave. Escape would have left it.
- Planet Strike takes it for "stay here" and plays on.

The host program with `BS_SLOW=1` has the badge's times for a sleep and a picture. With it the old scripts failed on the PC in the same
steps, with the same state at the end. The scripts now wait for the value `elevator`: the floor under the frame, -1 while the
statistics are counted. `tests/badge/elevator-aog.txt` and `elevator-ps.txt` prove the elevator alone, also that a closed floor
stays closed and that the way back works.

`VL_WaitVBL()` now waits for the next 70th of a second, as a VGA card did, and not for a 70th after the drawing.

## The statistics, and the start of a sound

In build 107cf57 both elevator scripts passed, but the statistics took 28.5 seconds on the badge. That was not the pace of the
original. In its source (`ShowRatio()` in `3D_AGENT.C`, of 2013) each of the 48 steps of a bar waits for one picture of the VGA card,
a 70th of a second. Every second step starts an effect, and each bar that is not empty ends with one that is waited for: 161 steps of a
140th of a second, 1.15 s. The scripts see 80 steps and three such bars: 80 / 70 + 3 x 1.15 = 4.6 s.

The rest was the start of the effects, 43 times about 550 ms. bstone starts DOSBox's sound chip anew for each AdLib effect. Each start looks
for the 62 attack rates of the chip by trying: 20 million rounds of a loop. A PC does not notice it; the badge stood still for
half a second, also in play and at each step in a menu. The runs on the badge did not show it, because their measured
seconds had digitised effects only. Now the loop takes all rounds that only add to a counter in one step.

A second fault came to light there. A new effect of the menus or the player did not end the one before it: bstone's
`stop_and_remove_voice()` only forgets it. With four chips for effects a bar's last effect could then be lost, with the wait for it. Now
it ends, as in the original and as for all other sounds.

The scripts have a line `sounds` for this: how many started, how many were lost, and the longest start.

## Colours that look wrong and are not

The pictures of the elevator from the badge are the same as bstone's own drawing on the PC, pixel for pixel, but for things that move.

- "-- TELEPORT DISABLED --" is dark in some pictures: its colour is one of two that take turns (0xF5, the same in the original's source).
- The dark blue text on the elevator's panel in Aliens of Gold ("Current floor: / Select a floor.") is bstone's colour 0x97.
  Apogee published the source of Planet Strike only, so there is nothing to compare it with. It stays.

## The start

| Until | Aliens of Gold | Planet Strike |
|---|---|---|
| the first line of the log | 5.2 s (5.0) | 5.2 s (5.2) |
| the app's own checks done, the game starts | 5.6 s (6.1) | 5.7 s (5.6) |
| the checksums of all files | 7.3 s (9.3) | 7.2 s (8.8) |
| sound and picture | 7.8 s (10.9) | 7.8 s (10.5) |
| main menu, a key a second through the title screens | 18.5 s (21.7) | 17.7 s (20.5) |

Measured on the badge, build 107cf57, in brackets build e910653. The game reads 7.7 and 8.1 MB up to its first look at the keys.
Large reads now go through a buffer that the card's driver can write into (`bs_read()`); before, they went 2 KB at a time. That saves
about 3 seconds. Of the first 5.2 seconds the app spends 2.3: 0.1 before `app_main()`, 1.6 for the badge, 0.6 for the card. The other
2.9 seconds pass before the chip's timer runs. The title screens have sounds and music, which now start faster too; that is not measured
yet. A player who does not want the title screens can switch them off in the game: GAME OPTIONS, SWITCHES2, SKIP INTRO/OUTRO.

## Version 0.1.2: the launcher's volume, short presses

- **Volume.** `app_main()` takes `tpk_audio_launcher_volume()`. The settings file says `format 2` and has a volume only when the player
  set one in this app. A file without `format` is from 0.1.1 or older, which always wrote a volume: 80 there counts as none. Somebody who
  chose 80 on purpose loses it once. Headphones that go in while the app runs do not change the volume.
- **How loud the game is by itself** (measured on the PC, 14 scripted runs): the highest peak is -1.3 dBFS, seconds with shots and voices are at
  -12 to -15 dBFS RMS. The music alone is much softer: a typical second is at -33 to -36. One percent of volume is about
  0.9 dB, so at 70 the game is some 9 dB softer than at the old 80. That may be too soft for the music on the speaker; nobody listened yet.
- **Short presses.** A press that began and ended between two looks was lost: of the gamepad in any menu, of the mouse in play as well.
  `ask()` now uses the kit's `badge_hid_look()` in the app's menu and in the game's own menus, and `bs_machine_event()` gives a click's two
  halves to two looks. `tests/input/run.sh` tests it with the kit's USB code; with the code of 0.1.1 it fails in nine places.
- The kit's own marks for the start (`tpk_start.h`, 0.3.0) came from this port's `main/start.c`. The app keeps its own: it is what 0.1.1
  was released with. Changing over would drop `main/start.c`, most of `main/entry.c` and `tests/start`.

## The hang at a start on 30 December

Seen once on the badge with the release 0.1.0, by hand: right after the click on the icon the panel stayed light blue. Directly before it
another app was removed from AppFS in the launcher. The same build then started well each time. No address, no log. The cause is not found.

What was read and tried for this app's own start, from the first instruction to the first picture (reading, except where a test is named):

- What the launcher leaves in RTC memory cannot stop the start: the port kit compares numbers and has only loops with an end.
- A panic in the start is not a panel that stays blue. The release restarts silently into the app, that start only reports and goes to the
  launcher, and a second panic goes there directly.
- **A start that waits for ever does stay blue.** The release had no stall detector: it needs `CONFIG_FREERTOS_USE_TRACE_FACILITY`, which
  `sdkconfigs/release` switched off, in the test build too. It would also have begun only after the start. ESP-IDF ends the bootloader's
  watchdog before `app_main()`.
- Waits without an end that the start can meet, all in ESP-IDF: the DSI clock and lanes (`esp_lcd_mipi_dsi_bus.c:97` and `:100`), the
  reads from the panel (`mipi_dsi_hal.c:218` and `:220`) and the I2C bus that stays busy (`i2c_master.c:642`). For the reads from the panel
  the component `mipi_dsi_abstraction` has an option with a limit, which is off here and in the sibling ports that were looked at. That one
  of them was the cause is not proved.
- With an end: the coprocessor (10 s for each transfer), the SD card (three tries, limits in `sdmmc`), the settings in flash.

Since then `main/start.c` marks each step in RTC memory (`bs_start`) and restarts after 20 seconds in one step. The next start writes the
step and the addresses to the card. `tests/start/run.sh` tests that part on a PC. `BS_START_TEST=1 make build RELEASE=1 DEVICE=tanmatsu` makes a build
that hangs in the start, `2` one that crashes. Both ran on the badge on 30 December: each went back to the launcher and left its report on
the card, the first with "hung for 20 s in step 4, badge", the second with the address of the crash.

The new build then started 20 times out of 20 on the badge, each time directly after another app was written to AppFS and removed over
BadgeLink. The launcher's own Uncache was not used, so that way is not tried again. The hang did not come back and its cause stays open.

The stall detector stayed quiet on the badge while the menu and then the question of F7 stood for 75 seconds each. That it ends a game that
stands still was not tried on the badge.

Limits: what hangs before `app_main()` leaves no report. When the start for the report hangs as well, the badge goes to the launcher without
one. Without a card there is no report.

## The random player

`monkey <seed> <ms>` in a script plays at random. A run of a minute with Planet Strike on the PC found a crash that is in bstone 1.3.4: F7 and Y end
the game through `Died()`, which turns the view to the killer, and `killerobj` is null when nobody killed the player before. Both games
crashed each time on the PC (`tests/endgame-*.txt`), with the change in `patches.cmake` neither does, on the PC and on the badge.

## Open questions

- The hang at a start, see above.
- The random player stopped Aliens of Gold twice with a message of the engine, not looked into: "'actorat' value out of range" when a floor
  is saved (seed 1, after 314 s) and "Current floor number out of range. (14)" in the elevator (seed 2, after 157 s). The random player goes to
  floors and places without the elevator, so both may come from that.

1. On the badge nothing was tried by hand yet: keys, USB devices, how it sounds. The faster start of an effect ran there by script on 30 December 2026: the elevator's statistics take 5.9 s (was 28.5), the longest start of a sound 16.7 ms.
2. The free first episode (`*.BS1`) is another game to bstone. It could be a third row in the menu; nobody tried it.
3. GOG's files were not tried. bstone knows their checksums if they are of a known release.
4. The games were not played to their end. bstone's float positions could matter in the largest levels; the tests see two
   floors of each game.
5. A savegame is written to a temporary file, then the old one is removed and the new one renamed. A card taken out
   between the two leaves the temporary file only.

## Lessons for the skill

- A release build with `# CONFIG_FREERTOS_USE_TRACE_FACILITY is not set` has no stall detector: `tpk_crashlog_watch()` then only logs a line,
  which a release does not show either. Keep the option on in `sdkconfigs/release`. Source: `sdkconfigs/release`,
  port-kit `tpk_crashlog.c`. Badge: no, read in the build's sdkconfig. Belongs: release.md.
- The stall detector begins after the start, and the start has waits without an end in the panel's and the I2C driver. Mark the steps in
  RTC memory and give each a limit, from the first line of `app_main()`. Source: `main/start.c`. Badge: no. Belongs: diagnostics.md.
- A release can report a crash without a log: compile the crash component and `main.c` with `LOG_LOCAL_LEVEL=ESP_LOG_WARN` and open the
  file only in the start after a crash. Source: `main/CMakeLists.txt`, `main/main.c`. Badge: no. Belongs: diagnostics.md.
- A random player in the host build finds a null pointer within a minute that the scripts of the normal way never meet. Source:
  `components/bstone/port/bs_script.cpp`, `monkey`. Badge: no. Belongs: diagnostics.md.

- DOSBox's `dbopl` takes about half a second for `Chip::Setup()` on the P4: it looks for the attack rates with 20 million rounds. An
  engine that starts the chip for each AdLib effect stops for that long at each one. Leave out the rounds that only add to the
  counter (the same rates, 10,000 rounds), or start the chip once. Source: `components/bstone/patches.cmake`, `dosbox/dbopl.cpp`.
  Badge: yes, the slow start; the repair is not measured there yet. Belongs: audio.md.
- The longest picture of a benchmark says nothing about a sound that did not play in it. Measure the longest start of a sound by itself,
  and look at any step of a script that takes far longer than on the PC with the badge's times. Source: the line `sounds` of
  `components/bstone/port/bs_script.cpp`. Badge: yes, the statistics in build 107cf57. Belongs: diagnostics.md.
- A scripted test that waits a fixed time passes on a PC and fails on the badge: a host clock that costs nothing for a sleep and a picture
  hides it. Give the host a mode with the badge's times (a sleep ends up to 1 ms late, 5.3 ms for a picture) and let scripts wait for
  a state, not for a time. Source: `tools/host/host.cpp`, `BS_SLOW`; the elevator in build e910653. Badge: yes, the failure.
  Belongs: diagnostics.md.
- An unbuffered `read()` can stay aligned at any place in a file: read to `buffer + position % 512` with a buffer aligned to 128. The file
  system copies the first part of a sector, and the rest lands at a whole sector. Source: `components/bstone/port/bs_sys.cpp`,
  `bs_read()`. Badge: yes, 7.7 MB in 745 ms, about 3 s less at the start. Belongs: storage-memory.md.
- The profiler keeps the last minute only: for the start of the app the run must end within a minute. Source: port-kit
  `tpk_profiler.c:29`. Badge: yes. Belongs: diagnostics.md.

- A linker fragment with `file (noflash_text)` places the code only: the file's `.bss` then follows the archive's line with the star,
  here to PSRAM, without a message. A scheme with `text -> iram0_text` and `bss -> dram0_bss` keeps both inside. Look at the
  addresses with `nm`: 0x4ff is internal, 0x48 is PSRAM. Source: `components/bstone/linker.lf`. Badge: no. Belongs: storage-memory.md.
- An engine with `dynamic_cast` needs `CONFIG_COMPILER_CXX_RTTI=y`. `-frtti` for the component alone compiles, and then the link misses
  type information that is not in the libstdc++ without it. Source: `sdkconfigs/tanmatsu`. Badge: no. Belongs: scaffold/toolchain.md.
- An engine that is all `double` can be built as `float` with `#define double float` after all system headers and
  `-fsingle-precision-constant`. Every system header that the engine uses must be in that list: `<iomanip>` and `<locale>` after the
  define fail with "'long' specified with 'float'". Look afterwards for `__muldf3` and its family with `nm` on the objects. Source:
  `components/bstone/shim/bs_prefix.h`. Badge: no. Belongs: scaffold/patching.md.
- A PC build can hide a header that the badge does not have: bstone includes `vulkan/vulkan.h`, which was installed on the PC.
  Source: the last lines of `components/bstone/patches.cmake`. Badge: no. Belongs: scaffold/patching.md.
- A clock of its own in the host build makes scripted runs repeatable, but only when the engine's random seed comes from that
  clock too: bstone's took it from `steady_clock`. Source: `components/bstone/patches.cmake`, `id_us.cpp`. Badge: no.
  Belongs: diagnostics.md.
- The BSP's keyboard task is "Tanmatsu coprocessor interrupt task", priority 0; `xTaskGetHandle()` wants the name cut to
  `configMAX_TASK_NAME_LEN`. Source: `components/bstone/port/badge/bs_input.cpp`, after `tanmatsu-powerslave`
  `components/exhumed/port/ps_input.c`. Badge: no, not in this port. Belongs: scaffold.md.
- The port kit's `test/script.h` plays an app's own menu on the PC, in C++ too, with `-DBS_SD_MOUNT=…` for the card. A question
  takes no key in its first half second. Source: `tests/menu/test_menu.cpp`. Badge: no. Belongs: input.md.
- The stall detector needs `tpk_crashlog_progress()` in the look at the keys. bstone draws nothing while a message waits for a key: with the
  call beside the present alone, 60 seconds at the first message of a floor would have restarted the badge. Found by a scripted
  run on the PC that counted 1 picture in 4 seconds. Source: `components/bstone/port/badge/bs_tanmatsu.cpp`, `bs_game_looks()`.
  Badge: no. Belongs: diagnostics.md.

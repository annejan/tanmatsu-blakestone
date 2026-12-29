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
| Release build, `application.bin` | about 1,353,000 bytes, 21 pages | measured |
| Internal memory for static data (all of the app) | 159 KB, with 88 KB of code in IRAM beside it | measured, from the ELF file |
| bstone's static data in PSRAM | 0.23 MB | measured, from the ELF file |
| Files on the card | 9.7 MB for both games | measured |
| A savegame | 4 to 12 KB | measured, PC |
| Peak of the sound, music and effects at the game's own volumes | 27,300 of 32,767; nothing clipped in 3.4 minutes | measured, PC |
| Pictures a second in both games | 70.0, the engine's own limit; the longest took 16.9 ms | measured, badge, build e910653 |
| Of a picture: walls 2.0 to 2.7 ms, floors 0.1 to 1.3, things 0.0 to 0.2, menus and colours 3.6 | | measured, badge, build e910653 |
| Free while playing | 178 KB internal, 25.4 to 25.8 MB PSRAM | measured, badge, build e910653 |
| Start to the main menu, a script that presses a key each second | 21.7 s and 20.5 s, see "The start" | measured, badge, build e910653 |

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

`VL_WaitVBL()` now waits for the next 70th of a second, as a VGA card did, and not for a 70th after the drawing. So the
statistics count at the pace of the original.

## The start

| Until | Aliens of Gold | Planet Strike |
|---|---|---|
| the first line of the log | 5.0 s | 5.2 s |
| the app's own checks done, the game starts | 6.1 s | 5.6 s |
| the checksums of all files | 9.3 s | 8.8 s |
| sound and picture | 10.9 s | 10.5 s |
| main menu, a key a second through the title screens | 21.7 s | 20.5 s |

Measured on the badge, build e910653. The game reads 7.7 and 8.1 MB up to its first look at the keys (measured, PC). Large reads now go
through a buffer that the card's driver can write into (`bs_read()`); before, they went 2 KB at a time. How much that saves is not
measured yet: the log has a line "Read from the card so far", and "Start:" for the time before the first line. A player who does not
want the title screens can switch them off in the game: GAME OPTIONS, SWITCHES2, SKIP INTRO/OUTRO.

## Open questions

1. On the badge nothing was tried by hand yet: keys, USB devices, how it sounds.
2. The free first episode (`*.BS1`) is another game to bstone. It could be a third row in the menu; nobody tried it.
3. GOG's files were not tried. bstone knows their checksums if they are of a known release.
4. The games were not played to their end. bstone's float positions could matter in the largest levels; the tests see two
   floors of each game.
5. A savegame is written to a temporary file, then the old one is removed and the new one renamed. A card taken out
   between the two leaves the temporary file only.

## Lessons for the skill

- A scripted test that waits a fixed time passes on a PC and fails on the badge: a host clock that costs nothing for a sleep and a picture
  hides it. Give the host a mode with the badge's times (a sleep ends up to 1 ms late, 5.3 ms for a picture) and let scripts wait for
  a state, not for a time. Source: `tools/host/host.cpp`, `BS_SLOW`; the elevator in build e910653. Badge: yes, the failure.
  Belongs: diagnostics.md.
- An unbuffered `read()` can stay aligned at any place in a file: read to `buffer + position % 512` with a buffer aligned to 128. The file
  system copies the first part of a sector, and the rest lands at a whole sector. Source: `components/bstone/port/bs_sys.cpp`,
  `bs_read()`. Badge: no, not measured yet. Belongs: storage-memory.md.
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

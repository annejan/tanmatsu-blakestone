# Blake Stone for the Tanmatsu

Blake Stone: Aliens of Gold (1993) and Blake Stone: Planet Strike (1994), the two shooters by JAM Productions and Apogee, on
the [Tanmatsu](https://tanmatsu.cloud) badge: an ESP32-P4 without a GPU. The engine is
[BStone](https://github.com/bibendovsky/bstone) 1.3.4 by Boris Bendovsky and contributors, made from the source code that
Apogee published in 2013. One app plays both games.

**This repository and the app hold nothing of the games. You need your own copy:**

| Game | Shops |
|---|---|
| Aliens of Gold | [Steam](https://store.steampowered.com/app/358190/), [GOG](https://www.gog.com/en/game/blake_stone_aliens_of_gold) |
| Planet Strike | [Steam](https://store.steampowered.com/app/358310/), [GOG](https://www.gog.com/en/game/blake_stone_planet_strike) |

| State | |
|---|---|
| Version | 0.1.2 |
| Tested on a PC, by scripts | both games: a new game, walking, shooting, a door, an informant, the way to the next floor, saving, loading, leaving; with the keys alone and a gamepad alone, and the menus with a mouse alone |
| Tested on the badge, by a script | both games, at 70 pictures a second, which is the most the engine draws: walking, shooting, a door, an informant, the elevator or teleporter there and back, saving, leaving |
| Tested on the badge, by hand | 0.1.0 was played on 30 December 2026 and ran well, but one start stayed on a light blue screen. The cause is not known. 0.1.1 and 0.1.2 were only run by scripts: 20 starts of 0.1.1 in a row went well, and 0.1.2 passed the scripts of both games, with keys and with simulated gamepad presses |
| Which files | those of Steam. The other releases that BStone knows should work and were not tried. The free first episode (`*.BS1`) does not work in this app. |

## The files on the SD card

Copy the files of one game or of both to these folders on the card. One game is enough.

| Folder | Files | Size |
|---|---|---|
| `/blakestone/aog` | the 12 files `*.BS6` of Aliens of Gold: `AUDIOHED`, `AUDIOT`, `EANIM`, `GANIM`, `IANIM`, `MAPHEAD`, `MAPTEMP`, `SANIM`, `VGADICT`, `VGAGRAPH`, `VGAHEAD`, `VSWAP` | 4.9 MB |
| `/blakestone/ps` | the 10 files `*.VSI` of Planet Strike: the same names without `GANIM` and `SANIM` | 4.8 MB |

In Steam: right click on the game, Manage, Browse local files. The files are in the folder with the game's name. If a file is
missing the app says which.

## Keys

| | Badge or USB keyboard | Controller (USB) | Mouse (USB) |
|---|---|---|---|
| Walk | Arrows, W and S | Left stick, d-pad | |
| Turn | Arrows | Right stick, d-pad | Left and right |
| Step aside | A and D | Left stick | |
| Walk slowly (you run by default) | Shift | B, left trigger | |
| Fire | Left space bar, Ctrl | X, right trigger | Left button |
| Open, talk, use | Middle or right space bar | A | Right button |
| Weapon | 1 to 6, Q and E | L1 and R1 | Wheel |
| Map and results | Tab | Y, Select | |
| Zoom of the radar (Planet Strike) | - and = | L3 and R3 | |
| Save, load | F2 and F3 | In the menu | In the menu |
| Quick save, quick load | F5 and F6 | In the menu | In the menu |
| Menu | Esc, the power button | Start | |
| Leave the game | Menu, LOGOFF | Menu, LOGOFF | Menu, LOGOFF |

On the badge F2 is the orange triangle, F3 the yellow square, F5 the blue cloud and F6 the purple diamond. A USB keyboard's space
bar is the middle one: it opens doors, and Ctrl fires.

In a menu: arrows and Enter, or the controller's stick and A, or the mouse and its left button. Esc, B or the right button goes
back. A question takes Enter, A or the left button for yes. The game proposes a name for a savegame, so that no letters
are needed.

To go to the main menu without the title screens: GAME OPTIONS, SWITCHES2, SKIP INTRO/OUTRO. It also leaves out the end of a game.

The volume keys work everywhere. The app starts at the launcher's volume, until you set one here: then it keeps that one. The app's start menu has the volume, a counter of the pictures a second, and this list of keys.

## Savegames and settings

They are in `/blakestone/saves` on the card, and the app's own settings in `/blakestone/settings.txt`. A savegame takes
4 to 12 KB.

## When something goes wrong

If the game does not answer for five seconds the power button goes back to the launcher. After a crash the badge does that by itself,
also when the game or its start stands still, and writes what it knows to `/blakestone/blakestone-crash.txt` on the card. Please send
that file with a report.
Please open an issue with the game, the floor and what you did.

## Build

    git submodule update --init
    make badgelink                          # once: the tool that talks to the badge
    make build DEVICE=tanmatsu RELEASE=1    # needs ESP-IDF 6.0.2
    make install DEVICE=tanmatsu RELEASE=1
    make run DEVICE=tanmatsu RELEASE=1

With `TEST=1` instead of `RELEASE=1` it is a test build, an app of its own beside the released one. It writes
`blakestone-log.txt` to `/blakestone`, plays a script when there is one (`run-aog.txt` or `run-ps.txt` in `/blakestone`, see
`tests/badge`), and writes a profile when it leaves.

The games also run on a PC without a window, played by scripts that check what happens and write pictures:

    cmake -S tools/host -B build/host
    cmake --build build/host
    tools/host/test.sh build/host <folder with aog/ and ps/> <folder for the pictures>
    tests/menu/run.sh <folder for the pictures>      # the app's own menu; after a build for the badge

BStone is an unchanged submodule. The build changes copies of its files: `components/bstone/patches.cmake`. `NOTES.md` tells
why, with the measurements.

## Licence

The app as a whole is under the GNU General Public License, version 2 or later. [LICENSE](LICENSE) lists the parts, with their
authors and licences.

Blake Stone is a trademark of its owner. This port is not made, endorsed or supported by Apogee Entertainment or by the authors
of BStone.

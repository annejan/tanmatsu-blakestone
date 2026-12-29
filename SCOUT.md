# Blake Stone on the Tanmatsu: scouting notes

2026-12-29, before the first build. What the builds showed is in `NOTES.md`.

## Engine: bstone 1.3.4

| Candidate | For | Against |
|---|---|---|
| **bibendovsky/bstone** e65a6b4 (v1.3.4) | Plays both games and every known release of them, has a software renderer, checks the data by SHA-1, and keeps every SDL call behind its own `bstone_sys_*` interfaces | C++14 with exceptions, `double` in the renderer |
| xXNukem/bstone-3ds 1b85722 | The same engine on a 268 MHz ARM11 with 256 MB | From an older bstone, with a renderer for the 3DS's GPU. Useful to read, not as a base |
| Apogee's source of 2013 (johndrinkwater/blake-stone) | The original | Planet Strike only, 16-bit Borland C and assembly |

bstone is a submodule and stays unchanged. The build copies its files and changes the copies
(`components/bstone/patches.cmake`). The video, sound and system layers are our own files.

## Licence

- The game code is GPL-2.0-or-later: the licence that Apogee gave its source in 2013, kept by bstone. bstone's new files
  are MIT. DOSBox's OPL emulator in it is GPL-2.0-or-later. `LICENSE.txt` and an SPDX line in each file say so.
- GitHub shows no standard licence only because `LICENSE.txt` holds several texts one after the other.
- Not used, so not in the app: SDL, OpenAL Soft, Vulkan and OpenGL headers, xBRZ (GPL-3.0), Nuked OPL3 (LGPL), stb.
- The app as a whole is GPL-2.0-or-later. The games themselves stay commercial: the player brings the files.

## Data

bstone knows each release by the SHA-1 of its files (`id_ca.cpp`). The owner's files:

| Game | Release | Files that match |
|---|---|---|
| Aliens of Gold (Steam) | full, v2.1 | 12 of 12 (`*.BS6`) |
| Planet Strike (Steam) | the only one | 10 of 10 (`*.VSI`) |

`SVSWAP.BS6` is not known to bstone and is not needed. Together the two sets are 9.6 MB on the card.

## Memory (estimated)

| What | Bytes |
|---|---|
| `VSWAP` in memory (walls, sprites, sounds) | 3.2 MB |
| `VGAGRAPH`, `AUDIOT`, maps | 1.5 MB |
| Sprites unpacked, 2 bytes a pixel | up to 5 MB |
| bstone's sound cache: `float` at 44100 Hz from 7000 Hz | 25 MB or more: not kept, see below |

Our own mixer plays the sounds from the `VSWAP` data in place. Then about 12 of the 32 MB are in use.

## Speed (estimated)

The renderer is Wolfenstein 3D's with textured floors: one ray for each column, wall columns, floor rows, sprite columns. At
400x200 that is 60,000 pixels a picture. bstone uses `double` for each pixel of a sprite, a wall and a floor row, and the P4 has
no `double` in hardware. With those loops in fixed point the picture should take 8 to 12 ms, so 35 to 60 pictures a second. With
bstone's own loops it would be under 5.

## Risks

1. `double` in the game code too (positions, line of sight). `float` has 24 bits, the map needs 6 + 16: enough, but it must be
   tested.
2. The OPL emulator on the second core: 14 to 33% of it in tanmatsu-doom.
3. bstone writes a compressed savegame with a checksum. A card pulled out during a write loses that game.
4. The menus ask for a typed name for a savegame, and a gamepad has no letters.

**Go.** Nothing rules it out.

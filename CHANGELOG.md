# Changelog

## 0.1.3

- With a Google Stadia controller each trigger also did what the other one
  does: holding the left one to run or to go slower also fired. Now the right
  one fires and the left one changes the speed. Other controllers work as
  before.
- Built with tanmatsu-port-kit 0.4.3, which has the repair. Still ESP-IDF
  v6.0.2. In the game itself nothing changed: its files, settings and saved
  games stay as they are.

## 0.1.2

- The games start at the volume that is set in the launcher, for the speaker or
  for headphones. A volume that you set in this app stays. The first start after
  the update takes a saved volume of 80 for the old default, not for yours.
- Short presses of a controller in the menus and short clicks of a mouse are no
  longer lost while the badge draws a page.

## 0.1.1

- F7 and then Y, the end of a mission, no longer crashes when no enemy killed
  the player before.
- A start that stands still for 20 seconds, or a game that does for a minute,
  goes back to the launcher.
- After a crash there is a report on the card:
  `/blakestone/blakestone-crash.txt`.

## 0.1.0

The first version.

- Blake Stone: Aliens of Gold and Blake Stone: Planet Strike in one app, with
  the files of the full games.
- AdLib music and effects, digitised effects, savegames.
- 400x200 with the shape of the original's pixels, on the whole panel, at up to
  70 pictures a second.
- The menus and the games work with the keys of the badge alone or with a USB
  controller alone. The menus also work with a USB mouse alone.
- A savegame gets a name without typing.
- The app says which files are missing.

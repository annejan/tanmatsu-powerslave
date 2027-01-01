# Changelog

## 0.1.2

- With a Google Stadia controller each trigger ran and fired at once. Now the
  left one runs and the right one fires. Other controllers work as before.
- Built with tanmatsu-port-kit 0.4.3, which has the repair. In the game itself
  nothing changed: its files, settings and saved games stay as they are.

## 0.1.1

- The game starts at the volume that is set in the launcher, for the speaker or
  for headphones. 0.1.0 always started at 100, the loudest. The volume keys
  change it until you leave the game, as before: it is not saved.
- When the game stands still for 60 seconds, the badge goes back to the
  launcher. In the released 0.1.0 this was switched off by a setting.
- After a crash or a standstill there is a report in `/powerslave/crash.txt`.
- A USB gamepad that numbers its twelve buttons in Sony's order, such as a
  Logitech F310 in its D mode, has the right names for its buttons.
- Saved games and settings of 0.1.0 are read as they are.
- Built with tanmatsu-port-kit 0.4.2 and ESP-IDF v6.1.1 (was v6.0.2).

## 0.1.0

The first version.

- PowerSlave with the files of the DOS Classic Edition: all levels, the film,
  the demo, the music and the voice of King Ramses.
- 400x240, scaled to the whole panel.
- The menus, the map and the questions work with the keys of the badge, with a
  USB gamepad or with a USB mouse.
- A new game without a name gets one.
- Black sides next to the story pictures.
- Esc leaves the credits and the speech of the king.

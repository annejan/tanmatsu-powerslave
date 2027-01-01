# PowerSlave for Tanmatsu

PowerSlave (Lobotomy Software, 1996; Exhumed in Europe) on the
[Tanmatsu](https://tanmatsu.cloud) badge, with PCExhumed, the port of the game
to the EDuke32 version of the Build engine that comes with
[NBlood](https://github.com/NBlood/NBlood). NBlood is a git submodule and is
not changed: the port is a platform layer next to it and a short list of
patches that the build applies to copies.

All 20 levels, the film, the demo, the music and the saved games are there. The
game runs at 400x240, scaled to the whole panel, at up to 60 pictures a second. At the start of levels
1 to 19 it holds that rate.

This repository and the app do not include game data. Bring your own copy.

## Game data

You need the MS-DOS files of PowerSlave, for example "PowerSlave (DOS Classic
Edition)" from [Steam](https://store.steampowered.com/app/1260020/) or
[GOG](https://www.gog.com/en/game/powerslave). Only the Steam release is
tested. There they are in `PowerslaveCE/PWRSLAVE`. Put them in the folder
`/powerslave` on the SD card:

| Files | What for |
|---|---|
| `STUFF.DAT` | The game (27 MB). The only one that must be there |
| `BOOK.MOV` | The film at the start (10 MB) |
| `DEMO.VCR` | The demo behind the menu |
| `MUSIC/Track02.ogg` to `MUSIC/Track19.ogg` | The tracks of the CD (60 MB): the music, and the voice of King Ramses. Without them the king's words are text only |

With the card in a card reader, `tools/copy-data.sh` copies them:

```
tools/copy-data.sh <the DOS files> <the card>/powerslave
```

Settings and saved games go to the same folder. The game saves by itself, after
each level, in one of the five places that you choose at "New game". After a
crash, or when the game stood still for 60 seconds, `/powerslave/crash.txt` has
a report.

The game starts at the volume that is set in the launcher.

GOG's release keeps the film and the music inside an image of the CD. This port
does not read that image.

## Controls

On the badge or a USB keyboard:

| Key | What it does |
|---|---|
| W, A, S, D, or the arrow keys | Walk and turn |
| Left space bar | Fire |
| Middle space bar | Jump |
| Right space bar, or E | Open, use |
| Ctrl | Crouch |
| Shift | Run |
| Fn + C, or F6 | Always run |
| 1 to 7 | Weapons |
| F1, F3 | Choose an item |
| F2, or Enter | Use the item |
| Tab | Map |
| F4 | Brightness |
| F5 | View from behind |
| Fn + Up, Down | Look up and down |
| Fn + Left | Look straight ahead |
| Fn + minus, equals | Smaller, larger view |
| Fn + P | Pause |
| Esc | Menu |
| Fn + F | Frame rate |
| Volume keys | Speaker volume |
| Power button | Leave the game |

A USB gamepad:

| Button | What it does |
|---|---|
| Left stick, right stick | Walk, look |
| Right trigger | Fire |
| Left trigger | Run |
| A | Jump |
| B | Crouch |
| X | Open, use |
| Y | Use the item |
| Left and right on the direction pad | Choose an item |
| Shoulder buttons | Previous, next weapon |
| Down on the direction pad | Follow the player on the map |
| Up on the direction pad | View from behind |
| Right stick pressed | Look straight ahead |
| Left stick pressed | Always run |
| Back | Map |
| Start | Menu |

A USB mouse looks around; its buttons fire, open and jump, and the wheel changes
the weapon.

In the menus: the arrow keys, Enter and Esc; the direction pad or the left stick,
A and B; or the wheel and the two buttons of the mouse. A new game asks for a
name. Enter without a name gives it one.

## Build

You need ESP-IDF v6.0.2. Put its path in the file `.IDF_PATH`.

```
git submodule update --init
make build                 # debug: log on the SD card
make build RELEASE=1       # release
make install               # to the badge, over badgelink
make run
```

The app goes on the badge over badgelink only. Do not flash a Tanmatsu over
its serial port.

`tools/host/run.sh` builds the game for a PC from the same sources and plays a
script with it, without a window. It writes pictures and the sound to files.

## How it works

- `components/exhumed/NBlood`: the engine and the game, unchanged.
- `components/exhumed/patches.cmake`: the changes, made to copies in the build
  folder.
- `components/exhumed/stb`: stb_vorbis, the decoder for the music, unchanged
  (MIT or public domain).
- `components/exhumed/port`: video, input, sound, files, memory and the game
  task.
- `port-kit`: [tanmatsu-port-kit](https://github.com/annejan/tanmatsu-port-kit),
  for the display, the audio task, USB input, the SD log and the crash
  record.
- The game draws 8-bit pictures of 400x240. The port converts them to RGB565
  through the palette on both cores, and the PPA scales them to the panel.
- `components/exhumed/hot`: the busiest functions run from PSRAM instead of
  flash, which is faster on this chip.
- `components/exhumed/port/ps_music.c` streams the music: a task decodes three
  seconds ahead, so the card never holds up the sound. The film comes from the
  card a part at a time as well.
- `NOTES.md` has the decisions and measurements.

## Licence

- The Build engine is copyright (c) 1993-1997 Ken Silverman, under his BUILD
  licence. It permits distribution free of charge only: no commercial use.
- The game code of PCExhumed is under the GNU General Public License, version 2.

| Part | Licence |
|---|---|
| Build engine (`source/build` in the NBlood submodule) | BUILD licence (`LICENSES/LicenseRef-BUILD.txt`) |
| PCExhumed (`source/exhumed`) | GPL-2.0-only |
| Sound and control libraries (`source/audiolib`, `source/mact`) | GPL-2.0-or-later, some files GPL-2.0-only |
| Tanmatsu port (`main/`, `components/exhumed/`) | GPL-2.0-or-later; `port/ps_game.cpp` and `port/ps_cd.cpp` GPL-2.0-only |
| stb_vorbis (`components/exhumed/stb`) | MIT or public domain |
| tanmatsu-port-kit (`port-kit`) | MIT and BSD-2-Clause, one file Unlicense or CC0-1.0 |
| unscii-16 by Viznut, the letters of the message screens (`main/unscii_16.h`) | CC0-1.0 |
| Build files from tanmatsu-template | CC0-1.0 |

[LICENSE](LICENSE) names the authors and the libraries in the app, and
`LICENSES/` has the texts. `tools/reuse-check.sh` checks this repository
against the [REUSE](https://reuse.software/) specification.

PowerSlave and Exhumed are trademarks of their owner. This project is not
affiliated with or endorsed by the owners of PowerSlave, Lobotomy Software, Ken
Silverman or the NBlood developers.

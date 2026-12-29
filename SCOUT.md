# PowerSlave on the Tanmatsu: scouting notes

2026-12-29, before the first build. What the builds showed is in `NOTES.md`.

## The engine

PCExhumed lies in the NBlood tree (`source/exhumed`, 53,000 lines) that tanmatsu-blood already uses. It has the same Build
engine, sound library and input library. The submodule stands at NBlood af094bfa (r14397, 2026-12-11), which is
the newest commit of NBlood `master` today. `source/exhumed` itself last changed in December 2024 (b8cbe403). So
there is nothing to update.

The game's own files are GPL version 2 only, the engine has Ken Silverman's Build licence: the same set as Blood.

## What the Blood port gives

- The platform layer: video modes, the 8-bit frame in internal RAM, conversion on two cores, keys, mouse, gamepad.
- The file layer (names without a folder, read windows, retries), the memory layer, the clock, the log.
- The mixer's driver, and Ogg music streamed from the card.
- Functions that run from PSRAM, the changes to the engine's files, the test script on the card, the build and CI.

## What is different

| Subject | Blood | PowerSlave |
|---|---|---|
| Menus | The engine's menu system, with mouse and gamepad | Raw keys only: arrows, Enter, Escape, Space. No mouse, no gamepad, no options menu |
| Gamepad in play | Defaults in the source | None (`TODO` in `config.cpp`) |
| Music | MIDI, CD tracks as an option | CD tracks only, read whole into memory (up to 10 MB) |
| Story | Smacker films | The CD tracks hold the king's lines; without them the text scrolls |
| Film | 16 files | One, `BOOK.MOV`, read whole into memory (10 MB) |
| Game data check | Fixed names | A CRC over all of `STUFF.DAT` (27 MB) at the first start |
| Saves | Anywhere, 300 to 490 KB | Between levels only, five places in one file of 501 bytes |
| MIDI and OPL | Yes | Not used: `components/dbopl` can go |

## Expected size

- AppFS: 1.2 to 1.4 MB, 19 to 22 pages of 64 KB. Blood has 1.55 MB with its menus, Smacker and OPL.
- PSRAM: 4 to 5 MB of static data, 8 to 12 MB of tile cache, 2 MB of sounds, 0.7 MB for the music, 0.6 MB of pictures. About
  half of the 32 MB.
- Card: 37 MB without the music, 97 MB with it.

## Order of work

1. Copy the shell, change the names, drop what Blood alone needs.
2. Patches: data check by size, film and music from the card, menus for pad and mouse, gamepad defaults.
3. The same sources and the same platform layer on a PC, with a clock of its own, no window and pictures in files.
4. The badge.

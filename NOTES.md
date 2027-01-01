# tanmatsu-powerslave: working notes

`SCOUT.md` has what was known before the first build.

## 1. The owner's answers

- 2026-12-29: port it from PCExhumed, starting at tanmatsu-blood. Data: their own copy of the DOS Classic Edition.
- Every menu must work with the badge keys alone, with a gamepad alone and with a mouse. Leaving goes back to the launcher.
- Message screens in unscii-16, doubled. They say what is missing and where to put it.
- Local commits only, until the owner has played it. No repository, tag or release before that.
- 2026-12-29, watching the scripted runs on the badge: "nice underwater scene . . bright cooours . . looks great !!" and "Sounds good too". Seen and heard, not played by hand. They turned the volume up with the badge's keys during a run that started silent, so those keys are proven by hand.
- 2026-12-29, watching the tour of the levels and the king's speech: "all looks and sounds great inclusis king tut or whomever he is ;-)". Again seen and heard in a scripted run, not played by hand.
- 2026-12-29, after playing the release build of 98f4087 by hand, with a USB gamepad: "that played well :-D". A real gamepad is proven with that.
- 2026-12-29, the same build with a real USB mouse: "I feel that I am a PC gamer ..  mouse went way better :-D".

## 2. Decisions

| Subject | Decision | Why |
|---|---|---|
| Engine | NBlood af094bfa, `source/exhumed`, unchanged submodule | The newest commit of `master` on 2026-12-29. `source/exhumed` last changed in December 2024 |
| Changes to upstream | Copies made at configure time, changed by `components/exhumed/patches.cmake` | As tanmatsu-blood. A text that moved stops the build |
| Data check | The size of `STUFF.DAT` | Upstream reads all 27 MB for a checksum at the first start |
| Menus with gamepad and mouse | `port/ps_layer.cpp` turns their buttons into keys, but only outside play (`psPlaying`) | The game's menus, maps and questions read raw keys. One place serves all of them |
| `psPlaying` | Set at the top of the game's main loop, cleared before each menu | Not in the event handler: the renderer calls that too, from menus |
| A new game without a name | Becomes "GAME n" | A gamepad has no letters, and upstream refuses an empty name |
| After death | "Jump" goes on, as "Open" does | Space is the key of the original, and A the first button of a gamepad |
| Escape | Ends the credits (five minutes) and the king's speech | Nothing else ended them |
| Music | `port/ps_music.c` streams the Ogg files with stb_vorbis, three seconds ahead | Upstream reads a track whole, up to 10 MB |
| Film | `port/ps_film.h` reads `BOOK.MOV` a part at a time | Upstream reads it whole, 10 MB |
| Story pictures | The sides of the screen get the darkest colour of the picture's own palette | The number of the game's black is cyan or yellow there |
| Video | 400x240, twice as large on the panel | The 8-bit frame of 96,000 bytes fits in internal RAM |
| Tile cache | 10 MB | 13.6 MB of PSRAM stay free in a level |
| GOG's release | Its game image is not read | The film and the music are in an image of the CD. README says so |

## 3. The badge

- Take it with `badge_claim` (tanmatsu MCP), `sd_folders` `/sd/powerslave` and `/sd/apps/com.annejan.powerslave`.
- Install over badgelink only. Never flash over serial.
- Debug builds: log `/sd/powerslave/powerslave-log.txt`, profile of the last minute `powerslave-profile.bin`. A test script is
  `/sd/powerslave/autorun.txt` (the steps are explained in `components/exhumed/port/ps_autorun.cpp`). It is renamed when it
  starts. Its option `crc` only logs the CRC-32 of the game's files, to compare them after an upload.
- The release build has no log, no profile and no script.

## 4. Builds and runs

On a PC, the same sources with a clock of their own (`tools/host/run.sh`): logos, the whole film, title, menus by keys, by
gamepad and by mouse, demo, all 20 levels, level end with the save, load, the king's speech, the credits, death and the
return to the menu. The pictures were looked at.

With AddressSanitizer on a PC: levels 1 to 20, the story, the menus with the mouse, and six fights of two minutes with all
weapons and monsters from the cheat console. Three holes of upstream, fixed in `patches.cmake`: the sound of a sprite that is
not in the map (sector 1024), a sound when no channel is left, and monsters without a target that look at sprite -1. After
the fixes: no report.

On the badge, 2026-12-29:

1. 403774c, without game data: "Not found: STUFF.DAT", and back to the launcher.
2. 403774c with the script steps `type` and `crc` (1,412,480 bytes, 22 pages of AppFS). The five files that were uploaded have the right checksums.
3. The same build, 125 s by keys: logos, 50 s of the film (10 pictures a second, as it was made), title, new game with a name, map, level 1, the map in play, then the power button. First picture 6.4 s after the start. Level 1: 60 pictures a second, the engine's limit. No refresh of the panel was late. PSRAM 13.6 MB free, internal RAM 189 KB. Music: the buffer never below 2.6 s, 12 to 21% of core 1.
4. The same build, 60 s with a gamepad alone: all menus, new game, level 1, volume, and "Quit game" at the end.
5. The same build, 165 s of the demo: 24 to 44 pictures a second, mean 37.6. The game task waited for the clock in 48% of the samples: the demo makes at most one picture for each of its 30 steps a second, so this is not a measure of the speed.
6. 98f4087 (debug, 1,332,688 bytes, 21 pages), with all 18 tracks: levels 1 to 11 in 146 s, then 11 to 19 in 114 s, through the cheat console, turning around at the start of each. 60 pictures a second in every level; the lower numbers in the log are the seconds with a level load, a fade or a picture for the script. No late refresh. The track changes with the level. PSRAM at least 13.5 MB free, internal RAM 189 KB.
7. The same build, 73 s with a mouse: menus, new game over an old one, look, attack, level end, the game saved by itself, "Load game" gives level 2 back, then a new game with the keys.
8. The same build, 84 s: the king's speech with his voice (track 3) at 60 pictures a second, then level 2 with a gamepad.
9. The release build of 98f4087 (1,169,856 bytes, 18 pages), started once with no settings and no saves: it plays the film, 50 pictures in 5 s (`numframes` over JTAG). Sent back to the launcher over JTAG. Its keys and its way out were not tried.

Not tried on the badge: level 20 and the credits, the story pictures looked at (the script only passed two of them), fights with many monsters, a crash in the release build, GOG's release.

The host's camera saw only black: the pictures are the game's own, from the card.

## 5. 0.1.1: port kit 0.4.2

- The volume at the start is the launcher's (`main/main.c`, before the card is mounted). It was 100, the kit's own start value. The game
  saves no volume, so there is no old one to take for "none". The volume keys work in steps of 5, from there.
- `CONFIG_FREERTOS_USE_TRACE_FACILITY` is on in `sdkconfigs/release`. `make build` runs `tools/check-stall-detector.py` on the ELF.
  The signs of life are those of the debug builds of 0.1.0, where the detector was on: each picture, each look at the
  events, each read from the card. The screens that wait for a key come before the detector starts, or after it stops.
- `tpk_crashlog_report_file()` takes the place of the two calls for the log: the release build leaves `crash.txt`.
  The workflow keeps the release's ELF, because nothing else can read the addresses in that file.
- Short presses needed no change: the input task looks at the gamepad every 10 ms and keeps each press until the game
  has read it, and a click of the mouse comes from `badge_hid_take_state()`.
- `tools/update-run.txt` is a run of two minutes for the badge: a new game in the last place, level 1, its end by the
  cheat console, which saves, level 2, and that game loaded again.

## 6. 0.1.1: ESP-IDF v6.1.1

The port has no copies of ESP-IDF's drivers, so only the version changed: no line of code. The commit stands alone and can
be taken back. The two release builds of 0.1.1, from the map:

| | v6.0.2 | v6.1.1 |
|---|---|---|
| `application.bin` | 1,174,480 bytes, 18 pages | 1,188,720 bytes, 19 pages |
| Code in internal RAM | 61,226 | 63,428 |
| Data and bss in internal RAM | 50,144 | 49,248 |
| Internal RAM that the heap gets less, all together | | 1,280 bytes |

With v6.1.1 (FatFs R0.16) `mkdir()` of the card's root gives EINVAL where v6.0.2 gave EEXIST, so code that makes a path part
by part can fail at its first part. Nothing here does: `main.c` makes one folder, the engine's three calls make one folder each,
two of them never run with the port's options, and the one in `loguru.cpp` that goes part by part is not compiled (from the source).

The other part, about 10 KB in other ports, is taken while the app runs. 0.1.0 had 189 KB free on the badge, so about 178 are
expected (an estimate).

On the badge, 2027-01-01, by script, debug build of e05197f, twice: 60 pictures a second in levels 1 and 2, the music never empty, least
free internal RAM 172,859 bytes, no `crash.txt`. In the first run the load missed: the first picture that was written to the card took 3 s,
with the game standing still, and a key of the script was lost in it. With all later steps 4 s later it loaded the game of level 1's
end and was back in level 2. The release build showed 9 pictures a second after 45 s: that is the film, made at 10.

## Lessons for the skill

- A game whose menus read raw keys gets gamepad and mouse in one place: turn the buttons into key presses while no game is in play, and hold the key until the next picture. Source: `components/exhumed/port/ps_layer.cpp`, `take_buttons()`. Badge: yes for the gamepad. Belongs: input.md.
- "In play" must come from the game's main loop, not from its event handler: Build's renderer calls `faketimerhandler()` in menus as well. Source: `patches.cmake`, `psPlaying`. Badge: yes. Belongs: input.md.
- A demo's frame rate can be the demo's own clock. PCExhumed plays its demo at one picture for each game step; the profile showed 48% of the time in `vPortYield` under `handleevents`. Look at the waits in the profile before you optimise. Source: `exhumed/src/exhumed.cpp`, the `bPlayback` branch of the main loop; run 5. Badge: yes. Belongs: symptoms/6-slow.md.
- A PC build of the badge's sources with a virtual clock found all menu and story problems before the first install, in seconds a run: 20 levels, a 130 s film, the credits. FreeRTOS tasks become coroutines, `vTaskDelay()` moves the clock. The first badge run then had no crash. Source: `tools/host/host.cpp`. Badge: yes. Belongs: diagnostics.md, "Test on the host first".
- Checksums after an upload need no tool on the PC side: an option in the test script that logs the CRC-32 of each file, 27 MB in 12 s. badgelink has no checksum for files on the card. Source: `ps_autorun.cpp`, `log_checksums()`. Badge: yes. Belongs: tanmatsu unattended.md.
- A cheat console is a test tool: PowerSlave's "HOLLY" with `LEVEL n` walks through all levels in one session. Type one other letter first, because the game's matcher drops the letter on which a half match fails. Source: `exhumed.cpp`, "Handle cheat codes". Badge: no. Belongs: playtest.md, "Unattended runs".
- A script that starts with the speaker at 0 looks like a broken speaker to someone who watches. Say so, or start at 60 in the daytime. Source: the owner, 2026-12-29. Badge: yes. Belongs: tanmatsu unattended.md.
- The cheat console also makes the fights for AddressSanitizer: `CREATURE n` puts a monster at the start of the level. The levels alone gave one report, the fights another within a minute (sprite -1). An index of -1 that many places read is best mended at the array: one zeroed entry in front of it. Source: `patches.cmake`, `sprite_s`. Badge: no. Belongs: diagnostics.md, "Test on the host first"; symptoms/4-crash-in-play.md.

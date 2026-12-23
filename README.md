# Steve Lab

A practice menu for Steve in Training mode: a native mod (one DLL and a text file of drills) for [OpenSmash-Ultimate](https://github.com/OpenSmash-Ultimate/OpenSmash-Ultimate), the PC port of Smash Ultimate 13.0.5.

- **13 timing drills** (NIL 1 to 4, routes, combos) with a frame-by-frame timing bar. Short hop and full hop are told apart.
- **18 block setups** with numbered see-through blocks and a clock. Seven of them need Battlefield.
- **Two reset modes:** Pause and Instant.

## Install

1. Close the game.
2. Unzip `Steve Lab.zip` from the latest release into OpenSmash's `mods` folder, so that you have `mods\Steve Lab\native\steve_lab.dll`.
3. Turn on Steve Lab in the mod list and start the game.
4. In Training as Steve (player 1), press F9 or Shield + Down taunt.

The tutorial clips are attached to the release too.

## What is where

| Folder | Holds |
| --- | --- |
| `src` | The mod's source |
| `native` | The built DLL and `steve_lab.ini`, the drills and setups |
| `setups`, `drills`, `research` | The setups and routes, with sources and what was tested |
| `test` | Scripted test runs |
| `tools/record` | The recorder for the tutorial clips |

`NOTES.md` has the build and test steps. Paths in the scripts are for the PC it was made on.

Tested with scripted presses in the game. How well the setups hold against someone fighting back has not been tested. No game files are included.

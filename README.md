# Steve Lab

A practice menu for Steve in Training mode: a native mod (one DLL and a text file of drills) for [OpenSmash-Ultimate](https://github.com/OpenSmash-Ultimate/OpenSmash-Ultimate), the PC port of Smash Ultimate 13.0.5.

![The timing bar after a perfect NIL 2](timing-bar.png)

- **14 timing drills** (NIL 1 to 4, routes, combos, ground elytra) with a frame-by-frame timing bar. Short hop and full hop are told apart.
- **Combos are judged by the hit:** true means the opponent never got out of hitstun. The frames in which a hit freezes Steve are not counted. The bar shows the opponent's weight. While nobody is hit, the timing decides.
- **Up special trainer:** your stick live, its path over the frames against the best one, the height you gained and the one thing to change next. The measurements: `research/elytra.md`.
- **17 block setups** with a clock. What goes where is shown see-through and outlined, as the thing it is: dirt, anvil, TNT, minecart. Six of them need Battlefield. In the ledge and offstage ones the opponent starts off the stage, below the ledge, and has to recover. In the Training menu, set the CPU's behavior to CPU, or he will not come back.
- **Save states:** Shield + Side taunt saves where Steve and the opponent are, and their percents. Shield + Up taunt goes back there. Works on platforms and in the air, with or without a drill. Setups have their own exact start: there Shield + Up taunt starts over.
- **Two modes after a try.** Instant puts everything back. Free play puts nothing back: play on, and the first move of the drill starts the timer again.
- **Full reset** in Instant: tools, resources, both fighters' percents and shields, stale moves, leftover blocks and items, the crafting table.
- **Tools:** Wood, Stone, Iron, Gold or Diamond, chosen in the menu (Tools row, left and right).
- **D-pad in setups:** left and right slide the wall setups and Landing brake by a block, down turns them round. Ledge and platform setups stay put.

## Install

1. Close the game.
2. Unzip `Steve Lab.zip` from the latest release into OpenSmash's `mods` folder, so that you have `mods\Steve Lab\native\steve_lab.dll`.
3. Turn on Steve Lab in the mod list and start the game.
4. In Training as Steve (player 1), press F9 or Shield + Down taunt.

## What is where

| Folder | Holds |
| --- | --- |
| `src` | The mod's source |
| `native` | The built DLL and `steve_lab.ini`, the drills and setups |
| `setups`, `drills`, `research` | The setups and routes, with sources and what was tested |
| `test` | Scripted test runs, and the presses for every drill (`test/clips`) |

`NOTES.md` has the build and test steps. Paths in the scripts are for the PC it was made on.

`test/REGRESS.md` tells how to replay all 32 after a change.

Every try starts with 12 stone and 12 iron (a match: 0 and 3), so that every setup can be built.

Tested with scripted presses in the game. How well the setups hold against someone fighting back has not been tested. No game files are included.

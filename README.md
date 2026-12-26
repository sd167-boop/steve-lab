# Steve Lab

A practice menu for Steve in Training mode: a native mod (one DLL and a text file of drills) for [OpenSmash-Ultimate](https://github.com/OpenSmash-Ultimate/OpenSmash-Ultimate), the PC port of Smash Ultimate 13.0.5.

![A perfect NIL 2: Steve stands on the block, two blocks up, and the bar shows each press](docs/nil2.png)

**[Download the latest version](https://github.com/sd167-boop/steve-lab/releases/latest)** · [Install](#install) · [Buttons](#buttons) · [Your first drill](#your-first-drill) · [Combos](#combos) · [Up special trainer](#up-special-trainer) · [Block setups](#block-setups) · [If something seems wrong](#if-something-seems-wrong)

## Install

1. Close the game.
2. Unzip `Steve Lab.zip` from the [latest release](https://github.com/sd167-boop/steve-lab/releases/latest) into OpenSmash's `mods` folder, so that you have `mods\Steve Lab\native\steve_lab.dll`.
3. Turn on Steve Lab in the mod list and start the game.
4. Go into Training as Steve (player 1) and hold <img src="docs/buttons/r.svg" width="42" align="center" alt="Shield"> R, then press <img src="docs/buttons/dpad-down.svg" width="42" align="center" alt="D-pad down">.

## Buttons

The pictures show a GameCube controller with the game's default controls (Shield is R or L). If you changed yours, use your own Shield, Attack, Special and taunt buttons.

**Any time**

| Press | What it does |
| :---: | --- |
| <img src="docs/buttons/r.svg" width="42" align="center" alt="Shield">&nbsp;R&nbsp;+&nbsp;<img src="docs/buttons/dpad-down.svg" width="42" align="center" alt="D-pad down"> | Open or close the Steve Lab menu (Shield + Down taunt, or F9) |
| <img src="docs/buttons/r.svg" width="42" align="center" alt="Shield">&nbsp;R&nbsp;+&nbsp;<img src="docs/buttons/dpad-left.svg" width="42" align="center" alt="D-pad left"> or <img src="docs/buttons/dpad-right.svg" width="42" align="center" alt="D-pad right"> | **Save state:** remembers where you and the opponent are, and both percents |
| <img src="docs/buttons/r.svg" width="42" align="center" alt="Shield">&nbsp;R&nbsp;+&nbsp;<img src="docs/buttons/dpad-up.svg" width="42" align="center" alt="D-pad up"> | **Load state:** puts you both back there. In a block setup: start over |

Hold Shield first, then tap the D-pad. Save states also work on platforms, in the air and without a drill.

**In the menu**

| Press | What it does |
| :---: | --- |
| <img src="docs/buttons/stick.svg" width="42" align="center" alt="Control stick"> | Up and down: choose. Left and right: next group, or change the top two rows |
| <img src="docs/buttons/a.svg" width="42" align="center" alt="A"> | Start the drill |
| <img src="docs/buttons/b.svg" width="42" align="center" alt="B"> | Close the menu |

**In a block setup, before you start**

| Press | What it does |
| :---: | --- |
| <img src="docs/buttons/dpad-left.svg" width="42" align="center" alt="D-pad left"> <img src="docs/buttons/dpad-right.svg" width="42" align="center" alt="D-pad right"> | Slide the setup along the stage by one block (hold to keep going) |
| <img src="docs/buttons/dpad-down.svg" width="42" align="center" alt="D-pad down"> | Turn the setup round |

Sliding and turning are for the wall setups and Landing brake. Ledge and platform setups stay put.

**On the keyboard**

| Key | What it does |
| :---: | --- |
| F9 | Open or close the menu |
| F10 | Save the blocks on stage as a drill of your own |
| F12 | Reload `steve_lab.ini` after you edited it |

## Your first drill

<img src="docs/menu.png" width="420" alt="The Steve Lab menu">

1. Open the menu with <img src="docs/buttons/r.svg" width="42" align="center" alt="Shield">&nbsp;R&nbsp;+&nbsp;<img src="docs/buttons/dpad-down.svg" width="42" align="center" alt="D-pad down">, choose **NIL 1 (short hop)** and press <img src="docs/buttons/a.svg" width="42" align="center" alt="A">.
2. Tap <img src="docs/buttons/x.svg" width="42" align="center" alt="X"> for a short hop, then press <img src="docs/buttons/b.svg" width="42" align="center" alt="B"> for the block. Your first press starts the timer.
3. The bar shows each press against the yellow frames, the ones that work. The text tells you how many frames early or late you were.
4. Try again. The first move of the drill always starts a new try.

**Reset after a try** (top row of the menu):

- **Free play:** nothing is put back. Keep playing, and the drill's first move starts the timer again.
- **Instant:** puts everything back right away: both fighters, percents, tools, resources and blocks. If you saved a state, it goes back to that.

**Tools** (second row): practise with Wood, Stone, Iron, Gold or Diamond.

## Combos

- **TRUE COMBO** means the opponent never got out of hitstun. The number is how many frames you had to spare.
- If the hits did not combo, it tells you how long he was free.
- If nobody is hit, only your timing is judged, so you can also practise without hitting.
- The opponent's weight is shown at the bottom of the bar.

## Up special trainer

<img src="docs/trainer.png" width="640" alt="The up special trainer after a good try: 81 high">

In the menu under Tech: **Higher up special (stick down)**. It shows your stick live, and your stick's path against the best one (the yellow lane).

1. <img src="docs/buttons/x.svg" width="42" align="center" alt="X">, then <img src="docs/buttons/stick-up.svg" width="42" align="center" alt="Stick up"> + <img src="docs/buttons/b.svg" width="42" align="center" alt="B">.
2. Keep holding <img src="docs/buttons/stick-up.svg" width="42" align="center" alt="Stick up"> until the rocket ends.
3. Flick <img src="docs/buttons/stick-down.svg" width="42" align="center" alt="Stick down"> for about 8 frames, then hold <img src="docs/buttons/stick-up.svg" width="42" align="center" alt="Stick up"> again.

In my tests this rose 81 units; just holding up rose 58. After each try it tells you the one thing to change next. The measurements are in [research/elytra.md](research/elytra.md).

**Ground elytra** (also under Tech): <img src="docs/buttons/x.svg" width="42" align="center" alt="X">, then <img src="docs/buttons/stick-up.svg" width="42" align="center" alt="Stick up"> + <img src="docs/buttons/b.svg" width="42" align="center" alt="B"> 3 to 5 frames later. The wings open right above the floor.

## Block setups

- See-through blocks, anvils and TNT show what goes where, and in which order. A clock runs while you build.
- **Set the CPU's behavior to CPU in the game's Training menu.** In the ledge and offstage setups the opponent starts below the ledge and has to recover. A CPU that stands still falls.
- To start over: <img src="docs/buttons/r.svg" width="42" align="center" alt="Shield">&nbsp;R&nbsp;+&nbsp;<img src="docs/buttons/dpad-up.svg" width="42" align="center" alt="D-pad up">. In Free play you do this after every try.
- The group **Platforms** needs Battlefield.

## If something seems wrong

| What you see | What to do |
| --- | --- |
| The menu does not open | Be in Training with Steve as player 1. Hold Shield *before* you press Down taunt, or press F9 |
| Nothing resets after a try | You are in Free play. Load your state or start over with <img src="docs/buttons/r.svg" width="42" align="center" alt="Shield">&nbsp;R&nbsp;+&nbsp;<img src="docs/buttons/dpad-up.svg" width="42" align="center" alt="D-pad up">, or choose Instant |
| The opponent falls and does not come back | Set the CPU's behavior to CPU |
| A platform setup does not start | Go to Battlefield |
| No save state in a setup | Setups have their own exact start: <img src="docs/buttons/r.svg" width="42" align="center" alt="Shield">&nbsp;R&nbsp;+&nbsp;<img src="docs/buttons/dpad-up.svg" width="42" align="center" alt="D-pad up"> goes back to it |

## What is in it

- **14 timing drills** (NIL 1 to 4, routes, combos, tech) with a frame-by-frame bar. Short hop and full hop are told apart.
- **The up special trainer** and an example of a block layout of your own.
- **17 block setups** with a clock, six of them for Battlefield.

Every Instant reset gives 12 stone and 12 iron (a match starts with 0 and 3), so that every setup can be built.

Tested with scripted presses in the game. How well the setups hold against someone fighting back has not been tested. No game files are included.

## For developers

| Folder | Holds |
| --- | --- |
| `src` | The mod's source |
| `native` | The built DLL and `steve_lab.ini`, the drills and setups |
| `setups`, `drills`, `research` | The setups and routes, with sources and what was tested |
| `docs` | The pictures on this page |
| `test` | Scripted test runs, and the presses for every drill (`test/clips`) |

`NOTES.md` has the build and test steps. Paths in the scripts are for the PC it was made on.

`test/REGRESS.md` tells how to replay all 32 after a change.

## Credits

Button icons by Toomai Glittershine for SmashWiki: [Button icons (GCN)](https://www.ssbwiki.com/Category:Button_icons_(GCN)).

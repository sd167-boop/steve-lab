# Did anything break?

    /c/Games/OpenSmash/deps/python/python.exe test/regress.py [folder of a copy]

Builds the copy's `src/steve_lab.cpp` (into the output folder, the copy is not touched), then plays the known-good presses of all
31 drills and setups (`tools/record/clips`) in hidden games, three tries in a row each (nine games, about 5 minutes on mains power with both slots free; the queue comes on top, and on battery a game takes three times as long), and compares every try with
`test/regress_expected.txt`. The last line is `ALL GOOD` or `n PROBLEMS`; the exit code is 0, 1 (something broke) or 2 (it could not run).

Options: `--only name,name` (part of a name will do), `--resets pause|instant|both` (default `pause`), `--tries n`,
`--set VAR=value` (repeatable), `--dll` (the copy's own `native/steve_lab.dll` instead of a build), `--gap n` (more frames between tries,
if a change makes the reset take longer), `--write` (the first try of each drill becomes the expected table).
Set `LAB_LANE` as for the other test tools. The logs stay in `<old scratchpad>\<lane>\rg<time>_<game>\game.log`; the report names each.

## What the words mean
- `ok`: every try gave the expected result. For a setup that is the frame of every block, for a timing drill the frame of every step, takeoff and landing.
- `BROKEN`: a try gave something else, is missing (the reset was not over when the next presses came), or did not start from the same state.
- `KNOWN`: the first try is right and a later one is not, for a reason in the table's third column. Not counted as a problem.
  When a fix makes all tries the same it says `ok` by itself: then take the third column out, so that it can't come back unseen.
- `NEW`: all tries agree, but the table has no line for it.
- `n of 3 tries` above 3: the mod counted a try nobody played (something set the clock off by itself).
- `CRASH`, `ERROR`, `SLOW`: the game's exit code, an error line in the log, a setup that takes over 40 ms to draw on average.
- `no state line`: the mod does not log `steve_lab: state: steve <pct> foe <pct> tools <...> materials <...>`. Once it does, each try of a drill has to start with the same one.

A game that dies in the menus, before the mod sees Steve, is started once more: seen once, in the port and not in the mod.

## How it works
Drills with the same switches (stage) share games of up to about 80 s of fight, two games at a time. Each game gets its own `steve_lab.ini`
with just its drills, in one group, so the next one is always one line down in the menu: Shield + Down taunt, Down taunt, Attack.
Presses are given on fixed frames, not in answer to the log: the wait after a try is worked out from the table and the reset mode (`period`).
The overlay is drawn at 1920 x 1080 (`STEVELAB_DUMP` with a folder that does not exist: drawn, timed, not written).

## test/bug_repro.py
Things a player can do that put a setup into a bad state, a hidden game each: `test/bug_repro.py` lists the cases, `test/bug_repro.py <case> [--full]` plays them and prints the mod's log.

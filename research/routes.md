# Steve routes: what guides teach, and what the game says

Read December 2026. "Measured" = scripted presses in this port (13.0.5), Final Destination, Steve against an idle Mario in a 1v1 match.
The first jump press (or the up tilt's first frame) is frame 0. How: `test/routes_probe.py` (the mod plus a log of both fighters), `test/routes_lib.py`, the sweeps in `test/routes_sweeps.txt`.
Video pages gave only titles, so nothing here comes from watching a video.

"True" = the next hit landed while the game's own hitstun counter for Mario was still above 0. Mario did not DI, jump or air dodge.
Percents are what Mario had before the first hit. Match damage has the 1v1 bonus; Training may differ, so expect the ranges to move by some percent. Combo sweeps jabbed between tries so that up tilt was not stale.

## Chosen (drills/routes.ini)

| Drill | Inputs | Measured window | Evidence | Guide |
|---|---|---|---|---|
| Short hop up air > NIL 1 | short hop, up air, special | up air 3-5, block 17-22 | lands 1 up with status 0x1fc at up air 3 (block 14-22) and 5 (16-22); up air 7 needs block 20+, 8 needs 21+ | own link of two known parts; up tilt/up air/block strings: gamerch, Amiibo Doctor |
| Full hop up air > NIL 3 | full hop, up air, double jump, special | up air 5-9, double jump 21-23, block 4-5 after | lands 3 up. Misses: block 3 or 6 after; double jump at 17; at 24-25 only 5 after works | SSBWiki (NIL 3 is described with an up air) |
| Up air > up air > NIL 4 | same with a second up air | up air 5-9, double jump 21-23, up air 1-5 after, block 41-46 | corners tried, all land 4 up; also 40 and 48. Block at 32 is swallowed by the up air | SSBWiki, gamerch (up air > up air > block) |
| Full hop fair > fast NIL | full hop, fair, double jump, special | fair 5, double jump 37-38, block 4 after | lands **2** up. Fair 4 works only with double jump 38, fair 6 only with 37, fair 7 with neither tried (38, 39) | note.com (its "NIL 3" after a fair) |
| Up tilt > NIL 1 > up smash | up tilt, short hop, special, up smash | jump 8-16, block 7-9 after takeoff, up smash 0-3 after landing | true at 75, 85, 100, 115, 130%. Not at 60, 68 (Mario lands on the block) or 160 | note.com, gameranbu, SSBWiki |
| Up tilt > up smash | up tilt, up smash | 28-38 at 50% | 28, 32, 35, 38 true at 50%; 41 is late. Press 28 true at 35%, 35-36 at 65, 80, 95%. 20% fails. 21 and 24 give a tap jump | gamerch, altema (search text), gameranbu |
| Turnaround block cancel | hop, flick back, special, aerial | special 8-16, aerial 1-5 after | Steve turns as the special starts and the aerial comes out. Aerial 6 after: the block is placed first. Falling (special 28) 5 is already too late | SSBWiki (5 frames), Dragdown |
| Down throw > dash > jab | grab, down throw, dash, jab | jab 45-49 after the throw starts | true at 0% with a 10-14 frame dash, hitstun nearly over. Without a dash the jab misses (0, 20, 40%) | Dexerto (continues jab > fair, not reproduced) |

Weak spots: up tilt starts are real ones (a hop with up held through the landing, then attack), not the forced tilt. The jab and the up tilt share status 0x1e1, so an up tilt drill also starts on a jab.

## About the drills already in the mod

- **NIL 1**: block 23 and 24 land with status 0x204, not 0x1fc: an up smash buffered for the landing came out 9 frames after it instead of at once. The clean window is **11-22**.
- **NIL 2, 3**: windows confirmed clean. **NIL 4**: the tries at double jump 18 and 21, block 18 and 26 after, are clean; double jump 24 was not reached.
- **Up tilt > NIL 2 > up smash**: at its 60% the up smash (3 frames after landing) misses, because Mario comes down on the block. True at 110 and 130%. At 75% it hits, but only after he has touched the block; at 90% it missed too. Suggested opponent: 110%.
- After an up tilt that hit, takeoff was 24 after the tilt's first frame for jump presses at 8 and 16, 21 for 12 and 14. A jump pressed at 16 and held 5 frames is let go too soon and gives a short hop; 9-10 gives a full hop.

## Read, not chosen

| Tech | Inputs and claim | Why not | Sure? |
|---|---|---|---|
| Phantom block reversal | turnaround special in the last 9 frames of another move's endlag; Steve turns and can act | needs the facing and "the move before" | good (SSBWiki, Dragdown); not measured |
| Mine block cancel | on a fresh block tap special twice, then a ground move; the block breaks and cancels its endlag; down tilt is best | needs "the block broke" as an event; no frames given | fair (SSBWiki); not measured |
| Anvil landing cancel | jump just before the anvil lands | **measured**: full hop, double jump 18, anvil 28, anvil lands at 56: jump at 52-54 leaves it with no landing lag, 55+ is locked for 21 frames. Needs a window counted back from a landing, as it moves with height | good (SSBWiki: 2 frames before) |
| Phantom MLG | a phantom block during non-tumble hitstun, then act | needs an attacker | good; not measured |
| Diamond minecart | the cart cannot break in its first 17 frames | needs an attacker | fair (Dragdown) |
| Feather falling | special just before tumble ends, then fast fall | needs an attacker | fair (SSBWiki) |
| Jab > fair, pick loop | jab, short hop, fair, repeat | tries with jab held then fair did not connect; spacing changes each time | true in guides (Dragdown, Dexerto, gamerch); not reproduced |
| Up tilt > up air > NIL > up smash | gamerch, Amiibo Doctor | the up air hit truly at 20-100%, but Mario flew 2 blocks ahead and up smash missed, with or without drift | the full string was not reproduced |
| Up tilt > fair | | fair connected at 20-60%, then Mario was out of reach: an ender | measured |
| NIL 2 from a short hop | SSBWiki and Dragdown differ on the usual hop | Dragdown and note.com call it worse | not measured |
| CRUD (C-stick reverse up tilt after a dash), Whivot | names only, from search text | no inputs published in text I could read | poor |
| Down throw > smash, dash attack > forward smash, down tilt > forward smash | gamerch: heavy or large fighters only | not Mario; not timing tech | fair |

## Sources

- https://dragdown.wiki/wiki/SSBU/Steve/Techniques , https://dragdown.wiki/wiki/SSBU/Steve , https://dragdown.wiki/wiki/SSBU/Steve/Strategy (its Combos page is empty)
- https://www.ssbwiki.com/Phantom_MLG (opens the Mine / Craft / Create Block page: NIL 1-4, PBR, TBC, mine block cancel, feather falling)
- https://www.ssbwiki.com/Steve_(SSBU) and its /Down_aerial, /Up_smash, /Up_tilt, /Down_throw pages
- https://note.com/deft_gibbon2465/n/nc5b703591b06 (Japanese, NIL 1-4)
- https://gamerch.com/smashbros/189839 , https://gameranbu.jp/sumaburasp/33086bbb722094e379b8 (Japanese)
- https://dexerto.com/smash/how-to-do-minecraft-steves-zero-to-death-combo-in-smash-ultimate-1432497/
- https://amiibodoctor.com/2022/09/10/the-beginners-guide-to-training-the-steve-amiibo-in-smash-ultimate/
- https://ultimateframedata.com/steve
- Search text only, the pages refused or did not answer: altema.jp, game8.co, dotesports.com, dashfight.com

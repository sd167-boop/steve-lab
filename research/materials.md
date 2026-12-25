# Tool materials: what they change for the Combos drills

Measured December 2026 with scripted presses in this port (13.0.5): hidden 1v1 match, Final Destination, Steve against an idle Mario (no DI, no jump), every try after a full reset, so no move was stale and the tools were whole.
How: `test/kit_sweep.py` (many tries in one game, each with its own material and percent), which uses `test/kit_combo.py`.
"True" = the first hit of the up smash (or the jab) landed while the game's own hitstun counter for Mario was above 0. Percents are Mario's before the up tilt or throw.

## Result

**The percents the drills have now work with all five materials, so no drill has a `percent =` line.**

| Drill (its percent) | Wood | Stone | Iron | Gold | Diamond |
|---|---|---|---|---|---|
| Up tilt > NIL 2 > up smash (110) | 100-140 | 90-130 | 95-122 | 100-140 | 100-113 |
| Up tilt > NIL 1 > up smash (85) | 80-120 | 70-110 | 60-100 | 80-120 | 60-100 |
| Up tilt > up smash (50) | 40-100 | 20-90 | 30-80 | 40-100 | 30-70 |
| Down throw > dash > jab (0) | 0-10 | 0-10 | 0-10 | 0-10 | 0-10 |

Each number is the lowest or highest percent tried that was true, not the exact edge. Steps were 5 to 20%, mostly one or two good tries at each. What was seen just outside:

- **NIL 2.** Wood 85, 90 missed (one true try at 80, with 2 frames of hitstun left), 160 late. Stone 80, 85 missed, 140 late. Iron: one stray true at 60 with 2 frames left, 80 and 90 not judged, 125 and up no true try. Gold 85, 90 missed, 160 no true try. Diamond 60 missed, 115 to 120 late, 125 and up missed. 95 was only tried with iron and diamond, and no diamond try there was a good one.
- **NIL 1.** Wood 40 late, 60 and 70 missed, 140 late. Stone 40 late, 60 missed, 140 missed. Iron 40 missed, 120 late. Gold 40 and 70 missed, 60 not judged, 140 late. Diamond 40 missed or late, 110 late, 120 missed.
- **Up smash.** Wood and gold 0 late, 20 and 30 missed; stone 0 late, 120 missed; iron and diamond 0 and 20 missed. Gold 120 missed. Iron 90 and stone 100 only touched with a later hit of the smash, 1 or 2 frames before the hitstun ended; iron 100 and diamond 90 missed.
- **Jab.** All five missed at 15, 20 and 40. The throw itself does the same damage with every material.

**Diamond is the tight one:** NIL 2 stops 3% above the drill's 110, NIL 1 between 100 and 110. If it proves too tight in play, `percent = diamond:105` in the NIL 2 drill is a value that was true.

## What changes with the material

| | Wood | Stone | Iron | Gold | Diamond |
|---|---|---|---|---|---|
| Up tilt, damage | 8.2 | 9.0 | 9.8 | 8.2 | 11.1 |
| Up tilt, usual frame of the hit | 7 | 7 | 7 | 5 | 7 |
| Jab, first hit, damage | 4.3 | 4.7 | 5.1 | 4.3 | 5.8 |
| Sword, full durability | 25 | 40 | 50 | 25 | 50 |
| Axe, pickaxe, shovel, full durability | 70 | 85 | 95 | 70 | 95 |

- More damage throws Mario higher, so the range of a harder material begins and ends lower.
- **Timings are not quite the same.** Gold hits 1 to 2 frames sooner. After an up tilt that hit, a jump pressed 16 frames after its start leaves the ground about 1 frame sooner with gold and 1 frame later with iron and diamond than with wood and stone. The drills count the block from the takeoff, so their windows still fit.
- The up smash's damage was the same with all five.

## Not measured

- Nothing here was measured in Training mode. A 1v1 match has a damage bonus, so the ranges may sit a little higher there.
- The edges to the percent, and how often a combo works at one percent. The up tilt's hit came on frame 5 to 12, with Mario's idle pose, and that alone moved some results.
- The input windows of the drills for each material. They were measured with wood, and here only one or two presses inside or near them were tried. In NIL 1 many of the good tries had the block 1 to 3 frames later after the takeoff than the drill allows, with the landing one block up and the up smash in its window.
- Other opponents, other stages, DI. The NIL routes group with its up airs and fairs was not tried with other materials.

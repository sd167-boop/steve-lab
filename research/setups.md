# Block setups: what was found and measured

The candidates are in `setups/setups.ini`; the page to choose from is `research/setups_board.html` (made by `research/make_board.py`).
No source gave exact cells. Every cell is derived; what a source did give is said in each setup's `# layout:` line.

## Measured in the game (13.0.5, Final Destination, scripted inputs, dirt blocks)
Tool: `test/ledge_run.py` with its own small test mod `test/ledge_probe.cpp`. Mostly one run per case, against a scripted Mario.

- The ledge is at x = 80, on a grid line. Column -1 of the `ledge` anchor is x 70 to 80, column 0 is x 80 to 90. Steve is stopped at 79.03 by the edge; a hanging Mario is at 81.7, -10.7 and a hanging Steve at 81.9, -15.7.
- Blocks may float: they need no neighbour. The furthest column that took one on row 0 was 4 (x 120 to 130), with a press at x 130 giving nothing. The lowest row was -5 (y -50 to -40); presses lower gave nothing.
- A block appears 3 to 6 frames after the press, in the cell under Steve. With the stick held to a side, special gives a minecart: release the stick first.
- Dirt has 8 durability. It loses 0.02 a frame over the stage and in column 0 on row 0 (about 400 frames), and 0.06 a frame in the other offstage cells tried (about 130 frames).
- Standing on a block speeds that up only after about 18 frames of contact: 0.16 a frame over the stage, 0.49 offstage. Hopping off sooner keeps the slow rate. A dirt block stood on offstage gives way 30 to 35 frames after landing, onstage about 65.
- Getups are not stopped by blocks. A roll, a ledge jump and a getup attack each destroyed dirt in their path at once, and the getup was unchanged. A plain getup was not blocked by a wall in column -2 (that wall had already worn out, so this one is open).
- Mario's roll ends at x 41, a plain getup at 74, a getup attack at 70, a ledge jump at about 68.
- After letting go of the ledge, special places no block. A down air and a jump off the falling anvil restore it. The lock survives being moved by a mod: a try that began in the air right after one that ended on the ledge placed no first block, so a reset has to put Steve on the ground first.
- The anvil stood about 113 frames in one run. It works as a platform one block high.

## Read, not measured
- Durability: dirt 8, wood 12, stone 16, iron 20; the weakest material is used first ([Create Block](https://www.ssbwiki.com/Create_Block)). At most 8 blocks per Steve ([Steve](https://www.ssbwiki.com/Steve_(SSBU))).
- Blocks on a ledge-grab or climbing path are destroyed at once ([smashwiki.info](https://smashwiki.info/%E3%82%B9%E3%83%86%E3%82%A3%E3%83%BC%E3%83%96_(SP)/%E3%83%AF%E3%82%B6)); the runs above agree.
- TNT costs 50 points of material and goes off after 7 s ([smashwiki.info](https://smashwiki.info/%E3%82%B9%E3%83%86%E3%82%A3%E3%83%BC%E3%83%96_(SP)/%E3%83%AF%E3%82%B6)).
- Building below the stage to mine and stall was banned at Supernova 2025 ([Planking](https://www.ssbwiki.com/Planking)).

## Dropped
- Roof or row of blocks sealing the ledge ([pre-release idea](https://www.inverse.com/gaming/smash-ultimate-steve-minecraft-moveset-review)): getups smash straight through.
- Wall to stop the roll: the roll breaks it and ends where it always does.
- Back throw into a block at the edge ([gameranbu](https://gameranbu.jp/sumaburasp/e1dd3bb2118705506962)): block and throw both worked, but no version sent Mario down. From 12 or more units inside he bounced back onto the stage; from the very edge he passed under the block.
- Low row across the recovery path: Mario still got back, and dirt wears out too fast to walk a row wider than two.
- Block and anvil at the edge without TNT: buildable, but the anvil broke the block and a plain getup was free.
- Holding special to walk a five-block bridge out: it places, but the opponent's side of it was never useful.

## Other sources read
[Dragdown strategy](https://dragdown.wiki/wiki/SSBU/Steve/Strategy), [Dragdown techniques](https://dragdown.wiki/wiki/SSBU/Steve/Techniques), [EventHubs on GimR's trap](https://www.eventhubs.com/news/2020/nov/17/inescapable-trap-steve-ssbu-gimr/), [kinoppi's note](https://note.com/kinoppi_steve/n/nf7281cfcc07d), [BBB's note](https://note.com/bbb35/n/ne93e036305c6), [gameranbu](https://gameranbu.jp/sumaburasp/33086bbb722094e379b8), [EventHubs on ledge refresh](https://www.eventhubs.com/news/2020/oct/17/steves-refresh-invincibility-problem-ssbu/). No Reddit or Smashboards thread with a layout turned up; altema and game8 refused to load; videos were not watched.

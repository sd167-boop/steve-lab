# The platform setups on Battlefield, hidden: platforms.sh <name:drill:seconds> ...
cd "$(dirname "$0")/.."; export LAB_LANE=merged; for t in "$@"; do IFS=: read n d s <<<"$t"
( /c/Games/OpenSmash/deps/python/python.exe test/run.py pl_$n $d test/p_$n.seq $s SSBU_DEBUG_MATCH=p1=pickel,p2=mario,p2=human,stage=battlefield,stock=9,items=off,hazards=off STEVELAB_VERBOSE=2 $X > ../../merged/pl_$n.txt 2>&1 ) & done; wait
for t in "$@"; do n=${t%%:*}; echo "=== $n"; sed 's/^.*steve_lab: //' ../../merged/pl_$n.txt | grep -E 'Steve at|Steve status|  block|GOOD|MISS|reset|exit|Out of' | grep -v 'phase 0, frame 0, tick 1[0-9][0-9])' | cut -c1-150; done

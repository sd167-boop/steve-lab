# the kit in the real Training mode: kit_training.sh <tag> <drill> <wall seconds> <steps after the start of the fight> [VAR=value ...]
cd "$(dirname "$0")/.."; export LAB_LANE=v3_kit; T=$1; D=$2; S=$3; Q=$4; shift 4
O='C:\Users\seanc\AppData\Local\Temp\claude\s\022686473503\scratchpad\v3_kit'
/c/Games/OpenSmash/deps/python/python.exe test/training.py $T "@movie 60 @until:1000-1300/30:A/120 90:B 120:SRIGHT/8 40:SUP/8 60:A 130:SDOWN/8 50:SLEFT/8 50:A 160:A 600 0:SUP/19 20:SRIGHT/24 40:A 90:PLUS/6 @fight $Q" $S STEVELAB_DRILL=$D "STEVELAB_DUMP=$O\\$T\\hud" "$@" > /dev/null 2>&1
grep -a steve_lab /c/Users/seanc/AppData/Local/Temp/claude/s/022686473503/scratchpad/v3_kit/$T/game.log | sed 's/^.*steve_lab: //' | cut -c1-280

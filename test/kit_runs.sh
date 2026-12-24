# one kit run: kit_runs.sh <tag> <drill> <seq> <seconds> [VAR=value ...]; prints the kit's lines and the results
cd "$(dirname "$0")/.."; export LAB_LANE=v3_kit; T=$1; shift
/c/Games/OpenSmash/deps/python/python.exe test/run.py $T "$@" > /dev/null 2>&1
grep -a steve_lab /c/Users/seanc/AppData/Local/Temp/claude/s/022686473503/scratchpad/v3_kit/$T/game.log | sed 's/^.*steve_lab: //' | cut -c1-260

# The example setups in the real Training mode, hidden: setups_training.sh <tag> <wall seconds> <steps after the start of the fight> [VAR=value ...]
cd "$(dirname "$0")/.."; export LAB_LANE=setups; T=$1; S=$2; Q=$3; shift 3
R='C:\Users\seanc\AppData\Local\Temp\claude\s\022686473503\scratchpad\setups'
rm -rf ../../setups/tmod_$T; mkdir -p ../../setups/tmod_$T; cp native/steve_lab.dll ../../setups/tmod_$T/; cp test/examples.ini ../../setups/tmod_$T/steve_lab.ini
/c/Games/OpenSmash/deps/python/python.exe test/training.py $T "@movie 60 @until:1000-1300/30:A/120 90:B 120:SRIGHT/8 40:SUP/8 60:A 130:SDOWN/8 50:SLEFT/8 50:A 160:A 260 0:SUP/19 20:SRIGHT/24 40:A 90:PLUS/6 @fight $Q" $S "SSBU_MODS=$R\\tmod_$T" STEVELAB_DRILL=0 STEVELAB_VERBOSE=2 "STEVELAB_DUMP=$R\\$T\\hud" "$@"
grep -aE "steve_lab|\[capture\]|fight 1" ../../setups/$T/game.log | sed 's/^.*steve_lab: //' | cut -c1-170

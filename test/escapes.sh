# The three escape setups on FD, hidden: escapes.sh <tag!drill!sequence> ... ("_" for a space in the sequence)
cd "$(dirname "$0")/.."; export LAB_LANE=merged
one() { IFS=! read n d q <<<"$1"; echo "${q//_/ }" > ../../merged/es_$n.seq; /c/Games/OpenSmash/deps/python/python.exe test/run.py es_$n $d "../../merged/es_$n.seq" 20 STEVELAB_VERBOSE=2 > ../../merged/es_$n.txt 2>&1 </dev/null; }
while [ $# -gt 0 ]; do one "$1" & if [ $# -gt 1 ]; then one "$2" & shift; fi; shift; wait; done

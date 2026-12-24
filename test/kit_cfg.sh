# a kit run that starts with a steve_lab.cfg: kit_cfg.sh <tag> <cfg file> <drill> <seq> <seconds> [VAR=value ...]; prints the lines, then the cfg as the run left it
cd "$(dirname "$0")/.."; F=$2; T=$1; shift 2
cp "$F" native/steve_lab.cfg; (sleep 6; rm -f native/steve_lab.cfg) &
bash test/kit_runs.sh $T "$@"; echo "--- cfg after"; cat /c/Users/seanc/AppData/Local/Temp/claude/s/022686473503/scratchpad/v3_kit/$T/mod/steve_lab.cfg

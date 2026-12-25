# builds this copy: build.sh
cd "$(dirname "$0")/.."; /c/Games/OpenSmash/deps/python/python.exe C:/Games/OpenSmash/ssbu-recomp/fighter_sdk/tools/build_mod.py "$(cygpath -m "$PWD")/src/steve_lab.cpp" "$(cygpath -m "$PWD")/native" 2>&1 | grep -v deprecat

#!/bin/bash
# Every check, in the order a failure is cheapest to find. `uq-release check uqportal` runs it in a
# clean Arch container with everything it needs (scripts/release.conf), then uQ's own check of uq/.
set -euxo pipefail
node --test 'tests/**/*.test.mjs'
scripts/check-uq-native.sh
scripts/check-loc.sh
scripts/check-uq-nav.sh
cmake -B build -G Ninja -DCMAKE_BUILD_TYPE=Debug -DCMAKE_CXX_FLAGS="-Wall -Wextra -Werror"
cmake --build build
ctest --test-dir build --output-on-failure
sh tests/gui/smoke.sh build shots
sh tests/gui/files.sh build shots
python3 scripts/check-uq-speed.py -- build/uqportal /usr/share
for t in parity hover view tabs actions side versions live roms columns everyday finding looking reaching settings; do
    sh "tests/gui/$t.sh" build shots
done

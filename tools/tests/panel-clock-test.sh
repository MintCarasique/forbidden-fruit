#!/bin/bash
# Host test of the panel clock (D-057): takes galaxys_panel_clock.h out of the patches, builds and runs panel-clock-test.cpp
# against simulated panels. Needs g++ and patch (WSL). No xnu tree and no phone needed.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
python3 - "$HERE/../../patches/xnu" "$T" <<'PY'
import sys, re, glob, subprocess
for p in sorted(glob.glob(sys.argv[1] + '/*.patch')):
    text = open(p, encoding='utf-8', newline='').read().replace('\r\n', '\n')
    for part in re.split(r'(?m)^(?=diff --git )', text)[1:]:
        if re.search(r'^\+\+\+ b/\S*/galaxys_panel_clock\.h$', part, re.M):
            subprocess.run(['patch', '-d', sys.argv[2], '-p6', '--batch', '--quiet'], input=part, universal_newlines=True, check=True)
PY
g++ -std=gnu++11 -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-function -O1 -fsanitize=address,undefined \
    -I"$T" -o "$T/panel-clock-test" "$HERE/panel-clock-test.cpp"
"$T/panel-clock-test"

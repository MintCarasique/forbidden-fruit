#!/bin/bash
# Host test of drawing at the panel's size (D-061): takes galaxys_shrink.h out of the patches, builds and runs small-test.cpp
# with it and userland/gleng/gx_small.h. Needs g++ and patch (WSL). No xnu tree and no phone needed.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
python3 - "$HERE/../../patches/xnu" "$T" <<'PY'
import sys, re, glob, subprocess
for p in sorted(glob.glob(sys.argv[1] + '/*.patch')):
    text = open(p, encoding='utf-8', newline='').read().replace('\r\n', '\n')
    for part in re.split(r'(?m)^(?=diff --git )', text)[1:]:
        if re.search(r'^\+\+\+ b/\S*/galaxys_shrink\.h$', part, re.M):
            subprocess.run(['patch', '-d', sys.argv[2], '-p3', '--batch', '--quiet'], input=part, universal_newlines=True, check=True)
PY
g++ -std=gnu++11 -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-function -O1 -fsanitize=address,undefined \
    -I"$T" -I"$HERE/../../userland/gleng" -o "$T/small-test" "$HERE/small-test.cpp"
"$T/small-test"

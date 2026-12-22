#!/bin/bash
# Host test of the sound code (0111): takes galaxys_i2c.h and galaxys_sound.h out of the patches, builds and
# runs sound-test.cpp against them. Needs g++ and patch (WSL). No xnu tree and no phone needed.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
python3 - "$HERE/../../patches/xnu" "$T" <<'PY'
import sys, re, glob, subprocess
for p in sorted(glob.glob(sys.argv[1] + '/*.patch')):
    text = open(p, encoding='utf-8', newline='').read().replace('\r\n', '\n')
    for part in re.split(r'(?m)^(?=--- (?:a/|/dev/null))', text)[1:]:
        if re.search(r'^\+\+\+ b/\S*/galaxys_(?:charge\w*|i2c|sound)\.h$', part, re.M):
            subprocess.run(['patch', '-d', sys.argv[2], '-p6', '--batch', '--quiet'], input=part, universal_newlines=True, check=True)
PY
g++ -std=gnu++98 -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-function -O1 -fsanitize=address,undefined \
    -I"$T" -o "$T/sound-test" "$HERE/sound-test.cpp"
"$T/sound-test" "$@"

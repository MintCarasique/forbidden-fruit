#!/bin/bash
# Host test of the mach_vm_* translator (D-067): takes galaxys_mach_vm_wire.h out of the patches, builds and runs mach-vm-wire-test.c
# with it. Needs gcc and patch (WSL). No xnu tree and no phone needed.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
python3 - "$HERE/../../patches/xnu" "$T" <<'PY'
import sys, re, glob, subprocess
for p in sorted(glob.glob(sys.argv[1] + '/*.patch')):
    text = open(p, encoding='utf-8', newline='').read().replace('\r\n', '\n')
    for part in re.split(r'(?m)^(?=diff --git )', text)[1:]:
        if re.search(r'^\+\+\+ b/\S*/galaxys_mach_vm_wire\.h$', part, re.M):
            subprocess.run(['patch', '-d', sys.argv[2], '-p3', '--batch', '--quiet'], input=part, universal_newlines=True, check=True)
PY
gcc -std=gnu99 -Wall -Wextra -O1 -fsanitize=address,undefined -I"$T" -o "$T/mach-vm-wire-test" "$HERE/mach-vm-wire-test.c"
"$T/mach-vm-wire-test"

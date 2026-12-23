#!/bin/bash
# Host test of the touch packets and of the panel brightness: takes galaxys_touch_packet.h and galaxys_panel.h out of the
# patches (or from the xnu tree given as argument), builds and runs touch-panel-test.cpp. Needs g++ and patch (WSL).
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
if [ -n "$1" ]; then
    cp "$1"/iokit/Drivers/KernelBuiltIn/ARM/AppleARMPlatform/galaxys_touch_packet.h "$1"/pexpert/arm/galaxys_panel.h "$T"
else
python3 - "$HERE/../../patches/xnu" "$T" <<'PY'
import sys, re, glob, subprocess
for p in sorted(glob.glob(sys.argv[1] + '/*.patch')):
    text = open(p, encoding='utf-8', newline='').read().replace('\r\n', '\n')
    for part in re.split(r'(?m)^(?=diff --git )', text)[1:]:
        m = re.search(r'^\+\+\+ b/(\S*/)galaxys_(?:touch_packet|panel)\.h$', part, re.M)
        if m:
            strip = '-p%d' % (1 + m.group(1).count('/'))
            subprocess.run(['patch', '-d', sys.argv[2], strip, '--batch', '--quiet'], input=part, universal_newlines=True, check=True)
PY
fi
g++ -std=gnu++98 -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-function -O1 -fsanitize=address,undefined \
    -I"$T" -o "$T/touch-panel-test" "$HERE/touch-panel-test.cpp"
"$T/touch-panel-test"

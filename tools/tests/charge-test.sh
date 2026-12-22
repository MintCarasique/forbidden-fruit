#!/bin/bash
# Host test of the battery charge code (0090): takes galaxys_charge.h and the chip model out of the patch, builds and
# runs charge-test.cpp against them. Needs g++ and patch (WSL). No xnu tree and no phone needed.
set -e
HERE="$(cd "$(dirname "$0")" && pwd)"; T="$(mktemp -d)"; trap 'rm -rf "$T"' EXIT
python3 - "$HERE/../../patches/xnu/0090-galaxys-charging.patch" "$T" <<'PY'
import sys, re
text = open(sys.argv[1], encoding='utf-8').read().replace('\r\n', '\n')
for part in re.split(r'(?m)^--- /dev/null\n', text)[1:]:
    name = re.match(r'\+\+\+ b/(\S+)', part).group(1).split('/')[-1]
    body = re.split(r'(?m)^--- a/', part)[0]
    open(sys.argv[2] + '/' + name, 'w').write(''.join(l[1:] + '\n' for l in body.splitlines() if l.startswith('+') and not l.startswith('+++ ')))
PY
g++ -std=gnu++98 -Wall -Wextra -Wno-missing-field-initializers -Wno-unused-function -O1 -fsanitize=address,undefined \
    -I"$T" -o "$T/charge-test" "$HERE/charge-test.cpp"
"$T/charge-test"

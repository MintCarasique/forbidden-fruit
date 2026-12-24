#!/bin/bash
# wifi-prep.sh DEST [BTDEST]: the firmware of the BCM4329 and the settings of this board as a C header DEST (D-063), the one of its
# Bluetooth half as BTDEST (D-084). Both are Broadcom's and
# Samsung's, come from an Android image that the owner of the phone has (CyanogenMod 7.2 for the Galaxy S) and never go into git;
# without the image the kernel builds without them. Called by tools/build-kernel.sh.
set -e
DEST=${1:?dest}; BT=${2:-}; REPO=$(cd "$(dirname "$0")/.." && pwd); ZIP=${WIFI_ZIP:-$REPO/local/backup/cm-7.2.0-galaxysmtd.zip}
[ -f "$ZIP" ] || { echo "wifi-prep: no $ZIP"; exit 0; }
python3 -I - "$ZIP" "$DEST.new" ${BT:+"$BT.new"} <<'PY'
import sys, zipfile
z = zipfile.ZipFile(sys.argv[1]); d = 'system/vendor/firmware/'
fw = z.read(d + 'fw_bcm4329_apsta.bin')       # the one that does WPA itself
nv = [l.split(b'#')[0].strip() for l in z.read(d + 'nvram_net.txt').replace(b'\r', b'').split(b'\n')]
nv = b'\0'.join(l for l in nv if l) + b'\0\0'
nv += b'\0' * (-len(nv) % 4)
def c(name, b):
    return 'static const unsigned char %s[%d] = {\n%s\n};\n' % (name, len(b), '\n'.join(','.join(str(x) for x in b[i:i + 40]) + ',' for i in range(0, len(b), 40)))
open(sys.argv[2], 'w').write('/* made by tools/wifi-prep.sh; not ours, not for git */\n' + c('gw_firmware', fw) + c('gw_settings', nv))
print('wifi-prep: firmware %d bytes, settings %d bytes' % (len(fw), len(nv)))
if len(sys.argv) > 3:
    bt = z.read(d + 'bcm4329.hcd')
    open(sys.argv[3], 'w').write('/* made by tools/wifi-prep.sh; not ours, not for git */\n' + c('gb_firmware', bt))
    print('wifi-prep: Bluetooth %d bytes' % len(bt))
PY
for f in "$DEST" ${BT:+"$BT"}; do if cmp -s "$f.new" "$f"; then rm "$f.new"; else mv "$f.new" "$f"; fi; done

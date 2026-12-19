#!/usr/bin/env bash
# M3.2: IPSW iPhone3,1 10B329 -> расшифрованные rootfs (HFS+), kernelcache, DeviceTree.
# Apple-файлы остаются в $WORK/apple (вне git). Запускать в WSL от root.
#   extract-rootfs.sh [ipsw] [keys]
set -euo pipefail
REPO="$(cd "$(dirname "$0")/.." && pwd)"
IPSW="${1:-$REPO/local/ipsw/iPhone3,1_6.1.3_10B329_Restore.ipsw}"
KEYS="${2:-$REPO/local/keys/10B329-iPhone3,1.txt}"
WORK="${GALAXYS_WORK:-/root/galaxys-work}"; OUT="$WORK/apple/10B329-n90"
# shellcheck disable=SC1090
source <(grep -E '^[A-Z_]+=' "$KEYS")
mkdir -p "$OUT/enc"
echo "sha1 $(sha1sum "$IPSW" | cut -d' ' -f1)  (ожидается f8c53328656f2708e1d2bcb793f12ae46dd4eb23)"
python3 - "$IPSW" "$OUT/enc" "$ROOTFS_DMG" "$KERNELCACHE" "$DEVICETREE" "$RESTORE_RD" <<'PY'
import sys, zipfile, os
z = zipfile.ZipFile(sys.argv[1]); out = sys.argv[2]
for m in sys.argv[3:]:
    dst = os.path.join(out, os.path.basename(m))
    if not os.path.exists(dst) or os.path.getsize(dst) != z.getinfo(m).file_size:
        with z.open(m) as s, open(dst, 'wb') as d:
            while True:
                b = s.read(1 << 22)
                if not b: break
                d.write(b)
    print('unzipped', m)
PY
docker run --rm -v "$OUT":/o galaxys-ipsw-tools bash -euo pipefail -c "
  cd /o
  [ -f rootfs.hfs ] || dmg extract enc/$ROOTFS_DMG rootfs.hfs -k $ROOTFS_KEY > dmg.log 2>&1 || { tail dmg.log; exit 1; }
  # -decrypt: только расшифровать (встроенная распаковка xpwn падает на хвосте); распаковка — img3_lzss.py
  xpwntool enc/$KERNELCACHE kernelcache.img3 -iv $KERNELCACHE_IV -k $KERNELCACHE_KEY -decrypt 2>/dev/null
  xpwntool enc/$(basename "$DEVICETREE") DeviceTree.n90ap.bin -iv $DEVICETREE_IV -k $DEVICETREE_KEY
  dmg extract enc/$RESTORE_RD restore-ramdisk.hfs -iv $RESTORE_RD_IV -k $RESTORE_RD_KEY > rd.log 2>&1 || \
    xpwntool enc/$RESTORE_RD restore-ramdisk.hfs -iv $RESTORE_RD_IV -k $RESTORE_RD_KEY
  ls -la /o; file rootfs.hfs DeviceTree.n90ap.bin restore-ramdisk.hfs
  hfsplus rootfs.hfs ls / | head -30
"
python3 "$REPO/tools/img3_lzss.py" "$OUT/kernelcache.img3" "$OUT/kernelcache.dec" && file "$OUT/kernelcache.dec"
(cd "$OUT" && sha256sum rootfs.hfs kernelcache.dec DeviceTree.n90ap.bin restore-ramdisk.hfs > SHA256SUMS && cat SHA256SUMS)

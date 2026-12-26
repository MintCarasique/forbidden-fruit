#!/bin/bash
# The program that makes the memory card (tools/cardmaker), on invented files. With Docker and the image galaxys-ipsw-tools the volumes also go
# through fsck.hfsplus and fsck.vfat. No card, no phone and nothing of Apple's needed.
source "$(dirname "$0")/lib.sh"
python3 -I "$HERE/cardmaker-test.py" "$T" > "$T/out" || { cat "$T/out"; exit 1; }
if docker image inspect galaxys-ipsw-tools > /dev/null 2>&1; then
  docker run --rm -v "$T:/t" galaxys-ipsw-tools bash -c 'for i in fsck grown; do fsck.hfsplus -fn /t/$i.hfs || exit 1; done; fsck.vfat -n /t/fat.img' > "$T/fsck" 2>&1 \
    || { cat "$T/fsck"; exit 1; }
  echo "fsck: three volumes without errors"
fi
cat "$T/out"

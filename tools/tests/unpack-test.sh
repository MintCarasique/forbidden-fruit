#!/bin/bash
# Runs the memory for unpacked blocks (galaxys_unpack.h out of the patches, or from the directory $1) with threads, and the kernel's own
# zlib with its new inflate_fast (libkern/zlib) against the zlib of this computer. Needs references/xnu-hd2 (tools/fetch-sources.sh) or XNU_TREE.
source "$(dirname "$0")/lib.sh"
take "${1:-}" galaxys_unpack.h
mkdir "$T/z"
if [ -n "${XNU_TREE:-}" ]; then cp "$XNU_TREE"/libkern/zlib/*.[ch] "$XNU_TREE"/libkern/libkern/{zlib,zconf}.h "$T/z/"
else
  mkdir "$T/k"; git init -q "$T/k"
  git -C "$REPO/references/xnu-hd2" archive --format=tar HEAD:xnu libkern/zlib libkern/libkern/zlib.h libkern/libkern/zconf.h | tar -xf - -C "$T/k"
  for patch in "$REPO"/patches/xnu/*.patch; do git -C "$T/k" apply --allow-empty '--include=libkern/zlib/*' "$patch"; done
  cp "$T"/k/libkern/zlib/*.[ch] "$T"/k/libkern/libkern/{zlib,zconf}.h "$T/z/"
fi
cp "$HERE/unpack-block.c" "$T/z/"
for f in inflate inffast inftrees zutil unpack-block; do
  clang-18 -std=gnu89 -w -O2 -g -fsanitize=address,undefined -fno-sanitize=function -fno-sanitize-recover=undefined -I"$T/z" \
    -Dinflate=kz_inflate -DinflateInit_=kz_inflateInit_ -DinflateInit2_=kz_inflateInit2_ -DinflateEnd=kz_inflateEnd -DinflateReset=kz_inflateReset \
    -DinflateSetDictionary=kz_a -DinflateSync=kz_b -DinflateSyncPoint=kz_c -DinflateCopy=kz_d -DinflateGetHeader=kz_e -DinflatePrime=kz_f -Dz_crc32=crc32 \
    -DzlibVersion=kz_j -DzlibCompileFlags=kz_k -DzError=kz_l -Dzcalloc=kz_m -Dzcfree=kz_n \
    -Dz_errmsg=kz_o -Dinflate_table=kz_p -Dinflate_fast=kz_q -c "$T/z/$f.c" -o "$T/z/$f.o" &
done; wait
build_clang unpack-test "$T"/z/*.o -lz -pthread
"$T/unpack-test"

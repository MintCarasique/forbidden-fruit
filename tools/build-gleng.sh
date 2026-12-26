#!/usr/bin/env bash
# build-gleng.sh OUT: build our GL plugin for iOS (D-043) as an armv7 Mach-O dylib. Run in WSL as root.
# Needs clang (host) and the ld64 of the galaxys-darwin-toolchain image; no Apple SDK: libSystem is linked through a stub
# made from userland/gleng/libsystem.syms, the C headers are the few declarations in userland/gleng/inc.
# With IMG's DDK in local/sgx (never in git) the plugin contains the files of userland/gleng/ddk.list, else only our part,
# which offers no GL. Objects are kept in $GX_BUILD (default /root/galaxys-gleng) and rebuilt when something changed.
set -euo pipefail
OUT="${1:?output file}"; REPO="$(cd "$(dirname "$0")/.." && pwd)"; SRC="$REPO/userland/gleng"
DDK=${SGX_DDK:-$REPO/local/sgx/ddk}; B=${GX_BUILD:-/root/galaxys-gleng}; UK=${SGX_OUT:-/root/rfx/sgxbuild}/uk
shopt -s nullglob; mkdir -p "$B/obj"
CC="clang --target=armv7-apple-ios6.0 -mcpu=cortex-a8 -mfpu=neon -mthumb -O2 -ffreestanding -fno-builtin-malloc -fno-stack-protector -fvisibility=hidden -nostdinc -I$B/src/inc -I$B/src"
mkdir -p "$B/src"; rsync -a --checksum --delete "$SRC/" "$B/src/"
find "$B/src" -type f \( -name '*.[ch]' -o -name '*.list' -o -name '*.syms' \) -exec sed -i 's/\r$//' {} +
OURS="gleng"; GX=""; BASE=""; F_srv=""; F_egl=""; F_gles2=""
if [ -d "$DDK/eurasia" ]; then
  P=$(cat "$REPO"/patches/sgx/um-*.patch "$REPO"/patches/sgx/gl-*.patch 2>/dev/null | sha256sum | cut -c1-16)
  if [ "$(cat "$B/ddk.stamp" 2>/dev/null)" != "$P" ]; then
    rm -rf "$B/eurasia" "$B/obj"; mkdir -p "$B/obj"; cp -r "$DDK/eurasia" "$B/eurasia"
    for p in "$REPO"/patches/sgx/um-*.patch "$REPO"/patches/sgx/gl-*.patch; do
      [ -f "$p" ] && patch -d "$B/eurasia" -p1 --batch --quiet < "$p"
    done
    echo "$P" > "$B/ddk.stamp"
  fi
  [ -f "$UK/ukernel.h" ] || bash "$REPO/tools/sgx-ukernel.sh" > /dev/null
  E=$B/eurasia; T=$E/eurasiacon/binary2_540_omap4430_android_debug/target/intermediates; U=$E/tools/intern; S=$E/services4; C=$E/codegen
  GX="-DGX_DDK"; OURS="gleng gx_services gx_test gx_gl gx_eagl"; HI=${T%/target/*}/host/intermediates
  BASE="-w -D__linux__ -include $B/src/inc/gx_config.h -I$E/include4 -I$E/hwdefs -I$E/eurasiacon/include -I$S/include"
  F_srv="-DDEBUG -DPDS_BUILD_OPENGLES -I$C/pixevent -I$C/pixfmts -I$C/usegen -I$C/pds -I$E/common/tls -I$S/srvclient/include -I$S/srvclient/bridged -I$S/srvclient/bridged/sgx -I$S/srvclient/common -I$S/srvclient/devices/sgx -I$S/srvclient/env/linux/common -I$S/srvclient/env/linux -I$S/srvinit/include -I$S/system/omap4 -I$S/system/include -I$UK"
  F_egl="-DIMGEGL_MODULE -DPDS_BUILD_OPENGLES -I$C/pds -I$C/pixevent -I$C/usegen -I$E/common/dmscalc -I$E/common/tls -I$E/eurasiacon/common -I$E/eurasiacon/imgegl"
  F_gles2="-DGX_POOL -DPVRSRVAllocDeviceMem=gx_alloc_device_mem -DPVRSRVFreeDeviceMem=gx_free_device_mem -DSGXKickTA=gx_kick_ta -DSGXQueueTransfer=gx_queue_transfer -DOGLES2_MODULE -DPDS_BUILD_OPENGLES -DOUTPUT_USPBIN -DTIMING_LEVEL=0 -I$E/eurasiacon/opengles2 -I$E/common/tls -I$E/common/dmscalc -I$E/common/combiner -I$E/eurasiacon/common -I$C/pds -I$C/pixevent -I$C/pixfmts -I$C/usegen -I$C/combiner -I$U/usp -I$U/usc2 -I$U/oglcompiler/glsl -I$U/oglcompiler/powervr -I$U/oglcompiler/binshader -I$U/useasm -I$T/pds_mte_state_copy -I$T/pds_aux_vtx -I$T/pixelevent -I$T/pixelevent_tilexy -I$UK"
  F_gles1="-DGX_POOL -DPVRSRVAllocDeviceMem=gx_alloc_device_mem -DPVRSRVFreeDeviceMem=gx_free_device_mem -DSGXKickTA=gx_kick_ta1 -DSGXQueueTransfer=gx_queue_transfer1 -DOGLES1_MODULE -DPDS_BUILD_OPENGLES -DOUTPUT_USCHW -DTIMING_LEVEL=0 -DPROFILE_COMMON -DGL_API= -I$E/eurasiacon/opengles1 -I$E/common/tls -I$E/common/dmscalc -I$E/eurasiacon/common -I$C/pds -I$C/pixevent -I$C/pixfmts -I$C/usegen -I$C/ffgen -I$U/usc2 -I$U/useasm -I$T/pds_mte_state_copy -I$T/pds_aux_vtx -I$T/pixelevent -I$T/pixelevent_tilexy -I$UK -I$HI/sgxsupport"
  F_glsl="-DOUTPUT_USPBIN=1 -DGLSL_ES=1 -DGEN_HW_CODE=1 -DCOMPACT_MEMORY_MODEL=1 -I$U/oglcompiler -I$U/oglcompiler/binshader -I$U/oglcompiler/glsl -I$U/oglcompiler/parser -I$U/oglcompiler/powervr -I$U/usp -I$U/usc2 -I$U/useasm -I$T/glslparser"
  F_usc="-DINCLUDE_SGX_FEATURE_TABLE -DINCLUDE_SGX_BUG_TABLE -DOUTPUT_USPBIN -DOUTPUT_USCHW -I$U/useasm -I$U/usp -I$U/usc2 -I$HI/sgxsupport -I$HI/useparser"
  F_usp="-DOUTPUT_USPBIN -DINCLUDE_SGX_FEATURE_TABLE -DINCLUDE_SGX_BUG_TABLE -I$U/useasm -I$U/usc2 -I$U/usp -I$HI/sgxsupport -I$HI/useparser"
  F_asm="-DUSER -I$U/useasm -I$HI/sgxsupport -I$HI/useparser -I$HI/errata -I$HI/cparser -I$HI/pdsasmparser"
fi
# one object: compile if missing, or older than its source, our headers or the flags
one() { # object source flags...
  local o=$1 c=$2; shift 2
  if [ "$(cat "$o.cmd" 2>/dev/null)" = "$CC $*" ] && [ "$o" -nt "$c" ] && [ -z "$(find "$B/src" -name '*.h' -newer "$o" | head -1)" ]; then return 0; fi
  $CC "$@" -c -o "$o" "$c" > "$o.err" 2>&1 || { echo "build-gleng: $c"; grep -m5 -A2 "error" "$o.err"; return 1; }
  echo "$CC $*" > "$o.cmd"
}
export -f one; export CC B
LIST="$B/obj.list"; : > "$LIST"; LIST1="$B/obj1.list"; : > "$LIST1"; CMDS="$B/cmds"; : > "$CMDS"
for f in $OURS; do
  EX="$BASE $F_srv"; [ "$f" = gleng ] && EX=""; case "$f" in gx_gl|gx_eagl) EX="$BASE $F_egl $F_gles2 -DGLSL_ES=1";; esac
  echo "one $B/obj/$f.o $B/src/$f.c -Wall $GX $EX" >> "$CMDS"; echo "$f.o" >> "$LIST"
done
if [ -n "$GX" ]; then
  while read -r g f; do
    case "$g" in ''|'#'*) continue;; esac
    v="F_$g"; o="${g}_$(basename "$f" .c).o"
    echo "one $B/obj/$o $E/$f $BASE ${!v}" >> "$CMDS"
    [ "$g" = gles1 ] && echo "$o" >> "$LIST1" || echo "$o" >> "$LIST"
  done < "$B/src/ddk.list"
  echo "one $B/obj/gles1_gx_eagl.o $B/src/gx_eagl.c -Wall $GX -DGX_ES1 $BASE $F_egl $F_gles1" >> "$CMDS"; echo gles1_gx_eagl.o >> "$LIST1"
fi
xargs -P "$(nproc)" -d '\n' -I{} bash -c '{}' < "$CMDS" || exit 1
{ echo ".text"; grep -v '^#' "$B/src/libsystem.syms" | while read -r s; do [ -n "$s" ] && { echo ".globl $s"; echo "$s: bx lr"; }; done; } > "$B/obj/stub.s"
$CC -c -o "$B/obj/stub.o" "$B/obj/stub.s"; cp "$LIST" "$B/obj/link.list"; cp "$LIST1" "$B/obj/link1.list"
docker run --rm -v "$B/obj":/t -w /t --entrypoint bash galaxys-darwin-toolchain -c '
  LD="/opt/Developer/Toolchains/DarwinARM.toolchain/usr/bin/ld -arch armv7 -dylib -ios_version_min 6.0 -segalign 0x1000"
  $LD -o libSystem.B.dylib -install_name /usr/lib/libSystem.B.dylib -compatibility_version 1 -current_version 1 stub.o &&
  if [ -s link1.list ]; then
    # hidden names become local here: both drivers have a glBindTexture
    /opt/Developer/Toolchains/DarwinARM.toolchain/usr/bin/ld -arch armv7 -ios_version_min 6.0 -r -exported_symbol "_gx1_*" -exported_symbol _gx_es1_test \
      -o gles1.o $(cat link1.list) && echo gles1.o >> link.list
  fi &&
  $LD -dead_strip -exported_symbol "_gli*" -o GLENGINE -install_name /private/var/GLENGINE $(cat link.list) libSystem.B.dylib' 2>&1 | { grep -v "^ld: warning: \(directory not found\|ARM function\)" || true; }
cp "$B/obj/GLENGINE" "$OUT"
echo "build-gleng: $(cat "$LIST" "$LIST1" | wc -l) objects, $(stat -c %s "$OUT") bytes, sha256 $(sha256sum "$OUT" | cut -d' ' -f1)"

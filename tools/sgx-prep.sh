#!/bin/bash
# sgx-prep.sh DEST: put the PowerVR DDK 1.8@869593 sources the SGX540 port builds from (D-038) into DEST, an
# xnu work tree's iokit/.../AppleARMPlatform/sgx/ddk. Called by tools/build-kernel.sh when local/sgx exists.
#   DEST/km: the services' kernel part (eurasia_km, GPL; same as openpvrsgx letux/pvrsrvkm-1.8.869593)
#            + patches/sgx/[0-9]*.patch
#   DEST/um: what srvinit and the transfer queue need of the user-side tree (eurasia: include4, hwdefs, services4,
#            common/tls, codegen) + patches/sgx/um-*.patch
#   DEST/uk: the SGX540 rev 120 microkernel and PDS program headers, assembled by tools/sgx-ukernel.sh
# None of it is ours or goes into git; without local/sgx the kernel builds without the SGX services.
set -e
DEST=${1:?dest}; REPO=$(cd "$(dirname "$0")/.." && pwd); DDK=${SGX_DDK:-$REPO/local/sgx/ddk}
[ -d "$DDK/eurasia_km" ] || { echo "sgx-prep: no DDK at $DDK"; exit 1; }
rm -rf "$DEST"; mkdir -p "$DEST/km" "$DEST/um" "$DEST/uk"
cp -r "$DDK/eurasia_km/include4" "$DDK/eurasia_km/services4" "$DEST/km/"
cp -r "$DDK/eurasia/include4" "$DDK/eurasia/hwdefs" "$DDK/eurasia/services4" "$DEST/um/"
mkdir -p "$DEST/um/common"; cp -r "$DDK/eurasia/common/tls" "$DEST/um/common/"
for d in pds pixevent pixfmts usegen; do mkdir -p "$DEST/um/codegen/$d"; cp "$DDK/eurasia/codegen/$d"/*.[ch] "$DEST/um/codegen/$d/"; done
for p in "$REPO"/patches/sgx/[0-9]*.patch; do patch -d "$DEST/km" -p1 --batch --quiet < "$p"; done
for p in "$REPO"/patches/sgx/um-*.patch; do patch -d "$DEST/um" -p1 --batch --quiet < "$p"; done
UK=${SGX_OUT:-/root/rfx/sgxbuild}/uk
if [ ! -f "$UK/ukernel.h" ] || [ ! -f "$UK/pixelevent_tilexy.h" ]; then bash "$REPO/tools/sgx-ukernel.sh" >/dev/null; fi
cp "$UK"/*.h "$DEST/uk/"
echo "sgx-prep: DDK $(git -C "$DDK" rev-parse --short HEAD 2>/dev/null || echo '?') -> $DEST ($(ls "$DEST/uk" | wc -l) microkernel headers)"

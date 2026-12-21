#!/bin/bash
# sgx-ukernel.sh: build IMG's USSE/PDS host tools natively from the DDK 1.8@869593 tree in local/sgx (D-038; the
# tree is not ours and never goes into git) and assemble the SGX540 rev 120 microkernel into /root/rfx/sgxbuild.
#   SGX_DDK=<path to ddk>  (default: local/sgx/ddk of this repo, seen from WSL)
# Output: host/{useasm,uselink,pdsasm}, uk/<module>.{bin,h} + _labels.h, uk/<pds>.h + _sizeof.h (what srvinit includes); it also checks that the tools reproduce the DDK's own
# prebuilt 540 microkernel byte for byte from the DDK's preprocessed sources.
set -e
REPO=$(cd "$(dirname "$0")/.." && pwd)
DDK=${SGX_DDK:-$REPO/local/sgx/ddk}; E=$DDK/eurasia
B=$E/eurasiacon/binary2_540_omap4430_android_debug; OUT=${SGX_OUT:-/root/rfx/sgxbuild}
U=$E/tools/intern/useasm; P=$E/codegen/pdsasm; H=$OUT/host; G=$H/gen
rm -rf "$H"; mkdir -p "$G"; cd "$G"
gawk -f$U/gensgxsupport.gawk <$U/utils.c > sgxsupport.h
gawk -f$U/gensgxutils.gawk $E/hwdefs/sgxerrata.h > errata.h
bison -Wnone -d -o use.tab.c $U/use.y; flex -i -o use.l.c $U/use.l
# modern bison passes *yylsp to YYLLOC_DEFAULT: make the old macro precedence-safe
sed -e 's/Current\.pszFilename = (Rhs)->pszFilename;/(Current).pszFilename = YYRHSLOC(Rhs, (N) ? 1 : 0).pszFilename;/' \
    -e 's/Current\.uLine = (Rhs)->uLine;/(Current).uLine = YYRHSLOC(Rhs, (N) ? 1 : 0).uLine;/' $U/cparser.y > cparser.y
bison -Wnone -pyz -d -o cparser.tab.c cparser.y; flex -s -Pyz -o clexer.l.c $U/clexer.l
flex -d -i -o pdsasm.l.c $P/pdsasm.l; bison -Wnone -bpdsasm -d -o pdsasm.tab.c $P/pdsasm.y
cd "$H"
CF="-include $B/config.h -O1 -w -DLINUX -I$E/include4 -I$E/hwdefs -I$G -fcommon"
gcc $CF -DUSER -I$U -o useasm $U/useasm.c $U/usedisasm.c $U/userutils.c $U/useopt.c $U/usetab.c $U/utils.c \
    $U/specialregs.c $U/specialregs_vec.c $U/ctree.c $U/main.c $U/scopeman.c $G/use.tab.c $G/use.l.c $G/cparser.tab.c $G/clexer.l.c
gcc $CF -DUSER -I$U -o uselink $U/uselink.c $U/utils.c $U/specialregs.c $U/specialregs_vec.c
gcc $CF -I$P -o pdsasm $P/main.c $P/pdsdisasm.c $G/pdsasm.tab.c $G/pdsasm.l.c
# 1. the DDK's own preprocessed sources -> must equal its prebuilt binaries
R=$B/target/intermediates; mkdir -p $OUT/ref; cd $OUT/ref
ref() { n=$1; shift; o=""; for b in "$@"; do $H/useasm -quiet -fixpairs -obj -cpp $R/$n/$b.preproc $n.$b.obj >/dev/null; o="$o $n.$b.obj"; done
        $H/uselink -out=$n.bin $o >/dev/null; cmp -s $n.bin $R/$n/$n.bin && echo "ref $n: identical" || { echo "ref $n: DIFFERS"; exit 1; }; }
ref ukernel eventhandler.use.asm sgx_init.use.asm sgx_timer.use.asm sgx_utils.asm
ref ukernelTA ta.asm tacontextswitch.asm sgx_utils.asm
ref ukernelSPM spm.asm sgx_utils.asm
ref ukernel3D 3d.asm 3dcontextswitch.asm sgx_utils.asm
ref ukernel2D 2d.asm sgx_utils.asm
# 2. the current sources (same SGXMKIF structures, a slightly newer sgx_utils.asm)
D=$E/services4/srvinit/devices/sgx; INC="-I$E/hwdefs -I$E/include4 -I$D -I$E/services4/include -I$E/services4/system/omap4"
mkdir -p $OUT/uk; cd $OUT/uk
bin2h() { { echo "static const IMG_BYTE pb$2[] ="; echo "{"; od -An -v -tx1 -w8 "$1" | tr a-f A-F | sed -e 's/^ */\t0x/' -e 's/ \+/,0x/g' -e 's/$/,/'; echo "};"; } > "$3"; }
uk() { n=$1; l=$2; shift 2; o=""; for s in "$@"; do b=$(basename $s)
         gcc -include $B/config.h -DUSE_CODE $INC -x c -E $s -o $n.$b.preproc; sed -i -e 's/# /#line /' $n.$b.preproc
         $H/useasm -quiet -fixpairs -obj -cpp $n.$b.preproc $n.$b.obj >/dev/null; o="$o $n.$b.obj"; done
       $H/uselink -label_header=${n}_labels.h -label_prefix=$l -out=$n.bin $o >/dev/null; bin2h $n.bin $UKNAME $n.h; echo "built $n: $(stat -c %s $n.bin) bytes"; }
pds() { n=$1; l=$2; s=$3
        gcc -include $B/config.h $INC -x c -E $s -o $n.asm.preproc; sed -i -e 's/# /#line /' $n.asm.preproc
        $H/pdsasm -s $n.asm.preproc $n.h.pds $l >/dev/null; sed -e 's/FORCE_INLINE \(.*\) static/FORCE_INLINE \1/g' $n.h.pds > $n.h
        cp $n.h_sizeof.pds ${n}_sizeof.h; echo "built $n: $(grep -o '_SIZE\s*([0-9]*' ${n}_sizeof.h | grep -o '[0-9]*$') bytes"; }
UKNAME=uKernelProgram uk ukernel UKERNEL_ $D/eventhandler.use.asm $D/sgx_init.use.asm $D/sgx_timer.use.asm $D/sgx_utils.asm
UKNAME=uKernelTAProgram uk ukernelTA UKERNEL_TA_ $D/ta.asm $D/tacontextswitch.asm $D/sgx_utils.asm
UKNAME=uKernelSPMProgram uk ukernelSPM UKERNEL_SPM_ $D/spm.asm $D/sgx_utils.asm
UKNAME=uKernel3DProgram uk ukernel3D UKERNEL_3D_ $D/3d.asm $D/3dcontextswitch.asm $D/sgx_utils.asm
UKNAME=uKernel2DProgram uk ukernel2D UKERNEL_2D_ $D/2d.asm $D/sgx_utils.asm
pds sgxinit_primary1_pds UKERNEL_INIT_PRIM1 $D/sgxinit_primary.pds.asm
pds sgxinit_primary2_pds UKERNEL_INIT_PRIM2 $D/sgxinit_primary.pds.asm
pds sgxinit_secondary_pds UKERNEL_INIT_SEC $D/sgxinit_secondary.pds.asm
pds eventhandler_pds UKERNEL_EVENTS $D/eventhandler.pds.asm
pds loopback_pds UKERNEL_LB $D/loopback.pds.asm
pds vdmcontextstore_pds VDMCONTEXT_STORE $D/pds_vdmcontextstore.asm
pds tastaterestore_pds TASTATERESTORE $D/tastaterestorepds.asm
pds tasarestore_pds TASARESTORE $D/tasarestore.pds.asm
# the reference headers must match what this script generates (array syntax aside, same bytes)
for m in ukernel ukernelTA ukernelSPM ukernel3D ukernel2D; do cmp -s $m.bin $R/$m/$m.bin || echo "note: $m differs from the prebuilt (newer sgx_utils.asm)"; done
for m in sgxinit_primary1_pds sgxinit_primary2_pds sgxinit_secondary_pds eventhandler_pds loopback_pds vdmcontextstore_pds tastaterestore_pds tasarestore_pds; do
  cmp -s $m.h $R/$m/$m.h && echo "pds $m: same as prebuilt" || echo "pds $m: DIFFERS from prebuilt"; done

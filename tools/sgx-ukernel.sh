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
# 3. the transfer queue's programs (srvclient/devices/sgx, Linux.mk): fixed blit shaders and their PDS programs
C=$E/services4/srvclient/devices/sgx; INC="$INC -I$C -I$E/codegen/pds"
tqpds() { n=$1; l=$2; s=$3; shift 3; KINC=$INC; INC="$INC $*"; pds $n $l $C/$s; INC=$KINC; }
for i in 0 1 2 3; do L=TQ_${i}SRC; [ $i = 0 ] && L=TQ_KICKONLY; tqpds pds_tq_${i}src_primary $L pds_tq_primary.asm -DTQ_PDS_PRIM_SRCS=$i; done
tqpds pds_iter_primary TQ_ITER pds_iter_primary.asm
tqpds pds_secondary TQ_BASIC pds_secondary.asm -DTQ_PDS_SEC_ATTR=0
tqpds pds_dma_secondary TQ_DMA_ONLY pds_secondary.asm -DTQ_PDS_SEC_ATTR=0 -DTQ_PDS_SEC_DMA
for i in 1 3 4 6 7; do tqpds pds_${i}attr_secondary TQ_${i}ATTR pds_secondary.asm -DTQ_PDS_SEC_ATTR=$i; done
for i in 4 5; do tqpds pds_${i}attr_dma_secondary TQ_${i}ATTR_DMA pds_secondary.asm -DTQ_PDS_SEC_ATTR=$i -DTQ_PDS_SEC_DMA; done
KINC=$INC; INC="$INC -DTILE_EXTRA_SHIFTX=0 -DTILE_EXTRA_SHIFTY=0"; pds pixelevent PixelEvent $E/codegen/pds/pixelevent.asm; INC=$KINC
pds pixelevent_tilexy PixelEvent_TileXY $E/codegen/pds/pixelevent_tilexy.asm
UKNAME=transferqueue_use uk transferqueue_use TQUSE_ $C/transferqueue_use.asm
UKNAME=subtwiddled_eot uk subtwiddled_eot TQUSE_ $C/subtwiddled_eot.asm
# the reference headers must match what this script generates (array syntax aside, same bytes)
for m in ukernel ukernelTA ukernelSPM ukernel3D ukernel2D transferqueue_use subtwiddled_eot; do cmp -s $m.bin $R/$m/$m.bin || echo "note: $m differs from the prebuilt (newer sgx_utils.asm)"; done
for m in sgxinit_primary1_pds sgxinit_primary2_pds sgxinit_secondary_pds eventhandler_pds loopback_pds vdmcontextstore_pds tastaterestore_pds tasarestore_pds \
  pds_tq_0src_primary pds_tq_1src_primary pds_tq_2src_primary pds_tq_3src_primary pds_iter_primary pds_secondary pds_dma_secondary \
  pds_1attr_secondary pds_3attr_secondary pds_4attr_secondary pds_4attr_dma_secondary pds_5attr_dma_secondary pds_6attr_secondary pds_7attr_secondary \
  pixelevent pixelevent_tilexy; do
  cmp -s $m.h $R/$m/$m.h && echo "pds $m: same as prebuilt" || echo "pds $m: DIFFERS from prebuilt"; done

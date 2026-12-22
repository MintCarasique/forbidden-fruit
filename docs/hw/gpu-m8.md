# M8: GPU investigation (SGX535 driver of iOS 6 vs the SGX540 of the Galaxy S)

Status: closed. This is the first pass of 2026-12-21, static analysis only. It led to D-038; since then the GPU draws the UI of iOS, see
[gpu-gles.md](gpu-gles.md).

## Sources
- Apple: iPhone3,1 10B329 kernelcache (`local/`, not in git). Prelinked kexts extracted with
  `tools/kc-kext-extract.py`, disassembled with `arm-none-eabi-objdump` and annotated with
  `tools/thumb-annotate.py` (PC-relative string and import resolution).
- Apple userland: `/System/Library/Extensions/IMGSGX535GLDriver.bundle/IMGSGX535GLDriver` inside
  `dyld_shared_cache_armv7` (base 0x30171000, __TEXT 0xd1000).
- Galaxy S: CyanogenMod `android_kernel_samsung_aries`, commit `5e3dce22b215ee5abbf1f144fe99f63950ad7cf9`,
  `drivers/gpu/pvr` (GPL kernel part of the IMG DDK; sparse clone outside the repo, `/root/rfx/aries/k`).

## The Apple side
| Item | Value |
|---|---|
| Kernel driver | `com.apple.IMGSGX535` 73.16.1 (GraphicsDriversES-73.16.1), class `SGXDriver535`, 0x2d000 bytes |
| Matching | `IONameMatch` `sgx,s5l8920x`, provider `AppleARMIODevice`, category `IOAcceleratorES` |
| Dependencies | `IOAcceleratorFamily` (Apple binary kext, 0x1d000), `AppleARMPlatform`, `AppleMobileFileIntegrity` |
| Imports | 140; 68 resolve to kernel KPI symbols, 72 point into IOAcceleratorFamily / AppleARMPlatform (subclassing, vtables) |
| Device-tree properties | `gfx-qos`, `function-perf_advise`, clock `hclk`; a `S5L8940XFPGA` platform check |
| Microkernel | owned by the kext ("failed to map ukernel structures", "Microkernel detected lockup"); __DATA __data is 0x19914 bytes |
| User clients | `IMGSGXShared(UserClient)`, `IMGSGXGLContext` (validates `IOGLStreamHardwareCommand` with a "vendor payload"), `IMGSGXRenderTarget` |
| GL driver | "OpenGL ES 2.0 IMGSGX535-73.16.1": contains the IMG USSE shader compiler (usc2), built for one target, SGX535 |

Register programming seen in `SGXDriver535` init (base = mapped register window):

| Offset | Written | Meaning per `sgx535defs.h` | On SGX540 (`sgx540defs.h`) |
|---|---|---|---|
| 0x0000 | 6 fields, 4 bits apart (value 1 or 2 each) | CLKGATECTL: 2D, ISP, TSP, TA, DPM, USE | different layout: 2-bit fields ISP, ISP2, TSP, TE, MTE, DPM, VDM, PDS, IDXFIFO, TA, SYSTEM, plus CLKGATECTL2 at 0x0004 |
| 0x0CA0 | 0xC07C | BIF_MEM_ARB_CONFIG | not present |
| 0x0C78 / 0x0C7C | 0xF0FFF / 0 | BIF_BANK0/1: EDM, TA, HOST, 2D use dir list 15, 3D list 0 | not present |
| 0x0C74 | 0 | BIF_BANK_SET | not present |
| 0x0C84 + loop | page directory addresses | BIF_DIR_LIST_BASE0 (+ BASE1..15) | only BASE0 |

## The Galaxy S side (DDK 1.8, `sgxddk 18 1.8.GOOGLENEXUS.ED945322@2112805`)
- SGX540, `SGX_CORE_REV=120`, registers at physical 0xF3000000 (0x4000 bytes), IRQ VIC2 #10 (`IRQ_3D`),
  core clock 200 MHz, G3D power domain (regulator "pd") and clock "sclk".
- The microkernel is not in the GPL kernel part: Android loads it from the proprietary userland
  (`pvrsrvinit` / `libsrv_init`), with the DDK 1.8 host interface (`sgx_mkif_km.h`).

## Differences that matter
Feature defines (`sgxfeaturedefs.h`):

| | SGX535 | SGX540 |
|---|---|---|
| GPU virtual address space | 32 bit | **28 bit (256 MB)** |
| Memory contexts | multiple, 16 directory lists, BIF banks | **one** directory list |
| 2D core | yes | **no** |
| USE pipes | 2 | 4 |
| Other | general mapping heap, EDM full PDS range | multi-event kick |

Host registers: 71 named in the 535 header, 40 in the 540 header. 28 have the same name and offset, and 6 moved:
CLKGATESTATUS, CLKGATECTLOVR, CORE_ID (0x10 → 0x20), CORE_REVISION (0x14 → 0x24) and DESIGNER_REV1/2.
37 exist only on the 535: the 2D core, BIF banks, directory lists 1–15, tiling and memory arbiter.
6 exist only on the 540: CLKGATECTL2, EVENT_KICK1..3, POWER (0x1C), TIMER. The 3D pipeline state registers are
not in either header; the microkernel and the USSE code program them.

## Conclusions
1. **Apple's driver cannot simply be pointed at the SGX540.** The kext programs registers that do not exist on the
   540, and it programs the clock gating with the 535 layout. Its microkernel is built for the 535's memory-context
   scheme (BIF banks, 16 directory lists). It also assumes a 32-bit GPU address space, while the 540 has 256 MB.
2. **The same is true for the userland part.** The GL driver compiles shaders for the SGX535 only, and its command
   format is defined by Apple's kext and microkernel (73.16.1), not by the DDK 1.8 interface. For the 540, the only
   microkernel available is the Android DDK 1.8 one, with a different host interface.
3. **Loading Apple's binary kexts** (IMGSGX535 + IOAcceleratorFamily) would also need a kext linker in our
   kernel. It would need the iOS 6 IOKit C++ vtable layout byte for byte, plus AppleARMIODevice and AMFI
   stand-ins. That is a separate large project, even if the hardware matched.
4. Any GPU path is therefore a reimplementation. One option is our own SGX540 kernel driver (a port of the GPL
   DDK 1.8 services) that also speaks Apple's IOAccelerator/IMGSGX user-client ABI. It would translate Apple's
   command streams for the DDK 1.8 microkernel, after reverse engineering that format and the GL driver's state
   words. The other is a different GL stack. Both are measured in months, with a real chance of failing on
   undocumented details.

## Options for the decision (owner)
- (a) Run Apple's SGX535 kext and GL driver on the SGX540: **not feasible**, see conclusions 1–3.
- (b) Our own SGX540 driver behind Apple's user-client ABI, translating to the DDK 1.8 microkernel: months, high
  risk. The first steps are cheap and useful either way: power the G3D domain, read CORE_ID/REVISION at
  0xF3000020/24, take the IRQ.
- (c) Software GL (Mesa) as OpenGLES.framework: makes GL apps run, does not make the UI faster (the UI already
  renders in software).
- (d) No GPU for now. Speed up the software path instead: write-back cacheable memory (all of RAM is write-through
  today), the CPU at 1 GHz instead of 800 MHz, a profile of who uses the CPU, and possibly FIMD hardware windows
  for layer composition.

Recommendation: (d) now, plus the cheap SGX540 bring-up probe from (b) in the next phone booter, so we know the GPU
powers up and answers under XNU. Deeper work on (b) can follow later.

## Public sources found (web search, 2026-12-21; "checked" = confirmed on the page)
Ranked by use for D-038. Nothing was cloned into the repo.
1. **SGX540 microkernel we can load**: `libsrv_init.so` from the owner's CM 7.2 zip, DDK 1.6.16.4131 (see
   D-038). Alternative set: the Nexus S DDK 1.8 blobs `imgtec-crespo-jzo54k-c20bd30b.tgz` (sha256
   `c72b6a55…5b08`, developers.google.com/android/drivers, "personal devices" licence), matching the aries
   `cm-10.x` kernel part (build 2112805). Checked.
2. **openpvrsgx (Letux)**, github.com/openpvrsgx-devgroup/linux_openpvrsgx: GPL kernel part, one branch per DDK
   (1.5.15 … 1.8.869593 … 1.17.4948957), incl. `services4/system/s5pc110/`. Kernel only, no microkernel. Checked.
3. **DDK 1.17 on the S5PV210**: Jonathan Bakker ran kmscube on an SGX540-120 (openpvrsgx list, 2020-03-29,
   github.com/xc-racer99/linux `v5.5.1-all-devices-openpvr`), with TI 1.17 blobs. Proof that other DDK microkernels
   run on our core/revision. Checked.
4. **USSE ISA**: VelocityRa/usse-decoder-gen (ISC, SGX543 decoder tables, PS Vita); Vita3K's USSE translator;
   pvrsgx-hwdoc.readthedocs.io (reverse-engineered SGX544 registers). 543/544 are SGX5XT, close to the 540.
5. **SGX535**: SGX535-reMESA (GMA500, first triangles reported Oct 2026, docs only). No public reverse engineering of
   Apple's IMGSGX kexts, user-client selectors or command format was found: that part is ours to do.
6. **iOS without a GPU**: eShard ("Emulating iOS 14 with QEMU") notes older iOS honoured a `gpu=0` boot-arg for
   software rendering; worth checking how QuartzCore 10B329 chooses its renderer.

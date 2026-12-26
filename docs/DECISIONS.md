# Decision log

## D-001 · 2026-12-19 · target OS: iOS 6.1.3 (10B329), iPhone 4 userland

**Decision.** The main userland is the iPhone 4 (iPhone3,1 / N90AP), **iOS 6.1.3 build 10B329**, 32-bit armv7.
The kernel is XNU from the `xnu-hd2` line, adapted to the S5PV210.

**Why exactly this:**

- The iPhone 4 is the reference on which `xnu-hd2` already showed the iOS 7 userland on the HD2 (the author's tweet: "iOS 7 for
  iPhone 4 running on HD2"). So the iPhone 4 family userland and this XNU line are already compatible.
- 6.1.3 is the last and most polished iOS 6 for the iPhone 4; 32-bit armv7, no armv7s and no 64-bit.
- The iPhone 4 is the junior A4 smartphone with 512 MB RAM: exactly as on the i9000. Memory load is comparable.
- iOS 6 is lighter and cooler than iOS 7 (iOS 7 is notoriously sluggish on the iPhone 4), the UI is classic, and
  there are many compatible 32-bit apps for iOS 6.
- The iPhone 4S/armv7s and everything 64-bit do not fit: the Cortex-A8 cannot run armv7s.

**Fallbacks (not the main option):**

- iPhone 3GS, iOS 6.1.6 (10B500): a userland made for 256 MB and a 600 MHz Cortex-A8; lighter on
  memory, but 320×480 and a different set of resources. Take it if the iPhone 4 userland does not fit.
- iPhone 4, iOS 7.1.2 (11D257): exactly what xnu-hd2 already demonstrated; take it if 6.1.3
  turns out to be incompatible with some expectations of this XNU line.
- iPhone OS 3.x (iPod touch 2G style): only as a very light debugging userland, not a goal.

**What we do not take:** iOS 6.0.x (rawer), iOS 7.0.x, any 64-bit builds, armv7s (4S), iPad userland.

**Important:** Apple does not allow iOS on non-Apple hardware; we build the userland ourselves from our own IPSW and
do not distribute it. The project is a research one, not for everyday use.

## D-002 · 2026-12-19 · base: xnu-hd2, branch xnu/hd2-source

**Decision.** We start from `Garysss123/xnu-hd2` @ `xnu/hd2-source` (8137aa25, 2026-10-08) and its ancestor
`HTC-Leo-Revival-Project/xnu`. The `xnu/hd2-genericbooter` branch (36b5da2a) describes the boot
contract (raw Mach-O + DeviceTree handoff); we keep it nearby as documentation.

**What is known from the repository README (to verify against the code):**

- It is **not** a ready-made build package: it needs an external Darwin/Mach-O ARM toolchain, generated
  XNU headers and a matching target configuration.
- The sources include HD2-specific CPU/interrupt/timer, RAM, SDCC, MDP display and Type2A touch code,
  IOKit display/HID services. Target: ARMv7 Thumb.
- The repository audit checks only the integrity of the tree, not the build or the boot.

## D-003 · 2026-12-19 · fixed hardware target

- CPU: S5PV210 Cortex-A8, ARMv7-A, NEON/VFPv3. No `SDIV/UDIV` (only ARMv7VE+ has them):
  integer division instructions cannot be used from ARM mode, foreign code using them will not run.
- UART console: UART2 (`serial@e2900800`), ttySAC2 115200 (mainline `chosen/stdout-path`).
- Interrupts: VIC0–VIC3, PL192 (not a GIC, unlike newer ARM SoCs).
- Timers: PWM timers (`pwm@e2500000`) and the System Timer. The S5PV210 has no MCT (only Exynos4 has one).
- Memory (mainline DTS `memory@30000000`, 464 MB available to the kernel in total):
  `0x30000000+0x05000000`, `0x40000000+0x10000000`, `0x50000000+0x08000000`.
- Display: FIMD (`fimd@f8000000`) → parallel RGB → Samsung `s6e63m0` panel; MIPI-DSI is not
  used. The panel is controlled by bit-banged SPI over GPIO (mainline DTS, `s5pv210-aries.dtsi`).
  *Corrected 2026-12-19: the first revision wrongly said "FIMD + MIPI-DSI".*
- Touch: Atmel MXT224 (`atmel,maxtouch`, I²C address 0x4a, IRQ GPJ0-5).
- Audio: WM8994; PMIC: MAX8998; fuel gauge: MAX17040; accelerometer: BMA023; light/proximity: GP2AP002.
- Wi-Fi/BT: BCM4329; modem: XMM6160 (Samsung IPC); cameras: CE147 / S5KA3DFX.
- Storage: OneNAND (controller `0xB0600000`; bootloaders, KERNEL, EFS): we do not touch it; built-in
  moviNAND 8/16 GB on sdhci0 (non-removable); microSD on sdhci2 (bus-width 4, CD on GPH3_4,
  power LDO5); sdhci1 is taken by the BCM4329 Wi-Fi. For the first stage the rootfs lives on microSD.

## D-004 · 2026-12-19 · board code template: pe_s5l8930x.c (Apple A4), not pe_qsd8250_leo.c

**Decision.** For M2/M3 (UART, VIC, timer) we base on
`references/xnu-hd2/xnu/pexpert/arm/pe_s5l8930x.c` (and `pe_s5l8900x.c` for comparison). From the HD2 code
(`pe_qsd8250_leo.c`, `leo_*`, `IOS7Leo*`) we take the boot/handoff and the IOKit display, touch and
storage services.

**Why:**

- The S5L8930X is the Apple A4, the SoC of the iPhone 4 itself, and a close relative of the S5PV210 (the same Samsung
  line, Cortex-A8).
- The UART in the A4 code is the same type as the S5PV210's: registers `ULCON/UCON/UBRDIV/UFCON/UFSTAT/UTXH/URXH`.
- The A4 has 4 PL192-compatible VICs, like VIC0–VIC3 on the S5PV210.
- The `S5L8930X` target is already defined in `xnu/makedefs/MakeInc.def` (`-arch armv7`).
- The QSD8250 (HD2) is a Qualcomm part with completely different UART, interrupt controller and timers.

**Caveats:** the A4's addresses, interrupt numbers and clock gates differ: check against the S5PV210 TRM and
the mainline DTS. `timer_configure()` in the A4 code is a stub (`DUMMY`, hard-coded 24 MHz); we write the timer
ourselves on PWM/System Timer.

## D-005 · 2026-12-19 · a QEMU lab before the hardware

**Decision.** Before working on the phone we reproduce the build and boot in QEMU `realview-pb-a8`
(target `ARMPBA8`), and then run the iOS 6.1.3 userland there (M1, M3).

**Why:** xnu-hd2 already has the `IOS7Lab*` lab drivers (PL111 display, PL181 SD, PS/2,
HID): the HD2 author debugged the userland in QEMU. darwin-on-arm documents exactly this path
(`make TARGET_CONFIGS="debug arm armpba8"`, GenericBooter, QEMU). This separates toolchain/userland problems
from hardware problems, and the work proceeds without the phone and without a UART.

## D-006 · 2026-12-19 · boot chain: U-Boot aries → galaxys-booter → XNU

**Decision.** The phone keeps the stock IBL/PBL/SBL; instead of the Android kernel the KERNEL partition gets
U-Boot aries (`xc-racer99/u-boot-aries`, `v2018.09-aries`, `s5p_aries_defconfig`). It loads from
microSD our booter, a fork of `darwin-on-arm/GenericBooter` with the `S5PV210_GALAXYS` board, which lays out
the Mach-O kernel, DeviceTree and ramdisk (Image3) and hands over control with `boot_args` in `r0`.

**Why:** U-Boot aries already handles microSD/extlinux and initialises the display (`vidconsole`):
the framebuffer can be inherited, as the HD2 inherits MDP. GenericBooter already handles Image3/DeviceTree/
`boot_args`. A direct raw-Mach-O handoff (as in `xnu/hd2-genericbooter`) is possible later.

**Memory:** XNU gets one contiguous region `0x40000000`+384 MB (`physBase/memSize`);
bank0 `0x30000000`+80 MB is for the framebuffer, booter, DeviceTree, ramdisk.

## D-007 · 2026-12-19 · debugging without a UART jig

**Fact.** The owner has no UART jig (the phone was bought at a flea market).

**Decision.** Main debug channels: (1) the screen, the framebuffer U-Boot aries leaves behind:
checkpoint bars and the kernel text console, which the owner photographs; (2) a text log in RAM bank0
(`0x37F00000`, 1 MB; corrected to `0x34F00000` in D-011), dumped to microSD after a reset by a U-Boot menu item (`fatwrite`);
(3) USB mass storage / fastboot in U-Boot to exchange files without removing the card. All actions in
U-Boot are menu items of our build (no keyboard input). UART2 stays in the code as an optional
output. A jig is desirable but not required.

## D-008 · 2026-12-19 · iOS 6 userland on the xnu-hd2 kernel: ABI, layout, compression, disk

**Decision.**
1. The iOS 6 userland runs with `ios7lab_vmabi=1` (64-bit "wire" structures of the `mach_vm_*` calls,
   shared region, kernelrpc: common to iOS 6 and iOS 7) **plus** a new boot-arg
   `galaxys_ios6=1` (patch 0009): the Apple iOS 6 layout: dyld at `0x2fe00000`, stack below it,
   shared region `0x30000000–0x40000000`. The iOS 7 layout (`0x2c000000`) overlaps the iOS 6 dyld.
2. The commpage is duplicated read-only at `0xffff1000` (patch 0006), the address the iOS 6 dyld/Libc reads.
3. HFS+ compression (decmpfs types 3/4, zlib) is supported **built into the kernel** (patch 0005, our own
   implementation) instead of Apple's `AppleFSCompressionTypeZlib` kext. Needed both in QEMU and on the phone.
4. The rootfs is not edited: an SD image with an MBR, `disk0s1` = the original rootfs, `disk0s2` = `/private/var`
   (as in the stock `fstab`). Built by `tools/make-labroot.sh`.

**Why:** minimum differences from the original: everything that distinguishes iOS 6 from the HD2 iOS 7 lab
is gathered in explicit patches with a clear reason; Apple's user files are not modified.

## D-009 · 2026-12-19 · kernel bugs found by a long iOS 6 run

**Decision.**
1. Return after a `bkpt` in the kernel (patch 0010): if `pc` points at a `bkpt` and KDP is active, the
   prefetch abort handler hands it to KDP and continues with the next instruction; the exit goes
   through `return_to_kernel` (as for a data abort). Without this `stack_snapshot` (called by
   `ReportCrash`) looped, and the second KDP entry waited for an external debugger forever.
2. pmap `wired_count` is **clamped at zero** instead of an assert/panic (patch 0011). The real
   cause: the WIRED flag is stored on the physical page, while the counter is kept separately for
   each pmap; the right fix is a wired flag on every mapping (a software
   PTE bit). Deferred: the counter is only statistics, and a pmap rewrite is better done in M2
   on the target SoC.
3. Lab runs use `debug=0x8` (no wait for a debugger at startup) and QEMU auto-stop
   on a regular expression (`STOP_RE`/`STOP_DELAY` in `tools/run-lab-qemu.sh`).

**Why:** both bugs exist in the original xnu-hd2 and will show up on the phone; 0010 is the right
fix, 0011 a deliberate workaround with the reason recorded.

## D-010 · 2026-12-19 · the S5PV210_GALAXYS target inherits the ARMPBA8 path

**Decision.**
1. A new machine config `S5PV210_GALAXYS` (patch 0012). The build additionally defines
   `BOARD_CONFIG_ARMPBA8=1`: the ~150 ARMPBA8 blocks outside the RealView code are the iOS ABI adapters and
   tracing on which the iOS 6 userland was checked in QEMU (M3). The RealView hardware
   (`pe_realview.c`, the `IOS7Lab*` drivers, their registration) is excluded by `!BOARD_CONFIG_S5PV210_GALAXYS`.
   Audit: `docs/ios7-compat-audit.md`.
2. Platform (patch 0013, sources in `work/galaxys/`): UART2 console with U-Boot's settings
   (no reprogramming of the divider), VIC0–3 in non-vectored mode, timebase on PWM3
   (32-bit, extended to 64 as on Leo), a 1 kHz tick on PWM4 (VIC0 #25), the frequency from the clock
   registers (override `galaxys_pclk_hz=`), the screen is U-Boot's buffer from `boot_args.Video`,
   reboot via SWRESET. kprintf to the screen: `-galaxys-kprintf-fb` (no UART jig, D-007).
3. `isb` barriers after CSSELR/CPACR, as on Leo (patch 0014).

**Why:** fewest changes and the only path checked with the iOS 6 userland;
a separate macro instead of ARMPBA8 would need ~150 changes on top of patches 0006–0011.
**Cost:** the name ARMPBA8 in shared files means "iOS lab ABI", not "RealView".

## D-011 · 2026-12-19 · a safe U-Boot, the bank0 layout, a booter on GenericBooter

**Decision.**
1. U-Boot: `xc-racer99/u-boot-aries` @`8a1e975f` (v2018.09-aries) with our fragment
   `tools/uboot/galaxys-xnu.config` and menu/env patches. Env only in RAM, no OneNAND/UBI/
   mtdparts/fastboot/DFU commands; a 5-item menu (XNU boot, XNU probe, Dump RAM log, UMS, Reboot).
   Reason: the stock build expects UBI over `0x2380000–0x1EB00000`, where CM7 galaxysmtd keeps
   system…**EFS** (`0x1D880000–0x1E500000`)…radio, and its default item runs
   `ubi part ubi` after 20 s; env is written to OneNAND (`0x1940000`); there is "Update SPL". U-Boot is flashed only into
   KERNEL (`0x1200000`, a 0xC0000 slot out of 0x780000).
2. Bank0 (`0x30000000–0x34FFFFFF`) is ours, XNU does not see it: booter at `0x32000000` (with images no larger than
   32 MiB), framebuffer at `0x34000000` (2 MiB), booter heap at `0x34200000` (12 MiB), RAM log at
   `0x34F00000` (1 MiB, magic `GSLG`). The address `0x37F00000` from PLAN is wrong (outside bank0, 80 MiB).
   XNU: `0x40000000`, 384 MiB.
3. Screen: the booter reads window 0 from FIMD (WINCON0/VIDTCON2/VIDW00ADD*), copies U-Boot's picture into
   its own buffer in bank0 (565 → 32 bpp) and points the window at it; otherwise U-Boot's buffer (U-Boot
   relocates itself and the fb to the top of RAM, `0x4C…`) would end up inside kernel memory. If the FIMD state
   is not recognised, the screen is left alone and only the RAM log works.
4. Booter: GenericBooter @`b2f0298c` + the `BOARD_SAMSUNG_GALAXYS` board (`booter/`, applied by
   `booter/apply_galaxys.py` at build time; the reference is not modified). A raw binary for `go`, no ATAGs;
   on entry it does a clean+invalidate of the D-cache by set/way, MMU/caches/BP off. DeviceTree:
   `booter/devicetree/galaxys.dtsi` (compatible `AppleARM` for AppleARMPE; S5PV210 nodes).
   `machineType = 0x5210`. There is a dry-run build (stops before the jump) for the first run on the phone.

**Cost:** the iOS ramdisk (24 MiB) + kernel do not fit in 32 MiB when loaded at `0x32000000`, so for the
userland we will need to load the ramdisk as a separate file or put the root on microSD (M6).

## D-012 · 2026-12-19 · the booter is loaded at 0x30800000 (room for a ramdisk)

**Decision.** U-Boot (v5) loads `galaxys/booter.bin` at `0x30800000` and does `go` there; the booter
is linked at that address. The booter image with kernel and ramdisk may extend up to `0x34000000` (56 MiB, checked by
the build); framebuffer `0x34000000`, heap `0x34200000`, RAM log `0x34F00000` unchanged (D-011).
The first root is the darwin-on-arm ramdisk (24 MiB, HFS+, an open Darwin userland; in QEMU with the
xnu-hd2 kernel it reaches launchd), command line `rd=md0 -v debug=0x8 serial=3 -galaxys-kprintf-fb`
(`RAMDISK=darwin tools/build-booter.sh`).
**Why:** a 8.6 MiB kernel + 24 MiB ramdisk do not fit in 32 MiB from `0x32000000`. The bottom of bank0 after
U-Boot relocates (it moves to the top of RAM, `0x4C…`) is free.
**Cost:** one more KERNEL reflash. The iOS ramdisk/rootfs still will not fit: that is M6 (SDHCI).

## D-013 · 2026-12-19 · microSD driver: SDHCI2, PIO, read-only at first

**Decision.** `GalaxySSDHCI` (`work/galaxys/GalaxySSDHCI.cpp`, patch 0015) is an IOBlockStorageDevice modelled on
`IOS7LabPL181` (the same IOStorage personalities: IOBlockStorageDriver, IOFDiskPartitionScheme
(MBR), IOMediaBSDClient). The SDHCI2 controller at `0xEB200000` (microSD on aries), standard SDHCI 2.0.
Polled PIO, no DMA or interrupts; power/pins/clock source come from U-Boot; the card is
re-identified with CMD0 at SDCLK = base/256, transfers use U-Boot's divider (/2 if U-Boot kept
high-speed); 4-bit; CMD18/CMD25 up to 64 blocks. Writes only with `galaxys_sd_rw=1`; `galaxys_sd=0`
disables the driver. Built without new lines in `files.arm`: the file is included at the end of `IOS7LabPL181.cpp`,
registered from `AppleARMPE::start` (both via patch 0012).
**Why:** minimum new code and the IOKit→IOMedia→HFS root path proven in M3; PIO/polling
do not need SDHCI IRQs and DMA, which have not been checked on the hardware yet.
**Cost:** slow (PIO), the card appears non-removable; card-detect GPH3(4) is only printed.
Card layout for iOS: p1 FAT32 (U-Boot, booter), p2 HFS+ root, p3 HFS+ /var → `rd=disk0s2`.

## D-014 · 2026-12-19 · microSD for iOS: FAT32 + two HFS+, edited fstab, writes only to HFS+

**Decision.** The card image is built by `tools/make-sdcard.sh`: p1 FAT32 256 MiB (`galaxys/booter.bin`,
`galaxys/booter-ramdisk.bin`), p2 the iOS 6.1.3 rootfs, p3 `/private/var` (from `make-labroot.sh`).
U-Boot reads the booter only from `mmc 0:1`, so FAT32 is partition 1 and the root moves to `disk0s2`.
The only rootfs change is `/private/etc/fstab` (`disk0s2 /`, `disk0s3 /private/var`). The file in the rootfs
is compressed, so it is replaced via `hdutil grow` (+32 MiB), `hfsplus rm/add/chmod`, plus a copy of the alternate
volume header, which `grow` does not write; fsck_hfs (Linux) says "appears to be OK".
Booter: `rd=disk0s2 galaxys_sd_rw=1 … galaxys_ios6=1`. The driver writes **only inside MBR partitions of type
0xAF**: the FAT32 with the booter is protected from write bugs.
**Why:** no U-Boot reflash for a different partition number; editing one rootfs file is smaller than
nested tables or a virtual disk in the driver.
**Cost:** the rootfs is no longer byte-for-byte stock; if the HFS+ breaks, the image is written to the card again.

## D-015 · 2026-12-19 · screen for iOS (M6 stage B): the lab IOMobileFramebuffer + 3/4 scaling onto the panel

**Decision.** The phone enables the same `IOS7LabDisplay.cpp` (AppleCLCD/IOMobileFramebuffer +
IOSurfaceRoot) that works in QEMU, through the adapter `work/galaxys/GalaxySLabDisplay.h` (patches 0012,
0015). iOS still gets the native iPhone 4 screen: 640×960 BGRA. The surface slots and the main
surface live in one physically contiguous cacheable pool (9 × 0x301000 ≈ 27 MiB,
an `IOBufferMemoryDescriptor` at registration), not at QEMU's fixed addresses. "Presenting" a frame
(`ios7lab_realview_present_framebuffer` in `pe_s5pv210_galaxys.c`) copies the surface scaled 3/4
(nearest pixel) into the FIMD buffer: 480×720 centred, 40 px margins; vblank right after the copy.
After the first frame the kernel text console stops drawing (panics still draw), the RAM log records everything.
**Why:** the iOS 6 userland for n90 expects 640×960; the lab driver was already checked with
backboardd in QEMU. The pool is in ordinary memory: memory outside XNU would be mapped strongly-ordered
(the renderer's unaligned accesses → alignment fault); the Cortex-A8 caches by physical address,
so user writes and kernel reads are coherent.
**Cost:** a ~1.4 MiB CPU copy per frame; nearest-pixel scaling quality; no touch sensor.
Stage C (our own FIMD/panel driver) later.

## D-016 · 2026-12-19 · phone kernel: process faults do not bring the system down; iPhone power properties

**Decision.**
1. An alignment fault from user mode → `EXC_BAD_ACCESS`/`EXC_ARM_DA_ALIGN` to the process, not a
   panic; a `bkpt` from `Debugger()` during a fatal abort is stepped over (patch 0017).
2. A "dirty" page of a shared cache object (slide object) under memory pressure is not sent for
   writing to the cache file but stays in memory (returned to the active queue, patch 0018). The first
   variant, discarding it as clean, broke processes on the phone (syslogd/notifyd jumped to 0
   right after the discard), so it was reverted. Where the "modified" bit comes from (a false pmap bit or a real
   write to the file object) is not known.
3. The phone platform driver publishes an empty `SystemPowerProfileOverrideDict` on IOPMrootDomain,
   as the iPhone platform does (0012): without it
   `IOPMCopyPowerProfiles` in powerd takes a fallback path and crashes in CoreFoundation.
4. `ERESTART` from a BSD call restarts the call (pc back to the `svc`) instead of panicking (patch 0019).

**Why:** these are all places where the xnu-hd2 kernel diverges from the iOS kernel's behaviour, which showed up only
on the phone (real memory pressure, real process faults) or because of missing iPhone drivers.
All changes are only under `BOARD_CONFIG_S5PV210_GALAXYS`; the QEMU lab kernel does not change.

## D-017 · 2026-12-20 · iOS 6 userland fixes are shared by the phone and QEMU; a minimal AMFI

**Decision.**
1. Patches that fix iOS 6 userland behaviour (0012: XML createOffscreen parsing and
   `SystemPowerProfileOverrideDict`; 0016–0021, 0024) are enabled under `BOARD_CONFIG_ARMPBA8`, i.e.
   both in the QEMU lab kernel and on the phone (the phone kernel defines `BOARD_CONFIG_ARMPBA8`
   per D-010). Phone hardware code stays under `BOARD_CONFIG_S5PV210_GALAXYS`. This cancels the D-016 clause
   "the lab kernel does not change": the SpringBoard failure must be reproduced in QEMU
   with the same kernel, otherwise debugging goes only through phone runs.
2. The lab DeviceTree (RealView) presents itself as N90AP/iPhone3,1 (root
   `compatible`/`model`/`target-type`, as in `booter/devicetree/galaxys.dtsi`); `LAB_N90AP=0`
   restores the original.
3. A minimal `AppleMobileFileIntegrity` service is added to the kernel (patch 0025,
   `work/galaxys/GalaxySAMFI.cpp`): it only hands out a process's entitlements from the signature the kernel
   has already loaded (selector 0: pid, selector 1: audit token), with no signature checks and no
   policy. The iOS 6 Security.framework reads entitlements only this way (not via csops); without the
   service backboardd refuses SpringBoard's check-in (`com.apple.backboard.client`), and
   launchd stops SpringBoard.

**Why:** the cause of SpringBoard being stopped was found in QEMU from syslog (JOURNAL 2026-12-20). The real
AMFI is a closed Apple kext; we reproduce only the interface visible to the userland.

## D-018 · 2026-12-20 · the calendar is never earlier than the kernel build date

**Decision.** Until there is an RTC driver (neither PL031 in QEMU nor the S5PV210 RTC on the phone),
`AppleARMPE::getGMTTimeOfDay` returns the kernel build date (from `__DATE__`) or
`galaxys_time=<unix seconds>` if that is later (patch 0028).

**Why:** with the clock at 1970, installd on every boot considers `/Applications` (2013) newer than
its cache and rebuilds it; while registering apps with LaunchServices it synchronously waits for lsd,
and lsd, launched by that very message, waits for installd ("Seeding database"); SpringBoard waits for both,
no picture. With a time ≥ 2013 the cache saved on the previous boot counts as fresh.
Limitation: on the very first boot (no cache yet) the deadlock remains; a second boot is needed.
A real RTC is a separate task.

## D-019 · 2026-12-20 · workqueue: add a thread if all threads of a level are blocked

**Decision.** In `workqueue_add_timer` (bsd/kern/pthread_synch.c), when there are no active threads
at a priority level, a new thread is added right away even if some thread blocked less than
200 µs ago (patch 0029). **Why:** in installd, lsd's request waited for a third worker thread;
the timer refused to create it because of this heuristic and did not fire after being re-armed (the reason
it did not fire was not found). Dropping the heuristic only slightly increases the number of threads.

## D-020 · 2026-12-20 · MACH_PORT_TEMPOWNER: accept without importance donation

**Decision.** `mach_port_set_attributes` under ARMPBA8 accepts flavor 4 (TEMPOWNER) and 5
(IMPORTANCE_RECEIVER) for a valid receive right and returns `KERN_SUCCESS` without doing anything
(patch 0031). **Why:** the iOS 6 libxpc (xnu-2107) sets TEMPOWNER on the port of every new connection;
the xnu-2050 kernel's refusal broke all XPC connections (lsd → installd, SpringBoard "Connection invalid").
This kernel has no importance donation and priorities are not inherited; that is acceptable for a port.

## D-021 · 2026-12-20 · Lazy VFP switching: FPEXC.EN = 0 at startup and on every switch

**Decision.** Under ARMPBA8 `init_vfp` clears FPEXC, `save_vfp_context` disables VFP also for a thread
without live VFP state, and the trap loads the registers and sets `vfp_enable` atomically (patch 0035).
**Why:** the winocm scheme assumes FPEXC.EN = 0 on entry; on the phone the bootloader leaves it set, and
the VFP registers were not switched at all (launchd got someone else's data in q4 → an endless log → pid 1
crashed). Eagerly saving VFP on every switch is more expensive; making the lazy scheme correct is enough.

## D-022 · 2026-12-20 · maxproc 512 on 32-bit ARM

**Decision.** Under ARMPBA8 `bsd_scale_setup` raises maxproc to 512 and maxprocperuid to 2/3 of it
(patch 0044), instead of changing maxusers in MASTER.arm (which affects other tables too).
**Why:** bsmall gives 52 processes and 26 per uid; iOS 6 launches more, and almost all daemons and
apps run as mobile. fork/spawn failed, launchd kept restarting jobs.

## D-023 · 2026-12-20 · iOS 6 system calls 440–444 without fd-guard and jetsam

**Decision.** In `unix_syscall` under ARMPBA8: 440 `memorystatus_control` succeeds without action;
441/442 `guarded_open_np`/`guarded_close_np` are ordinary open/close; 444 `change_fdguard_np` succeeds
(patch 0045). 443 is already handled by the iOS 7 compatibility code.
**Why:** the xnu 10.8 tree ends at 439; iOS 6 daemons got SIGSYS on the very first guarded
open and restarted endlessly, overloading the system. Descriptor guards and jetsam are not needed for a
research port; if needed, port them from xnu-2422.

## D-024 · 2026-12-20 · A Sandbox stub in `__mac_syscall`

**Decision.** Under ARMPBA8, if there is no "Sandbox" policy, `__mac_syscall` answers the
libsystem_sandbox calls with success: 1/3/7/8/10/13 simply return 0; 2 (`sandbox_check`) writes a result of 0
("allowed"); 5 (issue extension) puts a dummy token into the caller's buffer; 6 (consume) writes
handle 1. The rest return ENOPOLICY as before (patch 0047).
**Why:** we have no Sandbox.kext; tccd aborts, mDNSResponder exits with 71, launchd restarts them
endlessly. Without a policy nothing is restricted anyway; the stub only removes
false refusals. Writing the output data is mandatory: on "success" without it launchd read garbage
from `sandbox_check` and stopped the boot.

## D-025 · 2026-12-20 · mXT224 touch: timer polling, single touch, iOS 6 format

**Decision.** The first touch driver (patch 0048) works without interrupts: a 10 ms work loop timer,
reading T5 when CHG is low (and every 500 ms unconditionally), I²C2 polling the pending flag. Only the first
T9 contact. Events use the iOS 6 format (event base with timestamp), through the same
`IOHIDEventService`/IOHIDLib protocol as the QEMU lab driver.
**Why:** the minimal path to reacting to a touch; the GPJ0-5 IRQ through GPIO-EINT and multitouch are
the next steps, once it is confirmed that iOS accepts the events.

## D-026 · 2026-12-20 · Battery: IOPMPowerSource from MAX17040 + MAX8998, read-only (M9.4)
- **Context.** SpringBoard and powerd look for `IOPMPowerSource` (`CurrentCapacity`, `MaxCapacity`,
  `ExternalConnected`, `IsCharging`, `FullyCharged`, `Voltage`). Without it there is no battery indicator.
- **Decision.** A built-in driver `GalaxySBattery` (an `IOPMPowerSource` subclass, patch 0049): software
  I2C on GPIO: MAX17040 @0x36 (MP05-1/0) for percentage and voltage, MAX8998 @0x66 (GPJ4-0/3) STATUS2
  for VBUS/charging/full. Polled every 20 s. Nothing is written to the PMIC: it manages charging
  itself, we do not touch the charge current registers. SOC recalculation as in U-Boot aries
  (the Samsung correction). Disable with `galaxys_battery=0`.
- **Why not a Linux-like charger driver.** Writing MAX8998 CHGR1/CHGR2 is a risk for the
  battery; reading is enough for an indicator.

## D-027 · 2026-12-20 · `BKNoWatchdogs = true` in the SD image
- **Context.** On the phone (logs 0047, 0048) backboardd kills the first launch of Setup.app with SIGKILL:
  the app launch watchdog is designed for an iPhone 4 with a GPU, while here the CPU draws everything. The Setup screen disappears,
  SpringBoard launches Setup again. The same watchdog killed MobileMail.
- **Decision.** `tools/make-sdcard.sh` puts into p3 (`/private/var`) the file
  `/mobile/Library/Preferences/com.apple.backboardd.plist` with `BKNoWatchdogs = true`, a standard key
  checked by `_shouldWatchdog` in backboardd. Nothing changes outside the image; the kernel is not touched.
  `GALAXYS_BK_WATCHDOG=1` builds the image without the key.
- **Rejected:** suppressing backboardd's SIGKILL in the kernel: opaque to backboardd, side effects.
- **Restore the watchdog** once there is graphics acceleration (M10).

## D-028 · 2026-12-20 · The first-boot migration is marked done in the SD image
- **Context.** On a fresh `/private/var` backboardd runs DataMigrator (`DMPerformMigration`).
  Stacks (log 0050): the DataAccess plugin waits for an answer from accountsd (`Accounts` → `semaphore_wait`), and accountsd
  crashes on every launch (`pc=0`: CoreData calls the `_PFMOClassFactoryData` method on a class
  created at runtime and lands on a null implementation). The migration never ends, and Setup does not start.
- **Decision.** `make-sdcard.sh` writes into `com.apple.backboardd.plist` (p3, user mobile) the key
  `BKDataMigratorLastSystemVersion` = `ProductBuildVersion` from the rootfs. Per the backboardd code
  (`CFPreferencesCopyAppValue` in the `com.apple.backboardd` app domain, compared with the system
  build) the migration is skipped when they match. This is the same state the old card had after
  the first successful migration. `GALAXYS_RUN_MIGRATION=1` builds the image without the key.
- **Cost.** The migration plugins (AddressBook, DataAccess, iMessage…) do not run. Their databases are created
  on first access. The accountsd crash itself is a separate task.

## D-029 · 2026-12-20 · External power is not shown to iOS
- **Context.** With the battery driver (0049) iOS sees a connected charger. At startup SpringBoard
  prepares system sounds (`InitializeSystemSoundPorts`), waits for mediaserverd (we have no audio, mediaserverd
  crashes or hangs), after ~30 s logs `posting message to kill mediaserverd` and kills itself.
  backboardd restarts it, round and round (log 0050-sbloop). Without a USB cable (log 0051-nousb) this does not happen:
  it reached Setup.
- **Decision.** By default `GalaxySBattery` reports `ExternalConnected`/`ExternalChargeCapable`/
  `IsCharging`/`FullyCharged` = false. Capacity and voltage stay real. The real MAX8998 state
  is still written to the log. `galaxys_battery_ac=1` restores honest values.
- **Cost.** iOS does not show charging. Remove once there is audio (or a stub for mediaserverd).

## D-030 · 2026-12-20 · Live log: the kernel writes the RAM log to a file on the card's FAT partition
- **Context.** Every log required rebooting into U-Boot and "Dump RAM log", i.e. an extra cycle
  with the battery and the card.
- **Decision.** At startup the SD driver (0055) looks in the FAT32 root for an existing `galaxys-xnulog.bin`
  (long name, exactly 1 MiB, contiguous clusters, inside partition 1) and every 5 s writes the RAM log area into its sectors:
  the header, new text sectors, the crumbs ring. Same format as the U-Boot dump.
  Writes are allowed only to these 2048 sectors. If any check fails, the live log is disabled
  and the reason is logged. Needs `galaxys_sd_rw=1`; `galaxys_livelog=0` disables it.
- **Checked** only the file lookup algorithm (a Python copy on a test FAT32 image, mkfs.vfat + mcopy: the sector
  matched the file contents). Not yet run on the phone.
- **Cost.** The kernel writes to the owner's card FAT partition. The risk is limited by the checks. The U-Boot dump
  still works and overwrites the file.

## D-031 · 2026-12-20 · Stubs for services the iOS 6 userland waits for: empty, no made-up data
- **Context.** Phone and QEMU logs repeat errors from missing iPhone drivers. Some of them are
  not just noise but waits: on every syscfg request libMobileGestalt waits for the
  `AppleDiagnosticDataAccess` service for up to 5 s (`giving up waiting for match`, 6–10 times per boot, in locationd,
  atc, backupd…). MobileWiFi and MobileGestalt assume Wi‑Fi exists as long as the registry has no
  `no-sdio-devices`. CoreTime looks for `kern.monotonicclock` (on an iPhone the PMU driver publishes it).
- **Decision.** Publish only what honestly describes this hardware or is empty:
  `kern.monotonicclock` = kernel uptime (0061); `AppleDiagnosticDataAccess` with a syscfg of a header only,
  no keys (serial number, region and other identifiers are not made up) and `no-sdio-devices = 1` (there is no
  Wi‑Fi driver) in 0062; `galaxys_stubs=0` disables them.
- **Deliberately not done.** `IOWatchDogTimer` and a PMU service: with them UserEventAgent (AppleAwatchd) enables
  a watchdog that forcibly kills SpringBoard/backboardd if they do not respond, which is harmful on a slow
  boot. AppleKeyStore: its clients (securityd, keybagd, installd) expect real key bag semantics
  (classes, wrap/unwrap); an empty service would only change the error code. Audio (mediaserverd `nort` and suicide by
  its own watchdog with a stackshot) and baseband (locationd opens `/dev/dlci.spi-baseband.cl1`) need drivers
  or modem emulation; a kernel stub does not cover them.
- **Cost.** If real Wi‑Fi ever appears, `no-sdio-devices` must be removed. An empty syscfg may produce
  new "key not found" messages instead of timeouts; checked in QEMU from the log.

## D-032 · 2026-12-21 · System sleep is forbidden on the port until there is a sleep/wake path
- **Context.** After 0065 (the `mach_vm_deallocate`/`mach_vm_protect` traps finally do their job) powerd
  gets as far as requesting system sleep. In QEMU after about 25 min idle IOPMrootDomain sent out sleep
  notifications (`PM response took …`), then `disk_sync_callout` → `IOHibernateSystemSleep`, and the kernel died with a data abort
  (`docs/logs/qemu-ios6-0065-sleep-panic.log`). But even without the hibernation code there is no sleep/wake path
  on this port: no platform sleep, no wake source. On the phone it would mean a permanently black screen.
- **Decision.** 0066: `IOPMrootDomain::checkSystemCanSleep` on `BOARD_CONFIG_ARMPBA8` refuses (code 7), just
  as with the user's sleep switch (`SleepDisabled`). The system always stays fully
  awake. Backlight and screen blanking are done by powerd/backboardd themselves; that is not system sleep. The boot-arg
  `galaxys_sleep=1` restores the old behaviour for experiments.
- **Cost.** The phone battery is not saved by sleeping. That comes back only together with a real suspend (DRAM in
  self-refresh, wake on button/PMIC), as a separate milestone.

## D-034 · 2026-12-21 · AppleKeyStore answers only "lock state": no passcode
- **Context.** D-031 rejected an AppleKeyStore stub: its clients (securityd, keybagd, installd) need a
  real key bag. Phone log 0075 + photo: after "slide to set up" SpringBoard shows "Enter
  Passcode". MobileKeyBag `MKBGetDeviceLockState` (10B329) = `IOConnectCallScalarMethod(AppleKeyStore, 17,
  0 in, 1 out)`; without the service it returns -1, and SpringBoard assumes a passcode is set.
- **Decision (0076).** An `AppleKeyStore` service whose user client answers only selector 17, with the value 3
  (`kMobileKeyBagDisabled`: no passcode set, which is true; nobody ever set one on this device). All other
  selectors return `kIOReturnError`, the same code clients get now ("Unexpected AppleKeyStore error:
  -536870212"): there are still no key bags or protection classes. The first calls of each selector are logged.
  `galaxys_stubs=0` disables it together with the other stubs.
- **Cost.** Clients now find the service and may take a different branch (keybagd, backupd); checked from the log.

## D-035 · 2026-12-21 · Audio: a kernel "silent codec" IOAudio2Device instead of workarounds
- **Context.** On every boot mediaserverd deadlocks in VirtualAudio (no physical
  audio device, `CAException nort`), kills itself, and its clients (SpringBoard, voiced) wait on RPC and die.
  Options: (1) an IOAudio2Device driver; (2) do not run mediaserverd; (3) hide VirtualAudio.plugin.
- **Decision (owner, 2026-12-21).** Option 1: a kernel driver that looks to CoreAudio
  (`HAL_IOA2PhysicalDevice`) like the N90 codec: PCM output and input through a shared ring buffer, time kept by a timer,
  the sound goes nowhere, the input is silence. The protocol is recovered from the CoreAudio/VirtualAudio 10B329 code and
  recorded in the journal; no Apple data is copied.
- **Why.** The workarounds leave the system without media and without audio routes; the driver fixes the root cause, and the
  phone's real codec (WM8994) can later replace the timer in the same driver.
- **Cost.** Several reverse engineering sessions; until it is ready the screen still goes dark after about 5 minutes.

## D-036 · 2026-12-21 · Setup Assistant is skipped in the SD image; activation is not touched
- **Context.** With 0080 Setup stays up and reaches "Connect to iTunes": the device is Unactivated (no baseband,
  no activation record), so Setup asks for iTunes activation and goes no further. SpringBoard 10B329 (+0xc3ad4)
  decides to run Setup when Setup.app exists (`setupApplication` / `fileExistsAtPath:/Applications/Setup.app`)
  and either `PSSetupAssistantNeedsToRun()` (Preferences: `com.apple.purplebuddy` `SetupDone`, `SetupVersion`) or
  `brickedDevice` (lockdown `BrickState`, true on an unactivated device) holds. Preferences alone cannot skip it.
- **Decision (owner, 2026-12-21: "skip Setup").** `tools/make-sdcard.sh` renames `/Applications/Setup.app` in p2 to
  `Setup.app.off` (installd and SpringBoard no longer see an app with the purplebuddy identifier), and writes
  `/mobile/Library/Preferences/com.apple.purplebuddy.plist` in p3 with `SetupDone = true`, `SetupVersion = 3`
  (the value Setup 10B329 writes) and `SetupFinishedAllSteps = true`. xpwn `mv` leaves the parent folder count one
  too high; two `fsck.hfsplus -fy` passes repair it before the usual alternate header copy. `GALAXYS_KEEP_SETUP=1`
  builds the old image.
- **Rejected.** Making lockdownd report an activated device or forging activation records; hiding the path in the
  kernel (opaque, as in D-027).
- **Cost.** A second rootfs change (after fstab). Setup does not set the language and region (defaults stay).
  The device stays Unactivated: whatever SpringBoard limits on an unactivated phone stays limited. Applying it
  means writing the whole image to the card again (a fresh `/private/var`).

## D-037 · 2026-12-21 · `/private/var` on the card is a journaled HFS+ volume
- **Context.** `make-labroot.sh` created `var.hfs` without a journal. With the lock screen (D-036) the display goes dark
  and there is no button to wake it, so the owner cut the power. On the next boot fsck found the Data volume dirty
  with overlapped extents (Calendar WAL, mobilecal and mobilephone preferences), iOS fsck_hfs could not repair it
  in its limited mode, and launchd rebooted at 67 s (`docs/hw/logs/phone-ios6-0082-lockscreen.log`). A phone
  has no clean shutdown path yet, so every power cut risks this.
- **Decision.** `mkfs.hfsplus -J` for `var.hfs`: XNU replays the journal at mount, as it does for the stock
  iPhone `/private/var`. xpwn `hdutil untar` and `hfsplus add` write into it with an empty journal; fsck of the
  result reports "Journaled HFS Plus volume … appears to be OK".
- **Cost.** About 8 MiB for the journal; journaled writes go through our SD driver for the first time (checked in
  QEMU first). Applying it means writing the image to the card again.

## D-038 · 2026-12-21 · GPU: our own SGX540 driver (M8 option (b))
- **Context.** M8 first pass (`docs/hw/gpu-m8.md`): Apple's IMGSGX535 kext, its microkernel and the GL driver's
  shader compiler target the SGX535. The SGX540 has one memory context, a 28-bit GPU address space, no 2D core and moved
  ID registers, so Apple's GPU stack cannot run on it unchanged. The owner chose option (b).
- **Decision.** Write our own SGX540 driver in the kernel, in steps, each with an observable result:
  1. Bring-up probe (patch 0083): the G3D power domain and clock come up, ID registers read, the SGX timer counts.
  2. Port the GPL kernel part of the DDK that matches the userland blobs we have, and boot the SGX540 microkernel
     under XNU. The microkernel comes from `libsrv_init.so` (`pbuKernelProgram`, `pbuKernelTAProgram`,
     `pbuKernelSPMProgram`, `pbuKernel3DProgram`, PDS `g_pui32PDSUKERNEL_*`) in the owner's CM 7.2 zip (`local/backup`).
     It matches the kernel driver DDK 1.6.16.4131 in `android_kernel_samsung_aries` branch `android-samsung-2.6.35`
     @ `f89c72ddba173d199cb70b2fbead09e52e41d3ed`. The microkernel and other IMG/Samsung blobs stay in `local/`, like
     Apple material: never in git.
  3. Then the hard part, a separate decision: make Apple's GL userland (IMGSGX535GLDriver, IOAccelerator user
     clients) drive it. This needs reverse engineering of Apple's command and shader formats and a translation to
     the SGX540 / DDK 1.6 microkernel.
- **Update (same day).** Step 1 ran on the phone: the SGX540 answers (core 1.2.0, timer counts). Step 2 uses
  the PowerVR DDK 1.8@869593 (`local/sgx`, not ours, never in git): its GPL kernel part equals openpvrsgx
  `letux/pvrsrvkm-1.8.869593`, and its microkernel builds from source for SGX540 rev 120 with IMG's own assembler
  (`tools/sgx-ukernel.sh`). This pair replaces the CM 7.2 DDK 1.6.16 blob, which stays a fallback.
- **Cost / risk.** Steps 1–2 are days to weeks; step 3 is months and may fail on undocumented details. Until step 3
  works, the UI stays on the software renderer.

## D-039 · 2026-12-21 · SGX540 services: how the DDK 1.8 is built into XNU
- **Decision.** The DDK's services kernel part and its host-side init run inside the XNU kernel, unmodified except two
  tiny patches (`patches/sgx/`). Our code is in three C layers and the C++ driver:
  - `GalaxySSGXOS.c`: the DDK's OS interface (osfunc.h) over a plain-C helper API (`galaxys_sgx_kern.h`), so XNU
    headers and DDK headers never meet in one file. GPU memory is physically contiguous (IOMallocContiguous), used
    and uncached: this ARM pmap ignores a mapping's own cache mode, so the pages are flushed and marked
    `VM_WIMG_IO` with `pmap_set_cache_attributes` (strongly ordered for every mapping of them). The LISR is polled every 2 ms; MISR and
    timers run on thread calls; one bridge mutex, dropped while waiting (Linux `gPVRSRVLock` semantics).
  - `GalaxySSGXSys.c`: the S5PV210 system layer (clocks, G3D power domain, timing, device map). Active power
    management is off for now.
  - `GalaxySSGXUM.c`: srvinit and the client bridge glue run in a kernel thread; `PVRSRVBridgeCall` calls
    `BridgedDispatchKM` directly with a fixed PID instead of an ioctl.
  - `GalaxySSGX.cpp`: the helper API (IOKit/Mach) and the bring-up thread (`galaxys_sgx=3`, the default when built in).
- **Sources.** Nothing from the DDK goes into git. `tools/build-kernel.sh` calls `tools/sgx-prep.sh`, which copies
  `local/sgx/ddk` (kernel part, GPL; user side, proprietary) into the work tree, applies `patches/sgx/`, and
  adds the microkernel headers built by `tools/sgx-ukernel.sh`. Wrapper files in the xnu patch `#include` the DDK
  files and are empty without them, so the kernel still builds without `local/sgx`. The two patches carry a few lines
  of header context (bridge ioctl numbering, a PDump macro guard), nothing else from the DDK.
- **Why.** Keeping the DDK unmodified keeps it comparable with the Linux and Android builds that work on the same core,
  and keeps the proprietary half out of the repository.

## D-040 · 2026-12-22 · Kernel preemption and interrupt state: the HD2 code path for every board
- **Context.** `_enable_preemption` always returned with interrupts off and never took a pending preemption (patch 0085
  has the details). xnu-hd2 fixed this for `BOARD_CONFIG_QSD8250_LEO` only; the lab and Galaxy S kernels ran without
  working kernel preemption all along.
- **Decision.** Use the fixed path on all boards, together with the compare missing in `irq_restore_kernel`, and make
  `ml_delay_should_spin` spin below 100 us instead of never.
- **Cost / risk.** Kernel code is now really preempted, so races hidden so far can surface. The first ones were in the rw locks (patch 0086). Drivers that rely on short
  IODelays keep their timing; delays of 100 us and more give the CPU away.

## D-041 · 2026-12-22 · The iOS frame is scaled by the SGX540, with the CPU copy as the fallback
- **Context.** iOS draws 640x960, the panel shows 480x720. The platform expert copied every frame with the CPU, nearest
  pixel, into uncached memory, while holding the display lock. The GPU can draw since 0087.
- **Decision** (owner: "move it to the GPU"). One transfer-queue blit per frame, bilinear, ARGB8888 to ARGB8888 (the
  panel ignores alpha). The surface pool and the panel buffer are mapped into the GPU's address space once
  (`PVRSRVWrapExtMemory`), so no frame is copied by the CPU. The commit still waits until the frame is complete, so
  iOS never draws into a surface that the GPU is reading.
- **The CPU copy stays**: until the GPU has passed a 64x64 scaling self-test from memory with the attributes of the
  iOS surfaces (cached, write-through), and for good after a queue error, a 500 ms timeout or a wrong picture. The
  picture is sampled on the first 8 GPU frames and on every 100th. `galaxys_gpu_present=0` keeps the CPU copy.
- **Not this.** Rendering is still done by iOS's software renderer; only the last step moves. Apple's GL stack on the
  SGX540 remains D-038 step 3.
- **Cost / risk.** 30 MB of surfaces and panel become writable for the GPU; a hung GPU costs one 500 ms stall.

## D-042 · 2026-12-22 · The driver runs the battery charger, and iOS sees the cable again (replaces D-026 "read only" and D-029)
- **Context.** D-026 left the MAX8998 charger alone, D-029 hid the cable from iOS. On the phone the charge does not rise
  while the phone is used on a cable: MAX17040 54.4 % -> 53.8 % within 6 minutes (log 0089), 56 -> 55 % in 0087 and 0088,
  although STATUS2 says "charging". Because iOS thought it was on battery, it also powered off at 5 % with the cable in.
- **Decision** (owner: "fix charging in the system"). Set the charger as Samsung's kernel for this phone does
  (`s5pc110_battery.c`): 475 mA from a PC port, 600 mA from a wall charger (the FSA9480 tells which), 4.2 V, safety timer on.
  Stop when full (top-off interrupt, believed only from 4.13 V; again below 4.08 V), above 50 C (again below 42 C) and at 0 C or
  below (again from 2 C). Samsung uses 63/58 C here; we take its tighter limits from the sister models. Without a
  working thermometer the current stays at 475 mA. Show the real cable, charging and full state to iOS; its critical level
  is held back only while the battery charges and has at least 3.45 V.
- **Safety of the write.** The MAX8998 also makes the CPU, core and memory voltages. The write function accepts four
  registers (CHGR1, CHGR2, LDO4, and ONOFF1 only to add the LDO4 bit), checks the bus bit by bit and breaks off before
  the chip takes a disturbed byte. `tools/tests/charge-test.sh` runs this code against a bit-level chip model.
- **Way back.** `galaxys_charge=0` never writes, `galaxys_battery_ac=0` hides the cable again.
- **Cost / risk.** 475 mA may still be about what the running phone uses, so on a PC port the charge may only hold.
  More than Samsung's 600 mA is not planned.
- **Addition (2026-12-25), after run 0195.** The chip does not always take CHGR1 and CHGR2 after a plug-in (at 8 of 38), while it takes other registers in the same second. Until then our stop when hot, cold or full
  does not work, and the battery hardly charges: its voltage does not rise, although STATUS2 says "charging" (run 0196). The driver used to give up after five failures. Now it tries three times per look, every 2 s for half a minute and then every 20 s until the
  cable goes out, and the log says at which step the write failed and what the chip has afterwards. The write itself and its checks are unchanged.
  The connector of the test phone is worn out, which fits: the chip sees a cable, but probably not enough power to start its charger. Not proven; a phone with a good connector would show it.

## D-043 · 2026-12-22 · iOS renders through our own GLEngine built on IMG's GLES driver (D-038 step 3)
- **Context.** D-038 step 3 assumed we had to emulate Apple's SGX535 user clients and translate its commands. The analysis in
  `docs/hw/gpu-gles.md` found a higher seam: OpenGLES.framework loads its whole GL as one plugin with 17 named functions, and
  QuartzCore changes from the software to the GL renderer by itself as soon as an EAGLContext can be created.
- **Decision** (accepted by the owner on 2026-12-22). Replace that plugin with ours: the GLES 2.0 driver of the DDK 1.8 (the version whose microkernel already runs on the
  phone) plus our glue to EAGL, IOSurface and the kernel. Apple's kext, microkernel, GL driver and command format are not needed.
  158 of 163 C files already compile for armv7 iOS; nothing is linked or run yet.
- **Alternatives.** Blits with CPU fallback in the software renderer: quicker, but only part of the drawing, and thrown away later.
  Emulating Apple's SGX535 driver: closed formats, months, may fail.
- **Way back.** `galaxys_gl=0` leaves Apple's path in place and iOS draws in software as now.
- **Cost / risk.** The largest piece of work so far; from step 3 on it can only be tested on the phone. The driver sources stay in
  `local/`, so without them the system still builds and draws in software.

## D-044 · 2026-12-22 · The phone runs the RELEASE kernel, built with -O2
- **Context.** Phone run 0101: with the GPU at 200 MHz the CPU limits, and most of that time is spent in the kernel. Our kernel was the DEBUG configuration: `-O0`, `mach_assert`,
  stack protector in every function, checks of the free page lists. This tree has `-O0` for RELEASE on ARM too.
- **Decision** (the owner agreed on 2026-12-22). RELEASE with `-O2` (patch 0101) for the phone and the lab. Our own log, the tick statistics and the log on the SD card do not depend on DEBUG and stay.
- **Completed by patch 0105** (2026-12-22): 0101 did not reach `osfmk`, whose own makefile kept `-O0`.
- **Way back.** `build-kernel.sh hd2 debug <machine>` and `KCONF=DEBUG` for the booter scripts; DEBUG is unchanged. Use it to look for a bug that an assert would catch.
- **Cost / risk.** Missing `volatile` or barriers can show only now, and QEMU has neither caches nor reordering. Reviewed: the SD driver (no DMA, all `volatile`), the register access of the SGX glue, the
  TLB flushes (a missing `dsb` was found and added). Not every file was read.

## D-045 · 2026-12-22 · Textures go straight to GPU memory, row after row
- **Context.** IMG's driver copies a picture into a buffer of its own and at the next draw into device memory, in the order the GPU likes best. On the phone that took 700 to 980 ms for 640x960 pixels
  (run 0099). iOS loads some 40 pictures for a page of the home screen.
- **Decision.** Our glue copies 32-bit pictures once, into device memory the texture reads row after row, the way it already reads an IOSurface. Pieces of up to 512 KiB come from chunks of 1 MiB that are
  never given back (at most 12). Everything else (8 and 16 bits, both sides a power of two, compressed, mipmaps) still goes the driver's way.
- **Way back.** `galaxys_gl` bit 512: the driver's way for all; bit 256: no reuse of memory.
- **Cost / risk.** The GPU reads rows less efficiently than its own order when a picture is turned or shrunk. A picture changed in the middle of a frame costs a `glFinish`. Up to 12 MiB stay taken.

## D-046 · 2026-12-22 · The display waits for the GPU, one frame ahead at most
- **Context.** iOS hands a frame over after `glFlush` and lets its kernel put the work in order. We waited for the GPU in `glFlush`, so SpringBoard, backboardd and the GPU worked one after the other (phone run 0110).
- **Decision.** The plugin tells the kernel which surface has a render under way (`GXIOC_FENCE`). The kernel holds the surface's sync object and the number of that render; the present returns at once and the present
  thread copies the picture when the render has ended. The next flush waits for the last frame, so there is never more than one ahead. Memory given back is used again two frames later instead of one.
- **Only for frame buffers**, that is surfaces that have been on the panel. Pictures drawn for other programs are still waited for: nobody else knows of the render.
- **Alternative.** The GPU could wait by itself if the panel copy named the render's sync object as its source. No CPU wait at all, but harder to look into; possible later.
- **Way back.** `galaxys_gl` bit 1024.
- **Cost / risk.** Up to 1 ms until the present thread notices the end of a render. A texture changed while the last frame still reads it would show as flicker; the places we know of wait.

## D-047 · 2026-12-22 · Sound: the DMA plays iOS's ring buffer for ever, only the amplifier is switched
- **Context.** The device of D-035 threw the sound away and made up the time. The Galaxy S has a WM8994 codec on I2S0, fed by a PL330 DMA controller.
- **Decision.** The codec makes the bit clock (its FLL runs from the 24 MHz crystal), I2S0 follows it, and PDMA0 reads the output stream's 64 KB ring buffer in an endless loop without interrupts. The time
  stamps for CoreAudio come from the address the DMA has reached, looked at every 40 ms. What has been played is wiped behind it, so a late iOS gives silence and not an echo. The outputs go on with the IO
  and off 3 s after it; codec, I2S and DMA never stop.
- **Why.** The clock iOS sees is the codec's own, so nothing drifts and nothing has to be resampled. No interrupt path to get wrong, and starting to play costs no codec set-up.
- **Speaker or headphones** are chosen in the driver from the jack switch. The speaker is mono.
- **Headphone jack** (0115, phone run 0118). iOS is told of a change with `{ 300, 'cval', new state }`; it then opens the level and mute of the other output (306/307 headphones, 314/315 speaker) by itself. The driver
  still switches at once and is silent until iOS has opened the new output; after 1.5 s it takes the other output's level, so that sound does not stay away.
  For ringtones iOS opens both outputs at once.
- **Both outputs** (0116, phone run 0119). While headphones are in and iOS has opened both, both play. They share one DAC level: it follows the louder output, and the other is turned down in its own output stage (1 dB steps,
  at most 45 dB for the headphones and 57 dB for the speaker). The outputs are off while the pair changes, so the ears never get the speaker's level. Sound is mono then.
- **Fallback.** If anything does not start (power, clock, codec, DMA rate off by more than a tenth) the silent device of D-035 stays, and the log says why.
- **Boot arguments.** `galaxys_sound=0`: the silent device; `galaxys_chime=1`: a start sound, off since 0135 (on until then). The start sound tells a fault in the hardware part from one between iOS and the driver.
- **Master clock** (0112, after phone run 0113). The 24 MHz on XCLKOUT are switched on by the driver, not taken over from the boot loader: our U-Boot runs after Samsung's SBL and skips its own clock
  set-up. The driver measures the clock through the codec; if the crystal gives nothing it takes EPLL / 4.
- **DMA pace** (0113, after phone run 0114). The peripheral request is flushed after every word, as in Samsung's kernel; otherwise the DMA does not wait for the I2S. The bus rate is measured without the DMA, by hand-fed
  words, and the DMA must keep to it; four ways (PDMA0 or PDMA1, with or without a barrier) are tried. A rate other than 44100 Hz is taken as it is: a wrong pitch is better than silence.
- **Volume** (0114, after phone run 0115). VirtualAudio sets the level of codec element 4 (control 314, in dB) through method 2 of the user client; the driver adds the master level (305) and writes the sum to the DAC volume.
- **Lab.** QEMU has no codec: the registers are an array there and the DMA place comes from the clock. The register sequences, the DMA program and the I2C are checked by `tools/tests/sound-test.sh`.

## D-048 · 2026-12-22 · Licence: MIT for our own code
- **Decision.** MIT for everything we wrote; patches keep the licence of the code they change. Details in the README.
- **Why.** Our code is linked with XNU (APSL 2.0) and applied next to GPL code. MIT fits both; GPL for our drivers would not go together with the APSL.

## D-049 · 2026-12-22 · The kernel patches are grouped by subject and edited with git
- **Context.** 117 patches in the order in which they were made. Many changed the same lines again, and finding all of the sound driver meant reading a dozen files.
- **Decision.** 16 patches, one per subject. `tools/xnu-patches.sh` turns them into a git repository with one commit per patch and back; a change goes into the patch of its subject, not on top as a new file.
- **Numbers.** Old numbers ("0098") stay in code comments, journal and decisions; `docs/patch-notes.md` says what they were. Booters keep their own running number (0120, 0121 ...).
- **Limits.** The series was cut from the final sources, not from history: only all 16 together are known to build.

## D-050 · 2026-12-22 · Card reads by DMA through a buffer of our own; the card is announced as solid state
- **Context.** The driver copied every word from the controller's FIFO and waited in a busy loop. In the phone logs that is about half of the processor's time in the first 90 s after the start. launchd read 40 MB before it
  started anything: dyld looks at the header of every library in the shared cache, and XNU read up to 1 MB around every page it touched, as it does for a disk with heads.
- **Decision 1.** Both card drivers say "Medium Type: Solid State". XNU then reads at most 128 KB around a page fault, and at least 16 KB instead of 32 KB.
- **Decision 2.** Reads of 4 KB and more go by SDMA into one 128 KB contiguous buffer and are copied from there; the thread sleeps until the controller's interrupt (60, VIC1 line 28). The buffer spares us scatter lists and cache
  trouble with memory of others; the copy costs little against the FIFO.
- **Writes stay with the processor**, and so does everything after a panic: they are few, and a mistake there damages the card's contents.
- **Test at every start.** The same 128 KB are read by the processor, by DMA and by DMA with the interrupt, and compared. Any difference or time-out: the processor reads as before. Three errors later on do the same. A lost interrupt costs a
  time-out and then the driver polls. The log gives the three times and the clock registers of the controller.
- **Way back.** `galaxys_sd_dma=0`.
- **Checked** with the driver's own code on QEMU's Samsung controller (`tools/tests/sd-test.sh`), because the QEMU lab has another controller. Whether it works in the S5PV210 only the phone can tell.

## D-051 · 2026-12-23 · Several fingers, brightness and vibration through the services iOS looks for itself
- **Context.** One finger only (D-025), full brightness always, no vibration. iOS 6 drives brightness and vibration through IOKit services of the iPhone's drivers, which are not here.
- **Fingers.** A touch packet is a "hand" event with one event for each finger that is down or has just been lifted, five at most. One header makes it for the phone, the QEMU lab and the host test. The driver keeps for each finger what
  iOS has been told; a packet that finds no room is made again at the next poll, so that a lift cannot get lost. The rest of D-025 stays: polling, no interrupt.
- **Brightness.** A service with `backlight-control`, `new-backlight-architecture` and a table for the slider. IOKit in backboardd then does the slider, the fades and the dimming and sets `brightness-nits` for each step. Without the
  second property it sets `brightness` and `FadePeriod` and leaves the fades to the driver. The table goes from 30 to 300 cd/m2, the limits of the panel's own tables.
- **Panel.** An AMOLED panel has no backlight; the brightness lies in the voltages of its grey levels (21 bytes, sent over GPIO pins). 300 cd/m2 stays exactly what U-Boot sets on this phone. For lower values the differences between the rows of
  Linux' table are added; that table is for another set of voltages, so colours in the dark range may be a little off. Only the eye can tell.
- **Screen off.** 0 nits now darkens the panel. The hook in `mach_msg` that listened to SpringBoard's requests for it is gone.
- **Vibration.** CoreMedia in mediaserverd looks for a service named `vibrator` and hands it strength, times and "repeat". A work loop timer switches the motor; a repeated pattern ends after five minutes should nobody stop it.
- **Way back.** `galaxys_backlight=0`, `galaxys_vibrator=0`; booter 0122.

## D-052 · 2026-12-23 · The card runs at 48 MHz, after a try-out at every start, and falls back at the first error
- **Context.** U-Boot leaves the card at 24 MHz (EPLL 96 MHz, divided by 4). 128 KB take 11.8 ms by DMA (run 0121), of which 10.9 ms are the bus. The card's high speed mode allows 50 MHz.
- **Decision.** The driver asks the card for high speed (CMD6), takes it, and halves the divider. The host's own high speed bit stays off, as in Linux for this controller (`SDHCI_QUIRK_NO_HISPD_BIT`).
- **Delays.** U-Boot already leaves what mainline Linux uses from 25 MHz up (CONTROL2 `c0004100` plus the clock source, CONTROL3 `8080`; `arch/arm/mach-s5pv210/setup-sdhci.c`, v3.0). If they fail, the values of the vendor kernel for
  this phone are tried (both feedback clocks, CONTROL3 `80800000`).
- **Try-out at every start.** First the old clock in the new mode, because that is the way back; if this reads wrong, the card is started again from CMD0. Then 1 MB from four places of the root partition, compared with what came at
  24 MHz. Then 32 KB of patterns are written and read back, three times, in the end of `galaxys-xnulog.bin`: that part belongs to the driver and is normally empty. Nothing else on the card is written to for the test.
- **Later on**: the first failed transfer brings the old clock back until the next start, and the transfer is repeated there. Data is covered by the CRC of the SD bus in both directions. After a panic in the middle of a transfer the log goes at the old clock.
- **Way back.** `galaxys_sd_hs=0`; booter 0123.
- **Checked** with the driver's own code on QEMU's Samsung controller. It says nothing about signals at 48 MHz: that is what the try-out on the phone is for.

## D-053 · 2026-12-23 · A profile of the start that does not change the start
- **Context.** iOS shows its first picture 44 s after the kernel starts. `galaxys_diag=1` slows the system down and gives sums for ten seconds at a time; neither says what SpringBoard waits for.
- **Decision.** A separate argument, `galaxys_bootprof=<seconds>`. Every clock tick (1 ms on the phone) charges its time to a process, to the place in the code and, in the kernel, to all functions on the stack, for phases of 5 s. Idle time
  is split into "the card is at work" and "nothing to do". The main threads of SpringBoard and backboardd are followed: running, ready while somebody else has the processor (and who), waiting for the card, waiting for something else. Their
  stacks are kept ten times a second, those of their other threads once a second; a stack that stays the same is stored once.
- **Nothing is printed before the time is over**, because printing costs time too: up to 700 KB of the 960 KB log come at the end. `tools/bootprof.py` turns them into names with `mach_kernel.sys` and the shared cache, neither of which is in git.
- **Limits.** Ticks do not come while interrupts are off; that time goes to the place that turns them on. A place needs 2 ms in a phase to be listed.
- **Way back.** Leave the argument out; what remains is one test per tick.

## D-054 · 2026-12-23 · A Wi-Fi address that is nobody's, and no log on the screen once launchd runs
- **Context.** Run 0125: 10 s of the start are two time-outs in lockdownd, about 4 s of processor time after the start of launchd go into drawing the log.
- **The wait.** libMobileGestalt makes the unique device ID from the serial number, the ECID, the Wi-Fi and the Bluetooth address. It looks for `local-mac-address` in a service called `sdio`, then in one called `wlan`, and only if both are
  missing it waits 5 s for an `IONetworkController`. `no-sdio-devices`, which we already set, is not asked there. The result, no ID, is not remembered, so every question costs 5 s again.
- **Decision.** An empty service `wlan` with the address 02:00:00:00:00:00: marked as locally administered, so it cannot be anybody's. No network controller is pretended to exist. The ID stays unknown as before, because `udid-version`
  is still missing: iOS gets the same answer, only at once.
- **Screen.** The log is drawn until the kernel has started launchd, then one line says that it goes on in the file. A panic before the first picture of iOS is still drawn.
- **Way back.** `galaxys_screenlog=1` draws everything again; `galaxys_stubs=0` leaves out all stand-ins; booter 0125.

## D-055 · 2026-12-23 · The GPU starts at 5 s, and who asks for it earlier waits
- **Context.** The GPU driver started 30 s after the kernel, a value left from the first probes. backboardd asks for the GPU once, when it begins to draw. With the start 16 s faster (D-054)
  it asked at 29 s, got "not available" and drew everything with the processor until the phone was switched off (run 0126).
- **Decision.** The bring-up starts at 5 s, as in the QEMU lab. Opening `/dev/gx` blocks while the bring-up is due or running, 20 s at most, so that the order no longer depends on two clocks. After the bring-up, with or without success, nobody waits.
- **Way back.** `galaxys_sgx_delay=30`; booter 0125.

## D-056 · 2026-12-23 · The GPU sleeps, wakes us itself, and reads pictures where they are
- **Context.** Since D-038 the GPU has been on all the time, and a thread asked it every millisecond whether it had finished. Pictures that iOS keeps in memory of its own (IOSurface around the memory of a process) were refused when the
  memory could only be read, for example a wallpaper mapped from a file; iOS then copied them, and each refusal cost time in the kernel (425 of 829 ms of backboardd in 5 s, run 0127).
- **Sleep.** The driver's own power management is used: after 100 ms without work the microkernel reports idle, the driver switches the clocks off, the next command switches them on again. A command that comes too early is put off, not lost.
- **Interrupt.** Interrupt 74 of the chip instead of asking; a look every 100 ms remains as a net.
- **Ways out, by themselves.** Before iOS may use the GPU the kernel lets it fall asleep and wake up three times and draws after each. If that fails, sleep stays off for this boot. If interrupts are missed, or come for nothing, asking comes back.
  A failure while waking later switches sleep off as well.
- **Pictures.** Memory that can only be read is wired and mapped for reading. The driver never writes there. No copy, no kernel mapping, and it does not count against the display heap.
- **Way back.** `galaxys_sgx_pm=0`, `galaxys_sgx_irq=0`; booter 0127.

## D-057 · 2026-12-23 · iOS draws to the pictures of the panel
- **Context.** iOS is told 60 times a second to draw. That tick was a clock of our own, multiples of 16.667 ms. The panel has its own clock. When the two drift apart, one frame is shown twice or never, however fast we are.
- **Decision.** The display controller says in VIDCON1 which line it sends. One look at each tick, together with the time, gives the start of the picture; looks far apart give the exact length. The tick and its number follow that.
  The registers are only read. Interrupts of the controller are not used: a tick is a timer anyway, and iOS switches it off when nothing moves.
- **Checked without the phone** by `tools/tests/panel-clock-test.sh`: panels of 48 to 72 Hz, counting up and down, pauses of a minute, a panel that starts anew.
- **The rate of the panel**, computed from the registers that U-Boot saved to the card in an early session (`galaxys-fimd.bin`, `galaxys-clock.bin`): 831 lines of 514 dots at 667 MHz / 5 / 5 = 62.46 Hz. A tick of 60 Hz therefore had one frame shown
  twice about 2.5 times a second. The same dump shows the line counter at work (line 704, active). Not measured on the phone yet; the next log says it ("galaxys panel: ... Hz").
- **Ways out.** No answer from the controller, or a counter that stands still: the clock of 60 Hz for the rest of the boot. `galaxys_panelsync=0`.

## D-058 · 2026-12-23 · OpenGL ES 2.0 for applications, without ES 1.1
- **Context.** Until now only backboardd got the GPU. Maps, Safari's canvas and everything built on GLKit or Core Image found no GL context.
- **Decision.** Programs whose path contains `/Applications/` are offered OpenGL ES 2.0 with bit 2048 of `galaxys_gl`. Daemons are not. An application waits for the GPU at the end of each frame: that costs it some time, but no other process
  can see a picture that is not finished.
- **ES 1.1 is not built.** In the shared cache only one library uses it. It becomes useful with old applications from outside, which cannot be installed today.
- **Test.** Apple's Maps draws with GL by itself, also without a network, so nothing has to be added to the system image.
- **Way back.** Leave the bit out: `galaxys_gl=21`.

## D-059 · 2026-12-23 · Three buffers for the panel
- **Context.** Run 0128: the picture tears, because the GPU draws into the buffer that the panel is sending.
- **Decision.** Two more buffers of 480x800 (1.5 MB each, allocated by the kernel when the GPU starts). The GPU draws into one that is neither on the panel nor waiting for it; then the display controller gets its address, which it takes when it
  begins the next picture. Which buffer is on the panel follows from the line it was sending at the last change and the line it sends now (`galaxys_flip.h`). Three and not two, because with two the GPU would have to wait for the panel.
- **The first buffer** stays the one of the console and of the copy by the processor: a panic and every failure of the GPU switch back to it. The blinking square of the kernel's tick is gone once iOS is on the screen, it would only be in one of three buffers.
- **Cost.** 3 MB of memory; a frame appears with the next picture instead of in the middle of the current one.
- **Checked without the phone** by `tools/tests/flip-test.sh`: panels of 55 to 65 Hz, five ways of pacing, 1.6 million frames, no tear; the old way gives millions of tears in the same test.
- **Way back.** `galaxys_flip=0`.

## D-060 · 2026-12-23 · A frame waits for its picture instead of replacing the one before
- **Context.** Run 0129: a fifth of the frames was never shown, because the next one replaced them (D-059 gave each finished frame to the panel at once).
- **Decision.** A fourth panel buffer (1.5 MB) and a queue of one: a frame that is finished while the one before still waits for its picture gets the picture after that. The present thread gives it to the controller as soon as the panel has
  begun the earlier one. Only when a further frame is finished before that is one left out.
- **Checked without the phone** (`tools/tests/flip-test.sh`): frames finished 12 to 16 ms after a picture began, give or take 4 ms: 8 to 23 % are never shown without the queue, none with it.
- **Cost.** After a late frame the picture is 16 ms further behind the finger until the movement pauses. A steady movement matters more to the eye than that.
- **Way back.** `galaxys_flip=3`: as in D-059.

## D-061 · 2026-12-23 · iOS draws its frame buffers at the size of the panel
- **Context.** Run 0130: on full pages the GPU needs 10.9 ms for a frame of 640x960 and 2 ms more to scale it to the 480x720 of the panel, of 16.0 ms.
- **Decision.** The two frame buffers of iOS hold 480x720 in the memory they have anyway. iOS keeps its 640x960: layout, touch, everything it asks for. Only while one of its frame buffers is drawn to, our GL plugin converts the viewport and the
  scissor (`gx_small.h`). 44 % fewer pixels in the last and largest step of a frame; pictures that iOS prepares beforehand keep their size.
- **The copy to the panel stays**, now without scaling. iOS redraws only what has changed and relies on the rest of its buffer, so it cannot draw into the panel's buffers.
- **Which surfaces**: those that have been on the panel. A picture of the screen that iOS takes for itself has the same size and format and must keep it. When a frame buffer is drawn to again after its first time on the panel, the kernel scales what
  it holds once, in place (`galaxys_shrink.h`), and remembers it by address: the copy by the GPU, the copy by the processor and the check of the picture all take it as it is.
- **Regions** follow the rule by which the GPU decides which pixels a rectangle covers: a pixel belongs to a region if its centre does. Rounding outward would redraw pixels for which iOS leaves out layers that only touch them.
- **Filter.** iOS switches the filter off for pictures that lie exactly on its pixels. In backboardd it stays on, or text would lose pixels.
- **What may look different**: a line one pixel of iOS high is three quarters of a pixel of the panel. Scaling a finished frame blurs such a line; drawing it at this size shows it or leaves it out, depending on where it lies.
- **Checked without the phone** by `tools/tests/small-test.sh`: all regions, neighbours without gap or overlap, scaling in place. What the GPU draws can only be seen on the phone.
- **Phone run 0131**: a frame is ready 2 ms earlier, no faults seen in the picture. The phone keeps it.
- **Switch**: bit 4096 of `galaxys_gl`, off by default. Way back: leave it out, `galaxys_gl=21`.

## D-062 · 2026-12-23 · Windows of applications
- **Context.** With D-058 an application could draw with OpenGL ES 2.0, but not to its window (`CAEAGLLayer`).
- **How iOS does it** (read from the code of OpenGLES.framework, GLEngine and QuartzCore): the layer hands the GL library a small table of functions, its "native window": begin, end, give me a surface, show it, layout. Behind it is a queue of up to three
  IOSurfaces to backboardd, which draws the newest one into the frame like any other picture. GLEngine only connects this table with a renderbuffer.
- **Decision.** `gliBindViewES` and `gliPresentViewES` in `gx_eagl.c` do the same. Each surface of the window has a texture of ours, and the framebuffer object of the application gets the one whose turn it is when something is drawn. The driver would
  also take the surface as the memory of the renderbuffer itself, but then sets up its render targets anew for each frame and waits for the GPU, and it does not take the byte order of these surfaces there.
- **First row at the top**: the driver draws framebuffer objects with the first row at the bottom and windows with the first row at the top. It knows both, `patches/sgx/gl-0001` lets it ask our plugin which one is wanted.
- **No overlays.** CoreAnimation gave the window a layer of its own in the display controller and left the one we show empty. Our display service now says that no picture fits into an overlay (property `IOMFBMaxSrcPixels`), and everything is drawn into one
  picture. The S5PV210 has overlays, but for our panel they would have to be scaled as well.
- **Finished frames only**: the application waits for the GPU before it shows a frame (D-058).
- **Eight attributes** for a vertex and not sixteen as on Apple's chip: a limit of this revision of the SGX540. Numbers from 8 on are accepted as long as the program does not use the name; if it does, the log says so.
- **Also added**: `glProgramUniform*`, which Maps uses.
- **Phone run 0132**: Maps draws its map this way, no error.
- **Way back.** Leave bit 2048 out of `galaxys_gl`: `galaxys_gl=4117`.

## D-063 · 2026-12-23 · Wi-Fi: our own driver, WPA by the firmware
- **Context.** The phone and the iPhone 4 have the same chip, a BCM4329 on SDIO, but wired to different host controllers. Without a network Maps, Safari and Mail have nothing to show.
- **Options.** (a) Apple's drivers out of the kernel of the iPhone: made for another xnu and another SDIO controller, not ours to change, and would have to be taken apart to run. (b) Our own driver for controller and chip.
- **Decision.** (b). The controller is the same as that of the memory card, `IONetworkingFamily` is already in the tree of the reference port.
- **Firmware**: `fw_bcm4329_apsta.bin` with the settings `nvram_net.txt` out of the Android image the owner has. Of the two firmwares in it this one can do WPA itself ("idsup"), so the kernel needs no cryptography and iOS no supplicant for the start.
  Neither is ours: `tools/wifi-prep.sh` puts them into the build, they are not in git, and a booter that contains them is not published. Without them the kernel builds and the driver stops after the identification.
- **Two files**: `galaxys_wifi_chip.h` has no kernel in it and runs on the host against a model (`tools/tests/wifi-test.sh`); `GalaxySWiFi.cpp` has pins, clocks and the thread.
- **Privacy**: names and addresses of networks and the lower half of the phone's own address never go into the log. A password will be read from the card and not be logged either.
- **Off by default**; the chip is switched off when the driver has nothing to do.
- **Not decided yet**: how Settings gets its list of networks (`wifid` talks to Apple80211, not to an Ethernet interface).
- **Pins** (after phone run 0133): the device tree of the family is not enough, the one of the GT-I9000 overrides it. GPH3-5 is Home here, so the chip has no wake line from us; it is woken over SDIO if that is ever needed.

## D-064 · 2026-12-23 · A writable mapping counts as a changed page
- **Problem**: the VM asks the pmap whether a page was written to. ARMv7 page tables have no such bit, and our pmap never set its own, so changed pages were freed as unchanged when memory ran short.
- **Decision**: a page counts as changed as soon as it is mapped writable. The VM gives write access only for a write or for a new page of zeros, so this is nearly exact. When the VM clears the mark, the write access of user mappings is taken away, and the next write sets it again. Removing a mapping keeps the mark; freeing the page clears it.
- **Not done**: marking on the first write with a fault of its own. It would cost a fault for each page and gain little.
- **Side effects**: more pages count as changed, so programs keep more memory and the kernel ends one of them sooner. Pages of files that the kernel maps writable for a transfer may be written back once more.

## D-065 · 2026-12-24 · Name and password of the Wi-Fi network come from a file on the card
- **Decision**: `wifi.txt` in the root of the FAT partition: the name in the first line, the password in the second (none: an open network). The card driver reads it at the start, only if `galaxys_wifi` has bit 3, and only reads.
- **Why**: there is no other way in as long as Settings has no Wi-Fi page, and the file never gets near the sources or the booter. It is plain text on the card, so whoever has the card has the password; it goes away with step 5 of the plan.
- **Privacy**: the log says how long the name is and whether there is a password, nothing else. The text is wiped in the kernel after it was read, the buffers after the key was sent. `wifi.txt` is in `.gitignore`.
- **Joining**: up to three tries, so that one run tells as much as possible: the firmware makes the key out of the password; we make it (PBKDF2, checked with the examples of IEEE 802.11i); the same with any cipher. WPA3-only networks and those that demand protected management frames are beyond this chip; the log says so.
- **Proof** that data goes through: a DHCP question and its offer. The address is not taken; that is for iOS once there is an `en0`.

## D-066 · 2026-12-24 · en0: an Ethernet interface that the Wi-Fi driver fills and empties
- **Correction to D-063**: `IONetworkingFamily` lay in the reference tree, but was never compiled. It is now (12 files), together with `IONetworkStack`, whose start was reserved for the HTC HD2; without it configd cannot name an interface.
- **Decision**: `GalaxySNet.cpp` is a plain Ethernet controller with a queue of 64 frames and a small interface to a carrier: take a frame, hand one in, wait for something to send, link up or down. On the phone the carrier is the thread of the Wi-Fi driver, which stays the only one that touches the chip. In the QEMU lab it is the LAN9118 of the emulated board, so everything above the chip can be tried without the phone.
- **Address**: iOS asks for it itself (configd, DHCP). Our own question from D-065 stays as a test before the interface goes up.
- **Ethernet, not Wi-Fi**: configd calls it "Ethernet Adaptor (en0)". Wi-Fi in its eyes is what speaks Apple80211, which is step 5 of the plan. Until then no Wi-Fi sign in the status bar and no page in Settings; `no-sdio-devices` stays.
- **A medium** (Ethernet, automatic) is declared although there is nothing to choose: configd believes "no connection" only of an interface that has one.
- **Lost connection**: link down, search and join again (every 5 s, later every 30 s), link up. If the chip does not answer: power off and start again, ten times at most.
- **Frames for us alone**: before the link goes up, five questions to the router whose answers come to us alone. If none comes, the chip is told to hand over everything it hears, and we ask again; the log has both numbers.
- **Polling for now**: 1 ms after traffic, 10 ms when idle. The log counts whether the interrupt line of the card and the mailbox of the chip announce each frame, for step 4.
- **configd and empty reads**: configd stops watching the network when a read of its event socket brings nothing, and that happened in one QEMU run although it had been told there was something. The cause is not known. The kernel answers such a read with 0 bytes instead of an error, for configd and this socket only, and logs it.

## D-067 · 2026-12-24 · Calls with 64-bit addresses, and what counts as an undefined instruction
- **Found** through `imagent`, which used 91 % of the processor in phone run 0145. Two mistakes of the kernel, one on top of the other.
- **mach_vm_\***: programs of iOS 6 send 64-bit addresses and sizes in this family of messages; the kernel is built with 32 bits and checks the size of the message. `mach_vm_map` and `mach_vm_remap` had translators from the HD2 port, the first three calls go through traps, 14 others and the fallback of those traps were refused (-304). libxpc ends its program when `mach_vm_read` fails; that happens when it hands a service its environment.
- **Decision**: translate the messages by a table (`osfmk/kern/galaxys_mach_vm_wire.h`) instead of widening the types of the kernel, which some 80 files use. In all these messages the 64-bit values stand together at the start, so one entry per call is enough. A value above 4 GB is refused, never cut.
- **task_info**: the answers for dyld and for the basic numbers of a task (flavors 17 and 20) get 64-bit fields as well.
- **Undefined instructions**: the handler took every one but a single encoding for the first floating-point instruction of a thread, switched the unit on and ran it again. A Thumb `trap`, with which libraries end a program, was therefore run for ever. Now the instruction is decoded: only VFP/NEON ones with the unit off are run again, all others are reported and end the program.
- **Stubs that stopped the kernel**: `pmap_attribute_cache_sync`, `pmap_sync_page_data_phys` and `pmap_sync_page_attributes_phys` only called the debugger. A program could reach the first one. They now flush the page and empty the instruction cache.
- **Log**: each kernel call refused because of its layout is written down (`galaxys: kernel call N of pid P refused`, 40 at most), so that the next such difference is seen at once.

## D-068 · 2026-12-24 · Wi-Fi: the chip calls, we do not ask
- **Before**: the thread of the driver looked into the chip every 1 to 10 ms; in phone run 0146 that were 51 thousand looks for 673 that found something.
- **Decision**: rest until iOS has a frame or the card raises its interrupt line. The line is a level: it stays up as long as the chip has something for us. In the two phone runs with polling it was up in all 1041 looks that found a frame and down in all 71697 others. SDHCI1 is interrupt 59.
- **No lost call**: the thread puts itself on the waiting list first and lets the interrupt through afterwards; the controller and the VIC are closed again at the first call, so a line that stays up cannot flood the processor.
- **Safety**: every 200 ms the driver looks all the same. It goes back to polling for the rest of the connection if three frames in a row come without the line, if the line is up three times in a row without an interrupt, or after 1000 calls for nothing. The log says which.
- **Other news of the chip** (for instance "awake") are confirmed now even when no frame comes with them; before, the line would have stayed up.
- **Not part of this**: DMA for the frames and the sleep of the chip's radio. First the interrupt has to prove itself on the phone.

## D-069 · 2026-12-24 · Wi-Fi: iOS decides, through Apple80211
- **Before**: the driver joined the network of `wifi.txt` by itself; iOS saw a cable. Settings had no Wi-Fi.
- **Decision**: `en0` is an `IO80211Interface` below an `IO80211Controller`, and answers the two ioctls through which `wifid` asks and orders (search, join, leave, power, signal). What the requests look like was read from `wifid` itself. `galaxys_air.h` holds the answers, has no kernel in it and is tested on the host.
- **The chip** is served by its own thread as before; it takes the wishes of `wifid` between two frames. `wifid` hands over the finished WPA key; the firmware does the rest. WEP and company networks are refused.
- **`wifi.txt` is not used then**: iOS does not ask for an address in a network that `wifid` has not chosen (seen in QEMU).
- **While connected** a search repeats the last list: a real one would stop the traffic for 4 s.
- **Limits of the signal** (request 106) must be answered: without them `wifid` names no threshold of its own from the driver, and Settings fall back to +10, which no signal in dBm reaches. Ours: a network is shown from -90 dBm.
- **Switch**: `galaxys_air=1`; without it everything is as in booter 0147.

## D-070 · 2026-12-24 · The keychain works, without protection; `wifi.txt` is gone
- **Before** (D-034): AppleKeyStore answered only the lock state. securityd has the key of every keychain item wrapped by it, so nothing could be saved. `wifid` takes the password of a network from the keychain, not from the text field: without it Settings say "incorrect password" and no order to join ever reaches the driver (phone run 0149).
- **Decision**: selectors 10 (wrap) and 11 (unwrap) work. The "wrapped" key is a mark, the protection class and the key itself.
- **This protects nothing**: whoever has the card can read the passwords in the keychain. On an iPhone a secret inside the processor stands behind it; the S5PV210 has nothing we could use in the same way. A number of the chip could at least tie the card to this phone; left for later.
- **Other selectors** (key bags, backup) are still refused.
- **`wifi.txt` (D-065) is removed** on the word of the owner, with the code that read it and joined by it: networks are chosen in Settings only. On the phone `en0` is always Wi-Fi, `galaxys_air` is for QEMU.

## D-071 · 2026-12-24 · Accelerometer: a second HID event service
- **The sensor** is a Bosch BMA023 on a bit-banged I2C of its own (GPJ3-6 data, GPJ3-7 clock, address 0x38). Registers as in Linux (`bma150.c`, and `bma023.c` of the Android kernel for this phone).
- **Decision**: a HID event service of usage page 0xFF00, usage 3, beside the touch screen; that is what CoreMotion looks for, in backboardd and in the applications. It sends events of type 13, x y z in g.
- **How often**: iOS sets the property `ReportInterval`. The driver reads the chip in that rhythm (10 ms to 1 s) and puts it to sleep at 0, when nobody asks.
- **Axes**: the Android driver of the GT-I9000 passes x, y and z on as the chip gives them, so they are the axes of Android: +1 g on the one that points up. iOS has the opposite sign on all three. No source says how the chip lies on the board; phone run 0154 confirmed it.
- **Writes** go to two registers only, sleep and range with bandwidth; the bits of the maker beside them are kept.
- **Checked without the phone** by `tools/tests/motion-test.sh`, against a model of the chip on its two wires.

## D-072 · 2026-12-24 · iOS must not update itself
- **Why**: with Wi-Fi and a charger iOS 6 looks for updates by itself and fetches them. An update of Apple's does not run on this phone and would spoil the system on the card. There is no setting against it.
- **Decision**: the kernel writes launchd's own list of switched-off jobs (`/private/var/db/launchd.db/com.apple.launchd/overrides.plist`) when it is missing or empty, with `com.apple.softwareupdateservicesd` and `com.apple.mobile.softwareupdated` in it. launchd then does not know the two services at all. Refusing to start the programs would only make launchd try again and again.
- **From the second start on**: the list is read before the kernel gets to write it, so the first start with a fresh card is not covered.
- **An existing list with something in it** is left as it is.

## D-073 · 2026-12-24 · Wi-Fi: the radio may rest
- **Before**: our driver told the chip to keep the radio on all the time (`mpc` 0, power save 0), so that joining and the first frames had one unknown less. iOS never orders anything else: no request to set power save was seen from `wifid` in the logs of 0149 to 0152.
- **Decision**: 5 s after joining power save 2, as Linux does with this chip. The radio sleeps between the beacons of the router, which keeps the frames until then, and stays awake for a moment after each frame. `mpc` 1 lets it go off while there is no network. For joining everything is on again.
- **Way back**: if three connections in a row break or the chip fails within two minutes while the radio rests, it stays on. `galaxys_wifi` bit 64 keeps it on from the start.
- **What it saves** the chip cannot tell: this firmware has no counter for it. Only the battery shows it.
- **DMA put off**: in phone run 0152 the processor was busy about half a millisecond per frame, and a quarter of a percent of the time without traffic. DMA would help downloads, not the battery at rest.

## D-074 · 2026-12-24 · iOS on the whole panel, with a taller screen instead of a stretched picture
- **Before**: iOS draws 640x960, the panel shows it at 480x720, so 40 rows above and below stay black. The panel has the proportions 3:5, the iPhone 4 has 2:3.
- **Wish of the owner**: use the whole panel, without stretching.
- **Decision**: with `galaxys_tall=1` iOS is told of a screen of 640x1064 (320x532 points). Three quarters of that are 480x798: the same proportions, the same speed of the small frame buffers (D-061), one black row above and below. Everything takes the height from one function, `galaxys_ios_height()`: display, scan-out, GPU copy, CPU copy, touch, and the GL plugin through bit 8192 of the level that the kernel reports to it.
- **Why iOS 6 can do that**, read from its code: GraphicsServices takes any size from MobileGestalt, the factor 2 comes from `display-scale` in the device tree. SpringBoard does not ask for the 568 points of the iPhone 5 but whether the screen is higher than 480: then the home screen has five rows instead of four. Applications without a start picture for the height are shown at 480 points between bars (corrected after phone run 0156: that includes those of Apple, because the pictures are not in the system of an iPhone 4; see D-075).
- **Not covered**: MobileGestalt knows no screen class for this size and leaves `main-screen-class` out; MediaPlayer and HomeSharing ask for it. The Camera has pictures for 480 and 568 points only.
- **Off by default**, so that the known state is one boot argument away.

## D-075 · 2026-12-24 · Applications on the whole screen: two bytes of SpringBoard changed in memory
- **Before**: with `galaxys_tall=1` SpringBoard looks for `Default-532h@2x.png` in every application, finds none and shows the application at 480 points between bars.
- **Ways**: links with that name in the system partition; or the comparison in SpringBoard. The partition is mounted read-only, is nearly full, and a sudden power loss could damage it if it were writable. The owner agreed to leave it read-only.
- **Decision**: when SpringBoard starts, the kernel compares 24 bytes of its code with those of 10B329 and changes one comparison (`cmp r2, #0` to `cmp r2, #255`), so that the exception SpringBoard makes for applications that lend views to others holds for all. The page is a private copy of that process; nothing on the card changes. If the code is a different one, nothing is touched.
- **Consequence**: an application from outside that knows only 480 points is not protected by bars any more. None can be installed at present.
- **Way back**: `galaxys_tall=2` keeps the bars, 0 or no argument is the old screen.

## D-076 · 2026-12-24 · Programs that know only 480 and 568 points: a table of changes in memory
- **Before**: some programs of iOS 6.1.3 take every screen above 480 points for the one of an iPhone 5, or know exactly 568. The pictures they then ask for are not in the system of an iPhone 4.
- **Decision**: the way of D-075, as a table in the kernel: program, place, checksum of the code there, new bytes. A place is changed only if the checksum is right. No Apple code is in the table.
- **Entries**: SpringBoard (applications without bars; the pictures of folders and of the notification list that exist), Reminders (the background that exists, first size from the screen), Compass (background and compass moved together, nothing white behind them).
- **Not covered**: the camera screens also have pictures only for 568 points in their library. The camera does not work yet anyway.
- **Addition (2026-12-25), Voice Memos**: the name of its microphone picture is in a library that all programs share, but in the part with data, which every program may write to and then has a page of its own.
  So `mic-568h.png` becomes `mic.png`, which exists, for this program only. The shared cache lies elsewhere after every start of the phone; the kernel knows by how much and takes it into account. The library puts the picture where it belongs on 568 points; the program itself moves the whole view 24 points down, so that the
  microphone stands on the controls as on an iPhone 4.
- **Way back**: `galaxys_tall=2` makes none of the changes.

## D-077 · 2026-12-24 · The touch panel is a multiple point digitizer (usage 13/12)
- **Before**: `PrimaryUsage` was 4 (touch screen). Ordinary touches do not depend on it, but SpringBoard finds the panel for its system gestures by 13/12.
- **Decision**: `PrimaryUsage` is 12, as SpringBoard of 10B329 expects. The pair 13/4 stays in `DeviceUsagePairs`, and 13/12 is added. The driver of the QEMU lab says the same.
- **Consequence**: SpringBoard now sees every touch a second time in a thread of its own, as on an iPhone.

## D-078 · 2026-12-24 · The threads that draw stay before the services
- **Found**: backboardd and SpringBoard have the same base priority (31) as the services of iOS; only the main thread of SpringBoard (47) and a few helpers have more. Under load a timeshare thread sinks, in QEMU down to 4. Then syslogd, locationd or atc run while a thread of the interface is ready.
- **iOS itself** does it no better: launchd marks backboardd and SpringBoard as `Interactive`, but also some sixty services, atc, syslogd and locationd among them. This is therefore a deviation, not the repair of a fault of the port.
- **Decision**: `task->galaxys_floor`. Load does not press a timeshare thread of these two programs below 33. Threads put into the background (base priority below 31) are not lifted. Sound (54) and the kernel (81 and more) still come first. Boot-arg `galaxys_uipri=N`, 0 switches it off.
- **Risk**: if the two take the whole processor for a long time, the services get nothing meanwhile. A thread that waits for a service sleeps and does not stand in its way.
- **Result of phone run 0160**: no gain can be shown, neither in the swipes nor in the start time (journal of 2026-12-24). The premise was too simple: in most of the gaps the interface was not waiting for the processor but asleep, and the services only filled that time. The limit stays in for now, unproven.

## D-079 · 2026-12-24 · Microphone: a second endless DMA into iOS's own ring, on only while iOS uses it
- **Before**: the input stream of the sound device was silence.
- **Decision**: PDMA channel 1 (request 9) takes the words of I2S0 into the 64 KB ring of the input stream for ever, as channel 0 does for the output (D-047). Both are started by one write to the I2S, so the same place in both rings is
  the same time and iOS needs only one clock; the input is up to 64 frames behind, the FIFO of the output.
- **Cache**: the ring is ordinary cached memory of mediaserverd, and this pmap has no safe way to map it uncached. Memory is written through, so nothing dirty can be in the way: at every look the kernel drops the lines of half a ring ahead of the DMA. iOS reads only behind it, by at least
  256 frames ("input safety offset"). Rejected: copying in the kernel, which would tie the sound to a timer that is up to 90 ms late.
- **Who switches it on**: iOS says which streams it uses (method 6 of the user client). The microphone, its supply (GPJ4-2) and the ADC are on only while IO runs and the input stream is used. Nothing listens otherwise.
- **Gain**: Samsung's kernel for this phone amplifies by 40.5 dB. iOS makes the microphone of an iPhone 4 ten times as loud by itself (measured in QEMU: 128 becomes 1267, 1920 becomes 18995, the shape stays), so the codec gives 20 dB less: 21 dB, all in the input stage. iOS sets its input level to 104 of 128 for the built-in microphone; that is taken as 0 dB.
- **Only the main microphone**, on both channels. The microphone of a headset is not used yet: the driver does not tell a headset from headphones.
- **Receiver**: while an application plays and records, iOS plays through the receiver at the ear. The driver now has that output (HPOUT2 of the codec), and only if iOS has closed the speaker and opened the receiver.
- **Way back**: `galaxys_mic=0`. If the input DMA does not keep pace at the start, the driver goes on without input.

## D-080 · 2026-12-24 · Light and proximity sensor: two HID services on one chip, with power only while iOS asks
- **Chip**: Sharp GP2AP002A00F. The light is a current through a resistor, read as ADC channel 9; proximity is an infrared LED with a comparator, set over two GPIO pins, the answer on a third (GPH0-2, low: near).
- **Decision**: two HID event services like the accelerometer's (D-071), usage page 0xFF00, usage 4 for light and 8 for proximity. The plug-in AutoBrightness of backboardd looks for the first and works only if it has the property `UseAABPlugin`. backboardd turns the
  second on while an application asks for it, during a call for example, and wants an event of type 14 with bit 0x40 for "near". It takes a proximity service only if its property `Placement` is 1,
  and with such a service it switches the sensor on only in detection mode 3 (screen at the face); the modes 1 and 2 stay passive.
- **Power**: both are off until iOS sets `ReportInterval`. The first one that is wanted brings the supply (GPJ1-4), the last one takes it. The LED and the registers are touched for proximity only: light needs nothing but the supply, as in Samsung's kernel.
- **Lux**: the formula of the Android library for this phone, 4 * 10^(uA / 10), in whole numbers, not above 100000. Five looks spread over one flicker period of a lamp make one value.
- **Proximity is polled**, every 50 ms and only while it is on; two looks must agree. An interrupt would save little: iOS wants it only for the length of a call.
- **The ADC** is now shared by the battery and the light, one conversion at a time under a lock.
- **A pin next to the memory card**: the data line GPG2-2 lies among the lines of the microSD card. The driver touches it only if it is a plain pin; in the logs it is one, the controller does not use it. If the pin is taken or the chip does not answer, there is light without proximity.
- **A sensor that is stuck**: while something is near, backboardd drops all touches, and on the lock screen it always switches the sensor on. A sensor that says "near" for ever (dirt, a foil) would lock the owner out. So "near" is believed only after the sensor has said "far" once since the start.
- **Way back**: `galaxys_light=0`, or 2 for light without proximity.

## D-081 · 2026-12-24 · Magnetic compass: the raw field for iOS, which calibrates by itself
- **Chip**: Yamaha YAS529 on GPJ0-0/GPJ0-1, reset GPB-1, address 2E. It has no registers, only commands. The facts come from the GPL driver of the aries kernel (`drivers/input/misc/yas529.c`); the code is ours.
- **Decision**: a HID event service, usage page 0xFF00, usage 10, events of type 21 (48 bytes) with the field along the axes of the phone in uT. That is what CoreMotion and locationd look for.
- **No calibration in the driver**: locationd finds the magnetism of the phone itself and keeps it in its own data base. Samsung does the same in a closed program of its own, which we do not need.
- **Apple's filter stays out**: the plug-in CompassPlugIn steers an amplifier that only the chip AKM8973 has. It takes a service by the property `IONameMatch`; ours has none.
- **Coarse offsets**: the window of the chip is narrow and is moved in steps. The driver adds the steps to the value, so a moved window makes no jump that would spoil the calibration of iOS.
- **Outside of the window** (a magnet, a loudspeaker): a pulse through the coil of the chip and new coarse offsets, at most once a second; no value in between.
- **How the chip sits on the board** is known only to Samsung's closed library. There are eight ways. The driver writes the field beside the direction of gravity into the log; the angle between the two is the same in every position of the phone only
  for the right way. Phone run 0165 gave number 8, on the back: smallest error, the field points 70 degrees down, and the centre agrees with the one from a sphere through all values. `galaxys_compass=1` to `8` chooses by hand.
- **No gyroscope**: locationd takes the answer from a table by model, an iPhone 4 always has one, and then waits for its values without end. The kernel changes one byte in the memory of locationd (`bsd/kern/kern_exec.c`, checked by a checksum); it then calibrates with the accelerometer.
- **Power**: nothing between the measurements, the chip measures only on command.
- **Way back**: `galaxys_compass=0`.

## D-082 · 2026-12-24 · What the drivers share is written once; the boot arguments of the system-call path are read once
- **Drivers**: `galaxys_service.h` publishes a service and connects a user client. `galaxys_sensor.h` is the base class of accelerometer, light, proximity and compass (queue, timer, HID properties, `ReportInterval`); a sensor keeps only its chip and its packet.
  `galaxys_hid_event.h` is the common head of their packets.
- **Boot arguments**: `ios7lab_vmabi`, `galaxys_ios6` and `ios7lab_syscalls` were searched for in the text of the boot arguments again and again: in every BSD call of a process with a number below 32, in every MIG call to the kernel and in every mach_vm trap.
  Now the first question reads all three into one word (`galaxys_boot_flags`, `osfmk/arm/status.c`). They cannot change while the system runs, and the first question comes long after `PE_init_platform`.
- **The register helpers of the bit-banged I2C are not inlined** (`GBB_ONCE`): the compiler had put the whole transfer into every place that calls them, 28 KB. The transfers with interrupts off keep them off as before.
- **Left apart on purpose**: the two halves of the PowerVR services (kernel and user space, different sources of truth), user clients that answer with other error codes, and the registration code that comes from upstream.
- **Way back**: the patches of the commit before; no boot argument, nothing in the behaviour is meant to change.

## D-083 · 2026-12-24 · USB: the phone shows itself as an iPhone 4 and carries usbmux
- **Decision**: no Ethernet or serial gadget but what iOS expects: Apple's vendor 05AC, product 1297, and the usbmux protocol on the interface FF/FE/02. The computer needs nothing of ours, Apple's or the free driver takes the phone, and lockdownd answers as on an iPhone.
- **Three files**: `galaxys_usb.h` runs the controller (DWC2) and answers the requests of the computer, `galaxys_usbmux.h` is the protocol without any hardware, `GalaxySUSB.cpp` joins them to sockets inside the phone. The first two run in host tests.
  The facts about the chip come from the register use of Samsung's GPL kernel, those about the protocol from libimobiledevice's usbmuxd; the code is ours.
- **Connections go from the kernel to 127.0.0.1.** lockdownd takes a connection for the cable only if its other end is process 0 (`TCP_PEER_PID`); Apple's own driver does it the same way. The service is called `AppleUSBDeviceMux`, and lockdownd gets the message it waits for when a computer comes or goes.
- **The question for the preferred configuration** (C0 45, one byte) is answered with 3: Apple's driver for Windows asks it every 5 s and resets the port if it does not like the answer.
- **Without DMA**: the processor moves the data. Simpler, and nothing to do with caches; enough for the log and lockdownd. DMA only if large transfers need it.
- **Three equal configurations**: Apple's driver on Windows picks the third one of a phone, others the first.
- **The kernel's log on port 5140**: it can be read live over the cable, without taking the card out. `tools/galaxys-usb.py`.
- **Power**: the regulators LDO3 (1.1 V) and LDO8 (3.3 V) are off on this phone. The battery driver owns the bus of the power chip, so it switches them, and only while the cable switch FSA9480 reports a computer. The write filter lets through these two bits and voltages only; the panel's bit is next to one of them and must be on already.
- **Open to whoever holds the cable**: every port of iOS on 127.0.0.1 and the log, without pairing. The log can hold addresses and names of web sites. `galaxys_usb=2` leaves the log out, 0 closes everything.
- **The serial number is invented** and the same for every phone with this kernel, so no number of the owner's phone goes out.
- **Way back**: `galaxys_usb=0`.

## D-084 · 2026-12-24 · Bluetooth: the kernel stands between iOS and the chip
- **Before**: the chip is the BCM4329 that also does Wi-Fi, an iPhone 4 has the same. iOS brings everything above the serial line: BlueTool starts the chip, BTServer is the Bluetooth stack.
- **Decision**: the kernel gives iOS what it looks for (the services `bluetooth` and `product`, the control socket `com.apple.uart.bluetooth`, `/dev/btreset`, `/dev/btwake`) and passes the packets between the socket and UART0. It changes three things on the way:
  - **Firmware**: the one in BlueTool is for a crystal of 37.4 MHz, this phone has 38.4 MHz. At the first piece the kernel sends the firmware of the Galaxy S instead and answers the rest of Apple's pieces itself. The file comes from the owner's Android image (`tools/wifi-prep.sh`), is not in git, and the kernel builds without it.
  - **Commands about the board of the iPhone** (sound lines, pins: FC19, FC1C, FC61, FFAA) are answered here and never reach the chip. Sound over Bluetooth is therefore not wired yet.
  - **Address**: that of Wi-Fi plus one. The phone's own one lies in its EFS, which we do not read.
- **Clock**: the line has its own, MPLL / 6 = 111 MHz. With the usual 66.7 MHz the divider for 3000000 baud is 0, and not one byte leaves the line (phone run 0172).
- **The supply is shared with Wi-Fi**: the Wi-Fi driver does not switch it off while Bluetooth holds it.
- **One byte of BTServer is changed in memory** (the way of D-076): its greatest common divisor never ends for two equal numbers, and our kernel's time base is 1/1. An iPhone 4 has 125/3. Changing the time base instead would touch every program.
- **Who leads a link** (since booter 0179, worked in run 0179): iOS follows on a link that others open. The kernel makes the chip ask for the lead instead, because headphones went silent after the key of such a link was renewed (runs 0177, 0178). `galaxys_bt=16` turns this off.
- **The log** names commands and lengths, and contents only of those about roles, encryption and power saving. Addresses, names and keys of devices stay out, except with `galaxys_bt=8`.
- **Way back**: `galaxys_bt=0`.

## D-085 · 2026-12-24 · A system call that slept reports its error
- **Before**: a program recognises an error by the carry flag. `unix_syscall()` clears it at the start and sets it for an error, but a call that sleeps with a continuation ends in `unix_syscall_return()`, which wrote the error number and left the flag clear. The program saw a success with an odd number.
  Seen with `pthread_cond_timedwait`: at the end of its time it returned 0, "woken", instead of ETIMEDOUT. BTServer's timers therefore never ran.
- **Decision**: `unix_syscall_return()` sets the flag, for every program. No exception for BTServer: this was simply wrong, and every wait with a time limit is concerned.
- **Consequence**: programs may behave differently from all runs before 0175, probably for the better; anything odd that is new should be looked at with this in mind.

## D-086 · 2026-12-24 · Sleep in steps: first iOS alone, then the processor off with the chip's state kept, the deepest mode last (ends D-032)
- **Context.** iOS asks for the sleep of the whole system about 40 to 60 s after the screen goes dark (phone runs 0154, 0155, 0168, 0169);
  the port has always refused (D-032). What Samsung's kernel for this phone does (GPL, read for the facts: `mach-s5pv210/pm.c`,
  `sleep.S`): it saves the clocks, the pins and the timers, writes the address to go on from into INFORM0 and halts in SLEEP mode; the
  boot ROM and Samsung's loader run at the wake-up and jump there. All registers of the chip are lost, so every driver has to
  start its device anew. A community kernel for the same phones (`cpuidle.c`, "deep idle") uses a mode between: the processor has
  no power, the rest of the chip keeps its registers, the pins and the memory are held.
- **Decision.** Three steps, each to be proven on the phone before the next:
  1. iOS goes to sleep and wakes up while the processor only waits for an interrupt (`galaxys_sleep=1`). Nothing in the chip changes, so
     whatever goes wrong here is iOS or IOKit, not the hardware.
  2. The processor loses its power, the chip keeps its registers. Drivers must have finished their transfers, no driver has to restore anything.
  3. SLEEP mode, only if step 2 uses noticeably more of the battery.
- **How step 1 works.** `AppleARMCPU::haltCPU` is where IOKit stops the last processor. All interrupts but the tick are masked, and
  every tick looks at GPH0..3, the pins that stay awake in every mode: Home, Power, the power chip (GPH0-7) and the USB switch (GPH2-7)
  wake the phone. The mode of these pins is not changed. The uptime stands still during the sleep, as programs expect; the calendar
  is moved on by the time slept. The button that woke the phone is handed to iOS even if it is up again. Writing an image of the
  memory to the disk (hibernation) is left out: it caused the panic of D-032.
- **No sleep with a cable in**: the kernel decides about the charger every 2 s (D-042), and the log over USB would stop.
- **Not covered yet**: alarms (nothing wakes the phone at a set time), Wi-Fi and Bluetooth across a sleep, music that iOS does not protect.

## D-087 · 2026-12-24 · Sleep, step 2: the processor off, the rest of the chip on; the slow clock looks after it every second
- **Context.** The S5PV210 has "deep idle" in two kinds: the processor alone loses its power, or the rest of the chip is held as well. A
  community kernel for the same phones uses both (`cpuidle.c`, `didle.S`; GPL, read for the facts). It enters them only when nobody else
  uses the memory: display, GPU, DMA and cards at rest. After the first kind no register outside of the processor is lost.
- **Decision.** The first kind first (`galaxys_sleep=3`; 1 stays the sleep of D-086). The second only after a measurement of the battery.
- **How.**
  - `galaxys_cpu_off.s` writes down the registers of the processor, empties the caches and waits. The boot ROM comes back to the address in
    INFORM0, with the MMU off. The page table the kernel was started with serves as the bridge: a copy of the one in use, plus the way
    back at its physical address.
  - The timer behind the timebase wraps after about 2 minutes, and nobody counts the wraps while the processor is off. So the clock of
    32768 Hz (RTC) tells how long it was, and wakes the processor every second. That look at the buttons also means that the phone wakes
    up even if the button itself does not end the deep idle.
  - Home, Power, the power chip and the USB switch become interrupts for the time of the sleep, on their way down, and inputs again after it.
  - The panel goes to standby and the display controller stops: until now it went on reading the memory for a black picture. The parts for
    video, TV and camera, which nothing uses yet, lose their power for the time of the sleep.
  - The DMA of the sound, which otherwise never stops, waits during the sleep: the I2S asks it for nothing.
  - If the GPU, a DMA channel or a card is busy, or the slow clock does not run, the phone sleeps as in D-086 and the log says why.
- **Tested in QEMU** in a way of its own: the registers of the processor are spoiled on purpose and the way back is taken for real. That
  proves the way back, not the hardware.

## D-088 · 2026-12-25 · The modem: started by the kernel, and iOS is to talk to it in AT commands
- **Context.** The owner asked for the cellular modem now, before the camera. The phone has an Infineon XMM6180 with 16 MB of memory that both
  processors share (OneDRAM), the iPhone 4 a chip of the same family on a serial bus. iOS (`CommCenterClassic`) speaks Infineon's AT commands
  through `/dev/mux.spi-baseband`; Samsung's Android speaks a protocol of its own ("IPC") through the shared memory. The strings in Samsung's
  program for the modem hold nearly all AT commands that `CommCenterClassic` uses, and a name for a terminal (DUN). Whether and where that
  terminal answers is not known.
- **Decision.** Three steps, each to be seen on the phone before the next:
  1. The kernel starts the modem, answers for its settings and interviews it: version, SIM card, network, and AT commands on the channel that
     could be the terminal (`galaxys_modem=7`).
  2. The device files and the service of an iPhone's baseband, so that CommCenter sees SIM card, operator and signal. If the terminal answers, AT
     goes through and only what Samsung's program lacks is translated; if not, all of it has to be translated into IPC, which is much more work.
  3. Sound of calls, short messages, data.
- **How step 1 works.** `galaxys_modem.h` has the protocol without registers or threads (`tools/tests/modem-test.sh`: against a pretend modem, which
  also notices when we touch the memory while it is not ours), `GalaxySModem.cpp` pins, line and files. Reset, a loader of 20 KB over UART3, the
  program and the settings through the shared memory, then three pairs of rings. The driver looks for words every 4 to 20 ms; interrupts later.
- **The settings of the modem (EFS) are never written.** They hold what makes the phone this phone and exist once. The modem gets a copy in memory;
  what it writes there is gone with the power. Program and settings come from the FAT partition of the card (`galaxys-modem.bin`,
  `galaxys-nv.bin`, from the phone's own backup) and are not in git.
- **The log never shows** what belongs to a person: runs of five digits and more, quoted cells and areas, contents of the messages about IMEI,
  SIM card, short messages, phone book, calls and settings.
- **Nothing is dialled or sent** by the interview; it switches the radio on, and the phone enters the network of its SIM card.
- **No sleep of the system** with the modem on for now (`galaxys_sleep=0`): it would find nobody to answer.
- **Sources**, for facts only (GPL): `mach-aries.c` and `drivers/misc/samsung_modemctl` of CyanogenMod's kernel for this phone, libsamsung-ipc.
- **Open.** CommCenter of a phone that is not activated keeps the radio off. What that means here is for step 2.

- **Addition, after phone run 0184.** The modem starts. Its terminal was closed; how it opens was read in its own program (`oempsd.c` according to
  the strings in it): channel 25 goes to `CsiTerminalSend`, 1 to data calls, 10 to 24 to packets, 28 and 29 to its log, every other channel to
  nobody. Message `0d0f` (GPRS, pin control) with signal 4 (DTR) and state 1 opens the terminal, as on a serial port. There is one such terminal,
  `CommCenterClassic` wants a dozen; so the kernel will have to put the commands in line, or the modem's own `+CMUX` works on it. To be seen.

- **Addition, after phone run 0185.** The terminal opens and speaks Infineon's AT commands, so step 2 passes AT through and does not translate
  everything into IPC. Unknown to it, of what `CommCenterClassic` sends: `+XDRV` (sound, sensors), `+XSIGSTR` (signal), `+XCIPH`, `+XEMC`, `+XTRLEV`,
  `+XPOW`, `+XSMS`, `+XDNS`, `+XGAUTH`, `+XLOCK`, `+XCELLINFO`; the kernel has to answer these itself, sound and signal with the help of IPC. Two of
  them (`+XEMC`, `+XTRLEV`) got no answer at all within 5 s. `+CMUX` exists; whether it gives several terminals on this channel is to be tried.

## D-089 · 2026-12-25 · The modem for iOS: the lines of Apple's multiplexer over the one terminal of this modem
- **Context.** Step 2 of D-088. `CommCenterClassic` of 10B329 opens `/dev/mux.spi-baseband`, sends `at`, makes 12 lines with ioctls of Apple's
  AppleSerialMultiplexer (`call`, `reg`, `sms`, `low`, `pdp_ctl`, `chatty`, `cl1`, `pdp_0` to `pdp_3`, `extra_0`), opens each as
  `/dev/dlci.spi-baseband.<name>` and writes AT commands. It also wants a service `AppleBaseband`, which says whether the modem runs, and one named
  `AppleSerialMultiplexer`. The modem of the Galaxy S has one terminal, on channel 25 of the shared memory.
- **Decision.** The kernel makes these files and services itself (`GalaxySBaseband.cpp`); iOS is not changed, and it asks for the PIN, looks for the
  network and draws the signal with its own code. What goes over the lines is in `galaxys_lines.h`, without threads or registers:
  1. The modem's own multiplexer (`AT+CMUX=0`, 3GPP TS 27.010) is tried first. Then each line is a real one there: news go where they were asked for.
  2. If it refuses, does not begin or has not enough lines, the terminal is shut and opened again, and the commands of all lines go one at a time;
     news go to the line that asked for them last. Both ways are in one booter, so that one run on the phone tells which one works.
  3. Commands that Samsung's program does not know and that are about the board of an iPhone (`+XDRV`, `+XEMC`, `+XTRLEV`, `+XPOW`, `+XTXPWRLIMIT`...) are
     answered by the kernel: `OK`, or `ERROR` where a value of that board is asked for. Everything else goes to the modem and its answer to iOS.
  4. `+XSIGSTR`, from which iOS draws the bars, is unknown to the modem too. The strength comes from its own message (`0706`) and is real; Ec/N0 of a
     3G cell is not in it, so a fixed fair value (-8 dB) is sent along.
  5. The lines for packets are answered by the kernel for now: no data over the network yet.
- **"The modem runs" comes half a second before the first answer.** The other way round CommCenter takes the message for a crash and starts all over (seen in QEMU).
- **CommCenter's own log** is used for the diagnosis (`galaxys_modem`, bit 16). It goes nowhere for want of a buffer; seven instructions in the memory
  of the process hand it to syslog instead. It passes the same mask as our own lines (`galaxys_hide.h`): no runs of five digits, no quoted cells and
  areas, no `CPIN=`, no long hex. The card is not changed.
- **No PIN is ever sent by us.** Only what iOS writes goes to the modem.
- **Tested in QEMU** with a program that plays the modem (`tools/tests/at-modem.py`: answers from phone run 0185, SIM card and network invented). With a
  card that wants its PIN CommCenter asks the system for the PIN dialog; with one that does not it enters the network, gets the name of the
  operator and tells the system to draw 5 bars. The missing activation does not stop it, which was an open question of D-088.
- **Not known before the phone**: whether the real multiplexer works on this channel, whether the real network lets us in, what the real modem
  answers to commands that were not asked in run 0185.
- **Addition, 2026-12-25, after run 0186.** On the phone the terminal gave no answer to `AT+CMUX` and none to anything after it. Point 1 is therefore off (bit 32 of `galaxys_modem`
  switches it on for tests), point 2 is the way it works from the start. The cost: a slow command of one line, such as a search for networks, holds up the others.
- **Addition, 2026-12-25, after run 0187** (PIN taken, registered for a minute, then reset by CommCenter). One terminal for all lines needs more care than point 3 had:
  - `+COPS=0` is answered by the kernel with `OK` and the last `+CREG` is said once more, as long as iOS has not chosen a network by hand: the modem chooses by itself anyway,
    and the command made it lose the network. After a choice by hand it is passed on.
  - `+XCFC` and `+XTHUMB` get `ERROR`, `+XMER=` and `+XLOG=` get `OK` from the kernel.
  - An `OK` without the data that a question must bring (`+XPINCNT`, `+CRSM`, `+CIMI`...) is not taken for its answer, once, for 4 s.
  - The strength: if the modem has sent nothing for 15 s, `AT+CSQ` is asked every 10 s between the commands of iOS. The value is what the modem says.
  - A reset by CommCenter leaves a healthy terminal open; the modem itself is not reset, so the PIN is not needed again.
  - No answer is awaited for longer than CommCenter's own 45 s, except a list of networks.
- **Addition, 2026-12-25, after run 0191**:
  - Codes such as `*100#`: iOS dials them (`ATD*100#`), and this modem says `ERROR` within 20 ms. The kernel turns them into `+CUSD=1,"...",15`, written in hexadecimal digits as CommCenter writes
    its own `+CUSD` (it has set `+CSCS="HEX"`); if the modem refuses that, once more in plain letters. Codes that change a PIN (`**04`, `**05`) are left as they are: they are for the
    card and must not go out to the network. They are masked in the log.
  - The name of the network: the kernel asks for it (`+COPS=3,0;+COPS?;+COPS=3,2`) five seconds after the registration, three times at most, puts it in place of the empty name in the modem's
    `+XCOPS: 7`, and says the last `+CREG` again so that iOS asks. Whether CommCenter takes a name in this form is not known; the log shows it.
- **Addition, 2026-12-25, after run 0192**:
  - The modem refuses `+CUSD` with hexadecimal digits (`+CME ERROR: 100`) and takes plain letters, although the alphabet is set to "HEX". So codes go over in plain letters at once, and what iOS
    writes as an answer to a menu (`+CUSD=1,"3123", 15`) is turned back into letters.
  - In its `+CUSD:` the modem writes the bytes of the text as they are, up to the first zero. In the alphabet with two bytes for each letter (72) next to nothing is left, and iOS, which reads
    hexadecimal digits, shows an empty window. The same answer comes in the IPC message `0C0A` (`SS_RELEASE_COMPLETE`; `0C08` is `SS_USSD`, names from the headers of libsamsung-ipc),
    261 bytes, 5 ms earlier. The kernel takes the text from there and writes it as iOS wants it: hexadecimal digits of the bytes that came over the air, seven-bit letters packed.
  - The layout of `0C0A` is not documented anywhere we know. The text is therefore looked for: the alphabet, a length and a text that begins as the one in the terminal; if that fails, by its
    beginning alone, and at last the text of the terminal is taken. The log tells which way it was, and the bytes before the text, never the text.
  - The name of the network goes to iOS in hexadecimal digits too; a bare number of the network is not taken for a name.
- **Addition, 2026-12-25, after run 0193**:
  - `0C0A` begins with a length that counts one byte more than the text (25 for 24 bytes), then one unknown byte (`0B`), then the text; what follows is not part of it.
  - `+XCOPS=7` is the name of the seller of the SIM card and stays as the modem says it, empty or not. The name of the network iOS asks for with `+XCOPS=9`, 6 and 2 (short) and 8, 5 and 1 (long),
    and it tells its programs only when it has both; this modem says `ERROR` to the first one, and iOS gives up. Once the kernel knows the name it answers these itself: nothing for the names out of
    the SIM card (5, 6, 8, 9), its own name for 1 and 2, the same for both. Another number in `+COPS: 0,2` makes it forget the name and ask again.

## D-090 · 2026-12-25 · Activation: Legacy-iOS-Kit's lockdownd hacktivation patch, applied in memory
- **Context.** The device has been Unactivated: Setup is skipped (D-036), but lockdownd still answers Unactivated and SpringBoard says so.
  The owner asked to activate the system and then pointed at Legacy-iOS-Kit. For iOS 6.1.3 (commit `63179c3b`) that tool's
  `hacktivate_prepare` / `device_hacktivate` take the bsdiff patch
  `resources/firmware/FirmwareBundles/Down_iPhone2,1_6.1.3_10B329.bundle/lockdownd.patch` and write the patched file over
  `/usr/libexec/lockdownd` (the original is kept as `lockdownd.orig`). On a phone this method needs a jailbreak with SSH, or its
  custom-IPSW route. The patch applies to our `lockdownd` (the same binary); applied with the tool's `bspatch`, it changes six code
  bytes and twenty bytes of the CodeSignature.
- **Decision.** The two code changes of that patch go into the table of changes in memory (D-076) for `lockdownd`:
  - at Mach-O header offset `0xe1e8`, 32 bytes, CRC32 `0xf235ddb7`; at `+0x14` the instruction `10 d1` (`bne`) becomes `13 e0`
    (`b`): a valid activation record is no longer consulted, the short-circuit test is always reached;
  - at `0xe214`, 32 bytes, CRC32 `0xe168c6ed`; at `+0x12` the instruction `0c f0 3b fd` (`bl 0x1bca0`, the `should_hactivate`
    accessor) becomes `01 20 01 20` (`movs r0, #1` twice): the test that follows always branches to lockdownd's own
    "Short circuiting activation state to Activated".
  Both are applied only if their checksum matches, in the private memory of the process only. `galaxys_activate=0` leaves both
  out; without the argument they are on. The twenty CodeSignature bytes are not needed here: our kernel does not check the
  signature there and already changes other programs in memory (D-075, D-076, D-084). The patch file itself is not added to the
  repository, only these offsets and bytes.
- **What it is not.** No activation record is forged or written and Apple's servers are not involved. lockdownd takes its built-in
  shortcut, so iOS reports the device as Activated; anything that still needs a genuine record or ticket may not work.
- **Checked in QEMU**, ARMPBA8 kernel rebuilt from all 28 patches: `galaxys: lockdownd: 2 of 2 changes made in its memory`;
  lockdownd logs `has_telephony: false, should_hactivate: false` (that flag is left alone); SpringBoard first says
  `[Unactivated], state is 1`, then four times `[Activated], state is 3`; no panic in the 180 s log, the interface and the GPU
  go on (`docs/logs/qemu-activation.log`). With `galaxys_activate=0`: no change in lockdownd's memory, `should_hactivate: false`,
  SpringBoard stays at `[Unactivated], state is 1` (`docs/logs/qemu-activation-off.log`). All 19 host tests pass.
- **Built, not run on the phone.** Booter 0189 `ba5f7494…` has the modem fix of 0187 (not yet run either) and these arguments
  plus `galaxys_activate=1`. A first build that day (booter 0188) forced the MobileGestalt answer `ShouldHactivate` with one
  two-byte change; it worked in the lab too, but was dropped when the owner proposed Legacy-iOS-Kit's path.
- **Supersedes** the part of D-036 that left activation untouched. Setup Assistant stays skipped.

## D-091 · 2026-12-25 · The processor at 1 GHz

- **Context.** Samsung's loader leaves the processor of the phone at 800 MHz. 1 GHz is the rated clock of the S5PV210, and Samsung's own kernel uses it, so this is not overclocking.
  The owner asked for it.
- **Decision.** `galaxys_cpu=1000`; without the argument the clock stays as it is, only the voltage and the clocks are written into the log. The battery driver does it, once, one second after the
  start: it already talks to the power chip, and the GPU does not run yet.
  1. The voltage of the processor (BUCK1 of the MAX8998) goes to 1275 mV, Samsung's value for 1 GHz on this phone. Only the one of four registers that the pins SET1 and SET2 select, only
     upwards, only from 1100 mV on, and read back. The filter for writes to the power chip lets nothing else through.
  2. The PLL is changed in the order of Samsung's kernel: processor and memory bus run from the other PLL (667 MHz) for those 30 microseconds, with the memory refreshed after fewer clocks.
  3. The memory bus stays at 200 MHz and the GPU at 200 MHz, as before; everything else hangs on the other PLL. So does the timer, which means that no time in the kernel changes.
- **If something is not as expected** (another PLL setting, another source, an odd voltage), nothing is written and it stays at 800 MHz. If the PLL does not lock, it goes back.
- **The proof** is a measurement: the cycle counter of the processor against the timer, before and after, in the log (`[galaxys-cpu]`).
- **Left out.** No change of the clock with the load, so the processor uses more power all the time; it still stops when idle. Not together with the deep sleep (`galaxys_sleep`, bit 1): the way
  back out of it has not been tried at 1 GHz, so the clock then stays at 800 MHz.
- **Sources**, for facts only (GPL): `arch/arm/mach-s5pv210/cpufreq.c` and `mach-aries.c` of CyanogenMod's kernel for this phone, the same two of Samsung's 2.6.35, `drivers/regulator/max8998.c`.
- **Ran on the phone** (0191): 799 MHz before, 1000 MHz after; the loader leaves 1200 mV.

## D-092 · 2026-12-25 · The modem and 1 GHz during the deep sleep
- **Context.** Deep sleep works (D-087, phone run 0183), but only without the modem and at 800 MHz. The modem tells about its signal every few seconds. Samsung's kernel lets every word of the modem wake the
  whole phone; for iOS that would mean no sleep worth the name.
- **Decision.**
  - **The modem ends a nap, not the sleep.** Its line for "a word waits" (GPH1-3) wakes the processor. With interrupts off and nothing else running, `gmd_sleeping` hears the modem out, answers for its settings,
    and the processor goes off again. That takes milliseconds, 60 at most; what is left waits for the next nap to end.
  - **iOS is woken only for what a person waits for**: a call, a short message, an answer of the network to a code, or if the modem's program ends. Anything else that the terminal says is kept (3000 bytes)
    and handed over after the wake-up.
  - **Going to sleep**: the modem thread is asked last, finishes what is under way (1.5 s at most) and lets go. PDA_ACTIVE is low meanwhile, as with Samsung.
  - **The clock**: 800 MHz for the time of the sleep, because the way back from the power-off is proven there, and 1 GHz again after the last nap. The voltage stays. If a change does not succeed, the processor
    stays where it is and the log says so.
- **Not possible to test here**: that a call wakes the phone. The SIM card is in roaming, so nobody calls it; this is only tested against the pretend modem.
- **Sources**, for facts only (GPL): `modem_ctl.c` of CyanogenMod's kernel for this phone; `misc.c` of libsamsung-ril (nothing is told to the modem when the screen goes dark).

## D-093 · 2026-12-25 · The camera: our kernel in the place of Apple's camera driver
- **Context.** The last large piece of hardware. At the back sits a CE147 (NEC), an image processor with its own 5 megapixel sensor: it sends finished pictures over eight wires into the capture unit of the
  S5PV210 (FIMC), which scales them and writes them to memory. At the front a bare VGA sensor (S5KA3DFX).
- **What iOS expects.** Its media server loads one plug-in for the camera of the iPhone 4, `H3ISP.mediacapture`, which is part of the shared cache and complete. Everything below it is Apple's kernel driver:
  the plug-in looks for a service `AppleH3CamIn` and calls 85 numbered methods, nearly all of them one or two numbers (exposure, white balance, focus). The pictures: it hands the kernel three IOSurfaces
  (number, width, height; two planes, format `420v`), and each comes back through a notification when it is full, with 4656 bytes of facts about the picture attached to the surface.
- **Decision.** We answer as that service. No program of iOS is replaced or changed. The FIMC writes exactly this format, so no picture has to be converted.
- **Rejected**: a plug-in of our own in the place of Apple's. It would have to do all that Apple's does above the kernel (streams, clocks, format lists), and the system partition stays read-only (D-076).
- **Steps.**
  1. The kernel alone (`galaxys_camera=1`): switch the camera on, ask what it is, take pictures into memory, tell in the log what came, switch it off.
  2. The service `AppleH3CamIn` in QEMU with a drawn picture, until the Camera application shows it.
  3. Both together on the phone: the preview.
  4. Focus, photographs in full size, the front camera, video. Video needs an encoder; the one of the iPhone is hardware we do not have.
- **The supplies** come from the MAX8998, which also feeds the processor and the memory. The filter for writes (D-042, D-083, D-091) gets seven entries: BUCK4 and LDO11 to LDO16, one voltage each and only their
  own switch, and only while the supplies of processor, memory and panel read as on. A voltage is only changed while the supply is off. If one step fails, all seven go off again.
- **Privacy.** The test writes small pictures of what is in front of the camera into the log. Such lines are not published.
- **Sources**, for facts only (GPL): `ce147.c`, `mach-aries.c`, the FIMC driver and `clock.c` of CyanogenMod's kernel for this phone; `drivers/regulator/max8998.c` of Linux. The names and numbers of the
  methods: read out of the plug-in of iOS 6.1.3.
- **Step 1 ran on the phone** (0197): 30 pictures per second, 640x480 and 720p scaled down.
- **Addition, 2026-12-25 (steps 2 and 3).** `AppleH3CamIn` alone is not enough:
  - The media server also wants `AppleM2ScalerCSCDriver`. We answer as that too, on the processor, and only for `mediaserverd`: other programs that find a scaler would change their way of drawing. The FIMC can scale
    in hardware; that comes if the processor is too slow.
  - libMobileGestalt asks the device tree whether there is a camera at the back. The kernel adds the entry when it starts; the loader stays as it is.
  - iOS takes the size of a photograph for the preview as well: 2592x1936 from `AVCaptureSession.plist`. The kernel changes these two numbers to 640x480 while a program reads the file. **Rejected**: more memory for
    surfaces (seven of 7.5 MB and more, on a phone with 512 MB, all filled by enlarging a picture of 640x480); a changed file (the system partition stays read-only, D-076). Photographs in full size are step 4 and need another way.
  - In QEMU the Camera application got its pictures (drawn ones). On the phone: not proven yet.
- **Addition, 2026-12-25 (what the phone runs 0200 and 0201 showed).**
  - The preview works on the phone, with the quarter turn on the processor. At 30 pictures per second that starved the interface, so there is a quick way for this one case, and 15 pictures where iOS asks for 15.
  - A surface has a number of users in its control page, because CoreVideo asks for it before it takes a buffer again.
  - iOS hands a surface to the GPU once and expects the texture to be that memory. A copy is wrong for everything that changes later. So the GL driver now takes the two parts of a camera picture in place.
  - The quarter turn will go to the GPU, through the transfer queue of the kernel. **Not chosen**: the FIMC, which needs contiguous memory for each surface; a pass of our own in the GL plug-in, which would have to keep the state of CoreAnimation intact.
- **Addition, 2026-12-25 (what the phone runs 0202 and 0203 showed).**
  - The GPU turns the pictures of the preview. It has to pass a test against the processor at the first picture of every start; otherwise the processor does it.
  - A photograph needs `AppleJPEGDriver` too. We answer as that and make the file on the processor. **Not chosen**: a service that exists and refuses (Celestial would then let ImageIO make the file, but a part of a picture
    is not possible that way); the JPEG unit of the S5PV210, not needed for 640x480.
- **Addition, 2026-12-26 (step 4, first part: focus and photographs in full size).**
  - **Focus**: the chip searches by itself, in the middle or around a point. iOS says when (method 11) and where (method 21); the answer goes back in the facts about a picture (byte 192: 2 while the lens moves).
    The thread of the pictures asks the chip once per picture, so nobody waits.
  - **Photographs in full size**: iOS goes on believing in 640x480, its surfaces stay small. When Celestial has a file made out of a whole picture of the running camera, the chip takes the photograph itself (2560x1920), makes the
    JPEG file and sends it through the wires of the pictures; the capture unit writes it to memory as it comes. The memory that iOS asks for the file is made larger (2.4 MB instead of 0.2).
  - The parts of the file for programs are cut out (maker, small picture): iOS writes its own.
  - Meanwhile iOS gets the last picture of the preview again and again; otherwise it would take the camera for dead. The preview stands still for that time.
  - If anything goes wrong, the file is made of the small picture, as before. `galaxys_camera` bit 5 (value 32): always so.
  - **Not chosen**: surfaces in full size (seven of 7.5 MB and more); 2560x1920 as a raw picture and our own maker of files (7 MB in one piece, and at least 16 times the work of a small one).
  - **The price**: the photograph is taken about a second after the picture that iOS chose, and zoomed ones stay small.
  - **When to search again** (after run 0205): iOS decides that from a number for the sharpness, which the chip does not give. We make it from the picture and only change it when the picture has become another one. **Not chosen**: a
    number that never changes (the lens would search once and then only at a touch); the raw measure (3 % beside it are enough for iOS, noise alone does that).
  - **Trials from the computer** (after run 0206): a port of the kernel at the cable passes commands on to the chip. Off unless `galaxys_camera` has bit 64, since anybody at the cable could use the camera. **Not chosen**: more ways built into
    the photograph, one booter after the other; each run answers one question only.
  - **The order of a photograph** (run 0207): the preview of the chip goes on, only the capture unit of the phone stops; the lens has to rest. Found by trials from the computer, as every other order fails without a word.
  - **No second search for the same picture** (after run 0208): iOS decides when to search, but for 3 s after a search the driver only pretends to, unless there was a touch or the picture changed.

## D-094 · 2026-12-26 · The start: the program of the modem and the card
- **Problem.** Loading the modem kept the card busy for six seconds in the middle of the start of iOS (journal of 2026-12-26).
- **Decision.** `galaxys_fat.h` follows a file through the table with one sector of it kept, and `readFile` lets others have the card between its pieces. The modem still starts 3 s after the root file system is there.
- **Not chosen**: to start the modem after the first picture. CommCenter would wait longer for it, and the reading would only disturb something else.

## D-095 · 2026-12-26 · A floor for the priority of lockdownd, securityd and launchd
- **Problem.** backboardd and SpringBoard wait for lockdownd at the start, lockdownd for securityd, and both of those for launchd, at the priority of everybody else among sixty services (phone run 0210: ten seconds of waiting, about two of work).
- **Decision.** They get the floor that SpringBoard and backboardd have had. **Not chosen**: a ceiling for the others; one that holds a lock of the file system would then keep everybody waiting.

## D-096 · 2026-12-26 · What was slow on this phone
- **Problem.** The base of the port was made for the HTC HD2, and much of it was only meant to work. At the start the processor is busy without a pause.
- **Decision.** Patch `0032-speed`. Each part has a bit of the boot argument `galaxys_fast` (`osfmk/arm/galaxys_fast.h`); without the argument all are on, so a part can be switched off on the phone without a new kernel.
  - **1, compressed files**: iOS asks for 4 to 32 KB, the file has blocks of 64 KB, and each question unpacked the whole block again. Up to 20 blocks and 12 tables are kept, only for the partition that is never written. `inflate_fast` reads and
    writes words instead of bytes; this part has no switch.
  - **2 and 128, TLB**: up to 32 pages by their address, more than that everything; nothing for a page that was not mapped before. This also repairs entries that stayed (see the journal).
  - **4, the kernel's program** in pages of 64 KB. A Cortex-A8 has 32 entries for code.
  - **16, services**: twelve that nothing waits for sleep in launchd's child, before it becomes the service. They go on 3 s after the first picture, one every 0.4 s; or all at once when the processor is idle; or after 30 s.
    They were nineteen in booter 0212; one of them, `misd`, is asked by SpringBoard (phone run 0212). Now nothing is on the list that SpringBoard or backboardd name.
  - **SpringBoard before backboardd** (0213, no switch): the first backboardd does not stop a SpringBoard that somebody has started already. After a crash of backboardd it still does.
  - **32, the screen**: one line instead of the kernel's messages. A panic is still drawn, and `galaxys_screenlog=1` brings the messages back.
  - **64, the card**: no cleaning of the cache before a read. Memory is write-through, so there is nothing to clean. The one after the read stays.
  - **`cc_fips_test`**: skipped with its own boot argument, `fips_mode=0`. It checks that Apple's cryptography is unchanged, which a certificate asks for; nothing in iOS works differently without it.
- **Not chosen**: entries of the TLB with the number of their process (nG): with 32 entries almost nothing survives a change of the process, and every place that relies on global entries would have to be found.
- **Still open**: memory as write-back instead of write-through, probably the largest gain that is left, but the GPU, the card and the page tables read memory behind the back of the cache; DMA of the card straight to where the data is wanted;
  the tests of the sound, touch panel and card at the start; delays that keep the processor busy.

## D-097 · 2026-12-26 · The GPU driver: less work for each frame, and OpenGL ES 1.1
- **Problem.** The GPU needs about 7 ms for a frame of the interface, the processor about as long to ask for it. The owner wants the driver faster, and as complete as possible.
- **Decision, speed** (patch `0033-gpu-speed`, `patches/sgx/0004`, `um-0002`, `gl-0003`, `userland/gleng`). What was only there to find faults is gone from the normal way or has an argument (`galaxys_watch=1`, bit 16384
  of `galaxys_gl`): checks of the kernel stack, asserts and traces of the driver, an error question after each call. A list of what the GPU was told to draw into replaces the search through all surfaces; an entry has a stamp, so that whoever
  waited for an older picture cannot strike out a newer one. Parameter buffers are kept and only cleared where the last call wrote. Mutexes, thread values and copies of vertices without calls.
- **Decision, OpenGL ES 1.1** (this ends that part of D-058): IMG's second driver, linked separately so that both can use the same names, with a second copy of our glue. **Not chosen**: 1.1 on top of 2.0 with shaders of our own; the driver
  exists and knows the chip.
- **Decision, missing functions**: `gx_more.h` gives them a simple and right answer, not a fast one. The strings of the driver do not name them until the tests have passed on the phone, because programs of iOS choose their way by those strings.
- **DEBUG stays defined** for the parts that share structures with the microkernel; without it the sizes differ.
- **Way back.** `galaxys_gl=0` as before; 1.1 is used by nobody who does not ask for it.

## D-098 · 2026-12-26 · The touch panel and the buttons by interrupts
- **Problem.** The driver of the first days (D-025) looks at the pins of the panel and of the buttons every 10 ms for as long as the phone runs, every 4 ms with a finger down, and reads each message of the chip over I2C while the processor waits: 13 bytes at
  260 kHz, about 0.45 ms (computed, not measured). That is worst when the time is needed most, while a finger moves the picture. The owner suspected as much.
- **Decision** (patch `0034-touch-interrupts`). The chip's line CHG (GPJ0-5) calls while it is low, by the group interrupt of the pins (VIC0, 30). The handler starts the I2C transfer, and the controller (VIC1, 19) calls after each byte; a call does the next
  step and leaves. The thread gets whole messages, those of one look of the chip together. The buttons call at both edges (VIC0, 16). `galaxys_touch_bus.h` has the steps, apart from the driver, so that a host test can run them against a model of the controller.
- **What is left of the timer**: a look every 100 ms; 10 ms after a button moved, for as long as it is not sure; a few ms after a move that was held back because the one before it was less than 14 ms ago (so far such a move waited for the next poll, too).
- **If the interrupts do not come**: the look of the timer finds messages nobody called for, counts them, and after more than 20 of them, if they are more than a quarter of all calls, the driver goes back to polling and says so. A transfer that does not end within 30 ms is dropped.
- **Not chosen**: a faster I2C clock (400 kHz is allowed). Without waiting it would save next to nothing.
- **Way back.** `galaxys_touchirq=0` polls as before.

## D-099 · 2026-12-26 · A program that makes the card from an IPSW and uses all of it
- **Problem.** The image of `make-sdcard.sh` gives the data 834 MiB, whatever the card has, and needs WSL, Docker and a program to write images. The owner asked for a tool: choose the card, choose the IPSW, and the data get the rest.
- **Decision.** `tools/cardmaker/`, plain Python for Windows with a window and a command line. It does itself what other programs did so far: decrypts and unpacks the system image, writes FAT32 and HFS+. `make-sdcard.sh` stays for the lab.
- **Two ways.** *Install* writes a new card: the system as before (`/etc/fstab`, no Setup.app, 32 MiB of room), and a new data partition, case-sensitive as on an iPhone (the one of `make-sdcard.sh` is not). *Enlarge* keeps everything: it plays back
  the journal, which is never empty on a card that comes out of the phone, makes the partition larger, writes a new bitmap behind the old end and the header last. Until the header is written the old volume is as it was.
- **The journal** is read with the checks of `replay_journal` in xnu. If it is damaged before the first complete transaction, the program changes nothing and asks for one more start of the phone, instead of dropping what is in it as the kernel would.
- **Other disks.** Only USB disks that call themselves removable and SD/MMC readers are offered, never the one Windows runs from, and none above 2 TB. The card is looked up again right before writing, its volumes are locked first, and it asks with name and size.
  Enlarging refuses a card whose partitions are not ours. While a new card is written it has no partition table, so a half-written one does not look finished. At the end everything written is read back.
- **Key.** Not included, neither here nor by a link; the user gives it.
- **Way back.** With *Enlarge* a copy of the old data partition can be saved first (`local/backup`, it holds private data). There is no way to make the partition smaller again.

## D-100 · 2026-12-26 · What the phone says it is
- **Problem.** iTunes shows an "iPod touch" without a serial number. iBoot of an iPhone fills in the serial number, the model and the region in the device tree; here they were empty, and the number of the chip was 0x8900.
- **Decision** (patch `0035-identity`). The kernel sets them when it starts: serial number `GTI90000A4S`, model `MC603`, region `LL/A`, chip 0x8930, board 0. That is a black iPhone 4 with 16 GB, the device this iOS is made for.
- **The serial number is made up** and the same on every phone. Apple uses no I and no O in serial numbers, so it is nobody's. The real one of the phone is not used: it is private, and it means nothing to iTunes. The end `A4S` is in libMobileGestalt's list of black iPhones.
- **Left as it is.** The phone number comes from the SIM card, if the owner's number is stored there. The unique device ID is still unknown to iOS (`udid-version` is missing); iTunes goes by the one of the USB descriptor.
  The capacity is that of the data partition, so it is right after D-099.

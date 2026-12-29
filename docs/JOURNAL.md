# Journal

## 2026-12-19 — stage 0

- Path 2 chosen: our own XNU/iOS port to the GT-I9000.
- Target OS: **iOS 6.1.3 build 10B329, iPhone 4 (iPhone3,1 / N90AP), armv7**. See D-001.
- Created: `README.md`, `docs/PLAN.md`, `docs/DECISIONS.md`, `docs/JOURNAL.md`.
- Cloned the reference: `references/xnu-hd2` → `xnu/hd2-source` @ 8137aa25 (2026-10-08), looked at
  the `xnu/hd2-genericbooter` branch @ 36b5da2a (it has `BOOT-HANDOFF.md`).
- Downloaded mainline DTS: `references/linux-s5pv210/{s5pv210-galaxys.dts,s5pv210-aries.dtsi,s5pv210.dtsi}`.
  Confirmed from them: UART2 `0xe2900800`, stdout-path uart2; VIC interrupts; 464 MB of memory in total;
  panel `s6e63m0`; touch `atmel,maxtouch` 0x4a; microSD on sdhci2 (CD GPH3_4); Wi-Fi on sdhci1.
- Looked at the xnu-hd2 `README.md` and `SOURCE-AUDIT.md`: the repository is source-only; the build needs
  an external Darwin/Mach-O ARM toolchain, generated headers and a target configuration;
  the audit does not confirm a build/boot.
- Read the `README.md` of iOS-on-iPod-nano and `xnu-hd2`: the nano port uses the XNU line from xnu-hd2,
  an iOS 4 era kernel, LZ4 compression, reuses the MBX Lite driver; the HD2 port ran the iOS 7
  iPhone 4 userland (per the author's tweet).

**Next:** study `pe_qsd8250_leo.c` / the board files; find or build a toolchain and a target config
for a reproducible HD2 kernel build.

## 2026-12-19 — plan revision

- Found `pe_s5l8930x.c` (Apple A4) in `xnu-hd2`: the same Samsung UART and 4 PL192 VICs as the
  S5PV210. Adopted as the template for M2/M3: D-004.
- Fixed mistakes: the display is FIMD → parallel RGB + SPI panel control (not MIPI-DSI);
  the S5PV210 has no MCT (PWM timers + System Timer); recomputed the UI scaling in M7
  (320×480 pt × 1.5 = 480×720 px on 480×800).
- Added to the plan M1.5 (handoff U-Boot → XNU) and M5.5 (GPU investigation:
  SGX540 vs the iPhone 4 SGX535); the GPU is raised to the main risk. M1 gets a fallback toolchain path.
- The project root is under git; `references/xnu-hd2/` and Apple files are excluded via `.gitignore`.

## 2026-12-19 — detailed plan for the executor

- Studied the xnu-hd2 tree: Darwin 13.0.0 (the iOS 6 line); the entry contract (`boot_args` in r0,
  one contiguous RAM region, `deviceTreeP` is a VA); `locore.s` hard-codes the UART at `0x7f600000`; Leo requires
  a 128-byte handoff in `/chosen` (we do not copy it); 54 files with `QSD8250_LEO`; there is a lab target
  ARMPBA8 with `IOS7Lab*` drivers.
- Found the documented build path (the darwin-on-arm wiki: Linux, darwin-sdk, clang-3.4, QEMU
  realview-pb-a8, GenericBooter, image3maker, dtc-AppleDeviceTree).
- U-Boot aries: `s5p_aries_defconfig`, flashed into KERNEL, boots from SD, brings up the display.
- Took the addresses and interrupts of the S5PV210 blocks from the mainline DTS (table in PLAN 0.4).
- PLAN.md rewritten as a specification: milestones M0.5–M9, criteria, [HUMAN]/[DECISION]; added AGENTS.md,
  D-005 (QEMU lab), D-006 (boot chain). Fixed the storage description (OneNAND vs moviNAND).

## 2026-12-19 — M1: toolchain, kernel build, boot in QEMU

- Owner: no UART jig → the plan is redone for debugging via the screen, RAM log → microSD,
  USB mass storage/fastboot in U-Boot (D-007, PLAN M0.5).
- Environment: WSL2 Ubuntu 24.04 + Docker inside WSL; image `galaxys-darwin-toolchain`
  (Ubuntu 14.04, clang-3.4, darwin-sdk/cctools 895). Pitfalls and fixes: `docs/build.md`.
- Built the darwin-on-arm/xnu `armpba8` reference → `Mach-O armv7 executable`.
- xnu-hd2: the export is incomplete for building: CRLF (Windows clone), lost exec bits, no
  `IOKit/storage` Makefile, `#` notices in C/yacc, the nokextd barrier only for LEO, 5 includes by
  bare name, HD2 files missing from `files.arm`, no `leo_scanout_row.c` and 5 diagnostic functions.
  All closed by 5 patches (`patches/`), the `references/` sources were not modified.
- Built: `hd2 armpba8`, `hd2 qsd8250_leo` (the HD2 code compiles and links with our toolchain;
  the LEO kernel was not run and will not be: our SoC is different).
- **QEMU realview-pb-a8: the xnu-hd2 kernel (ARMPBA8) boots into the darwin-on-arm ramdisk userland**:
  Darwin 13.0.0, `BSD root: md0`, `launchd[1] has started up`, fsck_hfs, getty
  (`docs/logs/m1-qemu-armpba8.txt`). There is no `login:` prompt on the serial console (getty is on
  another tty); unimportant for what follows.
- Finding: the HD2 renders iOS in a 320×533 pt mode and scales ×1.5 → 480×800: the mode for us.

**Next:** M2.4: audit of the `QSD8250_LEO` blocks (iOS 7 adapters vs iOS 6); M3: needs the IPSW
`iPhone3,1_6.1.3_10B329_Restore.ipsw` from the owner (in `local/ipsw/`); M0.5: phone check.

## 2026-12-19 — M3 start: iOS 6.1.3 rootfs; the phone

- Owner: the phone is a GT-I9000 with **CyanogenMod 7.2** (has root), no microSD inserted yet; the IPSW
  `iPhone3,1_6.1.3_10B329_Restore.ipsw` is in `local/ipsw/`, SHA1 `f8c53328…eb23` matches the
  official one (api.ipsw.me, URL secure-appldnld.apple.com).
- 10B329 iPhone3,1 keys (codename **BrightonMaps**, not Innsbruck) from The Apple Wiki,
  saved in `local/keys/` (not in git).
- Image `galaxys-ipsw-tools` (xpwn: dmg, xpwntool, hfsplus): `tools/build-ipsw-image.sh`.
- `tools/extract-rootfs.sh`: rootfs → HFS+ 1.27 GB (iOS 6.1.3 10B329, dyld_shared_cache_armv7,
  165 LaunchDaemons, `IMGSGX535GLDriver.bundle`), DeviceTree N90AP (Apple flat DT), restore ramdisk,
  kernelcache → `Mach-O armv7` (our own decompressor `tools/img3_lzss.py`; the stream is 35 bytes short and
  adler32 does not match: probably the unencrypted img3 tail gets corrupted by decryption; irrelevant for analysing
  kexts, but keep it in mind). Everything is in `/root/galaxys-work/apple/10B329-n90` (WSL, outside git).
- `docs/hw/backup.md`: EFS backup over adb (read-only): waits for the phone to be connected.

**Next:** M3.3–M3.4: the lab rootfs on PL181 (SD in QEMU) and booting the iOS 6 `launchd` with the ARMPBA8 kernel;
the EFS backup once the owner connects the phone.

## 2026-12-19 — EFS backup, phone reconnaissance

- Connected over adb: `CyanogenMod-7.2.0-galaxysmtd`, kernel 2.6.35.14,
  `console=ttySAC2,115200`. adb shell is root right away.
- **MTD layout** (not BML): OneNAND mtd0 boot 7.5 MB, mtd1 recovery, mtd2 system, mtd3 cache,
  mtd4 efs 12.8 MB, mtd5 radio, mtd6 datadata, mtd7 reservoir; moviNAND 8 GB (`mmcblk0`: p1 5.9 GB
  "sdcard", p2 1.9 GB /data). Linux sees ≈ 338 MB of RAM. No external microSD.
- Backup (read-only): `tar /efs`, `tar /radio`, plus the CM 7.2 zip and the JVT radio from the phone →
  `local/backup/`, hashes in `docs/hw/backup-hashes.txt`, md5 of `nv_data.bin` checked against the phone.
  Raw MTD images could not be taken (I/O error; nanddump without a limit was stopped, the file deleted).
- **Important for M0.5:** U-Boot aries and `heimdall --KERNEL` must be checked against the CM7 MTD layout
  (PIT/partitioning after the switch to MTD). The owner must flash nothing before this check.

**Next:** M3.3–M3.4: the iOS 6 rootfs in QEMU.

## 2026-12-19 — M3: iOS 6.1.3 launchd starts in QEMU

**Result (ran in QEMU, not on the phone):** the xnu-hd2 ARMPBA8 kernel mounts the original 10B329 rootfs
from the emulated SD (PL181), `launchd[1] has started up`, fsck of both partitions, mount of `/` and
`/private/var`, then launchd starts 47 processes: configd, syslogd, lockdownd, mediaserverd,
powerd, keybagd, locationd, wifid, BTServer, mDNSResponder, … and last `backboardd`.
Log: `docs/logs/m3-qemu-ios6.txt`, table: `docs/userland/daemons.md`, decisions: D-008.

The path (each step: an observed error → cause → fix):
1. SD image: MBR, disk0s1 = the rootfs as is, disk0s2 = `/private/var` (`tools/make-labroot.sh`).
   xpwn failed on compressed files and lost owners → `tools/hfs_tree_tar.py` + `hdutil untar`,
   an xpwn `readlink` patch. Two 10/8-byte compressed files in var (`.forward`, `SweepStore`) are empty.
2. The HD2 PL181 driver is enabled by `ios7lab_sdroot=1`; with `rd=disk0s1` the root is mounted.
3. `exec /sbin/launchd errno 45`: decmpfs type 4 is not registered → **patch 0005**, our own
   implementation of the type 3/4 zlib decompressors in the kernel.
4. dyld: data abort at `0xffff1020` → the iOS 6 commpage at `0xffff1000` → **patch 0006** (alias).
5. dyld: `dyld_fatal_error` → **patch 0007** prints the message: "throwf, out of memory" (the
   `mach_vm_allocate` ABI) → `ios7lab_vmabi=1`; then "Library not loaded: libbsm": the shared cache was not
   accepted.
6. **Patch 0008** (tracing) showed: map OK, slide EFAULT; not a single page of the region can be read,
   `vm_fault=KERN_INVALID_ADDRESS`: the region did not enter the task map: the iOS 7 layout
   (`0x2c000000`) overlaps the iOS 6 dyld (`0x2fe00000`) → **patch 0009**, boot-arg
   `galaxys_ios6=1`. After that the slide is OK and the userland runs.

Kernel: sha256 `dca2fe9b…8280` (`docs/logs/m1-kernels.sha256`).

**Not checked:** what the daemons do after exec (some probably crash/wait for hardware); the log
output stopped at the start of `backboardd`; a 10-minute run is in progress. Patches 0007/0008 are
lab diagnostics and do not go to the phone (or only behind a flag).

**Next:** analyse the long run and `backboardd`; M2 (the S5PV210_GALAXYS target).

**Addendum (600-second run):** **SpringBoard** was launched (exec OK), 61 process launches in total;
`powerd` dies on an undefined instruction in the shared cache, `mediaserverd` on a data execution
denial; after ~8 minutes a kernel panic with no text in the log
(`docs/logs/m3-qemu-ios6-long.txt`, analysis in `docs/userland/daemons.md`).

## 2026-12-19 — analysis of the panic and `powerd` (D-009)

**Done.** Lab runs with `debug=0x8`; patch 0007 extended with the user thread stack
and a kernel prefetch abort dump.
- The panic without text = a hang in KDP: `ReportCrash` → `stack_snapshot` → `bkpt`, return to the same
  `bkpt`. **Patch 0010**: continue after the `bkpt`; along the way fixed a broken `__abort_count`
  (it caused "recursive abort") and the return from a kernel prefetch abort (it corrupted the SVC `sp` → stack protector).
- Next an assert `wired_count >= 1` in pmap (`launchd`) → **patch 0011** (clamp at zero,
  a workaround; the real cause is recorded in D-009).
- `powerd`: a deliberate CF trap in `_CFBasicHashAddValue` from `IOPMCopyPowerProfiles`: the IOPM
  answer differs from an iPhone; the kernel has nothing to do with it.
- `tools/run-lab-qemu.sh`: auto-stop by `STOP_RE`/`STOP_DELAY`.

**Checked (ran in QEMU):** ~17 minutes without a panic, 82 process launches, the stack snapshot
is handled (`docs/logs/m3-qemu-ios6-stable.txt`). Kernel hash: `docs/logs/m1-kernels.sha256`.

**Does not work:** `powerd` (in a loop), `mediaserverd`, `mDNSResponder`, `imagent`.

**Next:** a test service for a quick `stack_snapshot` check; IOPM properties for `powerd`;
M2 (the S5PV210_GALAXYS target).

## 2026-12-19 — M2: the S5PV210_GALAXYS target builds

**Done.** Patches 0012 (target registration, ARMPBA8 inheritance, RealView exclusion,
identity map of the UART `0xE2900000` in locore), 0013 (`pe_s5pv210_galaxys.c/.h`,
`galaxys_s5pv210_timer.c`; sources in `work/galaxys/`), 0014 (`isb` for a real A8).
`tools/mkpatch.py` handles new files. Platform block audit: `docs/ios7-compat-audit.md`, D-010.

**Checked (built, not run):** `build-kernel.sh hd2 debug s5pv210_galaxys` →
`mach_kernel` Mach-O armv7, `__TEXT` vmaddr `0x80001000`, no RealView symbols, `GalaxyS_*` present;
sha256 `ec78888f…abada` (`docs/logs/m1-kernels.sha256`). The ARMPBA8 build with patches 0001–0014
passes; for ARMPBA8 only preprocessor conditions changed, the QEMU run was not repeated.

**Not checked:** everything about the hardware: the PWM/VIC/UART/clock registers were checked against the Linux
DTS and memory of the TRM, not against the TRM itself (marked "TRM" in `pe_s5pv210_galaxys.h`). Running happens only
on the phone (M4/M5).

**Next:** M0.5: build U-Boot aries and check it against the CM7 MTD; M4: the booter (boot_args: physBase
`0x40000000`, memSize 384 MiB, Video from the U-Boot FIMD, zeroed TTB, boot-args
`ios7lab_vmabi=1 galaxys_ios6=1 -v -galaxys-kprintf-fb`).

## 2026-12-19 — M0.5: U-Boot aries built; M4: booter built (not run on the phone)

**Done.**
- Checked against the phone's layout: the MTD table was extracted from the CM7 galaxysmtd kernel (EFS
  `0x1D880000–0x1E500000`). The stock U-Boot aries is dangerous for it (UBI over EFS, env in OneNAND,
  Update SPL) → our own safe build (D-011): `tools/build-uboot.sh`, `tools/uboot/`.
  `u-boot.bin` 429 760 bytes, sha256 `2911fb03…dff4ef`; the option/menu string check passed.
- Booter: GenericBooter + the Galaxy S board (`booter/plat-galaxys`, `booter/apply_galaxys.py`),
  DeviceTree `booter/devicetree/galaxys.dtsi`, built by `tools/build-booter.sh` →
  `booter.bin` / `booter-dry.bin` (9.1 MB each: S5PV210_GALAXYS kernel + 5.7 KB DT + empty ramdisk).
  Checked statically: `_start` = `0x32000000`, `.mach` embedded, size < 32 MiB.
- Files for the owner: `local/flash/` (+SHA256SUMS), instructions in `docs/hw/uboot.md`.

**How it was checked:** only the build and `nm/objdump`. There is no QEMU model of the S5PV210: neither U-Boot nor the booter
were run.

**Not done / risks:** the U-Boot menu buttons are unchecked; whether the RAM log survives a reboot is
unknown; the iOS ramdisk does not fit in the booter image (D-011).

**Next:** the owner flashes U-Boot into KERNEL, XNU probe, dry-run booter (photo, xnulog.bin);
then the real booter and analysis of the first kernel messages (M5).

## 2026-12-19 — heimdall talks to the phone

- heimdall 1.4.0 for Windows (`local/tools/heimdall/`, zip sha256 `5a117709…5787173a`); the owner
  installed WinUSB via Zadig on `04E8:6601` (Download mode).
- `heimdall download-pit --no-reboot`: the session passed, the PIT is saved in `local/backup/i9000.pit`
  (hash in `docs/hw/backup-hashes.txt`). The standard I9000 PIT (13 entries): KERNEL is 30 blocks of
  256 KiB, start = (1+1+40+5+5+20)·256 KiB = `0x1200000`, size `0x780000`: matches
  U-Boot aries' `ONENAND_U_BOOT_OFFS` and the slot from D-011. Nothing was written to the phone.

## 2026-12-19 — the owner flashed U-Boot into KERNEL

- Owner: `heimdall flash --KERNEL local/flash/u-boot.bin --no-reboot`. The first attempt gave
  "Protocol initialisation failed" (a second heimdall session without restarting the phone), the retry gave
  "KERNEL upload successful". Only KERNEL was written (`u-boot.bin` sha256 `2911fb03…dff4ef`).
- Next: first U-Boot start, the menu, XNU probe, dry-run booter.

## 2026-12-19 — first run of U-Boot and the booter (dry run) on the phone

**Ran on the phone.** U-Boot started and ran "XNU boot" on timeout; the booter (dry run)
ran to the end: the kernel laid out from `0x40001000`, DeviceTree and boot_args assembled, stop at
checkpoint 3.

**Problems.**
- The U-Boot menu buttons are not read (volume/Power). Cause not found (stdin
  `serial,gpio-keys`, the gpio-keys driver is in the image). Workaround: the default item itself saves
  the previous RAM log, register dumps and the button GPIOs (`gph.bin`) to SD and shows `coninfo`.
  U-Boot v2: sha256 `9ef3f693…6b49ccf79b`.
- Colours: white → purple, blue → red, yellow → blue, green gone = R↔B swapped and no G:
  U-Boot left HAWSWP set in WINCON0 (for 565). The booter now clears bits [18:15] and sets WSWP,
  as Linux s3c-fb does for 32 bpp.

**Next:** reflash U-Boot v2 into KERNEL, the real booter on SD (jump into XNU), a screen photo;
files from SD (`gph.bin`, `fimd.bin`, `xnulog-prev.bin`) into `docs/hw/logs/`.

## 2026-12-19 — U-Boot v2: boot loop, fixed in v3

**Ran on the phone (seen on the owner's video).**
- `coninfo`: only `serial` (stdin) and `vidconsole`: **there is no gpio-keys device**, hence the dead
  buttons. The buttons are described only in the `s5pc1xx-galaxys` DT; which DT `guess_board()` picked, v3
  prints `fdtfile`.
- `fatwrite` into `galaxys/…` → "FAT: illegal filename": U-Boot 2018.09 cannot write into subdirectories
  (reading `galaxys/booter.bin` works though).
- `data abort` (r7=`f2000000`) on `cp.l 0xf2000000 … 0x10`: reading the write-only PL192 registers
  (INTENCLEAR and onwards) gives a bus error → reset → the menu again → boot loop. The booter did not run.
  The kernel reads only IRQSTATUS from the VIC, so it is unaffected.

**v3:** files go to the card root (`galaxys-*.bin`), the VIC is read only at `+0x00..+0x10`, GPH only
CON/DAT/PUD, the board DT is printed. sha256 `08fd4149…6d8c526a`. Not yet run on the phone.

## 2026-12-19 — U-Boot v3 on the phone: boot loop again; v4 + a hardware probe in the booter

**Ran on the phone (seen on video).** The files
`galaxys-{fimd,clock,pwm}.bin` were written (`docs/hw/logs/probe-1/`); after "writing
galaxys-pwm.bin" (followed by `cp.l 0xf2000000 … 5`) the screen goes dark, and after ~13 s there is a cold restart.
`board DT: s5pv210-aries.dtb`: `guess_board()` did not recognise the I9000 → no gpio-keys.

**Dumps.** FIMD: 480×800 RGB565, U-Boot's buffer at `0x4CB00000` (inside XNU RAM), stride 960,
WINCON0 `0x00010015` (HAWSWP, confirming the colour analysis). APLL 800 MHz, MPLL 667 MHz,
PCLK_PSYS 66.7 MHz (= the kernel timer's fallback). PWM: U-Boot runs timer 4 (prescaler1 16, 1/4).

**v4:** VIC/GPIO removed from the auto-save; `guess_board()` is forced to BOARD_GALAXYS (patch
0003). sha256 `3900b149…0c73a46d29`.
**Booter:** `galaxys_probe_hw()`: its own vectors (VBAR), reads with undef/data abort trapping:
SCR (Secure/Non-secure), NSACR, VIC0–3 IRQSTATUS/INTENABLE/PERIPHID, TZIC0, TZPC0, GPH2/3, PWM,
UART2, CHIPID; the dry run repeats the report at the end on a clean screen. Question: is the VIC reachable from
the current CPU mode? The kernel interrupt driver depends on it.

## 2026-12-19 — U-Boot v4 + booter probe on the phone: the VIC is reachable, the CPU is Secure

**Ran on the phone (seen on a photo).** U-Boot v4 no longer
crashes, the dry-run booter reached the end. Colours fixed (the dry-run bar is purple, as intended).
- `cpsr 600001d3` (SVC, IRQ/FIQ disabled), U-Boot VBAR `4ca72000`, ID_PFR1 `00000011`.
- **SCR = 0 → Secure world** (NS=0): TrustZone does not get in the way, the kernel runs Secure.
- All 22 reads (VIC0–3 IRQSTATUS/INTENABLE/PERIPHID, TZIC0, TZPC0, GPH2/3, PWM, UART2, CHIPID)
  **passed without an abort** with the MMU off. So U-Boot's crash on the VIC is a U-Boot peculiarity
  (probably its MMU/attribute tables), not the hardware; the VIC is reachable for the kernel.
- The values were not printed: GenericBooter's mini-printf does not know `%-14s` (arguments shifted).
  Fixed to `%s`.

**Next:** the real booter on SD (jump into XNU), a video of the screen.
- Owner: **the U-Boot menu buttons now work**: the cause was `guess_board()` (it picked the aries DT
  without gpio-keys); forcing BOARD_GALAXYS (patch 0003) fixed it.

## 2026-12-19 — FIRST XNU RUN ON THE PHONE: the kernel reached the wait for the root disk

**Ran on the phone** (U-Boot v4 → booter `77fc9b49…` → mach_kernel S5PV210_GALAXYS).
The kernel console is on the screen (`-galaxys-kprintf-fb`),
colours correct. Last lines: `mbinit: done [24 MB total pool size, (16/8) split]`,
`bsd_autoconf: calling kminit`, `lo0/gif0/stf0: attached`,
`Added memory device md0/rmd0 … for 0x1000` (an empty 4 KB placeholder ramdisk),
`Waiting on <dict>…IOProviderClass IOMedia…Content Apple_HFS…`: waiting for the root.

**What this proves:** the kernel MMU/VM over 384 MiB from `0x40000000`, exceptions, timebase/tick
(PWM3/PWM4, otherwise it would not reach BSD), the VIC, the framebuffer from boot_args, the IOKit platform
(AppleARMPE from the DeviceTree), BSD init all work on the hardware. The M5 criterion (console/timer/IRQ) is
met by the screen; the kernel RAM log is not written yet.

**Does not work / next:** no root: the ramdisk is empty, there is no SD driver. Options: (1) a real
24 MiB ramdisk: it does not fit in 32 MiB with the booter loaded at `0x32000000`, it needs to load lower
(`0x30800000`, up to 56 MiB) → U-Boot v5; (2) an SDHCI driver (M6).

## 2026-12-19 — U-Boot v5 + booter with the darwin-on-arm ramdisk (D-012), built

- QEMU (ARMPBA8 lab kernel, `rd=md0 debug=0x8 serial=3 -v`): `BSD root: md0`,
  `launchd[1] has started up`, fsck: the ramdisk works.
- The booter is linked at `0x30800000`; U-Boot v5 loads it there (`146b65a9…f4b204b6`).
  The command line now goes through a generated `bootargs.h` (spaces broke `make -D`).
  `RAMDISK=darwin tools/build-booter.sh` → booter.bin 34.3 MB (`b6f2fea9…bb01773f18a`),
  cmdline `rd=md0 -v debug=0x8 serial=3 -galaxys-kprintf-fb` checked with `strings`.
- The S5PV210_GALAXYS kernel with this ramdisk has not been run (in QEMU only ARMPBA8).

## 2026-12-19 — Darwin userland on the phone: launchd started, stuck at sysctl

**Ran on the phone** (U-Boot v5, booter `b6f2fea9…`, darwin-on-arm ramdisk, `rd=md0`), the owner's
video:
`launchd[1] has started up`, `Verbose boot, will log to /dev/console`, `posix_spawn … /bin/launchctl`,
`lo0: attached v2 protocol`, rc: "Welcome to Darwin/BSD on ARM platforms", "Tuning kernel
parameters", `exec_mach_imgact` (the first `sysctl`), and then the screen is frozen for 30+ s. In QEMU it continues with
"Setting hostname", fsck.

**Hypothesis:** the PWM4 tick interrupts do not arrive (the timebase does run: `absolute_time`
grows), so a process with a timeout never wakes up. **Diagnostics (patch 0013 updated):**
a 16×16 square in the top right corner changes colour every 250 ticks (`GalaxyS_heartbeat`), the kernel log
is appended to the RAM log at `0x34F00000` after the booter's log. Kernel `25c6c5ee…`, booter `be2053ca…`.

## 2026-12-19 — Darwin on the Galaxy S reached `login:`

**Ran on the phone** (U-Boot v5, booter `be2053ca…`, kernel `25c6c5ee…`, darwin-on-arm ramdisk),
photo: rc got past "Tuning kernel parameters",
fsck_hfs on `/dev/rmd0` (the first pass `EXITED WITH SIGNAL 8`, the safe fsck "The volume sysroot
appears to be OK", as in QEMU), `posix_spawn /usr/libexec/getty`, and on the screen
**`Darwin/BSD (iPhone) (console)` / `login:`**. The heartbeat square in the top right corner is visible:
tick interrupts arrive.

**About the earlier "stall":** it did not repeat with this build; the only kernel differences are the heartbeat and the RAM log,
which do not affect scheduling. Most likely the earlier run was simply slow (the video ended
after ~30 s of no movement); not proven.

**Does not work:** no input (neither a keyboard nor button/touch drivers in the kernel), so `login:` cannot
be used. Next: input (GPIO buttons / I2C touch) or SDHCI (M6, the iOS root on microSD).

## 2026-12-19 — M6: microSD driver (SDHCI2) built, a read test prepared

- `work/galaxys/GalaxySSDHCI.cpp` + patch 0015, registration/enabling in the updated 0012 (D-013).
  A self-test at startup: prints the SDHCI version/registers, card type and size, reads the MBR and the partition
  table (`[galaxys-sd] …`). Read-only by default.
- The S5PV210_GALAXYS kernel builds (`1347ba1e…`); booter with the darwin ramdisk `592755f2…`.
  The ARMPBA8 build was not repeated after the 0012 change.
- **Not run on the phone.** Expected on the screen: `[galaxys-sd]` lines between the IOKit messages
  and `BSD root: md0`, then the same `login:`.

## 2026-12-19 — M6: first run of the driver on the phone (video IMG_2127)

- **Ran on the phone.** The driver started: `SDHCI2 version 2401 … present 01fa0000 clk 020x …
  cd-gpio low (card)`. PRESENT bit16 = 0: the controller's card-detect is not wired (CD goes through a GPIO).
- `card init error` (the code is unreadable in the video; rca is non-zero → the card answered CMD3).
  Probable cause: waiting for "transfer complete" after R1b (CMD7), which the Samsung SDHCI does not provide
  (Linux: `SDHCI_QUIRK_NO_BUSY_IRQ`).
- Then a panic in bsd_init: `Attempting to use a recover routine on a kernel map thread`, a data abort in
  `mcache_free` ← `m_free` ← `kev_post_msg` ← `iptap_init`. Without the driver the same boot reached
  `login:`. Suspicion: freeing the IOMemoryMap of the registers/buffer after a failed start.
- Fixed: R1b polls DAT0 in PRESENT; on failure resources are not freed; the step, status
  and CONTROL2/3/4 are printed. Kernel `411d587c…`, booter `27108796…`. Not run.

## 2026-12-19 — M6: the microSD is read from XNU on the phone

- **Ran on the phone** (booter `27108796…`). Log from RAM (U-Boot → Dump RAM log works):
  `docs/hw/logs/m6-sdhci-run2-xnulog.txt`.
  - U-Boot left: CONTROL2 `c00f4120`, CONTROL3 `00008080`, CONTROL4 `00030000`, CLK `020f`
    (divider /4), HOST `0e02` (4 bit, normal speed, 3.3 V power), CAPS `05e80080`.
  - Card: SDHC, 61 132 800 sectors (29 850 MiB), MBR 55aa, partition 1 type 0c (FAT32 LBA) at 2048.
    A CMD17 read at U-Boot's divider passed. READ-ONLY mode.
- The R1b fix (DAT0 polling) worked: init reached the end. No panic, boot to `login:`.
- The RAM log survives a reboot via Power, so a video is no longer required.
- Not checked: multi-block reads (CMD18) and reading IOMedia/partitions through IOKit (not visible in the log),
  writes.

## 2026-12-19 — M6: the iOS 6 microSD image (root disk0s2), checked in QEMU

- `tools/make-sdcard.sh` (D-014): p1 FAT32 256 MiB with the booters, p2 rootfs (fstab → disk0s2/disk0s3),
  p3 /private/var. Image `cd961d00…` → `local/flash/sdcard-ios6/`. fsck_hfs (Linux) on the rootfs is OK
  (after copying the alternate VHB, which `hdutil grow` does not write).
- Driver: writes only inside MBR partitions of type 0xAF (protects the FAT32). Kernel `bee279b7…`.
  Booter `1cb8ddfe…` (`rd=disk0s2 galaxys_sd_rw=1 … galaxys_ios6=1`), fallback `booter-ramdisk.bin`
  `7eb6a578…`. dosfstools/mtools/fdisk added to the ipsw-tools Docker image.
- **Ran in QEMU** (ARMPBA8 lab kernel + PL181, the same image padded to 4 GiB):
  `BSD root: disk0s2`, `/dev/disk0s2 on / (hfs, read-only)`, `/dev/disk0s3 on /private/var`,
  launchd starts services (installd, lskdd, mstreamd…). Log `docs/logs/m6-qemu-sdcard-disk0s2.log`.
- Not run on the phone; GalaxySSDHCI writes (CMD24/25) are unchecked on the hardware.

## 2026-12-19 — M6: iOS 6.1.3 boots from microSD on the phone

- **Ran on the phone**, image `cd961d00…`, booter `1cb8ddfe…`. Log from RAM:
  `docs/hw/logs/m6-ios6-sdroot-run1-xnulog.txt`.
  - The driver sees the image's MBR (p1 0c, p2/p3 af → writable), the card is read-write.
  - `BSD root: disk0s2`; `/dev/disk0s2 on / (hfs, read-only, journaled)`; `/dev/disk0s3 on /private/var`.
  - launchd starts services (UserEventAgent, wifid, awdd, timed, misd, backboardd, mDNSResponder, imagent…).
  - Not a single `[galaxys-sd] read/write … failed` error. Writes to /private/var happened (syslog.pid, utmpx),
    but whether the data reached the card correctly is not yet checked (fsck on the next boot will show).
  - HFS: the root has 4095 free blocks ("Very Low Disk"); the root is read-only, not critical.
- Crash loops (launchd restarts them): `powerd`: EXC_BAD_INSTRUCTION in CF (as in QEMU, D-009);
  **`syslogd`: EXC_BAD_ACCESS** (translation fault at a 1 MiB boundary, pc 0x39a8ed74 in libsystem,
  r3=0x01010101, looks like strlen/memchr past the end of a buffer). syslogd does not crash in QEMU. The system
  calls before the crash (the first 32) match QEMU. Cause not found.
- Also in a loop: mDNSResponder, imagent, backboardd (as in QEMU).
- Numbering: per PLAN this is **M7** (M6 is the display); the entries above saying "M6" belong to M7. Log → `docs/logs/m7-userland.txt`.

## 2026-12-19 — syslogd on the phone: strlen on an unmapped pointer; M6: the screen for iOS

- **syslogd crash** (log `docs/logs/m7-userland.txt`). The shared cache slide on the phone is 0x873000
  (`shared_region map … slide=`). pc 0x39a8ed74 → `_strlen+0x1c` (libsystem_c); the caller is a
  libsystem_c function `(msg, key, value, op)` with a limit of 800 (ASL). `strlen(value)` crashes on the first word:
  r6 = the pointer = the fault address (page aligned: 0x02700000, 0x00fe6000…). Hypothesis: the OOL buffer
  of the ASL message (id 118) received by syslogd is not mapped. Receiving id 118 (ASLIPC) is the same on
  the phone and in QEMU. Patch **0016**: on a fatal data abort print the vm_fault code, the map entry at the address,
  and the frame chain. To be analysed from the next log.
  `powerd` = `CoreFoundation+0x65d4` (as in D-009).
- **M6 stage B** (D-015): `IOS7LabDisplay` + the `GalaxySLabDisplay.h` adapter; iOS sees 640×960,
  presentation scales 3/4 onto the panel as 480×720 (40 px margins). Builds. The ARMPBA8 lab kernel
  was rebuilt after the 0012/0015 changes; **in QEMU** backboardd still gets the surface
  (`surface lookup id=1`): no regression. Not run on the phone.
- Kernel `8ea9b030…`, booter `08ffa229…` → `local/flash/sdcard-ios6/booter-sdroot.bin`.

## 2026-12-19 — M6 on the phone, run 1 (log `m6-display-run1-xnulog.txt`)

- **Ran on the phone.** `galaxys display: … pool phys 41639000 size 28348416`; AppleCLCD/IOSurfaceRoot
  registered; backboardd opened the framebuffer and got the main surface (`surface lookup id=1`).
  Then SpringBoard, lockbot, DataMigrator started. No frame (`iOS display: first frame`).
- Stuck at: IOSurface selector 0 (create from a dictionary, 366 bytes) → `kIOReturnUnsupported`: the lab
  driver accepts only the byte-for-byte XML from iOS 7. Added dictionary parsing for the phone
  (IOSurfaceWidth/Height/PixelFormat/BytesPerElement/BytesPerRow/AllocSize), printing the request.
- `Data/Stack execution not permitted: backboardd … rw` (in QEMU the same happens to mediaserverd): not analysed yet.
- **syslogd did not crash in this run** (not a single `galaxys fault`). The crash was intermittent.
- powerd in a loop (as before). Kernel `38d0d1bc…`.

## 2026-12-19 — M6 run 2: a hang right after `launchctl` (twice)

- **Ran on the phone** (kernel `38d0d1bc…`). Twice in a row: after `spawn … path=/bin/launchctl`, silence,
  the heartbeat square does not change (no ticks → the CPU is stuck with interrupts off or the bus hangs).
  Log `docs/hw/logs/m6-display-run2-hang-xnulog.txt`.
  The SD driver and the screen initialised as before; slide 0x2a1b000 (photo: 0x732000).
- The new kernel code (IOSurface dictionary parsing) does not run that early. Previous boots got past this
  stage; the previous run wrote a lot to the card (the driver's first big write).
  Hypothesis: the card contents were corrupted by the write. Check: dump the start of the card
  (`tools/windows/dump-sdcard.ps1`, read-only) and compare with the image.
- Owner: after the card was taken out of the PC and put back, the same card and the same booter got
  past `launchctl`. The card contents did not change between the hangs and the successful boot →
  the "write corrupted the card" hypothesis is unlikely; the hang is intermittent (the third case after the
  ramdisk sysctl one and the two at launchctl). The card was not dumped. `tools/windows/dump-sdcard.ps1`
  (read-only, tested on a file in PowerShell 5.1) is kept for the future.

## 2026-12-19 — M6 run 3: a panic on an unaligned access from a process; patch 0017

- **Ran on the phone** (kernel `38d0d1bc…`, slide 0x2bb9000). Reached SpringBoard (surface id=1
  obtained), then `Fatal exception: sleh_abort: alignment fault` in **user mode**:
  pc 0x33c24202 = CoreFoundation `CFEqual` (`ldrd r0,r1,[r5]`), r5 = far = 0x4202a05f (a garbage
  CF pointer). The kernel panics on any alignment fault instead of giving the process
  EXC_BAD_ACCESS. Then `Debugger()` executes a `bkpt` → a debug-event prefetch abort with
  `__abort_count=1` → `recursive abort` in a loop (the screen fills with repeats, the first panic scrolled away).
  Log `docs/hw/logs/m6-display-run3-xnulog.txt`.
- Patch `0017-galaxys-user-alignment-fault.patch` (GALAXYS only, on top of 0007/0010/0016):
  an alignment fault from user mode → `doexception(EXC_BAD_ACCESS, EXC_ARM_DA_ALIGN, far)` + a line
  `galaxys: <proc>[pid]: user alignment fault …`; a `bkpt` from Debugger during a fatal abort
  is stepped over (the report stays on the screen, then Halt). Built: kernel `b1b32354…`,
  booter-sdroot `2f997a3c…`. Not yet run on the phone. Which process passed garbage to CFEqual
  will show in the new line.

## 2026-12-19 — M6 run 4: 0017 works; a pageout panic on a "slid" page; patch 0018

- **Ran on the phone** (kernel `b1b32354…`). The kernel no longer dies on process faults: powerd
  gets EXC_BAD_INSTRUCTION in CoreFoundation and restarts (as in D-009), the system carries on.
- backboardd: main surface id=1, `surface open`, then
  `Data/Stack execution not permitted: backboardd[pid 39] at 0x29f3000, rw` (mediaserverd had the same
  in QEMU too). No selector 0 request (create a surface from a dictionary) in this run. SpringBoard
  was stopped by launchd and started again.
- After ~247 s: `panic: slid page … not allowed on this path dirty=1 slid=1 off=0xa676000`
  (`vm_pageout_iothread_continue`). On the phone (384 MiB) memory ran short for the first time, and `vm_pageout_scan`
  sent a "dirty" page of the shared cache object (the dyld_shared_cache file, onto which the
  slide is applied) to be written to the file. In QEMU there is enough memory and the path was never taken.
- Patch `0018-galaxys-discard-slid-shared-cache-pages.patch` (GALAXYS only): such pages
  are discarded as clean (on the next access vm_fault reads the file and applies the slide
  again), printing `galaxys: discarding slid shared-cache page …` (up to 8 times). Built: kernel
  `878b5ffd…`, booter-sdroot `0a7800eb…`. Not yet run on the phone.
- Open: where the memory pressure comes from (the 27 MiB screen pool + restarts), execution from an rw page
  in backboardd.

## 2026-12-19 — M6 run 5 (kernel `878b5ffd…`); why powerd crashes

- **Ran on the phone.** No panic (the log `docs/hw/logs/m6-display-run5-xnulog.txt` was taken before
  memory ran short; no `discarding slid` lines). Same picture as run 4: backboardd got
  surface id=1, no second IOSurface client and no selector 0, SpringBoard stopped by
  launchd ("Stopping job") and started again; powerd crashes every few seconds.
  The 0016 diagnostics fired once: `configd code=1` at an unmapped address (to analyse later).
- **powerd (D-009, "CoreFoundation+0x65d4"):** analysed against the shared cache. Stack:
  powerd → an IOKit `IOPMCopyPMPreferences` wrapper → `IOPMCopyPowerProfiles` → appending
  defaults to "Battery Power" → `CFDictionarySetValue` → CF HALT (the dictionary is immutable, bit 6
  of `_cfinfo`). IOKit looks up `IOPower:/IOPowerConnection/IOPMrootDomain` and reads the property
  `SystemPowerProfileOverrideDict`: if it exists, it makes mutable copies of the profiles from
  `powerd.bundle/com.apple.SystemPowerProfileDefaults.plist`; if it does not and there is no `SystemPowerProfiles`,
  it takes a fallback path over immutable SCPreferences data and crashes. On an iPhone the property
  is published by the platform driver; our kernel did not.
- Fix (0012, AppleARMPE::start, GALAXYS only): an empty `SystemPowerProfileOverrideDict` on
  IOPMrootDomain. Decision D-016.
  Built: kernel `a8a47444…`, booter-sdroot `ea223c84…`. Not yet run on the phone.

## 2026-12-19 — M6 run 6 (kernel `a8a47444…`): powerd is alive; discarding slid pages breaks processes

- **Ran on the phone.** powerd no longer crashes (0 `powerd[` lines; before, every few
  seconds): `SystemPowerProfileOverrideDict` worked. Log `docs/hw/logs/m6-display-run6-xnulog.txt`.
- Still: backboardd has main surface id=1, no new surfaces; SpringBoard
  is stopped by launchd and restarted. installd: alignment fault (0017 gave the process
  EXC_BAD_ACCESS, the system lives). wifid: NULL+4 (no iPhone Wi-Fi, expected).
- Under memory pressure 8× `discarding slid shared-cache page` (0018), and right after that syslogd and
  notifyd loop on `prefetch abort at 0x00000000`, SpringBoard gets a data abort at 0x14. Discarding these
  pages loses data. 0018 was redone: such pages stay in memory (`goto reactivate_page`),
  printing `galaxys: keeping slid shared-cache page … resident`. The patch file was renamed to
  `0018-galaxys-keep-slid-shared-cache-pages.patch`. D-016 item 2 updated.
  Built: kernel `98930014…`, booter-sdroot `57bd5621…`. Not yet run on the phone.

## 2026-12-19 — M6 run 7 (kernel `98930014…`): an ERESTART panic in mediaserverd; patch 0019

- **Ran on the phone.** After ~131 s: `panic: unix_syscall: restarting syscall`
  (`bsd/dev/arm/unix_syscalls.c:469`), process mediaserverd.
  xnu-hd2 does not implement ERESTART (restarting a system call, e.g. after a signal with SA_RESTART),
  neither in `unix_syscall` nor in `unix_syscall_return`.
- Patch `0019-galaxys-restart-syscall.patch` (GALAXYS only): pc is rolled back to the `svc`
  (2 bytes Thumb / 4 ARM), the C flag is cleared; the argument registers are untouched, the call
  repeats. Added to D-016 (item 4).
- The run 7 log (`docs/hw/logs/m6-display-run7-xnulog.txt`): the ERESTART panic is a **consequence**.
  The primary event: right after `(com.apple.SpringBoard) Stopping job...` **launchd** (pid 1) crashed:
  NULL+8 in liblaunch `launch_data_dict_insert+0x48` (iterating dictionary keys, key = NULL).
  Stack in /sbin/launchd (slide 0x19000): `xpc_pipe_try_receive` → a request handler → walking the
  job tree (0xa644) → exporting a job to launch_data (0x75ec, inserting
  integer/string fields). A NULL key happens if a memory allocation in liblaunch returned NULL.
  No `keeping slid` lines in this run. Then launchd forked `/usr/bin/sample` (ENOENT) and
  a reboot began (`syncing disks... Killing all processes`), during which mediaserverd
  got ERESTART → panic (0019 removes it).
- The 0016 diagnostics now add a `galaxys mem: free/active/inactive/wired` line on every
  fatal process fault (up to 24 times), to test the memory pressure hypothesis.
  Built (0016 with memory + 0019): kernel `7849ee7d…`, booter-sdroot `df997656…`. Not yet run on the phone.

## 2026-12-19 — M6 run 8 (kernel `7849ee7d…`): the memory pressure hypothesis is refuted; syslogd

- **Ran on the phone.** Log `docs/hw/logs/m6-display-run8-xnulog.txt`.
  At the faults 30–44 thousand pages (117–170 MiB) are free →
  the launchd/syslogd crashes are not from memory pressure. SpringBoard was again stopped by launchd; launchd
  did not crash this time.
- syslogd: the first fault (pid 48) and then every restart is a `strlen` at an address past the end of
  the mapped region. Stack: syslogd (0xabcf) → liblaunch +0x49bc (per the code, parsing the launchd
  log, `_vprocmgr_log_drain`): a MIG call to launchd returns an OOL buffer and its size; the loop
  walks the records (`obj_sz` at +0x48), turns the offsets +0x28/+0x30/+0x38/+0x40 into pointers
  and calls the syslogd callback → `asl_set(…,"Sender",…)`. The pointer goes past the end of the buffer
  (e.g. buffer 0x1bc000–0x44a000, address 0x534000), i.e. the buffer contents/size do not
  agree. The launchd log stays after the fault, so every new syslogd crashes again.
- Patch `0020-galaxys-ool-receive-trace.patch`: prints `galaxys ool: <proc> rcv … size … copy type …`
  for all syslogd OOL receives and all OOL ≥ 64 KiB (up to 48 lines).
  Built: kernel `ccf75571…`, booter-sdroot `4665c267…`. Not yet run on the phone.

## 2026-12-19 — M6 run 9 (kernel `ccf75571…`): syslogd OOL is fine; mediaserverd and SpringBoard

- **Ran on the phone.** Log `docs/hw/logs/m6-display-run9-xnulog.txt`.
  syslogd did not crash. The launchd log reached syslogd as an OOL buffer of 86128 bytes (copy type 1,
  kr 0); the other syslogd OOLs are ASL messages of 200–400 bytes (copy type 3). launchctl,
  UserEventAgent, lockdownd receive OOLs of 20/10 MiB from launchd (virtual copy): check
  later. Could not compare with the syslogd fault address (there was no fault).
- Before SpringBoard was stopped: `Data/Stack execution not permitted: mediaserverd[51] at 0x151b000 rw`
  → mediaserverd restarted (pid 83) → the same for pid 83 (0xbd000) → immediately
  `(com.apple.SpringBoard) Stopping job...`. The same message for backboardd and MobileStorageMounter.
  The addresses are page aligned: looks like ObjC block trampolines (libobjc makes them with
  `vm_remap` of a shared cache code page; the new page must be r-x). Hypothesis: SpringBoard
  is stopped because mediaserverd does not work, and mediaserverd crashes because of wrong permissions after `vm_remap`.
- Patch `0021-galaxys-vm-remap-trace.patch`: prints `galaxys remap: <proc> src … -> … cur/max;
  entry sub/prot/off/needs_copy` for user `vm_remap` calls (up to 40 lines).
  Built: kernel `70766884…`, booter-sdroot `a059f803…`. Not yet run on the phone.

## 2026-12-19 — M6 run 10 (kernel `70766884…`): vm_remap is not involved; awdd

- **Ran on the phone.** Log `docs/hw/logs/m6-display-run10-xnulog.txt`.
  Not a single `galaxys remap:` line: there were no user `vm_remap` calls, the trampoline-via-`vm_remap`
  hypothesis is refuted. The "Data/Stack execution not permitted" message is printed by vm_fault
  with the address truncated to a page, so it is not necessarily the start of a page: the processes
  (MobileStorageMounter 0x2d000, backboardd 0x29ef000, mediaserverd 0x148c000) jump into heap
  data. Again right after the mediaserverd fault comes `(com.apple.SpringBoard) Stopping job...`.
- awdd (pid 28): a NULL dereference in libprotobuf (+0x52a32) during the static
  initialisers of libAWDProtobuf (dyld frames 0x2fe4…). A diagnostics service, not critical.
- To learn who stops SpringBoard and why, 0020 now prints the text of the
  syslog messages syslogd receives (`galaxys asl: <Sender>: <Message>`, up to 300 lines).
  Built: kernel `744b09ca…`, booter `d8ca0b1d…` (`local/flash/sdcard-ios6/card/galaxys/booter.bin`; from this run on the SD booter is built by `tools/build-booter-sdcard.sh` directly under its name and path on the card). Not yet run on the phone.

## 2026-12-19 — M6 run 11 (kernel `744b09ca…`): again a silent stop after launchctl starts

- **Ran on the phone.** Log `docs/hw/logs/m6-display-run11-hang-xnulog.txt`.
  The log ends at `spawn trace … path=/bin/launchctl` (pid 10),
  the same line 192 as in run 2. In a normal run it is followed right away by
  `port_context64` from launchctl, i.e. launchctl does not reach libSystem initialisation (it is stuck
  in dyld or in the kernel while the process is created). Unrelated to the shared cache ASLR (the slides of the stops were
  0x2a1b000 and 0x3177000, the successful ones in between).
- Patch `0022-galaxys-hang-watchdog.patch`: a kernel thread checks the RAM log length every 5 s;
  if it has not grown for 20 s, it prints all user threads (`galaxys hang: <proc>[pid] state
  wait cont pc lr sp cpsr`) and the running kernel threads, at most 3 times. For this,
  `galaxys_ramlog_length()` was added to `pe_s5pv210_galaxys.c` (0013). No output after
  a stop → the kernel is stuck with interrupts off.
  Built: kernel `a86b11a0…`, booter `7c2738ea…` (`local/flash/sdcard-ios6/card/galaxys/booter.bin`).
  Not yet run on the phone.

## 2026-12-19 — M6 run 12: the watchdog thread is silent → the kernel is stuck without interrupts; an event ring

- **Ran on the phone** (kernel `a86b11a0…`): again a stop right after launchctl starts,
  with a different microSD card the same (so not the card). No `galaxys hang` lines, the heartbeat square in
  the corner (drawn from the timer interrupt every 250 ticks) does not change colour → ticks stopped:
  the kernel spins with interrupts off (or in an exception loop). An IRQ storm would give a panic,
  and the timer in non-tickless mode is never turned off → what remains is a kernel hang with IRQs off.
- Checked and ruled out: cache incoherence (all memory and the kernel's linear mapping are
  write-through, the I-cache is flushed on every TLB flush and context switch); the SD driver
  (polling with timeouts, IOLock, never disables interrupts).
- Patch `0023-galaxys-kernel-event-crumbs.patch` + `pe_s5pv210_galaxys.c` (0013): the last 64 KiB
  of the RAM log area is a kernel event ring (BSD calls with pid/number/pc, mach_msg, data/prefetch
  aborts with far/pc/fsr/mode/nesting, thread switches with pid), each with a tick number.
  It survives a reset and is dumped by the same Dump RAM log. Parsing: `tools/galaxys-xnulog.py`
  (checked on a synthetic dump). Kernel `d76d9f31…`.
  Built: booter `ab207573…` (`local/flash/sdcard-ios6/card/galaxys/booter.bin`). Not yet run on the phone.

## 2026-12-19 — M6 run 13 (kernel `d76d9f31…`): syslog showed that iOS does not know what device this is

- **Ran on the phone**, no launchctl hang this time. Log
  `docs/hw/logs/m6-display-run13-xnulog.txt` (+ `-crumbs.txt`, 392 thousand events, the ring works).
  300 `galaxys asl:` lines: the first ~60 s of the boot (the limit ran out before SpringBoard was stopped).
- The main thing: libMobileGestalt in every process (backboardd, mediaserverd, installd, UserEventAgent…)
  logs `Could not open …/SpringBoard.app/samsung,aries.plist`, `Could not get device class`,
  `can't load capabilities … and can't figure out device type`; lockdownd says
  `product_type: Samsung Galaxy S GT-I9000`. The cause is the root of the phone's DeviceTree
  (`compatible = "samsung,aries", …`, `model = "Samsung Galaxy S GT-I9000"`), while the plan
  (PLAN 6.2) requires the N90AP identity. The rootfs has `SpringBoard.app/N90AP.plist`.
  Without a device class and capabilities SpringBoard/backboardd/mediaserverd cannot work:
  a likely cause of the SpringBoard stops.
- Fixed in `booter/devicetree/galaxys.dtsi`: `compatible = "N90AP", "iPhone3,1", "AppleARM",
  "samsung,aries", "samsung,s5pv210"`, `model = "iPhone3,1"`, `target-type = "N90"`. AppleARMPE
  matches on `AppleARM` (KernelConfigTables), which stays. Booter `7803fa04…` (same kernel),
  the N90AP string is in the booter. Not yet run on the phone.
- Other things from syslog: no AppleKeyStore (securityd/wifid/installd), sandbox `Policy not found`,
  `Inappropriate ioctl` for HFS protection classes: expected for a port, to analyse after the screen.

## 2026-12-19 — M6 run 14 (N90AP DeviceTree): the device class is there, surfaces are created; the iOS 6 SwapEnd format

- **Ran on the phone.** Log `docs/hw/logs/m6-display-run14-xnulog.txt` (+ `-crumbs.txt`). No picture.
- After the DeviceTree change the `samsung,aries.plist` / `Could not get device class` errors disappeared.
  For the first time selector 0 requests came (createOffscreen from an iOS 6 XML dictionary): three
  640×960 BGRA surfaces (ids 2–4) were created and mapped (the dictionary parsing from run 1 works).
  Then the framebuffer: methods 2, 4 (SwapBegin) and one method 5 (SwapEnd) with `struct-in=216`.
  The kernel expects the iOS 7 format (0x138 bytes) and returned an error **without completing the transaction**: all
  following SwapBegins would get kIOReturnBusy, frame output stalled. Then SpringBoard was stopped.
- The iOS 6 format was recovered from the IOMobileFramebuffer 10B329 code (the function table filled
  in IOMobileFramebufferOpen): SwapEnd = `IOConnectCallStructMethod(conn, 5, handle+0x10, 0xd8)`;
  word 0 is the transaction from SwapBegin (selector 4), words 1–3 the IOSurface IDs of layers 0–2
  (SwapSetLayer), 4–15 and 34–45 the layer rectangles, 46 the mask of set layers, 47 the mask
  of changed ones.
- Patch `0024-galaxys-ios6-swap-submit.patch`: for 0xd8 bytes the transaction always completes,
  layer 0 is shown via `ios7lab_present_owned_scanout`, printing `galaxys swap6:` (payload words
  the first 6 times, the output result).
  Built: kernel `c8465878…`, booter `ad9ca60b…` (`local/flash/sdcard-ios6/card/galaxys/booter.bin`). Not yet run on the phone.

## 2026-12-19 — M6 run 15 (kernel `c8465878…`): SwapEnd never came; "Data/Stack execution" is a false alarm

- **Ran on the phone.** Log `docs/hw/logs/m6-display-run15-xnulog.txt`. No picture. backboardd
  opened the framebuffer (methods 7, 15, 22, 8, 33, 27, 19, 3), but there were no surfaces and no SwapEnd this time;
  then `(com.apple.SpringBoard) Stopping job...`. No `galaxys swap6` lines.
- "Data/Stack execution not permitted" for backboardd/mediaserverd/MobileStorageMounter is **not a
  fault**: the message is printed by `vm_map_lookup_locked` (bsd/vm/vm_unix.c), and it is called by
  the next-page prefetch in `sleh_abort` (trap.c: if pc is in the last 16 bytes of a page,
  `vm_fault(page + 4K, EXEC|READ)`, the result is ignored). If __DATA follows the code (bundles and
  dylibs outside the shared cache), the message is printed while the process lives on (backboardd pid 39 does not
  change, no registers/EXC_BAD_ACCESS). The runs 9–10 hypothesis about jumps into data is withdrawn.
- The `galaxys asl:` buffer (300 lines) in runs 14–15 ran out before SpringBoard was stopped (configd,
  wifid took half). 0020 now: SpringBoard/backboardd/launchd are always printed (up to 600),
  the rest without configd/wifid/CommCenter and repeated libxpc/MobileGestalt lines (up to 300).
  Built: kernel `5bbd53e6…`, booter `1755a99d…`. Not yet run on the phone.

## 2026-12-20 — night session in QEMU: SpringBoard is stopped because there is no AppleMobileFileIntegrity

- The lab kernel (ARMPBA8 + PL181) now gets the same iOS 6 userland fixes as the phone
  (D-017): 0012 (XML createOffscreen, SystemPowerProfileOverrideDict), 0016–0021, 0024; the lab DeviceTree
  presents itself as N90AP (`build-lab-booter.sh`). The SD is a copy of the phone image
  `galaxys-sd-ios6.img`, padded to 4 GiB, `rd=disk0s2`.
- **Ran in QEMU** (log `qemu-hd2-20261220-022020.log`, no new changes): the `galaxys asl:` echo
  showed for backboardd:
  `Unable to get entitlements for client task. Error: ... Mach error -536870208 (iokit/common) no such device`
  and `Entitlement com.apple.backboard.client required to use _BKCheckInXXSystemAppIsWaiting`, then
  `BKSystemAppSentinel` and `(com.apple.SpringBoard) Stopping job...`: the same scenario as on the phone.
- The cause per the Security 10B329 code: `SecTaskCopyValueForEntitlement` → `SecTaskLoadEntitlements`
  opens `IOServiceMatching("AppleMobileFileIntegrity")` and calls `IOConnectCallMethod`
  (selector 0: pid as a scalar, selector 1: a 32-byte audit token; answer: XML up to 4096 bytes).
  No service → `kIOReturnNoDevice` (0xe00002c0) → SpringBoard fails the check-in.
- Patch `0025-galaxys-amfi-entitlements.patch` (`work/galaxys/GalaxySAMFI.cpp`): a minimal
  `AppleMobileFileIntegrity` that returns the entitlements from the signature already loaded by the kernel
  (`cs_entitlements_blob_get`), with no checks or policy.
- **Ran in QEMU** (log `qemu-hd2-20261220-024631.log`): `galaxys amfi: sel 1 pid 72 (SpringBoard)
  -> 3900 bytes`, no more entitlement errors, **SpringBoard is not stopped** (not a single
  `Stopping job` in 40 min), it logs `lockdown says the device is: [Unactivated]`; backboardd sends
  the iOS 6 SwapEnd: `galaxys swap6: transaction=1..4 layer0 surface=1 ... -> 0` (frames via 0024).
  The data migration (DataMigration) in QEMU takes ~260 s on every start from a clean copy.
- Along the way: `*.patch` were stored in git with eol=lf, but 0012 contains CRLF hunks for `AppleARMPE.cpp`,
  so 0012 would not apply from a fresh clone. 0012 and 0025 are marked `-text` in `.gitattributes`.
- Built for the phone: kernel `d89e1ddc…`, booter `4350bcd7…` (`card/galaxys/booter.bin`) with 0025.
  Not yet run on the phone.
- Does not work / next: a QEMU screenshot (the `MON=` monitor in `run-lab-qemu.sh`,
  `tools/lab-screendump.sh`), CommCenterClassic restarts in a loop (no baseband).

## 2026-12-20 — QEMU: why there is no picture with SpringBoard alive: SpringBoard waits for lsd, lsd waits for installd

- A QEMU screenshot (`MON=` + `tools/lab-screendump.sh`): the kernel console is on the screen the whole run.
  backboardd hands out frames (SwapEnd 1–4, layer 0 = surface 1, i.e. the PL111 itself; the CA software
  renderer draws straight into it), but there is nothing to draw: SpringBoard has not reached the UI.
- Patch `0026-galaxys-user-stack-sampler.patch`: boot-arg `galaxys_sample=<sec>`
  (+ `galaxys_sample_name=<prefix>`) prints pc/lr and the r7 chain of the
  SpringBoard/backboardd threads every N seconds. Symbolication against the shared cache is a scratchpad script (the cache slide is taken
  from the `shared_region map ... slide=` line).
- **Ran in QEMU** (`docs/logs/qemu-ios6-sampler-springboard.log`): the SpringBoard main thread
  sits for 40 min in `-[SBApplicationController init] → _loadApplications:… → MobileCoreServices →
  mach_msg` (waiting for lsd's answer). The second thread is in `MobileInstallation → MOXPCTransportReceiveMessage`.
- **Ran in QEMU** (`docs/logs/qemu-ios6-sampler-lsd.log`): lsd logs "LaunchServices: Seeding
  database" and falls asleep forever in `MobileCoreServices → MobileInstallationLookup →
  MOXPCTransportReceiveMessage → pthread_cond_wait` (the LSCV trace: one cvwait, not a single signal):
  installd's answer to the Lookup never comes. By then installd has already saved the app
  maps. Along the way installd logs: `Could not set protection class … Inappropriate ioctl for device`
  (HFS without protection classes), `Policy not found` (sandbox), `Unexpected AppleKeyStore error`.
- **Ran in QEMU** (`docs/logs/qemu-ios6-sampler-installd.log`): meanwhile installd sits in
  its request handler (a `CFArrayApplyFunction` loop over the apps → MobileCoreServices →
  `mach_msg` to lsd). This is a deadlock: installd synchronously waits for lsd, lsd (launched
  on demand by that same message) synchronously waits during "Seeding database" for `MobileInstallationLookup`
  from installd; installd has only three threads (main, the dispatch kevent manager, a blocked
  worker), and the workqueue does not create a new worker thread for lsd's request.
  Hypothesis: on an iPhone lsd's request would be served by a second worker thread (the workqueue adds a thread when
  the active one blocks); here that does not happen. Patch `0027-galaxys-workqueue-trace.patch`
  (`galaxys_wqtrace=<name>`) traces thread requests and the workqueue timer's decisions.
- **Ran in QEMU** (`docs/logs/qemu-ios6-second-boot.log`): a second boot with the same /var does not
  help: installd says `check_stale_maps: /Applications appears stale`, rebuilds again, lsd
  "Seeding database" again, SpringBoard waits again. The 0027 trace (`qemu-ios6-wqtrace-installd.log`):
  after one "busy" timer decision there are no new requests/decisions. The cause is not proven yet.
- Built for the phone: kernel `a30dfa92…`, booter `4883a820…` (0025 AMFI + 0026 sampler, off
  without the boot-arg). Not run on the phone.

## 2026-12-20 (morning) — the installd ↔ lsd deadlock: the 1970 clock and the workqueue timer

- The guest clock is at 1970 (no RTC driver): files in /var dated 1970, `/Applications`
  2013 → on every boot installd says `check_stale_maps: /Applications appears stale`.
  Patch 0028 (D-018): the calendar is never earlier than the kernel build date (or `galaxys_time=`).
  **Ran in QEMU** (`qemu-hd2-20261220-060549`, second boot): no more `appears stale`,
  but lsd still waits forever for `MobileInstallationLookup`: the deadlock is not only due to the rebuild.
- The 0027 trace: both installd worker threads are blocked (`active 0`, `sched 2`), request
  `req 1` hangs; the workqueue timer sees "a thread just blocked" (a 200 µs window),
  does not add a thread, re-arms itself, and never fires again. Patch 0029 (D-019): when there are
  no active threads the timer adds a thread right away without waiting for the window. Being checked.

## 2026-12-20 (day) — the lsd ↔ installd deadlock is gone: MACH_PORT_TEMPOWNER

- Extended 0029: 4 concurrent constrained workers on a single-core board and creating a worker directly
  in `workqueue_run_nextreq` rather than via the timer (on this board the timer does not fire after being
  re-armed). **Ran in QEMU**: installd and lsd got free threads, but lsd still
  hung in `MobileInstallationLookup`, so that was not the cause.
- 0030 (diagnostics, `galaxys_msgtrace=<name>`): a trace of a process's mach_msg sends/receives with the MIG
  return code. It showed: lsd does `bootstrap_look_up2` for installd (successfully), then
  `mach_port_set_attributes` with flavor 4 (`MACH_PORT_TEMPOWNER`) → `KERN_INVALID_ARGUMENT`
  (xnu-2050 does not know it), libxpc logs `Bug: 10B329: libxpc.dylib + 8339` and does not send the message
  to installd; MobileInstallation waits for the answer forever. The asl filter suppressed `Bug:` lines, so
  this was not visible before; the filter is lifted for lsd.
- 0031 (D-020): `mach_port_set_attributes` accepts TEMPOWNER/IMPORTANCE_RECEIVER for a valid
  receive right and returns success.
- **Ran on the phone** (booter `d86257dd…`, log `docs/hw/logs/phone-ios6-tempowner-black.log`):
  lsd sent the XPC to installd and got an answer (`LSCV RETURN`), seeding proceeded; SpringBoard got past
  `_loadApplications`, created offscreen surface id 2, swaps 1–7 on surface 1, from the 8th
  layer0 surface=0 (`e00002f0` = NotFound, the layer is off). The screen is black.
- Does not work: after ~40 s launchd crashes (`EXC_BAD_ACCESS` at 0x000f7000, a read past the end of the region
  0xf4000–0xf7000, similar to the earlier syslogd case with the launchd log buffer), the system goes into
  reboot and panics while unmounting with `Objects with slid pages not allowed`
  (memory_object.c:580, msync of slid shared cache pages).
- Next step: where SpringBoard draws after swap 8 (layer0 = 0: perhaps the content is in layers 1–2 or
  in offscreen id 2); the launchd crash; skip slid pages on msync.
- 0032: on reboot do not panic on msync of a slid shared cache object (return "nothing to write");
  a full SwapEnd dump when layer 0 is off (up to 4 times). **Built**, phone booter `b0ba34ed…`,
  not yet run on the phone.
- Phone log, second boot, but still with the old booter `d86257dd…` (kernel 07:42 UTC, without 0032):
  `docs/hw/logs/phone-ios6-second-boot-old-booter.log`. No seeding (the LS database already exists), no `Bug:
  libxpc`, SpringBoard works; swaps 1–7 on surface 1, from the 8th layer0 = 0 → black screen.
  The log ends at mDNSResponder (before the launchd crash). There is an early syslogd fault (NULL, 0x0).
  QEMU logs: `qemu-ios6-wq4-lsd-still-waits.log` (0029 with 4 workers, lsd still waits).
  The owner installed booter `b0ba34ed…`.
- **Ran on the phone**, booter `b0ba34ed…` (0032), log `docs/hw/logs/phone-ios6-0032-reboot.log`:
  - no more `slid pages` panic on reboot (`syncing disks... done`);
  - the SwapEnd dump: swaps 1–7 have layer0 = surface 1 (default), rect 640×960; from the 8th the whole layer 0
    is zeroed (surface 0, rect 0), layers 1–2 are 0 too, then `vsync disabled`. I checked the layout of the
    IOSurface answer against the 10B329 IOSurface.framework (ID +24 = wire info[4], alloc/width/height
    +28/+32/+36, base = [+8] + [+44]): it matches, so surface 2's ID is read correctly. It looks like
    backboardd/CA blanks the display itself (layer off + vsync off) rather than losing the surface;
  - the launchd crash reproduces: `EXC_BAD_ACCESS` at the end of a 3-page region
    (0x1e7000–0x1ea000), memmove in libsystem, the same frame chain as in the first log (launchd slide
    0xe1000); by the frames, in the bootstrap look_up2 handler (with `sandbox_check` nearby). After
    that launchd → reboot, the phone reboots by itself.
- 0033 (launchd crash diagnostics): on a user data abort, 64 words of stack from sp and 64 words before
  the fault address; a log of launchd's OOL receives from 2 KiB (address/size). I do not trust the r7 chain: by it
  memmove is called from a leaf function. **Built**, phone booter `52e6cc7a…`.
- The launchd crash site was found statically (image base: frames − 0xa000 land exactly on return
  addresses): xpc_pipe_try_receive → the MIG demux → the `log_drain` handler (0x18314). It does
  `mig_allocate(logmsg_queue_sz)` and copies the log message queue there by each entry's `obj_sz` (+0x48),
  subtracting it from the counter. The write runs past the end of the buffer (dfsr 0x807, destination 0x1e9fa8 near the end of
  3 pages): the sum of `obj_sz` is larger than the counter. `logmsg_add` (0x18020–0x1811c): obj_sz =
  (strlen msg+from+about+session + 0x5b) & ~7, calloc, `sz += obj_sz` without a lock. Hypothesis:
  a `+=` race between launchd threads or heap corruption; the same inconsistency explains the earlier
  syslogd crashes while parsing this buffer. Waiting for a log with 0033 (stack/data dump).
- **Ran on the phone** with 0033 (log `docs/hw/logs/phone-ios6-0033-launchd-diag.log`): the
  `log_drain` buffer is now 0x10c000–0x1c7000 (~765 KiB: launchd's log queue is huge), the write again goes past
  the end. The data before the fault address is all `Bug: 10B329: launchd + 16783 [...]: 0x3`. launchd+16783 =
  0x518f: the kqueue-demand thread (function 0x5140) loops on `select(kq+1, {kq}, 0, 0, NULL)`: on 1 it sends
  the main thread MIG 137000 (0x1e30) and waits for the answer; any other value (the select result, errno
  or the reply code) is logged through os_assumes. So this loop spins idly with the value 3, the log
  grows without bound, and the unlocked `+=` of the queue counter from two threads sooner or later
  diverges from the sum of `obj_sz` → overflow in `log_drain` → launchd (pid 1) crashes → reboot.
- 0034 (diagnostics): for launchd print select() calls with a result ≠ 1 or an error, and a non-zero
  137100 reply code. **Built**, booter `3d338e75…`.
- **Ran on the phone** with 0034 (log `docs/hw/logs/phone-ios6-0034-select-trace.log`): select()
  in launchd with nd=4 (only fd 3) returns 2–4: the input fd_set (ibits) holds garbage
  (`d9e6edcd`, `ffffffff`, `276fc72e`) where it should be `00000008`. launchd zeroes the fd_set with register
  q4 (d8/d9), which it sets once before the loop, so the kernel is corrupting the thread's VFP/NEON registers.
  The kernel itself does not use NEON (checked with a disassembler). Lazy VFP switching saves
  the registers only for a thread with `vfp_enable` and enables VFP on an undefined-instruction trap; if `FPEXC.EN` is already
  set by the bootloader, there is no trap, nobody is marked and nothing is saved: all threads share
  d0–d31. In QEMU FPEXC is 0 after reset, so it does not happen there.
- 0035 (D-021): `init_vfp` clears FPEXC; when switching from a thread without live VFP state,
  VFP is disabled; the load + marking in the trap happen with interrupts off. **Built**, phone
  booter `e04bd5f5…`, not yet run on the phone.
- Owner: with booter `e04bd5f5…` (0035) there are no more spontaneous reboots, the screen
  is still black (**ran on the phone**, no log sent).
- 0036 (diagnostics): if SwapEnd turns layer 0 off, the kernel copies the last unlocked
  640×960 BGRA offscreen surface (usually id 2) into the main framebuffer and shows it; the log says
  `swap6 ... -> 1002`. Goal: see what SpringBoard actually drew. **Built**, booter
  `1cdfcfbc…`.
- Log with 0035 (`docs/hw/logs/phone-ios6-0035-vfp.log`): zero `galaxys select:` lines (select in launchd
  returns 1), no launchd crash and no reboot. Of the user faults only fud remains.
  Screen: swap 8+ still has layer0 = 0.
- **Ran on the phone** with 0036 (log `docs/hw/logs/phone-ios6-0036-show-drawn.log`): the workaround
  works (`swap6 ... -> 1002`, surface 2 is copied and shown on every swap from the 8th),
  yet the screen is black, so surface 2 holds a black picture (or the copy does not reach
  FIMD). 0037 (diagnostics): pixel statistics (non-empty in rows 100/300/480/700/900, the centre) for
  the shown surface 2 and for the main framebuffer on swaps 1–7. **Built**, booter `54386170…`.
- **Ran on the phone** with 0037 (log `docs/hw/logs/phone-ios6-0037-pixels.log`): the main
  framebuffer on swaps 1–7 is all `00000000` (nobody drew into it), surface 2 on swaps 8+ is all
  `ff000000` (opaque black). Presentation works; SpringBoard really draws a black background. The log says
  `lockdown says the device is: [Unactivated]`; Setup.app (present in the rootfs) does not start: not a single
  UIKit app during the whole boot. Apps are launched by backboardd via launch_msg SubmitJob
  (`UIKitApplication:`), SpringBoard asks through BKSWorkspace. QEMU behaves the same.
- 0038 (diagnostics): on the 1st/2nd/5th/10th/20th/40th SwapEnd with layer 0 off, the kernel prints the threads of
  SpringBoard and backboardd (`galaxys sample 10NN:`). **Built** (lab and phone, booter `ea72bbcf…`).
- **Ran in QEMU** with 0038 (`docs/logs/qemu-ios6-blank-swap-samples.log`): the SpringBoard main thread is
  forever in `-[SpringBoard applicationDidFinishLaunching:]` → `-[SBUIController init]` →
  `[UIApp setStatusBarStyle:]` → `UIStatusBar _setStyle:` → `+[UIStatusBarServer
  getGlowAnimationStateForStyle:]` → a synchronous MIG 33014 to `com.apple.UIKit.statusbarserver`.
  SpringBoard never finishes starting, hence the black backdrop window, no lock screen and no Setup.
- 0039 (`docs/logs/qemu-ios6-statusbar-trace.log`): the server port belongs to SpringBoard itself
  (the `UIStatusBarServerThread` thread, brought up by `-[SBAlertItemsController init]`), the earlier
  requests 33000/33011/33012/33014/33015 were served, the last 33014 got no answer. In the snapshots the
  server thread is runnable (st 4) inside sending the `mach_msg` reply (the AppSupport MIG demultiplexer).
  Hypothesis: CPU starvation or a loop in the kernel while sending the reply.
- 0040 (diagnostics): the snapshots include thread priority, the list of runnable threads and the top by CPU time.
  **Built** (lab), a QEMU run is in progress.
- Speeding up QEMU: the migrated image was repaired on the host with `fsck.hfsplus` → `q-clean.img` (both volumes
  unmounted-clean); each run uses a throwaway qcow2 overlay (`SDFMT=qcow2` in `run-lab-qemu.sh`),
  iOS does only `QUICKCHECK ONLY; FILESYSTEM CLEAN`, with no migration. ~20 min to SpringBoard.
- **Ran in QEMU** with 0040/0041 (`docs/logs/qemu-ios6-cpu-samples.log`, `qemu-ios6-runnable-wait.log`):
  per-thread timers are not kept on this port (all ≈ uptime). By `last_run_time`: launchd and the
  SpringBoard main thread sit runnable for ≥ 0.5 s, the CPU goes to the backboardd p54 thread and to threads
  "boosted" to p4 (installd, securityd, mDNSResponder, libxpc in SpringBoard); some are in dyld,
  freshly launched. There is no separate "phantom" processor_t (`ml_processor_register` returns
  nothing for galaxys, `processor_start(NULL)` → KERN_INVALID_ARGUMENT).
- 0042/0043 (`docs/logs/qemu-ios6-exit-trace.log`): during one boot mDNSResponder was launched 16 times,
  imagent/itunesstored 11, securityd 9. securityd/imagent/itunesstored die with SIGSYS (12),
  mDNSResponder exits with 71 after `sandbox_init error Policy not found`, and the log has
  `proc: table is full`. The cause of the latter: MASTER.arm is built with maxusers 2 → maxproc 52,
  maxprocperuid 26 (scaling happens only for LP64).
- 0044 (D-022): maxproc 512, maxprocperuid 341. **Built** (lab), a QEMU run is in progress.
- **Ran in QEMU** with 0044 (`docs/logs/qemu-ios6-maxproc.log`): no more `proc: table is full`.
  SIGSYS comes from iOS 6 calls missing from the 10.8 tree (it ends at 439): 441 `guarded_open_np`
  (imagent, itunesstored, securityd, locationd, CommCenterClassic, awdd), 440 `memorystatus_control`
  (ReportCrash).
- 0045 (D-023): 440 is a successful no-op, 441/442 are ordinary open/close without fd-guard, 444 succeeds.
  **Ran in QEMU** (`docs/logs/qemu-ios6-setup-spawned.log`): no SIGSYS, imagent/itunesstored/
  securityd open and close files; **SpringBoard finished starting and launched
  `/Applications/Setup.app/Setup`**. Remaining: mDNSResponder (code 71, no sandbox policies) and tccd
  (SIGABRT) restarting. Phone booter built: `5741f5fa…`, not run on the phone.
- **Ran in QEMU** (`docs/logs/qemu-ios6-setup-watchdog.log`): Setup.app starts, but
  backboardd: `com.apple.purplebuddy failed to launch in time` → crash report → Setup killed with SIGKILL;
  the screen 1 and 2 min after Setup starts is black. Under emulation the app launch does not fit in
  backboardd's watchdog; on the phone (a native A8) it may fit: needs a phone run.
  Background: mDNSResponder (71) and tccd (SIGABRT) restart every ~10 s.
- 0046 (diagnostics): every SIGKILL is printed (`galaxys sigkill`), and when another process is killed,
  a thread snapshot. **Ran in QEMU**: at the moment it is killed Setup is blocked (backboardd has already
  suspended it for the crash report); the snapshot at launch shows Setup in dyld, priority dropped to p16.
- tccd (`sandbox_init: %s` → abort) and mDNSResponder (exit 71) die because there is no
  Sandbox policy. 0047 (D-024): a `__mac_syscall("Sandbox")` stub. The first version returned success
  without writing the `sandbox_check` result: launchd read garbage and stalled after launchctl; fixed
  (2 → *result = 0, 5 → token, 6 → handle).
- QEMU image `q-nowd.img`: a copy of `q-clean.img` with `BKNoWatchdogs = true` in
  `/var/mobile/Library/Preferences/com.apple.backboardd.plist` (backboardd CFPreferences;
  `-[... _shouldWatchdog]` checks this key).
- **Ran in QEMU** with 0044–0047 and without the watchdog (`docs/logs/qemu-ios6-sandbox-stub.log`):
  no tccd/mDNSResponder restarts, 36 drawing transactions (was 16). Setup reached the UIKit main
  loop and waits for SpringBoard (`SBAppWillOrderInContext`); MobilePhone and
  MobileMail started in the background. Then CoreAnimation fence timeouts (SpringBoard ↔ backboardd, `10004003`),
  `updates deferred for too long`, SpringBoard killed with SIGKILL (by whom did not fit in the snapshot limit),
  Setup removed by launchd. New crashes: accountsd (jump to 0 from CoreData), repeating.
  The QEMU screen is black. Conclusion: in QEMU we now hit the emulation speed (IPC timeouts).
- Phone booter with 0044–0047 **built**: `19aa05b5…`, not run on the phone.

## 2026-12-20 — **Ran on the phone: the first iOS 6 screen (Setup.app)**
- Booter `19aa05b5…` (0044–0047). The phone shows Setup.app: "iPhone", the unlock slider,
  the status bar "Searching…"; the blinking square at the top right is the kernel tick indicator (D-007), not iOS.
- Visible defects: the slider track is filled with light blue, there is no "slide to set up" text (track text/texture).
  Touch was not tested. Waiting for the log from the owner.
- Phone log (`docs/hw/logs/phone-ios6-0047-setup.log`, kernel of 20.12 13:31, booter `19aa05b5…`):
  the first Setup was killed by backboardd's watchdog (`purplebuddy failed to launch in time`,
  `galaxys sigkill … backboardd -> Setup`), the second launch made it, and that is what the photo shows. MobileMail
  in the background was also killed by the watchdog. accountsd still crashes (pc=0, a call from CoreData) every ~10 s.
- No touchscreen: there is no HID driver for galaxys (MXT224 on I²C2 is task M9.1). The battery is red:
  no `IOPMPowerSource` / gas gauge (`could not find IOPMPowerSource`, `Unable to look up battery
  voltage`): M9.4. Next step: the MXT224 touch driver (M9.1).
- M9.1, patch 0048 (D-025): touch driver `GalaxySTouch.cpp`: polls I²C2 (0xE1A00000, GPD1-4/5),
  mXT224 @0x4a, TOUCH_EN GPJ1-3, CHG GPJ0-5; the object table, T7 (if deep sleep, free run),
  T9 (enable, ranges), T5 messages every 10 ms when CHG=0. Single touch → `IOHIDEventService`
  with an IOHIDLib queue in the iOS 6 format (checked against IOHIDLib's `_queueEventSourceCallback` and
  `_IOHIDEventCreateWithData` in IOKit 6.1.3: a 16-byte header, a 24-byte event base with timestamp;
  the QEMU driver writes the iOS 7 format). **Built** (phone `1a8cea68…`, the lab build works too);
  not run on the phone. In the log: `[galaxys-touch]`.
- **Ran on the phone** with 0048 (`docs/hw/logs/phone-ios6-0048-touch.log`): touch works at the
  hardware level: mXT224 found (family 80, v1.6, 17 objects, T9 ctrl 8b orient 01, range 1023),
  touches arrive with sensible coordinates (top left ≈80,58; bottom right ≈985,945, a swipe along the
  slider). backboardd (pid 39) opened the service, mapped the queue, registered the port, but the queue
  is not drained: after ~17 touches `HID queue full`. No reaction on the screen.
- From IOHIDLib: `_queueEventSourceCallback` is peek → dispatch → dequeue, so the queue head stays put
  both when the callback is not called and when it hangs in the first dispatch. 0048 got diagnostics:
  queue head movement, a dump of the first packet, a SpringBoard/backboardd thread snapshot on
  overflow. **Built**: booter `13300300…`.

### 2026-12-20 — battery (0049, D-026)
- The phone ran flat during the touch test, the RAM log is empty (the whole file is `FF`). The diagnostic booter 0048b
  (`13300300…`) is not yet checked.
- 0049: `GalaxySBattery.cpp`: an IOPMPowerSource from the MAX17040 (percentage, voltage) and MAX8998 STATUS2
  (charger connected / charging / charged). Buses and registers come from `s5pv210-aries.dtsi` and the
  U-Boot aries drivers (`battery-max17040.c`, `charger-max8998.c`). The keys read by SpringBoard and powerd come
  from the strings in their binaries. **Built**: booter `34fd11ba…` (it also carries the 0048b touch diagnostics). Not
  run on the phone. Expect log lines tagged `[galaxys-battery]`.
- The Setup screen disappears (the owner's question): the 0048 log has `galaxys sigkill: backboardd[39] -> Setup[102]`.
  That is backboardd's app launch watchdog. SpringBoard launches Setup again (Setup[115] lives until
  the end of the log). D-027: `make-sdcard.sh` puts `BKNoWatchdogs = true` into backboardd's preferences on p3.
  **Built**: `local/flash/sdcard-ios6/galaxys-sd-ios6.img` `d68c8bdf…` (booter `34fd11ba…`).
  Checked by reading p3 from the image: the plist is in place (501:501, 644), fsck OK. Not run on the phone.
- **Ran on the phone**: the new SD image `d68c8bdf…` with booter `34fd11ba…` (`docs/hw/logs/phone-ios6-0049-nowd.log`).
  - The battery (0049) works: MAX17040 found (version 0002), 15 → 19 %, 3.80–3.88 V; MAX8998 STATUS2 `2c`:
    external power, charging.
  - Touch: backboardd now drains the queue: `HID reader head 0 -> 424 …`, the head catches up with the tail
    after every touch; the dump of the first packet matches the iOS 6 format.
  - Setup did not appear: the image has a fresh `/private/var`, so this is the first launch after a "restore".
    backboardd called `DMPerformMigration`, DataMigrator (pid 92) started and had not finished by the end of the log (~315 s
    of running, 1 kHz tick). Drawing stopped after the first frame (1 swap transaction).
    On the old card the migration had already completed once, which is why the 0047/0048 logs do not have it.
  - Next step: a first boot left alone for 20–30 min until the migration finishes.
- 0050: until iOS draws at least one non-black frame, frames are not copied to the panel (iOS is told
  "presented"), and the kernel text console keeps drawing. Before, backboardd's empty first frame
  covered the console, and during the migration the screen was simply black. **Built**: booter `c1c5a51c…`,
  not run on the phone.
- Owner: 20 min after booting the new image the screen is still black, the heartbeat square blinks.
- **Ran on the phone** (booter `34fd11ba…`, ~18 min, `docs/hw/logs/phone-ios6-0049-migration.log`):
  DataMigrator (pid 94) started, AddressBook gave an estimate of 0 s, then `MobileGestalt: giving up waiting
  for match` ×2 and `Unable to get AppleDiagnosticDataAccess service`. After that nothing from it: no
  `Data migration complete`, no exit. ASL forwarding into the log stops around minute 2. accountsd
  crashes all the time (pc=0); DataMigrator "dropped" its migrator (no dependent migrator).
  SpringBoard does not launch Setup until the migration ends. In QEMU `com.apple.DataMigration.plist` has only
  `Reason`. `LastSystemVersion` (a string in DataMigration.framework) seems to be written at the end.
- `build-booter-sdcard.sh`: `GALAXYS_EXTRA_BOOTARGS` is appended to the arguments. A diagnostic booter
  with `galaxys_sample=120 galaxys_sample_name=DataMigrator` (DataMigrator thread stacks every 2 min),
  same kernel (0050): **built**, `b562fde4…`.
- **Ran on the phone** (booter `b562fde4…`, `docs/hw/logs/phone-ios6-0050-dmsample.log`): the kernel text
  is visible until the first iOS frame (0050 works). DataMigrator stacks: the DataAccess thread waits for accountsd
  (`semaphore_wait` from `Accounts`), the second thread is the IMDPersistence runloop. accountsd crashes at `pc=0` after
  `objc_registerClassPair` in CoreData (the message `_PFMOClassFactoryData` to the new class; the method
  implementation was taken via `class_getClassMethod` and turned out to be null). Battery: polling is alive, on
  unplugging USB STATUS2 goes `2c` → `00`, 61 → 58 %.
- At first I mistakenly put `LastSystemVersion` into `com.apple.DataMigration.plist`: that key
  belongs to DataAccess. The real marker is `BKDataMigratorLastSystemVersion` in backboardd's preferences
  (found in the backboardd code via CFString references). D-028. **Built**: image `09b97be3…` (booter
  `b562fde4…`), checked in p3: `{'BKDataMigratorLastSystemVersion': '10B329', 'BKNoWatchdogs': True}`.
- **Ran on the phone** with image `09b97be3…` (`docs/hw/logs/phone-ios6-0050-sbloop.log`): no migration
  (the D-028 marker worked). But SpringBoard kills itself in a loop (`sigkill SpringBoard[N] ->
  SpringBoard[N]`, pid 73 → 102 → 105 → … every ~30 s) right after `InitializeSystemSoundPorts posting
  message to kill mediaserverd`. backboardd restarts it. mediaserverd[80] after `Data/Stack execution
  not permitted` hangs (st 1, idle > 100 s) and does not hand out the sound ports. In QEMU with `BKNoWatchdogs` it was the same
  (back then "SpringBoard killed, by whom did not fit"). On the old card mediaserverd crashed the same way, but SpringBoard
  got the ports.
- The NX fault addresses: MobileStorageMounter 0xe6000 with mach_header 0xdc000 is the start of `__DATA`
  (`__lazy_symbol`), right after `__symbolstub1`. mediaserverd 0x78000 with the image at 0xf000–0x2e000 is outside the image.
- 0051 (diagnostics): on an exec protection fault print the map entry (range, protection, tag, object) and
  pc/lr/sp/ip/r0/r1/cpsr. **Built**: booter `5ab893ea…`.
- **Ran on the phone** with 0051 (`docs/hw/logs/phone-ios6-0051-nx.log`). All "Data/Stack execution
  not permitted" cases are the same: `pc` = the last 8–12 bytes of an executable page (the ARM stubs of
  `__symbolstub1` at the end of a plugin's or program's `__TEXT`), the fault address = the next page, `__DATA` (rw, max rwx).
  The message comes from a hack in `sleh_abort` (user prefetch abort): when `pc & 0xfff >= 0xff0` the kernel
  pre-faults the next page with `VM_PROT_EXECUTE` too. For `__DATA` that is refused with a message, the result
  is unused, and it does not hurt the program. **It is a false alarm, not the cause of the crashes** (the earlier trampoline hypotheses are withdrawn).
- mediaserverd kills itself after writing a ReportCrash report (looks like a "simulated" report on a
  fatal audio error: we have no audio driver), the next instance hangs. Hypothesis for the
  SpringBoard loop: on the old card (0047/0048) there was no power source, and now (0049) iOS sees a connected
  charger. SpringBoard initialises system sounds (the power connected sound) → waits for mediaserverd →
  kills itself after ~30 s. Check: boot without the USB cable.
- The owner's question: does 0050 (console until the first non-black frame) hide the iOS interface? The 0050/0051 logs
  have only "black frame", there is no "first frame" line, so not a single frame passed the check. But the check
  looked at every 8th row and every 4th pixel, so sparse content on black (text) could slip through,
  and the number of dropped frames was not counted.
- 0052: every pixel is checked; the first 10 and every 50th dropped frame are logged with the address
  and the OR of all pixels; `galaxys_keepcon=0` restores the pre-0050 behaviour (the panel goes to the first iOS frame).
  **Built**: booter `dc400cfa…`.
- **Ran on the phone** without the USB cable (booter 0051 `5ab893ea…`, log `docs/hw/logs/phone-ios6-0051-nousb.log`):
  no `InitializeSystemSoundPorts` and no SpringBoard suicides, after 158 black frames **Setup** appeared
  ("first frame … (after 158 black)"). The charger hypothesis is confirmed → D-029 (0049 hides external power from iOS).
  Battery 21→19 %.
- Touch on Setup: packets arrive (down/up and moves, coordinates at the bottom of the screen where the slider is), backboardd
  drains the queue completely (head catches up with tail). No reaction on the screen. We do not know whether iOS redraws
  the screen at all after the first frame: only the 1st and every 500th present were logged, and 500 was never reached.
  0053: the first 60 presents with times, then every 100th.
- One booter for everything (at the owner's request, not collecting logs drop by drop): D-029 (power hidden), 0052 (full
  black frame check), 0053 (iOS presents with times), 0054 (after the first 8 touches: the mach messages of
  backboardd/SpringBoard/Setup for 1.5 s and thread samples after 300 ms, Setup added to the sampler), 0055 (live log
  on the card, D-030). **Built**: booter `9e04e935…`.
- **Ran on the phone** with booter `9e04e935…`, cable connected (`docs/hw/logs/phone-ios6-0055-bundle.log`):
  - D-029 works: no SpringBoard loop, Setup appeared (first frame at 347 s, after 185 black frames).
  - iOS redraws the screen: presents about 10 times a second, alternating two buffers (42e41000/41639000).
  - Live log: `galaxys-xnulog.bin at sector 95395 (cluster 85251, 1 sectors/cluster)`, no write errors.
    The U-Boot dump overwrote the contents on the card, so the writing itself is not yet checked.
  - **Why touch does not work**: for every event backboardd logs `__IOHIDEventCreate is creating an event
    that is too small for the data of an event type of 11 (104 > 96)`. After touches backboardd sends nothing
    to either Setup or SpringBoard (the 0054 trace: only syslogd and kernel objects). In the iOS 6 IOKit
    (`IOHIDEventCreateDigitizerEvent` creates data of size 0x68; field offsets in
    `…FingerEventWithQuality`) the digitizer structure is 104 bytes: the fields up to minorRadius match ours,
    two more follow. 0048: `GalaxySDigitizer` padded to 104 bytes. **Built**: booter `5136badd…`.
- Full analysis of the 0055-bundle log (at the owner's request), what can be fixed:
  - Quick: timestamps in RAM log lines (right now the chronology cannot be reconstructed: Setup appeared at 347 s, but it is unknown
    where the time went); remove obsolete traces (spawn trace, dyld_slide, exec_mach_imgact, vm_map_pmap_enter,
    port_context, remap, ool, statusbar, swap/pixels, amfi, ios6 syscall: about 1500 of 3400 lines; every line is also drawn
    on the console while the console holds); the prefault message "Data/Stack execution" (a false alarm).
  - Boot speed: SD in PIO without DMA (the CPU waits on every word), console scrolling, a full fsck of the var partition
    on every boot (the partition is dirty after pulling the battery). Measure with timestamps first.
  - Clock: the date is 2026-12-19 16:02 every time, the RTC is not read. The MAX8998 has an RTC on the same I2C bus.
  - Backlight: `UserEventAgent: Error calling IOServiceAddInterestNotification for backlight service`; there is no backlight service.
  - accountsd crashes 5 times (pc=0, CoreData `_PFMOClassFactoryData`), open since D-028.
  - No AppleKeyStore: keybagd, securityd (`aes codec not initialized`, `unable to access hwaes key`), installd:
    the keychain does not work.
  - mediaserverd without audio (crashes and hangs), voiced killed; D-029 only works around it.
  - lockdownd: the device is "Unactivated". Further on Setup will hit activation: that is for the owner to decide.
  - Cosmetic: SpringBoard cannot find FolderSwitcherBG-960h-640w, NewsstandBGWoodTile, BulletinListLinen-960h-640w;
    CoreAnimation fence timeouts (probably the slow CPU).
- **Ran on the phone** with booter `5136badd…`, cable connected, battery pulled without a dump
  (`docs/hw/logs/phone-ios6-0056-touch104.log`):
  - **The live log works (D-030)**: the file on the card holds this boot's log up to the last touch.
  - The `104 > 96` error is gone; backboardd drains the queue right away (head = tail after every packet).
  - The slider does not react. In the 1.5 s after touches backboardd sends nothing to Setup, only to SpringBoard (id 0, 6000101)
    and kernel objects. While a touch is in progress there are no presents (frame 18 → 19 only after release).
  - The CPU is overloaded: in the samples runnable threads (`st 4`) wait 0.3–1.3 s, timeshare priorities dropped to 4
    (base 31) for backboardd, SpringBoard, Setup, configd, launchd, misd.
  - SpringBoard killed itself again after `InitializeSystemSoundPorts` (after the touches): mediaserverd hangs. Setup
    exited with it. Audio is becoming a blocker.
- The next booter (items 1–4 of the analysis): 0056: `[sec.ms]` timestamps on every RAM log line, obsolete traces are not
  written (`galaxys_logall=1` writes everything); 0057: full ASL (escaped brackets, 300 characters, mediaserverd
  always); 0058: every 10 s the CPU share per process, idle and kernel (`galaxys_top=0` disables); 0049: reading the
  MAX8998 RTC at startup and after 20/40/60 s (read-only). **Built**: booter `754a3445…`.

## 2026-12-20 — log 0058 (booter `754a3445…`): boot time, touch, audio
- **Ran on the phone**, log from the card after pulling the battery (`docs/hw/logs/phone-ios6-0058-top.log`). Timestamps
  work. Time per stage: BSD root 12 s → launchd 22 s → fsck 24–61 s (`QUICKCHECK ONLY; FILESYSTEM DIRTY`, then a full
  check, ~37 s; the volume is dirty after every battery pull) → backboardd 79 s → SpringBoard 108 s → Setup 258 s →
  first frame 357 s.
- The MAX8998 RTC reads and runs (+20 s in 20 s), but is set to 2005-01-01: the time was never set. iOS gets the correct date
  from somewhere else (ASL says 2026-12-19).
- **The CPU report (0058) is wrong**: percentages exceed 100. Thread timers on this ARM port do not stop while a thread
  is blocked. 0058 was redone on `computation_metered` from thread_dispatch; idle = interval minus busy.
- **The 0056 filter did not work**: printf lines start with `\r`, and the prefixes do not match. Fixed: `\r` does not go
  into the line buffer.
- 0054 no longer spends 40 lines on messages to kernel objects (`kot != 0`).
- Touch: 4 edges (363–372 s). backboardd still sends nothing to Setup or SpringBoard (only to itself, id 40001).
  SpringBoard sends backboardd id 40002 (620/872 bytes). While a finger is on the screen there are no presents (frame 57 → 58: 1.6 s).
  backboardd in ASL: `CoreAnimation: timed out fence`, `updates deferred for too long`: the render server is starving.
- Audio: the full ASL text from mediaserverd is `VirtualAudio_PlugIn.cpp[725]: HALIsInitingOrExitingListener(): CAException
  thrown: nort` (the HAL is not ready, there is no audio device). After ~45–120 s mediaserverd sends itself SIGKILL
  (`sigkill 2000: mediaserverd[N] -> mediaserverd[N]`), launchd restarts it: 4 cycles per boot.
- **Built**: booter `68e736d1…` (0054 without kot, 0056 with `\r`, 0058 on computation_metered).

## 2026-12-20 — log 0058b (booter `68e736d1…`): the CPU is idle, touch does not reach Setup; 0059
- **Ran on the phone** (`docs/hw/logs/phone-ios6-0058b-top.log`). The corrected CPU report: after fsck the processor
  is **90–99 %** idle (fsck_hfs 98 % at 41–51 s). The boot is slow not because of the CPU but because of waits: SpringBoard
  89 s → Setup 197 s → first frame 265 s with an almost idle processor. The earlier "overload" was a counting artefact.
- The line filter worked (the log is 1719 lines instead of 3154). Frame output did not stop during touches.
- Touch: 6 edges. backboardd sends SpringBoard only `id 0 size 28` and `id 40002 size 28`; SpringBoard sends backboardd
  40002/40201 (CoreAnimation; in iOS 6 the render server lives in backboardd). Setup receives nothing; the Setup main thread
  waits in its run loop (briefly it was in `semaphore_wait` inside PersistentConnection). Stack addresses are translated by
  the `dscwho.py` tool, taking the shared cache slide into account (`shared_region map ... slide=`).
- Analysis of backboardd (static, `apple/bins/backboardd`): `BKSendGSEvent` sends events to the SpringBoard port
  (`GSGetPurpleSystemAppPort`) if the `backlight factor` == 0 or < 1 (`_isDisplayBacklightOff`, a global float);
  SpringBoard sets the factor via MIG BKHIDXX (6000000 SetBacklightFactorPending, 6000001 ...WithFadeDuration).
  backboardd has its own NSLog categories in the `BackBoardLogging` array of the com.apple.backboardd preferences: touch,
  backlight, display, workspace, keyboard, button, prox, multitouch-plugin.
- **0059** (built): right after backboardd starts, the kernel rewrites
  `/private/var/mobile/Library/Preferences/com.apple.backboardd.plist` (BKNoWatchdogs + BackBoardLogging), so the
  card does not need reflashing; `galaxys_bklog=0` disables it. Plus a log of all BKHIDXX requests during the boot with the first
  words of the body (the backlight factor). Booter `677b853f…`.

## 2026-12-20 — log 0059 (booter `677b853f…`): Setup did not appear, my mistake in 0059
- **Ran on the phone** (`docs/hw/logs/phone-ios6-0059-bklog.log`): the kernel wrote backboardd's preferences (446 bytes,
  err 0). But backboardd logs `DMPerformMigration ... System build version changed from (null) to 10B329` and starts
  DataMigrator; it hangs until the end of the log (544 s), SpringBoard does not get permission to start, Setup did not appear.
  Cause: rewriting the file erased the `BKDataMigratorLastSystemVersion` key, which backboardd keeps in the same file.
  The CPU is idle all the time (99 %); accountsd crashes and restarts as before.
- Fixed: `BKDataMigratorLastSystemVersion = 10B329` was added to the written plist. **Built**: booter
  `12169144…`. The file on the card now lacks the key; the next boot with the new booter will rewrite it.

## 2026-12-20 — log 0059b (booter `12169144…`): kernel panic, panic text lost; 0060
- **Ran on the phone**: the owner saw a kernel panic. The live log file (`docs/hw/logs/phone-ios6-0059b-panic.log`)
  ends at 111.6 s: flushing runs on a timer every 5 s, after the panic the timer does not fire, the battery was pulled,
  and the RAM log was lost. In the last crumbs lockdownd (pid 58, creating activation keys) often switches with a kernel
  thread. The written plist is now 515 bytes, DataMigrator did not start again. The cause of the panic is unknown.
- **0060** (built): after the backtrace Debugger() calls `galaxys_panic_flush` once. The SD driver is polled
  (IODelay), so it writes the log file straight from the panic; if the panic came in the middle of a transfer, it first resets the
  CMD/DAT lines and sends CMD12. Booter `f3507603…`.

## 2026-12-20 (night) — spam from missing hardware: 0061 monotonicclock, 0062 syscfg + no-sdio, 0063 accountsd
- The owner's task for the night: fix the hardware errors that spam the logs, test in QEMU.
- Analysis of logs 0058b/0059 (repeats per boot): CoreTime `no mib to monotonic clock conversion` (~18);
  MobileGestalt `giving up waiting for match` (6–10, each one a **5 s wait**) + `Unable to get
  AppleDiagnosticDataAccess service` (6); Wi‑Fi `"no-sdio-devices" property not found`; locationd opens
  `/dev/dlci.spi-baseband.cl1` (22); AppleKeyStore (8–20 in securityd, installd, imagent…); mediaserverd `nort` and
  suicide by its own watchdog (ReportCrash + stackshot = `kernel bkpt handled by KDP`); accountsd pc=0 (36).
  The QEMU bench reproduces almost everything (the same userland, image `q-nowd.img`, `rd=disk0s2`), so it can be checked there.
  Counters: `tools/count-hw-spam.sh <log>`.
- Causes (static analysis, libMobileGestalt/CoreTime in the dyld_shared_cache):
  - CoreTime reads `sysctlnametomib("kern.monotonicclock")`: 32-bit seconds since boot (on an iPhone the PMU publishes it).
  - MobileGestalt `copySyscfgData`: `IOServiceMatching("AppleDiagnosticDataAccess")`; if absent it waits 5 s, then reads
    the `AppleDiagnosticDataSysCfg` property (CFData ≥ 24 bytes, magic `gfCS`). Another 5 s wait is for `IONetworkController`
    (the Wi‑Fi MAC).
  - Wi‑Fi: MobileGestalt/MobileWiFi look for `no-sdio-devices` (non-zero = no Wi‑Fi) under `IOPlatformExpertDevice`.
- **0061**: `kern.monotonicclock` = kernel uptime. **0062** (D-031): an `AppleDiagnosticDataAccess` service with a syscfg of
  a header only (no keys, nothing made up) and `no-sdio-devices = 1` on the DeviceTree root; `galaxys_stubs=0`
  disables it. **0063** (diagnostics): on a user pc=0 print the objc state (at most 3 times).
- The first QEMU run with 0062: **a panic at startup** (`IORegistryEntry::setProperty` before `init()`, my mistake;
  `docs/logs/qemu-ios6-0062-panic-setproperty.log`). The phone booter `27a0390f…`, built before that, would not
  have booted with it: do not use. Fixed.
- **Ran in QEMU** (25 min each, before/after: `docs/logs/qemu-ios6-0061-before.log`, `qemu-ios6-0061-0063-after.log`):

  | counter | before | after |
  |---|---|---|
  | CoreTime monotonic | 16 | 0 |
  | MobileGestalt: 5 s wait | 9 | 3 |
  | MobileGestalt: no syscfg | 6 | 0 |
  | Wi‑Fi no-sdio / device not found / wifi addr NULL | 4 / 2 / 1 | 0 / 0 / 0 |
  | backboardd / SpringBoard / Setup started (`galaxys top` mark) | 36 / 65 / 200 | 31 / 60 / 185 |

  No new messages replaced the old ones (SpringBoard/lockdownd log `WiFi: no WiFi Hardware!` once). The remaining 3
  waits are locationd/atc after `Could not determine UDID version` (not analysed).
- **accountsd, 0063, ran in QEMU** (crashed 3 times): a metaclass created at runtime has on the heap the method
  `+_PFMOClassFactoryData` with **IMP = 0** (cache: `328bfa1f 1e595f90 00000000`); the static CoreData list in the shared cache
  is intact and correctly slid (`327b4ac1` = `30f1cac1` + slide `0x1898000`). A NULL IMP in `class_addMethod` is what
  `imp_implementationWithBlock` returns when libobjc cannot `vm_remap` the trampoline page from the shared
  cache. A hypothesis, not checked. 0064 traces failed `vm_remap` calls (and all of accountsd's).
- Not fixable by the kernel (D-031): AppleKeyStore (needs key bag semantics), audio (mediaserverd), baseband GPS
  (locationd). IOWatchDogTimer/PMU are deliberately not published: they would enable a watchdog that kills SpringBoard.

## 2026-12-21 (night) — accountsd: the mach_vm_deallocate/protect traps did not work (0064, 0065); system sleep (0066)
- **0064** (diagnostics, ran in QEMU, `docs/logs/qemu-ios6-0064-remap-fail.log`): all of accountsd's `vm_remap` calls
  fail with `KERN_NO_SPACE`. This is libobjc's trampoline page (`imp_implementationWithBlock`): libobjc does
  `vm_allocate` of 2 pages, `vm_deallocate` of the second and `vm_remap` of the trampoline text into its place at a fixed
  address. The second version of the trace showed that the target page **stayed occupied** after `vm_deallocate`.
- **Cause.** iOS passes the Mach traps -12 (`mach_vm_deallocate`) and -14 (`mach_vm_protect`) in registers as
  32-bit words (address lo/hi, size lo/hi). But in this kernel `mach_vm_address_t`/`mach_vm_size_t` are 32-bit, and
  the native argument structure reads **size = the address's high word = 0**. Hence `deallocate(size 0)` and
  `protect(size 0)` return success and do nothing. On the phone and in QEMU, from the very beginning, every
  user `mach_vm_deallocate` leaked and every `mach_vm_protect` was ignored. The Leo build already
  decoded this (`ios7leo_vm_deallocate64`), and so did `vm_allocate` (-10) on ARMPBA8 (`ios7lab_vm_allocate`).
- **0065**: the same decoding for -12/-14 with `ios7lab_vmabi=1` (which is in the phone's boot arguments).
  Ran in QEMU: the first calls look right (e.g. `vm_deallocate64 addr=000ac000 size=0000000c`, the
  port array from `task_threads`). accountsd: it was 4 launches and 3 crashes (pc=0) in 25 min, now **1 launch, 0
  crashes, 0 failed remaps**. NX violations unchanged (7), no new crashes.
- **A panic after 0065** (`docs/logs/qemu-ios6-0065-sleep-panic.log`): powerd, which now works, asked for sleep after
  ~25 min idle. The chain `PM response took …` → `disk_sync_callout` → `IOHibernateSystemSleep` →
  data abort. There is no sleep/wake path on the port; on the phone it would be a permanently black screen. **0066** (D-032):
  `checkSystemCanSleep` refuses as with `SleepDisabled`; `galaxys_sleep=1` restores the old behaviour.
  A 2500 s run with 0066 (`docs/logs/qemu-ios6-0065-0066-after.log`): no panic, but **there was no sleep request
  this time** (the moment varies), so the refusal itself is not yet seen working. A 3600 s run (`/root/galaxys-work/logs/night-sleep2.log`
  in WSL): no sleep request and no panic either, accountsd 0 crashes. 0066 is built and in the kernel, it has not been observed firing.
- SpringBoard SIGKILLing itself (fix1b/dealloc/nosleep, not in base) is not a regression from 0061/0062: it follows the 4th–5th death of
  mediaserverd (`InitializeSystemSoundPorts … kill mediaserverd`), base stopped earlier (top mark 258).
- Summary of the 0061…0066 run (2500 s): CoreTime 0, syscfg 0, Wi‑Fi 0, MobileGestalt waits 3, accountsd 0
  crashes, panics 0. backboardd/SpringBoard/Setup at top marks 32/61/181.
- **Phone booter** `local/flash/sdcard-ios6/card/galaxys/booter.bin` SHA-256
  `26d3780e90de69bed9ded21cee8e5a005947a55edd3ed3fa718d863bf8d3b3f9` (0059…0066). Built, **not put** on the card,
  not run on the phone. Booter `27a0390f…` is invalid (the 0062 panic).
- Not closed: AppleKeyStore, audio (mediaserverd kills itself; after `InitializeSystemSoundPorts … kill mediaserverd` SpringBoard also kills itself with SIGKILL, backboardd restarts it),
  baseband GPS, 3 MobileGestalt waits (`udid-version`). Touch and the panic text (0059/0060) are not checked on the phone.
  They are in the new booter.

## 2026-12-21 — mediaserverd hangs in VirtualAudio; phone log 0066; thread timers (0067, 0068)
- **Phone log** with booter `26d3780e…` (0059…0066), `docs/hw/logs/phone-ios6-0066.log`. No panics,
  accountsd's `vm_deallocate64` and remap calls go through. But accountsd still crashes 4 times (pc=0, lr in the shared
  cache, the cause is not yet analysed, QEMU does not show it).
- **Touch on the phone**: the chip delivers touches, the driver puts events into the HID queue, backboardd reads them (in ASL
  `[touch] Digitizer: count 1`, `Path index 1`) and sends SpringBoard messages 0/40002 of 28 bytes. Nothing reaches
  Setup. backboardd reads the queue seconds late, the 4 KB queue (17 events)
  overflows (`HID queue full`).
- **mediaserverd** (QEMU). The ReportCrash reports in `/var/logs/CrashReporter` (taken from the qcow2): 68 times clients
  asked to kill it on an RPC timeout: `fig rpc timeout -- FigPlayerRemoteCreate` (19),
  `AudioSessionSetProperty` (voiced, 43), `InitializeSystemSoundPorts` (SpringBoard, 6). It does not crash, it hangs.
- **0067** (diagnostics): on a SIGKILL to itself, print the user thread stacks (r7 chain) and the
  images outside the shared cache (`dyld_all_image_infos`). Ran in QEMU (`docs/logs/qemu-ios6-0067-mediaserverd-ubt.log`):
  the main thread is in `FigPlayerCMSessionOneTimeInitialization` → `AudioObjectGetPropertyData` → the plugin
  `/Library/Audio/Plug-Ins/HAL/VirtualAudio.plugin` (no symbols). In the second instance, a mutual wait on the
  plugin mutex (the main thread and a dispatch thread via `AudioObjectSetPropertyData`). VirtualAudio builds
  routes on top of physical HAL devices, and CoreAudio takes those from the IOKit `IOAudio2Device`
  (`HAL_IOA2PhysicalDevice`). We have no such service. Only an IOAudio2 driver fixes this (the
  user client protocol has to be recovered from CoreAudio); this is a [DECISION] for the owner.
- **Thread timers.** In the phone log all ready threads of normal priorities sit at 4 (backboardd `p4/55`,
  launchd `p4/31`). Cause: `osfmk/arm/etimer.c` `timer_grab/timer_update` read and write the first 8 bytes of
  `struct timer`, which is `tstamp`, not the accumulator. A thread's CPU time = time since its last run, `sched_usage`
  grows, the priority drops to `MAXPRI_THROTTLE`. Already fixed in the Leo build. **0068** (the same implementation for
  ARMPBA8) ran in QEMU twice: normal thread priorities hold (31), but background daemons with base 4
  (backupd, ptpd, softwareupdated, audio_device_arbitrator…) get almost no CPU in ~20 min: they sit
  ready at the dyld entry (`docs/logs/qemu-ios6-0068-bg-starvation.log`). At the same time locationd/imagent at p31
  wait 1–3 s for the CPU at 95 % idle. So there is one more bug: ready threads do not run while the processor
  is idle. Before, it was masked by everyone being at 4 and taking turns. 0068 is removed from the series until it is fixed.

## 2026-12-21 — scheduler: QEMU ate UART polling (0071), thread timers are back (0068)
- **Why background daemons starved with 0068.** 0069 prints the processor run queue: it is intact (bits = occupied
  levels, `mis 0`), but it holds 30–68 ready threads. The top counter (from `computation_metered`) showed
  "95 % idle", while the processor timers (correct since 0068) showed idle 0 % from early boot.
- **0070** (diagnostics): on every clock tick count the mode (user/kernel), the kernel address and the current thread;
  the top report prints a summary every 10 s and details while the processor is mostly busy (up to 20 times).
  Result in QEMU: 450–560 of ~550 ticks per 10 s are a p95 kernel thread at an address in `RealView_getc`.
- **Cause:** `serial=3` starts `serial_keyboard_poll` (MAXPRI_KERNEL), which every 16 ms calls
  `_serial_getc` and expects -1 right away. `RealView_getc` (pexpert/arm/pe_realview.c, QEMU lab only)
  instead spun up to 0x80000 reads of the PL011 register, and in QEMU every read is MMIO emulation. The thread
  ate ~95 % of the CPU in **all** QEMU runs since the start of the project. On the phone `GalaxyS_getc` does not wait.
- **0071**: `RealView_getc` returns -1 when the FIFO is empty. Ran in QEMU with 0068–0071
  (`docs/logs/qemu-ios6-0068-0071-getc-fix.log`, 1200 s): backboardd / SpringBoard / Setup after top
  9 / 16 / 29 (was 31 / 60 / 185), no ready threads waiting > 60 s (was ~66 of 80), priorities
  vary (imagent p13/31, SpringBoard p15/47 under load), CPU idle time appeared. panic 0.
  mediaserverd/voiced kill themselves 34 times: the system is faster, but mediaserverd still hangs in
  VirtualAudio (no IOAudio2Device).
- QEMU numbers before and after 0071 are not comparable: before, userland got ~5 % of the CPU.
- 0068 is back in the series. For the phone 0068 is the main thing (all ready threads sat at p4 there). 0070 on
  the phone will show where the CPU goes.
- **Phone booter built** (0059…0071, kernel of 09:07): `local/flash/sdcard-ios6/card/galaxys/booter.bin`,
  SHA-256 `6d9468014454375cda4147bae5a922bb377f4cc34059be139d888aceaf8b0090`. Not put on the card, not
  run on the phone. Expected: ready threads not at p4, `galaxys tick` lines (where the CPU goes),
  Setup appearing sooner and touch responding.

## 2026-12-21 — phone log 0071: priorities are normal; touch got x/y = 0 (0072); SpringBoard dies because of audio
- **Ran on the phone** with booter `6d946801…` (0059…0071), `docs/hw/logs/phone-ios6-0071.log`. Setup
  appeared after top 18 (was 19). No panics. The log ends at 323 s, when SpringBoard killed itself
  (the screen went dark).
- **0068 works on the phone**: ready threads are at their own priorities (backboardd p48/55, launchd p31/31,
  locationd p26/31), not at p4. Ticks (0070): the processor is busy early in the boot, after ~200 s it is mostly
  idle (idle 7481 of 8265 ticks in 304 s).
- **Touch.** The touch reaches backboardd (in ASL `[touch] Digitizer: count 1`, `is touching 1/0` correct), but
  `digitizer point: 0.000000 0.000000`. The packet has x = 0x5582, y = 0xf607 (≈0.334, 0.961). From the IOKit in the iOS 6.1.3
  shared cache: `_IOHIDEventCreateWithData` copies the event into the object from +0x20, and
  `_IOHIDEventCreateDigitizerEvent` writes x/y/z at +0x40/0x44/0x48 of the object, so the event base is 32 bytes, and
  the coordinates start at +0x20 of the data, not +0x18. Our structure (0048/0056) was shifted by 8 bytes:
  backboardd read x/y from empty fields. **0072**: the 8 spare bytes moved from the end to after depth,
  offsets pinned with `static assert`. Built, not yet checked on the phone.
- **Why the screen went dark.** The SpringBoard stack (0067): `AudioServicesAddSystemSoundCompletion` (from PhotoLibrary)
  → RPC to mediaserverd → timeout → `FigRPCTimeout_KillAndForceCrashReport` → SpringBoard kills itself.
  The root is the same: mediaserverd hangs in VirtualAudio (no IOAudio2Device).
- **Phone booter** (0059…0072): `local/flash/sdcard-ios6/card/galaxys/booter.bin`, SHA-256
  `40f6a09611b708502935f8f03c1057ea7bc4b5bc86ecee03c9cb9aec5a48fe3b`. Not put on the card.

## 2026-12-21 — a phone panic caused by the fault diagnostics (0073)
- **Ran on the phone** with booter `40f6a096…` (0059…0072), `docs/hw/logs/phone-ios6-0072-panic.log`:
  panic at 147 s, Setup was not reached, the 0072 touch was not checked. `fud` ("Nothing left to do, exiting.") on exit
  accessed 0xc0000008 (the kernel half). Our fault notes (trap.c) then read the words below the fault
  address: `copyin(0xbfffff08)`. In this port `copyin` treats an address ≥ 0x80000000 as a kernel address
  (`copyio_kernel` in bcopyinout.s, with no fault recovery), and the read itself caused
  a `Kernel data abort` in `.Lcopyio_copy8_loop` ← `sleh_abort`.
- **0073**: all diagnostic reads at addresses taken from process registers/memory (the fault notes, peek 0063,
  ubt 0067, the dyld message, the backtrace, the 0040 sampler) go through `galaxys_ucopyin/ucopyinstr`,
  which refuse outside [0, VM_MAX_ADDRESS). `copyin` is unchanged. Built (booter
  `dcf9fad678e801becb3928ae2f5d94c1069db6c80bc5e4d9838b78b38ee58a2f`, 0059…0073), not run.

## 2026-12-21 — log 0073: backboardd sees touches with correct coordinates, but late (0074)
- **Ran on the phone** with booter `dcf9fad6…` (0059…0073), `docs/hw/logs/phone-ios6-0073.log`. No panics.
  After 0072 backboardd logs real points (`digitizer point: 297 913` … `395 931`, screen 640×960).
  Setup does not react to touches. The owner swiped along the bottom of the screen (iOS x ≈ 200 → 560, y ≈ 910).
- backboardd reads an event 4–10 s after the touch. Our NSLog category `touch` (0059) produces 6 lines
  through syslogd per event, syslogd eats 16–34 % CPU. The queue (17 events) overflows on a swipe
  (8 lost), and "released" events are lost too: backboardd sees `is touching: 1` for a long time.
  At 276.2 s backboardd sent Setup a message id 123 (84 bytes); what it is, is not yet clear.
- Where the CPU goes during boot (0070): fsck_hfs ~30 s in a row (25–60 s, up to 95 % CPU) on every
  boot; then syslogd up to 34 %; the rest of the time the processor is mostly idle (waits/timeouts).
- **0074**: the `touch`/`multitouch-plugin` categories removed from BackBoardLogging; finger moves go into the queue
  no more than once per 40 ms and only while ≥ 4 slots are free (press/release are never lost); the Mach message trace
  turns on when backboardd takes events (12 windows of 0.6 s), without syslogd/notifyd/launchd.
  Built: booter `5e680241d659f42a95fd711d31201365e04d5f4a56d20f204982abba6a2bd2b0` (0059…0074), not run.

## 2026-12-21 — log 0074: touches reach SpringBoard, the slider does not move (0075)
- **Ran on the phone** with booter `5e680241…` (0059…0074), `docs/hw/logs/phone-ios6-0074.log`. No panics.
  backboardd takes events right away (head == tail), no more delay. backboardd sends every touch
  as a GSEvent (`id 123`, 140 bytes) to **SpringBoard**: in iOS 6 "slide to set up" is the SpringBoard lock
  screen, Setup.app appears after unlocking. The owner sees a reaction: the slider caption
  disappears or stops shimmering on touch. The SpringBoard main thread is in its normal run loop at that time.
- The slider does not move. (1) In the first swipe T5 is read in batches about every 0.5 s (the fallback poll every 50 ticks,
  CHG is not seen): 2–3 points per swipe. (2) Swipes start at iOS x ≈ 208–224 of 640, while the slider knob in
  iOS 6 is at the left edge (~20–150): either the finger is to the right of the knob, or the picture and touch do not match: needs checking
  against a photo. The picture is shown at 480×720 with 40 px bars at the top and bottom (640×960 → 3/4), touch
  is rescaled the same way.
- **0075**: while a finger is on the screen, T5 is read on every tick (10 ms), regardless of CHG.
- Built: booter `0b6aa459c9066eb4da93fc0f907bafaebcaf47875582b6f6c132fd256205fee7` (0059…0075), not run.

## 2026-12-21 — touch works on the phone; half scale and "Enter Passcode" (0076, 0077)
- **Ran on the phone** with booter `0b6aa459…` (0059…0075), `docs/hw/logs/phone-ios6-0075.log` + the owner's photo.
  **Touch works:** "slide to set up" moved, the "Enter Passcode" screen opened, keys respond.
  0075 solved it (polling the chip every 10 ms while a finger is on the screen).
- Half of the interface (keyboard, status bar, slider) is half size. Cause: libMobileGestalt
  `__copyFrameBufferInfo` takes `main-screen-scale` from `IODeviceTree:/chosen` `display-scale`, and dots per inch
  via IOMobileFramebufferGetDotPitch (selector 7). Neither existed; GraphicsServices itself sets
  2.0 for 640×960, so text has the right size, while images drawn from MG's answer are 1×.
- "Enter Passcode": no AppleKeyStore, `MKBGetDeviceLockState` = -1 (D-034).
- SpringBoard still dies after about 5 min (an RPC to mediaserverd times out): audio is not done.
- **0076:** `/chosen display-scale = 2`, selector 7 → 326; an AppleKeyStore with only the lock state = 3.
  **0077:** the touch diagnostics (status log, Mach traces, thread snapshots) are off, `galaxys_touchdiag=1` turns them back on.
- Built: booter `d164869b9704c7b1867ca1c63684fa4c67228b46b278a843f09c8f90252dc87b` (0059…0077), put on the card, not run.

## 2026-12-21 — mediaserverd: exactly where it hangs (analysis, no code changes)
- Phone log 0075, stacks at suicide (0067, slide 0x02764000): the main thread
  `FigMediaServerStart → FigPlayerCMSessionOneTimeInitialization (pthread_once) → CoreMedia → pthread_mutex_lock`;
  a dispatch thread `CoreMedia → AudioToolbox → AudioObjectSetPropertyData → VirtualAudio → pthread_mutex_lock`;
  the watchdog `FigSemaphoreWaitRelative` → `kill` of itself. Two threads wait on two different mutexes: a deadlock.
  Before each: `VirtualAudio_PlugIn.cpp[725]: HALIsInitingOrExitingListener(): CAException thrown: nort`
  (probably the plugin mutex stays held after the exception on the "no physical device" path).
- VirtualAudio builds devices from the classes `Device_Codec_Aspen`, `RoutingHandler_*_N90_N92` on top of physical
  HAL devices from the IOKit `IOAudio2Device` (the `HAL_IOA2PhysicalDevice` code in CoreAudio, no symbols). There is also
  `NullHALPlugin.pdev` (a physical "Null" device, it loads) and the class `va::Device_Null_Aspen`, but for N90
  VirtualAudio waits for the codec.
- Options: (1) a kernel `IOAudio2Device`: a silent N90 "codec" with a timer instead of DMA (the real solution, the protocol
  has to be recovered from CoreAudio, several sessions; later the WM8994 builds on it); (2) a quick experiment in QEMU:
  disable mediaserverd via launchd overrides on `/private/var`; (3) a quick experiment: hide
  `VirtualAudio.plugin` from mediaserverd (a kernel boot-arg). The owner's choice.

## 2026-12-21 — log 0077: scale fixed, the screen goes dark after the slide (0078)
- **Ran on the phone** with booter `d164869b…` (0059…0077), `docs/hw/logs/phone-ios6-0077.log` + photo.
  2× scale across the whole interface (status bar, battery, full-width slider, the "lined" background), the
  Apple logo appeared at boot. Setup on screen from 211.8 s, no panics.
- At 226 s the owner moved the slider (97,861 → 622,869). SpringBoard deactivates purplebuddy, activates
  `com.apple.mobilephone` and immediately blanks the screen: `BKHIDSetBacklightFactorPending 0`, `[display] Set Blanked: YES`.
- The AppleKeyStore from 0076 is found (`connect_to_service: Obtained connection`), but MobileKeyBag `initUserClient`
  first calls selector 0 with no arguments and drops the connection on error (`Can't open user client`).
  Selector 17 was never called; profiled: `Locking device`. SpringBoard thinks there is a passcode.
- **0078**: selector 0 with no arguments → success (open), the rest as in D-034.
- Built: booter `451890d93617f4a1e1109381048c2178b306867e24e0a66b6c6302630102dc36` (0059…0078), not run.

## 2026-12-21 — log 0078: a kernel panic in copypv, the phone "hangs on the Apple logo" (0079)
- **Ran on the phone** with booter `451890d9…` (0059…0078), `docs/hw/logs/phone-ios6-0078.log`; the phone
  was charging (MAX8998: external power, charging, 51 %). Charging is not to blame: a panic at 218.15 s.
- fsck_hfs ran until 65 s (before ~30 s), SpringBoard and Setup came up, iOS frames were drawn from 211.9 s.
  The 0078 keystore works: `selector 0 (open)` → `selector 17 (lock state -> 3, no passcode)` from imagent,
  wifid, securityd.
- voiced killed itself (watchdog, waiting for mediaserverd) at 218.03 s; at 218.15 s in a voiced thread, a `read()` of a compressed file:
  `panic: Kernel stack memory corruption detected`: `decmpfs_read_compressed → cluster_copy_upl_data →
  uiomove64 → copypv → __stack_chk_fail`.
- The cause is two port bugs that met:
  1. `copypv` (osfmk/arm/loose_ends.c) checks the same condition twice, and the "physical page →
     user address" copy (every `read()` through a UPL) is a plain `bcopy`: with no page fault
     recovery and with privileged writes that bypass user page protection.
  2. `copyinframe` (bcopyinout.s; `OSBacktrace` calls it, and the DEBUG kernel calls that on every UPL creation/commit)
     sets `thread->recover` and does not clear it, and the error path does not pop r4 off the stack. The next
     kernel page fault without its own recovery (here a `bcopy` into a page of the dying voiced) "recovers"
     into `_copyinframe_error` and returns with someone else's stack → the copypv canary.
- **0079**: copypv uses `copyout`/`copyin` if one side is a user address (bcopy only for kernel/physical pairs),
  `KERN_FAILURE` on error; copyinframe restores the previous `recover` on both paths and pops r4.
- Built: booter `eb9f8a5f5d500246885dacdedc551d35c73fe8a65a9160992d7d4b5e8bf035a5` (0059…0079), not run;
  a QEMU smoke run started.

## 2026-12-21 — log 0078b: without the charger iOS shut the phone down on battery
- **Ran on the phone** with booter `451890d9…` (0059…0078) without the cable, `docs/hw/logs/phone-ios6-0078b.log`.
  MAX17040: 6 % / 3612 mV at start, 5 % / 3570 mV at 110 s (on PC USB charging the 0078 log had 51 % /
  3802 mV: the voltage under charge inflates the estimate, the battery is actually almost empty).
- 173.6 s: `SpringBoard: Shutting down immediately due to kIOPMPSAtCriticalLevelKey battery notification`:
  a normal iOS shutdown based on our battery driver's data; 196 s `Userspace shutdown begun`, SpringBoard and
  backboardd exited, launchd finishes off the stuck ones (ubd). No panic. mediaserverd still kills itself.
- Booter `eb9f8a5f…` (0059…0079) put on the card at the owner's request, the SHA on the card verified.

## 2026-12-21 — log 0079: after the slide, language selection, then SpringBoard kills itself because of audio
- **Ran on the phone** with booter `eb9f8a5f…` (0059…0079), charging (49 %), `docs/hw/logs/phone-ios6-0079.log`
  + photo: about 10 s after the slide the Setup language screen opened (the 0078 keystore works), then the Apple logo
  for ~1 min and Setup again. No panics, the kernel ran for 300+ s.
- Why the interface restarted: `SpringBoard: InitializeSystemSoundPorts posting message to kill mediaserverd`,
  0.5 s later `sigkill SpringBoard -> SpringBoard` (214 s and 299 s). mediaserverd still kills itself every ~20–40 s
  after `HALIsInitingOrExitingListener(): CAException thrown: nort`, and so does voiced. Without a working
  mediaserverd SpringBoard's system sounds do not initialise: an audio driver is needed (D-035).

## 2026-12-21 — silent IOAudio2Device driver, first QEMU run (0080)
- Patch 0080 (D-035, work in progress): `GalaxySAudio.cpp` publishes `IOAudio2Device` "Galaxy S silent codec"
  (transport 'bltn', 44.1 kHz, 16-bit stereo input/output streams, mute/volume controls) with an
  `IOAudio2DeviceUserClient`; a timer advances the zero timestamps instead of DMA. `galaxys_audio=0` disables it.
- **Ran in QEMU** (600 s, `/root/galaxys-work/logs/night-q0080.log`): no panics, `IOAudio2Device published`;
  mediaserverd opens a user client (type 0) and registers a notification port (refcon 0x21), but makes no memory
  maps and no external method calls. `nort` is still thrown, mediaserverd and voiced still kill themselves, SpringBoard
  still SIGKILLs itself. The HAL apparently rejects the device after registering for notifications; next: find what
  CoreAudio reads after registerNotificationPort (registry properties, what VirtualAudio expects for N90).

## 2026-12-21 — VirtualAudio builds a route on the silent codec (0080 controls, 0081 VirtualAudio log)
- **0081** (diagnostics): VirtualAudio reads its log level from the preference `logpriority` in the domain
  `com.apple.audio.virtualaudio` (VirtualAudio 10B329 +0x86ec; error … minutiae). Right after launchd spawns
  mediaserverd the kernel writes `/private/var/mobile/Library/Preferences/com.apple.audio.virtualaudio.plist` with
  `minutiae` (mediaserverd runs as mobile: the write under /var/root fails with EACCES). `galaxys_valog=0` disables it.
- Static analysis of VirtualAudio: the device factory (`DeviceFactory_Aspen`, +0x7be80) picks the device class by UID,
  so "Codec" → `Device_Codec_Aspen` (our UID was right). `nort` is thrown by +0x113ac when the initial route
  activation returns failure. A public ioreg dump of an iPad 2 (iOS 5, CS42L63, gist EchoLiao/ipad2_ioreg) shows a
  real `AppleEmbeddedAudioDevice` "Codec" of this generation: `clock domain` 'I2Sm', no `transport type`, stream IDs
  100/200, and controls: `jack` (outp/inpt, read only), pass-through toggles `fm2r`/`bb2w`/`w2bb` with
  `property selectors`, `dmut`, master `vlme`, `vlme`+`mute` per codec element, output `dsrc` selector on element 4
  (xref/voic/codc), input `vlme`/`mute`/`dsrc` (emic/imic). For N90, VirtualAudio's `PV_GetCodecElement`
  (+0x11d0e4) maps headphones/headset/TTY/dock → element 1, receiver → 3, speaker → 4.
- 0080 now publishes that layout (elements 1–4). **Ran in QEMU** with elements 1, 3, 4 only (`night-q0080b`):
  VirtualAudio logs `Device_Codec_Aspen.cpp[582]: SetPropertyData(): Property [mute/outp/2] is not supported`, then
  `ProcessRoute: 'who?'`, `Routing Not Supported`, `nort`. Element 2 added.
- **Ran in QEMU** with elements 1–4 (900 s, `docs/logs/qemu-ios6-0080-audio-route.log`): **no `nort`**, no route
  errors. mediaserverd reads control values (method 2) and sets the volume (method 6, controls 0x64/0xc8); there is
  no StartIO and no memory map yet (nothing plays). The second mediaserverd instance (pid 82) lives to the end of the
  run, SpringBoard and Setup stay up, no `InitializeSystemSoundPorts … kill mediaserverd`. The first instance
  (pid 47) killed itself at top 21, before it opened the device (early-boot slowness under emulation; not analysed).
  No panics.
- Phone booter built with 0080 + 0081: kernel `927eb9cd…`, booter
  `3162c00bbd43063c678dfc6d16432233b600fcf335c92eee734c7c95a3679fa4`, put on the card at the owner's request,
  the SHA on the card verified. Not yet run on the phone.
- Open: method 2 is called with values (0x130–0x140) that are not our control IDs (we answer 0); method 6 sets 0x64
  and 0xc8, which look like the stream IDs 100/200. The meaning of the method arguments still has to be checked
  against CoreAudio `HAL_IOA2PhysicalDevice` before real sound (WM8994).

## 2026-12-21 — **Ran on the phone: Setup stays up and reaches "Connect to iTunes"** (0080, 0081)
- Booter `3162c00b…` (0059…0081). After the slide and the language/country screens Setup reached the
  activation screen "Connect to iTunes" and stays on it: no more Apple logo and Setup restart. The audio
  driver removed the last cause of the SpringBoard restarts (mediaserverd no longer kills itself, so
  `InitializeSystemSoundPorts` does not kill SpringBoard).
  (status bar "Searching…", battery indicator, the kernel tick square at the top right).
- The device is "Unactivated" (no baseband, no activation record), so Setup asks for iTunes activation. How to get
  past activation is a [DECISION] for the owner. No log from this run yet.

## 2026-12-21 — phone log 0081; Setup Assistant skipped in the SD image (D-036)
- **Phone log** (booter `3162c00b…`, `docs/hw/logs/phone-ios6-0081.log` + `-crumbs.log`): the same run as the
  "Connect to iTunes" photo. No `nort`; mediaserverd reads the controls, sets the volume and, unlike QEMU, **starts
  IO** at 208 s (`goin`, method 0, maps the status page and both 64 KB buffers). 26 s later it kills itself
  (`sigkill 2000`, no ASL message before it); the second instance comes up and only sets the volume. voiced also
  kills itself once. Setup is not affected. Why mediaserverd dies after StartIO is the next audio task (the timer
  timestamps are the first suspect).
- **SpringBoard and Setup** (static, SpringBoard 10B329 +0xc3ad4, +0x983d8): Setup runs when the purplebuddy app
  exists and `PSSetupAssistantNeedsToRun()` or `brickedDevice` holds; `brickedDevice` is lockdown `BrickState`, true
  while the device is Unactivated, so preferences alone cannot skip Setup. Setup 10B329 writes `SetupDone`,
  `SetupVersion = 3`, `SetupFinishedAllSteps`.
- **D-036** (owner: "skip Setup"): `tools/make-sdcard.sh` renames `/Applications/Setup.app` to `Setup.app.off` in p2
  and writes `com.apple.purplebuddy.plist` (user mobile) in p3. xpwn `mv` leaves the `/Applications` item count at 49
  instead of 48; two `fsck.hfsplus -fy` passes repair it, then the alternate volume header is copied as before;
  fsck of p2 and p3 "appears to be OK". `GALAXYS_KEEP_SETUP=1` builds the old image.
- **Ran in QEMU** twice (900 s `docs/logs/qemu-ios6-0082-nosetup.log`, 600 s `night-q0082ns2`): installd
  `Ignoring Setup.app.off`, Setup is never spawned, SpringBoard stays up (no exits, no panics), launches MobilePhone
  and MobileMail in the background, the display is unblanked with a full-screen non-black frame (centre pixel
  `ff55809f`, not the Setup linen) and is blanked again by the idle timer. The QEMU screendump shows only the kernel
  console (the lab PL111 does not show iOS surfaces), so what exactly is on screen is not confirmed.
- Card image built: `local/flash/sdcard-ios6/galaxys-sd-ios6.img`
  `e32722297c66b9556de61735bfc92eccdc523e08125f3485996a8f3d4c78df0e` (booter `3162c00b…` inside). Applying it
  means writing the whole image to the card (fresh `/private/var`). Not yet run on the phone.

## 2026-12-21 — **Ran on the phone: iOS 6 lock screen** (D-036 image)
- The owner wrote image `e3272229…` to the card. After boot the phone shows the **iOS 6 lock screen with the stock
  wallpaper**, then the display goes dark. Matches QEMU (unblank, then the idle timer blanks it). The port has no
  Home/Power button driver yet, so once blanked there is nothing that wakes the display; a touch on a blanked
  display does not wake iOS.
- No log: the new image's FAT had no `galaxys-xnulog.bin`, and the live log (D-030) writes only into an existing
  1 MiB file. `make-sdcard.sh` now creates it (image `067d26b7a161ad4c075619c2eb1bcdd5add9bb4dd6c5fb288c317cd5cefbd8f1`,
  only the FAT differs); on the card already written the owner can create the file by hand.
- Next: GPIO buttons (Home, Power, volume) as an iOS HID button service, so the display can be woken and unlocked.

## 2026-12-21 — power cut broke `/private/var` (D-037); buttons (0082)
- **Phone log** (`docs/hw/logs/phone-ios6-0082-lockscreen.log`, created by hand on the card as 1 MiB
  `galaxys-xnulog.bin`): the boot after the lock-screen run. The owner had to cut the power (dark display, no
  buttons). fsck: root OK; Data "QUICKCHECK ONLY; FILESYSTEM DIRTY", then the full check finds overlapped extents
  (Calendar.sqlitedb-wal, com.apple.mobilecal.plist, com.apple.mobilephone.plist), bitmap under-allocation, wrong
  counts; "Limited repair mode … could not be repaired", launchd reboots at 67 s. The Data volume had no journal.
- **D-037**: `make-labroot.sh` makes `var.hfs` with `mkfs.hfsplus -J`. **Ran in QEMU**: `/dev/disk0s3 on
  /private/var (hfs, … journaled …)`, "hfs: Initializing the journal", fsck quickcheck clean.
- **0082 buttons**: the touch service polls GPH2-6 Power, GPH3-5 Home, GPH3-2/GPH3-1 volume (active low,
  inputs with pull-up, 20 ms debounce) and enqueues iOS 6 keyboard events, Consumer page: Menu 0x40, Power 0x30,
  Volume 0xE9/0xEA. The event layout is from IOKit 10B329 `_IOHIDEventCreateKeyboardEvent` (40 bytes, usagePage and
  usage 16-bit at +0x20/+0x22, down at +0x24). The service also lists the Consumer Control usage pair.
  `galaxys_keys=0` disables it. The QEMU build gets `galaxys_keytest=N` (Home through the PL050 service).
- **Ran in QEMU** (`galaxys_keytest=60`, 900 s, `docs/logs/qemu-ios6-0082-homekey.log`): with the display blanked
  by the idle timer, "keytest: home down -> queued", backboardd reads the queue, SpringBoard sets the backlight to
  1.0, "[display] will unblank", "Set Blanked: NO". The Home key wakes the display. Setup is still skipped.
- **Built** for the phone: kernel `97328493…`, booter `7c7cff4c762a5aa4f9a87267d63888a080b762d74f831211cdab0a303023afa1`,
  card image `4bfc58627ba7187ddbc8482f80db44af3ceff08d965bc77b60c69c42b2c51250` (journaled var, no Setup, live-log
  file, this booter inside, checked from the FAT). Not yet run on the phone; the GPIO levels and pulls are logged
  (`[galaxys-keys] before/after`).

## 2026-12-21 — **Ran on the phone: buttons, unlock, home screen, Settings** (0082, image `4bfc5862…`)
- Log `docs/hw/logs/phone-ios6-0082-buttons.log` (live log from the file in the image). Boot: Data quickcheck clean.
- GPIO at start: GPH2CON 00000313 DAT c5 PUD 4540, GPH3CON 00000003 DAT a6 PUD 5240; all four keys read released.
- 182 s lock screen shown, 190 s blanked by the idle timer; **197 s Home -> "will unblank", display on**;
  200–201 s a touch drag 68,704 -> 443,713 (slide to unlock) -> **home screen**; 250 s **Settings
  (com.apple.Preferences) opened**, 276 s Home -> back to the home screen; 360 s auto-lock, 364 s Home wakes it again.
- **Power** (0x0C/0x30) at 327 s is queued but nothing happens (the blank at 360 s is the auto-lock, ~60 s after the
  last input). Volume keys not pressed. mediaserverd still kills itself once (221 s), as in 0081.
- Next: why SpringBoard ignores the Power usage (the lock button path in backboardd/SpringBoard 10B329).

## 2026-12-21 — M8 GPU investigation, first pass (`docs/hw/gpu-m8.md`)
- Owner report after the buttons run: the system works but is very slow. The tick samples show the CPU
  ~100% in user mode while the phone is used (the `galaxys top` summary line is wrong, it says idle 99%).
- Extracted IMGSGX535 73.16.1 (+ IOAcceleratorFamily, IOSurface, IOMobileGraphicsFamily) from the 10B329
  kernelcache (`tools/kc-kext-extract.py`), disassembled and annotated it (`tools/thumb-annotate.py`). Compared it with
  the SGX540 DDK 1.8 in the aries kernel (CyanogenMod `android_kernel_samsung_aries` @ `5e3dce22`).
- Result: Apple's kext programs SGX535-only registers (BIF banks, 16 directory lists, the 535 clock-gating
  layout), and its microkernel and the GL driver's shader compiler target the SGX535. The SGX540 has one memory
  context, a 28-bit GPU address space, no 2D core, 4 USE pipes and moved ID registers. Reusing Apple's GPU stack
  on the SGX540 is not feasible; any GPU path is a reimplementation (months).
- Static analysis only. **[DECISION]** for the owner: options (a)–(d) in the document. Recommended: speed up the
  software path (write-back cache, 1 GHz, profiling), plus an SGX540 power-up/ID probe in the next booter.

## 2026-12-21 — GPU option (b) chosen (D-038); SGX540 probe 0083 built; microkernel source found
- Owner chose M8 option (b). **D-038**: our own SGX540 driver, in steps.
- **0083 `GalaxySSGX.cpp`**: 30 s after start it logs CLK_SRC0/2, CLK_DIV0/2, CLK_GATE_IP0, APLL/MPLL/EPLL/VPLL,
  NORMAL_CFG, BLK_PWR_STAT and the computed G3D clock. Then it switches the g3d clock gate (CLK_GATE_IP0 bit 8) and
  the G3D power domain (NORMAL_CFG bit 2, waits for BLK_PWR_STAT bit 2) on, in the Linux order. It reads
  CORE_ID/REVISION/DESIGNER (0x20–0x2C), the clock-gating, power, event and BIF registers, checks the SGX TIMER
  (0x144) over 1 ms, write/read-backs BIF_DIR_LIST_BASE0 (restored), logs VIC2 bit 10, and switches the GPU off
  (`galaxys_sgx=2` keeps it on, `=0` disables the probe). It is registered from `galaxys_register_battery()`
  because AppleARMPE.cpp has CRLF lines.
- **Built** for the phone: kernel `7736cdf3…`, booter
  `987266b6e9166665a0f36ea2109798a349c9a6dcdfebaebef19e29a1fbcf5f9b`. Not run. QEMU is not affected (Galaxy S only).
- **Microkernel**: the owner's `local/backup/cm-7.2.0-galaxysmtd.zip` has the SGX540 userland. `libsrv_init.so`
  (sha256 `5acc88a0…`, not stripped) holds the microkernel: USSE `pbuKernelProgram` 23752 B, `pbuKernelTAProgram`
  22072 B, `pbuKernelSPMProgram` 18968 B, `pbuKernel3DProgram` 29064 B, and PDS `g_pui32PDSUKERNEL_*`. The matching
  kernel part is DDK 1.6.16.4131 (aries `android-samsung-2.6.35` @ `f89c72dd`). Extracted to `/root/rfx/sgx540`
  outside the repo.
- Next: the owner runs booter `987266b6…`, then the probe log decides step 2 (port of DDK 1.6.16 services).

## 2026-12-21 — **Ran on the phone: the SGX540 answers under XNU** (0083); DDK 1.8 source in `local/sgx`
- Log `docs/hw/logs/phone-ios6-0083-sgxprobe.log` (booter `987266b6…`). At 40 s:
  - clocks: CLK_SRC2 0 (SCLK_A2M), APLL 800 MHz, A2M /4 → **G3D 200 MHz**; U-Boot leaves every clock gate and power
    domain on (GATE_IP0 7fffffff, NORMAL_CFG ffffffff, BLK_PWR_STAT bf);
  - **CORE_ID 01140000, CORE_REVISION 00010200 (1.2.0)**, POWER 1, BIF_CTRL f700;
  - SGX TIMER counts (0x30f8 ticks per ms = 12.5 MHz = 200 MHz / 16); BIF_DIR_LIST_BASE0 write/read-back works;
  - then G3D switched off (NORMAL_CFG fffffffb, gate bit 8 cleared). No side effects: the UI came up as before.
  - Also seen: a long Power press opens "slide to power off", and the slider starts launchd's userspace shutdown at 300 s.
- Now in `local/sgx` (not ours, not in git):
  - the PowerVR DDK 1.8@869593, default target
    **SGX540 rev 120** (OMAP4430), with microkernel sources, USSE/PDS assemblers, prebuilt 540 binaries and the
    preprocessed sources they were built from;
  - openpvrsgx `letux/pvrsrvkm-1.8.869593` @ `a675ef48`: its `eurasia_km` is identical to the DDK's kernel part
    (199 files, only build glue differs), so the GPL kernel side and the microkernel sources are one build.
- `tools/sgx-ukernel.sh`: builds useasm/uselink/pdsasm natively in WSL (one bison compatibility fix in a copy of
  cparser.y). The DDK's preprocessed sources reassemble **byte for byte** into its prebuilt SGX540 microkernel (ukernel,
  TA, SPM, 3D, 2D) and PDS programs. The current sources assemble too (slightly newer `sgx_utils.asm`; the SGXMKIF
  structures are the same).
- Next (D-038 step 2): port the DDK 1.8 kernel services + the host-side init (`srvinit` `sgxinit.c`) into XNU and boot
  this microkernel.

## 2026-12-21 — D-038 step 2: DDK 1.8 services + srvinit in the kernel (0084); **ran on the phone: the services come up, the microkernel does not start yet**
- Patch `0084-galaxys-sgx540-services.patch` (D-039): the DDK 1.8@869593 services kernel part (30 files) and the
  user-side `srvinit` + `srvclient` glue are built into the Galaxy S kernel. Our layers: `sgx/GalaxySSGXOS.c` (XNU OS
  functions), `sgx/GalaxySSGXSys.c` (S5PV210 system layer), `sgx/GalaxySSGXUM.c` (srvinit's environment; bridge calls
  go straight to `BridgedDispatchKM`), kernel services in `GalaxySSGX.cpp`. The DDK sources are copied in at build time
  from `local/sgx` by `tools/sgx-prep.sh` (+ `patches/sgx/`); without them the kernel builds without the services.
- First phone run was wasted: the `GALAXYS_SGX_DDK` flag went to `IOS7LabHIDTouch.o`, but C++ objects are `.cpo`, so the
  0083 probe ran instead. The reboot after the lock screen in that run was iOS's own low-battery shutdown (4 %,
  "Shutting down immediately due to kIOPMPSAtCriticalLevelKey").
- Second run (log `docs/hw/logs/phone-ios6-0084-sgxsrv.log`, booter `97364466…`), at 40 s:
  - `core init ok` in 498 ms: services initialised, SGX device registered, clocks on;
  - srvinit runs to the end of the host side: 244 KiB of GPU memory, MMU (PD at 0x46e99000), init scripts, microkernel
    loaded, `EUR_CR_EVENT_KICK`;
  - **the microkernel never reports init**: `PollForValueKM: Timeout` on `ui32InitStatus`, still 0 two seconds later;
    no SGX interrupt; EVENT_STATUS only TIMER (0x20000000), HOST_ENABLE SW_EVENT. The rest fails from there
    (`PVRSRVInitSrvDisconnect: KM returned 24`). The system keeps running.
- Checked since: the KM and srvinit builds agree on the layout of every shared structure (SGX_BRIDGE_INIT_INFO 2060 B,
  SGXMKIF_HOST_CTL 68 B with InitStatus at 0, init scripts, bridge packages): compiled one probe in both environments.
- Lead: Samsung's Galaxy S kernel (project-voodoo `linux_gt-i9000` @ `ae936e5e`, `arch/arm/mach-s5pv210/clock.c`) and
  mainline `s5pv210.dtsi` (xc-racer99, who ran DDK 1.17 on S5PV210) both put the G3D clock on **MPLL / 10 = 66.7 MHz**;
  U-Boot leaves it on SCLK_A2M at 200 MHz. `EnableSGXClocks` now sets MPLL / 10 before power-up.
- Also added `galaxys_sgx_diag()` after a failed srvinit: the init scripts, every non-zero SGX register, and an SGX MMU
  walk for HostCtl / TA3DCtl / kernel CCB / event kicker (does the GPU's PTE point at the page the CPU writes?).
- **Built**, not run: booter `574c8efcdc9951544463b8a9885b5b31d155bc174001de44df8b8069bc8f73ae`.
- Next: run it; if the microkernel still does not start, the diag lines decide between clock, MMU and PDS setup (done below).

## 2026-12-21 — **Ran on the phone: the SGX540 microkernel starts under XNU** (0084, D-038 step 2 milestone)
- Run with booter `574c8efc…` (log `docs/hw/logs/phone-ios6-0084b-sgxclk.log`): G3D on MPLL / 10 = 66.7 MHz; still no
  InitStatus. The new diag showed the microkernel *was* running: no BIF fault (BIF_INT_STAT only FLUSH_COMPLETE), every
  shared structure mapped by the SGX MMU onto the page the CPU uses ("MATCH"), and registers the microkernel itself
  programs (EVENT_PDS_ENABLE, OTHER_PDS_EXEC/DATA, EVENT_TIMER). In `sgx_init.use.asm` the timer is started right after
  the `stad` of `ui32InitStatus = PVRSRV_USSE_EDM_INIT_COMPLETE`, so the GPU had written the flag and the CPU did not see it.
- Run with booter `bd8ec0ee…` (log `-0084c-sgxmem.log`): the memory snapshot never triggered: SGX540 has
  `SGX_FEATURE_MULTI_EVENT_KICK`, the start goes through `EUR_CR_EVENT_KICK2` (0x0AC0), not `EUR_CR_EVENT_KICK`.
- **Cause: this ARM pmap ignores the cache mode a mapping asks for.** `pmap_enter` takes the PTE attributes from the
  physical page (`pmap_get_cache_attributes`: write-through unless the page is marked `PMAP_OSPTE_TYPE_NOCACHE`), so
  `kIOMapInhibitCache` gave a write-through mapping: CPU writes reached RAM (the GPU read its setup fine), CPU reads hit
  stale lines (the GPU's writes stayed invisible). Fix in `gsgx_k_alloc_pages`: flush, then
  `pmap_set_cache_attributes(pn, VM_WIMG_IO)` for every GPU page (strongly ordered; also rewrites the kernel's own
  mapping of the pages); back to `VM_WIMG_WTHRU` on free.
- Run with booter `71c1f56c1a430cb13e8eb987e17e102d74c0024fe82dca1c6b3b5bf3b3c75f0d` (log
  `docs/hw/logs/phone-ios6-0084d-sgxuncached.log`), at 40 s:
  - `core init ok` (627 ms), **`srvinit ok` (2648 ms)**, 244 KiB of GPU memory;
  - **HostCtl InitStatus 1**; the microkernel timer runs: `ui32TimeWraps` 191 → 2629 in 2.4 s (≈ 1 kHz, as configured);
    no assert, no lockup; the system keeps running.
  - Open: `0 SGX interrupts handled` although EVENT_STATUS shows SW_EVENT (a0004000) with HOST_ENABLE SW_EVENT and
    HostCtl InterruptFlags 4. The polled LISR does not see or clear it.
- Next: find why the polled LISR does not fire (counters in the next build), then the first CCB command (SGX
  GetMiscInfo / DDK compatibility check through the microkernel).
- Later the same day: interrupt counters added for the open LISR question (LISR polls, last EVENT_STATUS seen,
  handled, MISR and timer runs; logged with the bring-up summary). **Built**, not run: booter
  `442ce1fd1e48c393dff140e57745d132e99f5cf74c75fa6256b43c63fe54608f`. Owner paused the GPU work here.
- Note: `srvinit ok` means `PVRSRVFinaliseSystem` passed `SGXGetMiscInfoUkernel`, i.e. the microkernel already
  answered one kernel CCB command (DDK/build-options compatibility check) by polling, without interrupts.

## 2026-12-22 — SGX540 stand-in for QEMU; the missing GPU interrupts were a kernel bug (0085)
- `sgx/GalaxySSGXStub.c` (in 0084, compiled in only when the board is not the Galaxy S): a software SGX540 for the QEMU lab.
  It provides the ID, status and timer registers, "starts" on the microkernel kick, takes commands from the kernel CCB
  through the SGX page tables, answers GETMISCINFO and raises SW_EVENT. It proves the driver around the GPU, not the GPU:
  no microkernel or shader runs in it. Run: `rd=md0 galaxys_sgx=3` on the lab kernel (`build-kernel.sh hd2 debug armpba8`).
- After srvinit the driver now sends 20 GETMISCINFO commands and counts the interrupts for them.
- **The bug from the phone reproduced in QEMU** (commands answered, `LISR polls 0`), so it is not the hardware. The LISR
  poll is a thread call, and thread calls did not run while the bring-up thread slept:
  - `_enable_preemption` masked interrupts *before* reading cpsr, so it always took the "interrupts were off" exit: it
    returned with IRQs off and never looked at a pending preemption. Every spinlock unlock and IOLog did that;
  - the next `IOSleep` then busy-waited with IRQs off for its whole length.
  - Fix (patch 0085, D-040): xnu-hd2's own correct code, which was enabled for the HD2 board only.
- First iOS boot with the fix hung at the root mount: with IRQs on, `IODelay(1)` turned into a sleep of about a timer tick,
  because `ml_delay_should_spin` was a stub returning FALSE, and the PIO SD driver does one IODelay per word. It now spins below 100 us.
- Checked, **ran in QEMU**: `LISR polls 322, handled 22, MISR runs 22`, 20 of 20 commands answered with 20 interrupts, 0
  page faults (first run of the fix); the same bring-up during an iOS boot (`docs/logs/qemu-sgx-stub-0085.log`); iOS
  reaches SpringBoard at about the speed of the old kernel (guest 220 s against 190 s, hosts loaded differently).
- **Correction:** the same iOS run panicked later, at guest 290 s, in the rw locks (next entry). Booter
  `8858f5e0c61e9c76b762806aaaf67367f9fdab323a28936be4b5ba65b8113abc` has that bug and must not be used.
- Next: the first drawing command: a fill through the DDK's transfer queue, checked by the CPU reading the memory back.

## 2026-12-22 — Working preemption exposed two bugs in the ARM rw locks (0086)
- Panic with 0085 in QEMU, iOS, guest 290 s, process backupd: `lck_rw_lock_shared_to_exclusive(): lock` … not held, from
  vm_fault. Two bugs in `osfmk/arm/hw_lock.s` (unmodified xnu-hd2 code), both need another thread to run while the lock is held:
  - `lck_rw_try_lock_exclusive` ignored `want_upgrade`, so it also took a lock that another thread held after an upgrade;
  - `lck_rw_lock_shared_to_exclusive` with other readers present jumped to the *shared* slow path. The right function
    was in `locks_arm.c` all along, with nothing referring to it.
- Checked, **ran in QEMU** (`docs/logs/qemu-rwlock-0086.log`): a temporary in-kernel stress test (5 threads, 6 s) finds two
  owners within the first 25 operations on the old code and none in about 165,000 on the new; the same kind of test on
  mutexes finds nothing (55,000 locks). Two iOS boots in parallel, 540 s each (guest 740 s): SpringBoard stays up, no
  panic. Not proven: that the two bugs are the only cause of that panic; it was seen once.

## 2026-12-22 — The first drawing job for the SGX540: transfer-queue fills from the kernel (0087); built, not yet run on the phone
- Patch 0087 builds the DDK client library's transfer queue (3D core path) next to srvinit. After the 20 test commands
  the bring-up creates a memory context and a transfer context, fills a 64x64 ARGB8888 surface with one colour, then a
  rectangle not aligned to the 16x16 tiles with another, and compares all 4096 pixels (`sgx/GalaxySSGXTQ.c`).
- `tools/sgx-ukernel.sh` now also assembles the transfer queue's shaders and PDS programs, identical to the DDK's prebuilt ones.
- The QEMU stand-in does the bookkeeping of transfer commands (context CCB, sync objects, status values) and draws nothing.
- Checked, **ran in QEMU** (`docs/logs/qemu-sgx-fill-0087.log`): both fills are queued, taken by the stand-in through the
  context's own page tables with no page fault, and completed; the pixel check then reports 4096 wrong pixels, as it
  must there. So the driver path is proven and the drawing is not: only the phone can show it.
- Also fixed: `gsgx_k_map_phys` printed a backtrace per call (`IOMemoryMap::getVirtualAddress` does that here).
- The same kernel booted iOS in QEMU (330 s, guest 380 s): 20 of 20 commands, both fills completed, SpringBoard started, no panic.
- **Built**: booter `cbe4226c029e5df837887fe7b474d5c9621b646ad0950f38fa3de384eeca5623` (0084-0087), kernel `f3eb6fc9…`.
  Expected on the phone: `20 of 20 test commands answered, 20 interrupts`, then `GPU fill test PASSED`. On a failure the log has the
  wrong pixels, the MMU fault address and the 3D core's registers (`tq: regs`).
- Next: the phone run; then a fill of the real framebuffer.

## 2026-12-22 — **Ran on the phone: the SGX540 draws under XNU** (0084-0087, D-038 step 2 done)
- Booter `cbe4226c…`, log `docs/hw/logs/phone-ios6-0087-sgxfill.log` (236 s, no panic, SpringBoard not restarted).
- `GPU fill test PASSED`: both transfer-queue fills are pixel-exact, 4096 of 4096. Queued in 251 and 217 us, finished 220
  and 192 us later; 2 interrupts. `BIF_FAULT` 0, no lockups. `BIF_INT_STAT` reads 00008000 afterwards; not looked into.
- The interrupt fix (0085) works on the hardware: 20 of 20 test commands with 20 interrupts; one command takes 59-89 us.
- Unchanged from earlier runs: mediaserverd kills itself once, backupd aborts twice, fud faults once.
- Reading the dump: the RAM log file keeps the tail of an older, longer run behind the valid part. Use
  `tools/galaxys-xnulog.py`, which cuts at the length in the header.
- Next: a GPU fill and copy into the real framebuffer, then the scaling of the iOS frame to the panel on the GPU.

## 2026-12-22 — The iOS frame goes to the panel through the SGX540 (0088, D-041); ran in QEMU, not yet on the phone
- Patch 0088. One transfer-queue blit per frame scales 640x960 to 480x720 with the bilinear filter. The surface pool
  (28 MB) and the panel buffer are mapped into the GPU's address space once. `pexpert/arm/galaxys_gpu_present.h` holds
  the decision "GPU or CPU" and is shared by the phone and the lab; the blits are in `sgx/GalaxySSGXTQ.c`.
- Before it takes over, the GPU scales a 64x64 test picture to 48x48 from cached memory; position, filter and the
  pixels around the target are checked. If it is only right after a cache flush, frames are flushed too (and the log says so).
- The CPU copy stays as the fallback: queue error, 500 ms timeout, wrong picture (3456 samples, on the first 8 frames
  and on every 100th). `galaxys_gpu_present=0` switches the GPU path off.
- The log compares both ways in one run: the first 5 frames after the GPU is ready are still copied and timed on the CPU.
- Checked, **ran in QEMU** (`docs/logs/qemu-gpu-present-0088.log`), iOS boots of 330 s with SpringBoard started and no panic:
  - normal: self-test passed, 8 GPU frames, 3456 of 3456 samples right in each;
  - `galaxys_gpu_fault=1` (wrong pixels from the 4th frame): noticed on that frame, back to the CPU copy, iOS goes on;
  - `galaxys_gpu_fault=2` (never finishes from the 4th frame): given up after 500 ms, back to the CPU copy, iOS goes on.
  - At the first blit at least 10 KB of the 16 KB kernel stack were free.
- **What this does not prove**: in QEMU a CPU loop draws in place of the GPU (seconds per frame, so the lab times mean
  nothing). Whether the SGX540 reads the cached surfaces correctly, filters as expected and is faster is for the phone.
- **Built**: booter `6d291efcd7487ab369128ef8767d927540d12b76de9129ff57df0d0bbe06161f` (0084-0088), kernel `4e6270b7…`.
  Expected in the phone log: `tq: blit test PASSED`, `iOS frames go through the GPU (0)`, 5 `frame copied by the CPU in
  … us`, then `frame N … on the panel after … us`. If it fails: `GPU present: OFF after … frames: <reason>`.
- Next: the phone run and the two times; then the G3D clock (66.7 MHz now, the vendor kernel's rate not checked yet).

## 2026-12-22 — **Ran on the phone: the SGX540 scales the iOS frames**, 13 times faster than the CPU (0088)
- Booter `6d291efc…`, log `docs/hw/logs/phone-ios6-0088-gpupresent.log` (306 s, no panic, ended by a normal shutdown).
  Owner: "it lags, but it got noticeably faster; now it is frames per second, not seconds per frame".
- One frame: CPU copy 83.7 ms (5 frames, all within 0.2 ms), GPU 6.5 ms on average over 400 frames, queued in 0.3 ms.
- Self-test: 2304 of 2304 pixels right, no cache flush needed, largest filter error 1 of 255. Every checked frame
  (3456 samples each) was right; the CPU fallback never came into play. At least 10 KB of kernel stack stayed free.
- So the output no longer limits the frame rate: in animations frames follow each other after 10-20 ms, with gaps of
  50-200 ms and more in between.
- **What limits now** (tick samples while the owner used it, 140-200 s): `GalaxyS_putc` alone takes 11-40 % of the ticks. The
  kernel sends every log character to a UART nobody has connected, 87 us each, also the lines that the RAM log
  filters out. On top, 8-43 % of the ticks are missing (interrupts off for longer than a tick), and 9-24 % land on the
  instruction after interrupts come back on; most of that is probably the same printing, not proven.
- Patch 0089: kernel log on the UART only with `galaxys_uart=1`. RAM log, SD card log and screen console unchanged.
- **Built, not run**: booter `22417c2c87b175f212946deee8c490a423a35a909008914a055863724789db99` (0084-0089), kernel `5ebd269c…`. The QEMU
  lab does not use this file, so only the phone can show the effect.
- Next candidates, in this order: compile the kernel with optimisation (it is `-O0` now, also for RELEASE), CPU at 1 GHz (U-Boot
  leaves it at 800 MHz), write-back instead of write-through caches (needs cache maintenance for the GPU's surfaces).

## 2026-12-22 — **Ran on the phone: 40-45 frames per second** without the UART log (0089)
- Booter `22417c2c…` (0084-0089, SHA on the card checked), log `docs/hw/logs/phone-ios6-0089-uartoff.log` (381 s, no panic, 1900 frames
  through the GPU, all sampled frames right, 6.5 ms per frame on average).
- In active phases 100 frames take 2.2-2.7 s: 37-45 frames per second; in 0088 the one full stretch gave 6 (the use was not
  the same, so this is an indication, not a benchmark). `GalaxyS_putc` is gone from the tick samples; after 170 s almost no
  ticks are lost.
- First iOS frame at 139 s instead of 150 s. Before it, 30-70 % of the ticks are still lost. Until iOS takes the panel each log line
  costs about 40-60 ms: the kernel's screen console draws and scrolls with interrupts off. About 820 lines come in that phase,
  so this looks like the largest part of the boot time that can still be saved. Not measured separately.
- Battery: on the cable from the start until about 373 s, "charging" all the time, 54.4 % -> 53.8 % (raw 366a -> 35c8). It loses charge.
- mediaserverd kills itself, now twice (239 s, 373 s; the second time within a second of the cable being pulled).

## 2026-12-22 — battery charging: the driver runs the charger, iOS sees the cable (0090, D-042)
- Owner: "fix charging in the system". Two causes: nobody set the charge current (the driver only read the PMIC; the
  value in its registers was never logged), and iOS was told that no cable is there (D-029).
- 0090: charge current, limits and the full/hot/cold stops as in D-042, `galaxys_charge.h`. The cable is looked at every 2 s (was
  20 s). Battery temperature from ADC channel 6. A `[galaxys-battery] charge:` line on every change and once a minute: cable
  type, limit, percent, mV, temperature, registers. The registers as found at boot are logged too.
- **Host test** `tools/tests/charge-test.sh`: 3967 checks, 0 failed. It found a real fault in the first version: a disturbed
  bus could put a wrong value into a neighbouring PMIC register. Now each bit is read back; the bus disturbed at 431 points, no
  wrong register or value.
- **Ran in QEMU** (`docs/logs/qemu-charging-0090.log`, the driver against the chip model `galaxys_battery_sim`): three iOS boots of
  430 s, no panic. Unplug and plug-in are followed within one poll. With the cable shown, SpringBoard keeps its pid to the end (the D-029
  loop does not come back). At 4 % on the cable iOS stays on. mediaserverd kills itself once in all three, also
  with the cable hidden, so that is not new.
- **Not shown by QEMU**: the ADC sequence, the FSA9480 answers, the real charge rate, and whether the charging chime (audio
  StartIO works on the phone only) upsets mediaserverd. The status bar icon was not looked at.
- **Built, not run on the phone**: booter `7cffbc41a59e69e381707cc43b6a6f119e27ea7e65fdd9ece15339836e51e960` (0084-0090), kernel `cfe1400e…`.

## 2026-12-22 — **Ran on the phone: the battery charges, iOS shows it** (0090); re-plug fixed (0091)
- Booter `7cffbc41…` (0084-0090, SHA on the card checked), log `docs/hw/logs/phone-ios6-0090-charging.log` (442 s, no panic, normal shutdown).
  Owner: "everything seems to work, the icon appears and disappears when the charger is connected or removed".
- Charger as found at boot: CHGR1 0a CHGR2 80, that is 475 mA. On a wall charger (FSA9480 type 40) the driver set 600 mA (5d a0).
- Charge on the cable, phone running: 54.4 % -> 55.7 % in 407 s, about +11 % per hour. In 0089 it was about -6 % per hour (cable
  type not known there). Gauge estimates over a few minutes, so only the direction is certain.
- Battery temperature: 30.8 C at boot, 38-40 C later. Plausible, not compared with a thermometer. The stop at 50 C, the full
  stop and a PC port did not occur.
- SpringBoard did not restart with the cable shown. mediaserverd killed itself once (348 s), as before.
- ONOFF1 reads 2b: BUCK1/2 are on although their bits are 0 (external enable pins), so the driver's own guard would refuse to switch
  LDO4 on. It was on already.
- **Two faults found in the log, fixed in 0091:**
  1. without a cable the PMIC resets CHGR1/CHGR2 and takes no writes. The driver counted failures and gave up after five, so after a
     long unplug a wall charger would have stayed at 475 mA without our temperature and full stops. The log has three such failures;
  2. `IOMemoryMap::getVirtualAddress()` logs a backtrace on every call: 144 of them from the ADC reads.
- **Ran in QEMU** (`docs/logs/qemu-charging-0091.log`): cable out for 140 s, then in: 600 mA set again, no failed write. Host test: 3989 checks, 0 failed.
- **Built, not run on the phone**: booter `0e71dfaeccd029db854fb34ff4c62e61472d4d8f1c072e367f53424889a3839d` (0084-0091), kernel `e64617ef…`.
- Owner's next task: the GPU (D-038 step 3).

## 2026-12-22 — GPU for the iOS UI: how it is drawn now, and a way in (analysis, D-043 proposed)
- Static analysis of QuartzCore, OpenGLES.framework and GLEngine (10B329): `docs/hw/gpu-gles.md`. backboardd uses the software renderer only
  because no EAGLContext can be created; it asks again while it has none. GL is one plugin with 17 `gli*` functions.
- Compile probe: IMG's GLES 2.0 driver, GLSL compiler and services client for armv7 iOS: 158 of 163 C files build. Not linked, not run.
- No kernel change, no new booter.
- Next: the owner's decision on D-043, then step 1 (our plugin loads in QEMU and reports "no context").

## 2026-12-22 — GPU step 1: our plugin loads instead of Apple's GLEngine (0092, D-043 accepted)
- The owner approved D-043. `userland/gleng` is the plugin, `tools/build-gleng.sh` builds it (clang + ld64, no Apple SDK), `build-kernel.sh`
  puts it into the kernel image. The kernel writes it to `/private/var/GLENGINE` and changes the path string of OpenGLES.framework in the
  mapped shared cache (one wired page, in memory only). The system partition is not touched.
- **Ran in QEMU** (`docs/logs/qemu-gleng-0092.log`): backboardd loads GLENGINE, gets "no pixel format" and keeps the software renderer; SpringBoard
  starts and frames come as before, no panic. With `galaxys_gl=0` there is no `[gx]` line and the boot looks the same.
- backboardd asks for GL again and again (over 30 times in this run), so a working plugin will be picked up without a restart.
- A mistake on the way: the first path address (0x325959b9) was the tail of the string; the kernel refused to patch it. Right is 0x325959a5.
- Not run on the phone. Next: step 2, user processes reach the GPU.

## 2026-12-22 — GPU steps 2 and 3: user processes reach the GPU, IMG's GL driver runs inside iOS (0093)
- **Step 2.** `/dev/gx` carries the PowerVR services bridge for user processes. GPU memory is mapped into the process as normal uncached memory; when a
  process ends, the kernel closes its connection and frees what it left. `patches/sgx/0002` makes the DDK's memory barriers real.
- **Step 3.** The plugin now contains IMG's GLES 2.0 driver, its shader compiler and services client (150 objects, 1.4 MB) with our own OS layer and EGL
  stand-in. The first process that loads it runs a self-test: two GPU fills, then four off-screen GL frames (clear, triangle, texture, render to texture),
  checked at 14 points altogether (the fills are checked at all 4096 pixels).
- The plugin still reports "no pixel format", so iOS keeps drawing in software.
- **Ran in QEMU** (`docs/logs/qemu-gx-gl-0093.log`, `galaxys_gl=7`): connection, 11 heaps, memory, command queue, GL context, both shader programs, framebuffer
  object complete, GL error 0 everywhere. The child that dies with everything open is cleaned up (244 KiB). backboardd stays alive, 24 frames, no panic.
  **Pixels are not checked there**: QEMU has no SGX, the stand-in only completes the commands, so the tests end with FAILED by design.
- A mistake on the way: the stand-in ignored 3D and clean-up commands, the driver waited for them and crashed backboardd while it destroyed its context.
  The stand-in completes them now, and after a failed test the context is left alone.
- `tools/build-gleng.sh` failed without the DDK after the rewrite; fixed, both ways build.
- **Built, not run on the phone**: booter `751d80048c772a948681007c004c81f7993daac9622378f6bb7a9373f838541e` (0084-0093, boot-arg `galaxys_gl=7`), kernel `a60b00c5…`. It
  also holds 0091, which has not run on the phone either.
- Interfaces for step 4 (dispatch table, contexts, share groups, IOSurface) are written down in `docs/hw/gpu-gles.md`.
- Next: the phone run of this booter; meanwhile step 4 (EAGL).

## 2026-12-22 — phone run 0093: a user process draws with the GPU; the GL frames stay empty; fix (0094)
- **Ran on the phone** (booter `751d8004…`, `docs/hw/logs/phone-ios6-0093.log`, 324 s, ended by a normal shutdown, no panic).
- **Step 2 done on the phone.** backboardd connects through `/dev/gx`, maps GPU memory (normal uncached) and fills a surface: 4096 of 4096 pixels right,
  1.4 ms and 1.2 ms. The child that dies with everything open is cleaned up (244 KiB). The in-kernel GPU frames go on beside it, all samples right.
- **Step 3 not yet.** IMG's GL driver starts in backboardd, both shader programs compile (184 ms and 29 ms), GL error 0, the framebuffer object is complete, but
  all 14 points still hold the old value, even after a plain clear.
- **Cause: two omissions in our EGL stand-in**, visible in the QEMU log of 0093 too (flags 71, render flags 10):
  1. by default this driver's `glFinish` only processes the geometry of a normal surface and leaves the render for the swap, and we have no swap. The driver's
     setting `FlushBehaviour` is 2 now: `glFlush` and `glFinish` start the render, as iOS expects;
  2. the surface had no colour space. The driver takes "unknown" as "no colour output" and asks for a depth-only render.
- The stand-in in QEMU completed such commands without a word; it now reports a scene that would draw nothing (0094).
- For the next run: at the first wrong point the test prints how many pixels were written and a grid of them, and the kernel prints the GPU's registers
  (`GXIOC_REPORT`, 0094). New fifth check: `glReadPixels` from the framebuffer object.
- **Ran in QEMU** (`docs/logs/qemu-gx-gl-0094.log`): every frame of the test is a full render with colour now (flags 73/62, render flags 400), none that would draw nothing; the grid and the register report arrive in the log; backboardd stays alive, 20 frames, no panic. Pixels cannot be checked there.
- 0091 (charger after a re-plug): the cable was in for the whole run and came out at the very end, so the fix is still untested on the phone.
- **Built, not run on the phone**: booter `e06b03bcd338b4460fb83ef8d38971e683b5ce6dea38eec8d892bbedf5b71116` (0084-0094, `galaxys_gl=7`), kernel `968b9fd2…`.
- Next: the phone run of this booter, then step 4 (EAGL).

## 2026-12-22 — phone run 0094: OpenGL draws on the phone; why the lock screen "hangs"; a dark panel (0095)
- **Ran on the phone** (booter `e06b03bc…`, `docs/hw/logs/phone-ios6-0094.log`, 305 s, normal shutdown, no panic).
- **Step 3 done.** IMG's GL driver draws in backboardd: all 12288 pixels written; clear, triangle, texture and framebuffer object show the right colours, GL error 0,
  2.4 to 4.8 ms per test frame at 66.7 MHz. The test said FAILED with 6 wrong points, but the test was wrong: it read the surface from the top, while with
  `PVRSRV_FLIP_Y` the first row in memory is y = 0, as in a framebuffer object. Every "wrong" colour is the one expected in the mirrored row. Fixed, with two
  points that tell a mirrored triangle.
- **The lock screen hang** (the owner: it freezes when it appears, then works again, perhaps after Home). SpringBoard sets an 8 s idle timer at 132.8 s; the first
  frame comes at 146.1 s; at 146.6 s iOS switches the backlight off. We have no backlight, so the last picture stayed on the panel. Two slides at 147.7 s and
  150.4 s went to a display that was off; Home at 162.5 s woke it and everything worked. The logs of 0090 and 0093 show the same.
- **0095**: SpringBoard's backlight factor 0 now paints the panel black with the FIMD window colour map (AMOLED: black is off), anything else shows the picture again;
  a panic always lights the panel. An 8 s idle timer set before the first frame becomes 45 s. `galaxys_dark=0` turns both off.
- **Ran in QEMU** (`docs/logs/qemu-dark-panel-0095.log`, `galaxys_gl=15`, Home pressed by the test): the timer switches the panel to dark, Home lights it, no panic.
  Not covered there: the FIMD registers, and the longer timer (iOS set no 8 s timer before the first frame in that run). The GL context and its surface are now also
  destroyed after the test (`galaxys_gl` bit 8), without trouble.
- 0091: the cable came out at 206 s and did not come back, so charging after a re-plug is still untested.
- **Built, not run on the phone**: booter `c0c69ea627e3978e2afa2af448d89eb35d74490a29e994f7144abc7f69c69f1c` (0084-0095, `galaxys_gl=7`), kernel `4eb3c71b…`.
- Next: step 4 (EAGL).

## 2026-12-22 — iOS draws its interface through our OpenGL (0096, D-043 step 4)
- **EAGL is connected** (`userland/gleng/gx_eagl.c`, `gx_dispatch.h`). backboardd (only it, `galaxys_gl` bit 16) is offered an OpenGL ES 2.0 renderer, and QuartzCore
  changes from the software to the GL renderer by itself: contexts, share groups, 149 functions of Apple's dispatch table, IOSurfaces as textures and render targets.
- **Kernel (0096, `patches/sgx/0003`)**: memory that iOS allocated is wired page by page and mapped for the GPU, so surfaces are not copied. Before the CPU reads a
  frame that the GPU drew (sampling, CPU fallback), its cache lines are dropped.
- **Found on the way**: QuartzCore gives the row length of every image with `GL_UNPACK_ROW_BYTES_APPLE`, which IMG's driver does not know (GL error 0x500 in the first
  run; images whose rows do not follow each other would have come out skewed). Handled in our `glPixelStorei` and upload functions. The fixed shaders say
  `sampler2DRect`, which ES does not know; the names are changed in our `glShaderSource`. Many small surfaces start 32 bytes into a page; at first they were copied,
  now the GPU reads them in place, as textures start and advance in 32-bit words.
- Before a swap iOS notifies the plugin (`gliSetInteger` 705) and we call `glFinish`, so that the display never shows an unfinished frame. (The phone run below
  shows that this does not wait for the right surface.) There are more swaps than notifications because a layer that fills the screen is shown directly.
- **Ran in QEMU** (`docs/logs/qemu-eagl-0096.log`, `galaxys_gl=29`, Home pressed by the test): SpringBoard comes up, 10 frames through GL, 3 programs linked, no GL
  error, the panel goes dark and wakes, backboardd and SpringBoard stay alive, no panic. **The pictures are not checked**: QEMU has no SGX, the screen stays black there
  and the self-test says FAILED by design.
- **Built, not run on the phone**: booter `7fd7ca3877dfa42dd5e13bba2ca8c2d653e6008392c2396571efa962894671a6` (0084-0096, `galaxys_gl=21`), kernel `ee2f344a…`. It also
  holds 0095 and 0091 (charging after a re-plug), which are untested on the phone. The way back is booter 0094 or `galaxys_gl=0`.
- Risk: IMG's shader compiler calls `abort()` on an internal error, which would end backboardd.
- Next: the phone run; if the picture is right, the G3D clock from 66.7 to 200 MHz as a separate patch.

## 2026-12-22 — phone run 0096: iOS on the GPU; frames shown before they were finished (0097)
- **Ran on the phone** (booter `7fd7ca38…`, `docs/hw/logs/phone-ios6-0096.log`, 219 s, normal shutdown, no panic). **iOS draws its interface with the SGX540**: both
  self-tests pass, no GL error, backboardd and SpringBoard stay alive until the shutdown, the lock screen and the slider work.
- **The owner saw** a fallback to the CPU at some point, and the picture shaking while scrolling.
- **The fallback**: the 100th GPU frame (184.9 s) differed from iOS's surface in 703 of 3456 samples, so 0088's check switched the scaling to the CPU for good,
  90 ms a frame instead of 12. Rendering itself stayed on the GPU.
- **Cause: the frame was copied while the GPU was still drawing it.** Our wait before a swap took 27 us, far too short for a full screen. iOS takes its
  surface off the framebuffer object before it swaps, IMG's driver starts the render then, and `glFinish` waits for the target that is bound now, a different one. The
  copy to the panel can then show what the buffer held before, a few frames back: a likely reason for the shaking, to be confirmed on the phone.
- **0097, plugin**: before a swap, and before a surface is given back, wait until the surface's own count of finished renders has caught up.
- **0097, kernel**: a wrong picture is copied once more; the CPU takes over only after three wrong ones in a row.
- **Why QEMU missed it**: the stand-in finished every render at once, so nobody ever had to wait. `galaxys_sgx_slow=<ms>` makes it late.
- **Charging after plugging in while iOS runs (0091) works**: the cable came at 119 s, the first write to the charger failed, the retry 4 s later succeeded, 600 mA,
  3640 -> 3842 mV. A second plug-in within one run is still untested.
- **Ran in QEMU**:
  - `docs/logs/qemu-slow-gpu-0097.log` (`galaxys_gl=29`, `galaxys_sgx_slow=30`, Home pressed by the test): after `glFinish`, 5 of the first 10 frames still had an
    unfinished surface, which is the bug of the phone run; now they are waited for, up to 25 ms. No GL error, no panic, backboardd and SpringBoard stay alive.
  - `docs/logs/qemu-repeat-frame-0097.log`: one broken frame (`galaxys_gpu_fault=3`) is repeated and the GPU goes on; with lasting faults (`=1`) the CPU takes
    over after the third wrong picture.
- **Built, not run on the phone**: booter `9f3e07be8f84a6a857ef59a621958e1d7749c7124ec9db63503b66c082f0aafb` (0084-0097, `galaxys_gl=21`), kernel `4cfc61e9…`.
- Next: the phone run: is the shaking gone, does the GPU stay on. If it still shakes: there is only one panel buffer and the GPU copies into it while it is being
  shown. Then the G3D clock from 66.7 to 200 MHz.

## 2026-12-22 — phone run 0097: home screen and an app on the GPU; the screen flickers between two pictures (0098)
- **Ran on the phone** (booter `9f3e07be…`, `docs/hw/logs/phone-ios6-0097.log`, 239 s, no panic). iOS got further than ever: home screen, a "Low Battery" alert, Game
  Center with its sign-in page. The GPU stayed on for the whole run: 2200 frames, about 6.7 ms each, all 30 checked ones right. No GL error.
- **The owner saw many graphical glitches** (video, 60 fps). Frame by frame: the screen changes between two pictures. One is right; the other has a right strip around the
  alert and, above and below it, an old frame of the unlock animation: no icons, two dock icons flying in at the edges.
- **What it is**: iOS draws into two buffers in turn and repaints only what has changed. On the video they change about every 83 ms, the rate at which iOS drew
  then (200 frames in 16.7 s). The copy to the panel is right, so the buffer itself holds the old picture.
- **Cause**: `failed to allocate 640 x 960 IOSurface`, 82 times. We have room for 8 frame-sized surfaces and iOS had used them all up by 173 s. QuartzCore asks for its
  buffers with `IOSurfaceBufferTileMode = true`; our kernel answered "not tiled" (selector 25) and refused to change that (selector 24). A buffer therefore never matched
  the next request, and iOS took a new one and kept the old. A frame without a buffer is lost while its changes count as drawn, so one buffer stays wrong
  until that part of the screen changes again. (That last step is read from QuartzCore's code, not observed.)
- **It is not new**: run 0096 had 12 such failures, and the QEMU log of 0096 has 95. I only looked for GL errors and panics there.
- **0098**: the kernel remembers the tile mode and reports it. The pixels stay linear, which is how the GL plugin and the panel copy read them. New log lines say who takes and
  gives back frame-sized surfaces, with a table once none is left.
- **Ran in QEMU** (`docs/logs/qemu-tile-mode-0098.log`, same boot arguments as the 0096 run, Home pressed by the test, about three times as long): 2 frame-sized surfaces
  asked for instead of 109, no failure instead of 95, 10 frames through GL as before, no panic. The pictures cannot be checked there.
- **Built, not run on the phone**: booter `1def3ea1d93d3480f524c1f2d66b0bdffcd3e3423a856db73d2ad6b0ad274d9e` (0084-0098, `galaxys_gl=21`), kernel `7a96e64b…`.
- Seen, not looked into: iOS shows each finished frame about 5 times (1000 swaps for 200 frames), and every time the GPU copies it again.
- Next: the phone run: is the flicker gone, is there tearing while scrolling (one panel buffer). Then the G3D clock from 66.7 to 200 MHz.

## 2026-12-22 — phone run 0098: the flicker is gone; sometimes a thin dark line (0099)
- **Ran on the phone** (booter `1def3ea1…`, `docs/hw/logs/phone-ios6-0098.log`, 321 s, normal shutdown, no panic). The fix of 0098 works: 4 requests for frame-sized surfaces,
  no failed allocation (82 in run 0097). The GPU stayed on, over 1100 frames, about 6.7 ms each, all checked samples right.
- **The owner**: better, but sometimes there are lines on the screen. The photo of the lock screen shows one dark line across the full width of the wallpaper, one panel row
  thick, near iOS row 508 (error a few rows). The check in 0088 looks at every 10th row only and would miss it.
- **Suspected cause, not proven**: how large textures are loaded. The wallpaper is one 640x960 texture of 2.4 MB (seen in QEMU). IMG's driver lets the GPU copy it out of a
  ring of 128 KiB, 16 or 32 rows at a time, while the CPU refills the ring. Row 512 is a border between two such pieces. If a piece is overwritten or read at the wrong moment,
  one row is wrong, and only now and then. Against it: the brightness of the line changes at about x = 256 and 512, which this does not explain.
  Another candidate is the rendering itself: row 512 is also a border between the GPU's macrotiles.
- **0099, plugin only** (no kernel patch):
  - The CPU writes textures directly (the driver's own hint `DisableHWTQTextureUpload`), without the ring.
  - New self-test at the start of backboardd: loads 640x960 pictures whose pixels tell their row and round, draws them 1:1, compares every row; 8 pictures with the
    driver's way, 4 with the CPU's. It logs wrong rows and whose content they show. If only the GPU's way is right, iOS gets that one.
- **How to read the next log**: wrong rows only with "GPU" = the cause is found. None at all = the test does not catch it. Wrong rows with both = the rendering.
- **Ran in QEMU** (`docs/logs/qemu-texture-upload-0099.log`): both ways run through, no GL error, 10 frames of iOS, backboardd and SpringBoard stay alive, no panic. Every row is
  wrong there because the stand-in draws nothing, so QEMU says nothing about the line.
- **Built, not run on the phone**: booter `903db0a04a1c49130bf6a435c3ac1a5a3f51471a34ba372c8e50571ca72f8f45` (0084-0098 and the new plugin, `galaxys_gl=21`), kernel `8e0d6d2d…`.
- Next: the phone run: is the line gone, what does "upload test" say. Then the G3D clock from 66.7 to 200 MHz.

## 2026-12-22 — phone run 0099: no lines seen; "slide to power off" now meant to switch the phone off (patch 0099)
- **Ran on the phone** (booter `903db0a0…`, `docs/hw/logs/phone-ios6-0099.log`, 245 s, no panic). The owner noticed no artifacts. No failed surface allocation, over 600 frames by the
  GPU, 5 to 9 ms each, all checked samples right.
- **Texture test**: 0 wrong rows in 8 pictures loaded the driver's way and in 4 loaded by the CPU. So the suspicion about the ring is **not confirmed**: either the test does not
  catch it or the cause is another one. The lines came only now and then and this run was short, so they do not count as fixed. The CPU's way stays. The test cost about 14 s
  before the lock screen; it now runs only with bit 32 of `galaxys_gl`, and bit 64 gives the driver's way back.
- **The owner**: "slide to power off" does not switch the phone off, it ends in a black screen with the blinking square.
- **Correction**: the entries for runs 0088 to 0098 say "normal shutdown". That was wrong. launchd had begun the shutdown and the log stopped soon after; no phone log shows
  the disks being synced or the kernel's last step.
- **Why, two causes**:
  - `ubd` never ends, not even by SIGKILL. It sits in `gethostuuid()`, which waits in the kernel, uninterruptible, for `IOPlatformUUID`, and nothing published that. launchd
    waits 20 s for it and then some more. In run 0099 all other processes had ended 3.4 s after the start of the shutdown.
  - The kernel's halt function did a reset (SWRESET) for "halt" as well.
- **Patch 0099**: the kernel publishes an `IOPlatformUUID` (made up, the same on every device). "Halt" clears PS_HOLD (0xE010E81C bit 8), as U-Boot and Linux do on this phone.
  Before that the RAM log goes to the card once more. Jobs that are still there 6 s after backboardd was told to end are killed. "Restart" is still SWRESET.
- **Ran in QEMU** (`docs/logs/qemu-power-off-0099.log`, new boot-arg `galaxys_offtest=60`: SIGTERM to launchd): the shutdown takes 6 s instead of 27, `ubd` ends by SIGTERM, nobody had to
  be killed, disks synced, "MACH Reboot". A second run with the GL plugin: 10 frames of iOS, backboardd and SpringBoard alive, no panic.
- **Not covered by QEMU**: that test ends in "restart", not in "halt", and there is no PMIC. Read from backboardd's code: the slider calls `reboot2(RB_HALT)`, which the kernel turns into
  the new branch.
- **Built, not run on the phone**: booter `8978c4c56b8035cb230ee80fa8676506d80b2a928a4018158aef68c7efaf0ce5` (0084-0099, `galaxys_gl=21`), kernel `4df0018e…`.
- Next: the phone run: power off without the cable first, then with it (the PMIC may keep the power on while a charger is there; the screen should stay dark). Then the G3D clock
  from 66.7 to 200 MHz.
- **Second phone run of booter `903db0a0…`** (`docs/hw/logs/phone-ios6-0099b.log`, 546 s, the longest so far with the GPU; no panic, no GL error, no failed surface allocation, all checked
  samples right). The texture test again found no wrong row. The log holds no shutdown, so it says nothing about power off. mediaserverd killed itself twice (189 s and 267 s) and was
  started again, as before. Battery at 8 % on a wall charger, 3.68 V, unchanged over 4 minutes with an idle system.
- Booter `8978c4c5…` is on the card (hash checked), not run yet.

## 2026-12-22 — phone run 0100: the shutdown runs to its end (patch 0099)
- **Ran on the phone** (booter `8978c4c5…`, `docs/hw/logs/phone-ios6-0100.log`, 195 s, no panic, GPU on, no GL error). The slider was used on battery power: the cable was pulled at 179 s.
- For the first time a phone log holds a whole shutdown: begun at 185.8 s, `ubd` ended by itself with status 0, nobody had to be killed, `reboot(RB_HALT)`, disks synced, last line
  "power off (PS_HOLD low)" at 194.9 s. 9 s in all; before, launchd alone needed over 20 s.
- The last log flush works: without it these lines would not be on the card.
- **What the log cannot show**: that the power is really gone. The line is written just before PS_HOLD is cleared. Only a look at the phone tells.
- The lock screen comes about 15 s earlier, since the texture test no longer runs (first frame of iOS at 150 s, 165 s before).
- Not tested yet: power off with the cable plugged in.
- Next: the G3D clock from 66.7 to 200 MHz, as its own patch.

## 2026-12-22 — GPU at 200 MHz (0100): faster GPU, but the CPU is what limits
- **Why 66.7 MHz was wrong**: that is only the start value in Samsung's `clock.c`. The same kernel sets the GPU to SCLK_A2M / 1 = 200 MHz (`cpufreq.c`), its SGX driver says
  200000000, and it keeps VDD_INT at 1.1 V for that. U-Boot leaves the clock at 200 MHz; it was our own code that lowered it.
- **Patch 0100**: 200 MHz if the PMIC reports 1.1 V or more for VDD_INT (BUCK2), 100 MHz from 1.0 V, else 66.7 MHz. The voltage is read, never set. `galaxys_gpu_mhz=<200|100|66>` limits it.
- **Ran in QEMU** (`docs/logs/qemu-gpu-clock-0100.log` for 200 MHz, with the PMIC model): all three choices come out right (1.1 V: 200, asked for 100: 100, voltage unknown: 66.7); 10 frames of
  iOS with 200 and 66.7, no panic.
- **Ran on the phone** (booter `1f806296123583db1e05f63fa99e3d31b926e2bfbd757c5306c0fff3026216e1`, `docs/hw/logs/phone-ios6-0101.log`, 230 s, no panic, no GL error, all checked samples right,
  shutdown complete to "power off (PS_HOLD low)"). VDD_INT is 1100 mV, the GPU ran at 200 MHz.
  - Clear of the screen 5.1 → 2.1 ms, copy of a frame to the panel 7.3 → 4.9 ms on average, wait for the GPU over the first 10 frames 12.8 → 12.1 ms.
  - **The owner notices no difference.**
- **What limits now is the CPU, in the kernel.** From 145 to 185 s it was never idle. The thread that draws the UI spent 70 to 94 % of its time in the kernel. Among the hot spots:
  zeroing memory (`OSMemSet`), checking the lists of free pages (`vm_page_verify_free_list`, a debug check), the SD driver's polling. The largest one is the instruction after interrupts come
  back on, which stands for all the time spent with interrupts off. Services that iOS starts after the unlock add to the load.
- The kernel is the DEBUG configuration: `-O0`, `mach_assert`, stack protector everywhere. `-O0` is also what this tree sets for RELEASE on ARM.
- Next: the RELEASE configuration with `-O2`, first in QEMU.

## 2026-12-22 — RELEASE kernel with -O2 (0101, D-044): the phone boots faster; the GPU did not start, fixed
- **Patch 0101 and D-044**: RELEASE instead of DEBUG (no asserts, no stack protector), and `-O2` for RELEASE on ARM. The lab kernel shrank from 11.5 to 7.1 MB. The booter scripts take RELEASE
  by default, `KCONF=DEBUG` brings the old one back.
- `OSMemSet` of our SGX glue, the second hottest function of phone run 0101, wrote byte by byte; it is `memset` now. `OSMemCopy` uses `memcpy` for word-aligned pointers.
- **TLB flushes** had no `dsb` before the invalidation: a table walk could still read the old entry. Found by reading, no failure seen. QEMU cannot show this.
- QEMU: the PL181 driver no longer waits 1 us after each word. `run-lab-qemu.sh` puts the process id into the log name: two runs started in the same second had written into one file, their
  results were thrown away.
- **Ran on the phone: run 0102** (booter `a381cc7acb2e4967cdfc3968569d7c8eb9f5a5f3c686c2cb643682f86c9bcb07`, without the `dsb`; `docs/hw/logs/phone-ios6-0102.log`, 155 s, no panic, shutdown to
  "power off"). launchd starts at 4.7 s (0101: 10.2), backboardd at 22.9 s (35.0), SpringBoard at 36.2 s (59.7).
  - The owner saw wrong scaling. **The GPU did not start**: "Mismatch in SGXMKIF structure sizes", so iOS drew in software and the CPU copied and scaled the frames, 54 ms each (GPU: 5 ms).
  - Cause: the microkernel was built with `DEBUG`, which makes `SGXMKIF_HWPBDESC` 4 bytes larger and sets a bit in the build options. Our kernel part had `DEBUG` only because the whole kernel was
    a DEBUG build. The SGX sources define it themselves now.
  - The booter had gone to the phone before the QEMU run of the GPU path had ended; that run then failed too (the plugin refused the kernel: "Build option mismatch"). The GPU model copied our own
    sizes; it reports the 13 sizes and the options (00368019) of the real microkernel now, taken from this phone log.
- **Ran in QEMU** (`docs/logs/qemu-release-o2-0101.log`): the fixed RELEASE kernel starts the GPU services against the real sizes, iOS gets OpenGL ES 2.0, 10 frames, no panic (the pixel tests fail
  there as always, the model draws nothing). A second run: complete shutdown up to "MACH Reboot".
- **Built for the phone, not run yet**: booter `19204d5453e00663e8069d10c5d1960989f28b4e8cc2b9a64c6111c8bf7d4963`.
- Seen elsewhere: https://github.com/devilAPI/ios3ds (iOS 4.2.1 on the Nintendo 3DS, GPL-3.0, so ideas only). It replaces the GL engine of OpenGLES.framework as we do. Its notes on boot time name
  Mail being started by SpringBoard (`SBDisableMailAutoLaunch`); here it started at 167 s in run 0101, while the CPU was at its limit.
- Next: phone run with the GPU; then the load of syslogd (up to 44 % of the CPU in run 0101), Mail at start, blits of unchanged frames.

## 2026-12-22 — Phone run 0104: the GPU works again; the screen still stands still for a second at times (0102)
- **Ran on the phone** (booter `19204d5453e00663e8069d10c5d1960989f28b4e8cc2b9a64c6111c8bf7d4963`, `docs/hw/logs/phone-ios6-0104.log`, 170 s, no panic, shutdown to "power off"): the GPU starts, the picture is right,
  a frame reaches the panel in 5 ms. The owner saw no gain in speed, and pauses of about a second every 2 to 3 seconds, "for several iterations already".
- What the log says:
  - Bursts of frames come 15 to 18 ms apart, so drawing can do 60 frames a second.
  - **20 to 80 % of the timer ticks were lost** until 131 s. A page fault ran `vm_fault` with interrupts off, and the SD driver polls: during a read from the card there was no timer, no touch and no
    other thread.
  - **The touch driver dropped moves less than 40 ms after the last one** (0074, from the time when the CPU drew the screen), 32 in two gestures. Scrolling could not be smoother than 25 steps a second.
  - From 141 to 151 s, with the owner at the screen, the CPU was idle for half of the ticks. So some pauses are waits, not work. The log cannot tell which.
  - Not the cause: the vsync notifications (no failed send), the kernel log (the UART is off on the phone).
- **Patch 0102**: interrupts on during page faults (for kernel faults if they were on before); touch moves every 14 ms; the live log writes the 64 KiB of crumbs only at a panic and at power off, not every
  5 s; the SD driver lets other threads run while the card is busy with a write.
- New in the log: `galaxys stall` (300 ms or more without a frame although the screen is touched: time by process, idle, interrupts off, SD card) with samples of backboardd and SpringBoard, and
  `galaxys irqoff`. New for QEMU: `galaxys_swipetest=<s>`.
- **Correction (0103)**: the swipes of this test had the packet layout of iOS 7 and never reached iOS 6, so the run below shows an idle system without a panic, not swipes.
- **Ran in QEMU** (`docs/logs/qemu-swipes-0102.log`): 50 swipes with the GL plugin, no panic; a second run: complete shutdown up to "MACH Reboot". The 14 stalls there are CPU load (idle 0: SpringBoard decoding
  pictures, daemons starting), no waits. QEMU has neither the phone's SD driver nor its touch driver, so those two changes are only built, not tested.
- Sometimes backboardd finds SpringBoard running when it starts and restarts it ("Found running system app"): also in two runs before 0102, not looked into.
- **Built for the phone, not run yet**: booter `0e73b4723340fa8f42b8aff56d9d4c63e829a6e0f3c923a1feac70d7f84f26fe`.
- Next: phone run; `galaxys stall` lines should name what the pauses wait for, `galaxys tick` should show far fewer lost ticks.

## 2026-12-22 — Phone run 0105: "respring" explained and fixed; half of the kernel was still at -O0 (0103 to 0105)
- **Ran on the phone** (booter `0e73b4723340fa8f42b8aff56d9d4c63e829a6e0f3c923a1feac70d7f84f26fe`, `docs/hw/logs/phone-ios6-0105.log`, 278 s, no panic, power off works). The owner saw a respring on the way to
  Spotlight, and stutters mostly from the first home page to the second and to Spotlight.
- **The respring.** `struct uthread` had room for 8 argument words of a system call; `psynch_cvwait`, `cvsignal` and `cvbroad` have 11. The last one, the nanoseconds of the timeout, landed in `uu_rval[1]`, which
  `unix_syscall` clears before the call. So `pthread_cond_timedwait` with less than a second waited for ever, and 1.5 s became 1 s, in every process. The I/O thread of CoreAudio never came back from its
  first wait, mediaserverd hung with the first sound and killed itself, and SpringBoard, which waited for it, was killed too (232 s in the log). **Patch 0104**: 12 words.
  - **Ran in QEMU**, 12 system sounds from backboardd (`galaxys_gl` bit 128, new in the plugin): before (`docs/logs/qemu-sound-0104-before.log`) the first one hangs, the kernel sees "waits 0 s 0 ns"; after
    (`docs/logs/qemu-sound-0104-fixed.log`) all 12 return and the device starts and stops.
  - Still there: one mediaserverd kills itself early in every boot, before it opens the audio device. Not looked into.
- **-O2 never reached osfmk.** `osfmk/conf/Makefile.arm` has its own `CFLAGS_RELEASEARM = -O0`, so 0101 changed bsd, iokit and libkern, but not the scheduler, page faults, pmap, IPC and locks. That is why run 0104
  was no faster. **Patch 0105**: -O2 there too (`vm_fault.o`: 13683 -> 6686 instructions, checked in the lab and in the phone build). The page table and timer code was read for missing barriers and
  `volatile`; nothing found, but not every file was read.
- **Patch 0103**: (1) the clock overflowed 64 bits after 553 s and went back to 0 (checked with a test on the host, not in a run that long); (2) scrolling the text console cost 35 ms a line with interrupts off,
  a large part of the first 121 s of a boot: the text goes on at the top of the screen now; (3) `galaxys jerk` lines: stops of 60 to 300 ms in a movement, with the code that ran; (4) a benchmark of write-back
  against write-through memory at the start (all memory is mapped write-through today); (5) QEMU sends touches in the layout of iOS 6. Before, iOS took the options word for the event size (r8 = b0013) and
  ignored the touch, or backboardd crashed.
- **The stutters: cause not proven.** In the phone log SpringBoard uses 200 to 600 ms and backboardd 100 to 350 ms of CPU at a page change, and up to 191 ms go into SD reads. 0105 should shorten the kernel part.
- **Ran in QEMU** (all patches, `docs/logs/qemu-swipes-0105.log`): 50 swipes that iOS receives, backboardd survives, GL plugin as before, no panic; a second run: complete shutdown up to "MACH Reboot".
- **Built for the phone, not run yet**: booter `e990c0584a08fb8f7a7b840480d8707cfacea516f4caf3bc43b997d58d30ea87`. The same without 0105, if -O2 makes trouble there:
  `930ab80fe43577f1395ed9b8675793e24779abc000d6c19b0a41c2382c08f368`.
- Next: phone run; `galaxys jerk` lines for what is left of the stutters, `[galaxys-sgx] memory` lines to decide about write-back caches.

## 2026-12-22 — Phone run 0107: no respring, much better; a pause of about 65 ms after the finger leaves the screen (0106)
- **Ran on the phone** (booter `e990c0584a08fb8f7a7b840480d8707cfacea516f4caf3bc43b997d58d30ea87`, `docs/hw/logs/phone-ios6-0107.log`, 258 s, no panic, power off works). The owner: much better, no respring
  (0104 and 0105 hold on the phone); short hangs are left, perhaps because the release of the finger is reported late.
- **What the log says.** After 130 s, when the start is over, 14 of the 29 `galaxys jerk` lines come right after a release, and in 11 of them the CPU was idle for most of the time. Frames go on to within about
  20 ms of the release, then typically 65 to 90 ms without one. So the moment is the one the owner named, but the touch driver passes the release on soon after the last movement; the wait comes after it.
  What iOS waits for is not known yet. Guess: iOS switches vsync off when nothing moves, and the first tick after switching it on comes a full period later, followed by two or three more periods.
- Write-back memory would bring little here: the benchmark at the start shows gains only for clearing 128 KiB (92 -> 28 us); copying and blending 1 MiB are no faster (1088 -> 1302 us, 3731 -> 4057 us). It ran once,
  in the middle of a boot.
- **Patch 0106**: vsync on absolute deadlines (before, 16.667 ms counted from after each message: 55 to 58 Hz by calculation, not measured); the touch chip is asked every 4 ms while a finger is down (moves came every
  20 ms, now about 16); T8 and T9 settings in the log; `galaxys jerk N marks`, a timeline of chip messages, events, vsync, frames and thread switches around a pause after a release.
- **Ran in QEMU**: GL plugin as before, no panic, complete shutdown, 51 swipes in a second run, the timeline prints. QEMU has not enough CPU to show the idle pause.
- **Built for the phone, on the card, not run yet**: booter `6592fb319ef298a95e2c4a39eecb4c26603fd9b5cf33d8e349083cceaeecf4e6`.
- Next: phone run; the marks should name the wait.

## 2026-12-22 — Phone run 0108: the pause after a release is in our display driver, not in the touch driver (0107)
- **Ran on the phone** (booter `6592fb319ef298a95e2c4a39eecb4c26603fd9b5cf33d8e349083cceaeecf4e6`, `docs/hw/logs/phone-ios6-0108.log`, 240 s, no panic): 29 `galaxys jerk` lines (59 in run 0107; the two runs were not
  the same gestures). The log ends in the middle of the shutdown, without the power off lines; not explained.
- **What the marks say** (jerks 4, 10, 11, 12, 15: 61 to 69 ms without a frame, 40 to 51 ms of it idle). The event goes to iOS in the same 0.1 ms in which the chip's release message is read, and SpringBoard runs 1 to 2 ms
  later. The time after that: first vsync tick for SpringBoard about 16 ms after the last frame, second one at 33 ms, backboardd's own tick, in another phase, at 42 ms, present at 58 ms, frame on the panel at 62 ms.
- **Patch 0107**: all clients get vsync on one grid, the first tick after switching on is sent at once if the client has not had it; backboardd's ticks come 5 ms after the others; the present returns while the GPU still
  copies, a thread waits for the end (`galaxys_async_present=0` for the old way); the GPU interrupt status is read every clock tick while the GPU works. Expected by calculation, not measured: 40 to 45 ms instead of 62.
- **Ran in QEMU**: 49 swipes sent (`docs/logs/qemu-swipes-0107.log`), no panic; a second run: complete shutdown up to "MACH Reboot"; GL plugin as before. **Not covered there**: a present that returns while a real GPU
  copy is under way (the five GPU frames of that run were of the first eight, which are waited for), and the length of the pause.
- **Built for the phone, on the card, not run yet**: booter `f1ffccb1f308e13d94f9e14c12cca4251d910e992f5f33020a132263da856fad`. It was copied at the owner's word before the QEMU runs had ended; they passed afterwards.
- Next: phone run: length of the pause, stripes or torn frames, the end of the shutdown.

## 2026-12-22 — Phone run 0109: hangs are left on the home screen; textures loaded in one copy (0108)
- **Ran on the phone** (booter `f1ffccb1f308e13d94f9e14c12cca4251d910e992f5f33020a132263da856fad`, `docs/hw/logs/phone-ios6-0109.log`, about 203 s, no panic, power off up to "PS_HOLD low"). Presents that do not wait
  work with the real GPU: no error, no wrong picture reported. One pause after a release is left in the log (47 ms from release to frame, 57 to 66 before). The owner: the hangs are still there, it seems only on the home screen.
- **What the log says.** On the home screen the CPU is busy during the stops (jerk 16: 139 ms, backboardd 104 ms, much of it in memcpy; 17, 19, 20 alike, partly inside our GL driver), and half of the busy time
  is spent in the kernel. That fits the loading of textures, but the log had no counters there: **a hypothesis, not proven**.
- **Changes.** (1) GL plugin: D-045, one copy instead of two, memory from chunks; what the driver still allocates itself is reused. (2) Patch 0108: new GPU memory is cleared through the cache, not through the strongly
  ordered mapping. (3) The log now has `gl: frame N: ... textures` (what loading cost) and `galaxys short N` (stops of 34 to 60 ms with a busy CPU, not logged before).
- Two mistakes on the way: the first test image stood in Setup, so there was no home screen to load; and the driver counts names in steps of 70001, so a table for names up to 4096 never matched ("0 direct").
- **Ran in QEMU** with the image without Setup, new and old way side by side: about 50 swipes each, no panic; complete shutdown up to "MACH Reboot" in a third run. The biggest batch of small pictures: 33 in 239 ms, before
  38 in 606 ms (`docs/logs/qemu-swipes-0108.log`). One run each, and QEMU has no caches.
- **Not covered by QEMU**: whether the pictures look right (the GPU stand-in draws nothing), whether pages really turned (screenshots show only the text console), and the effect on the hangs.
- **Built for the phone, on the card, not run yet**: booter `a764b308ee333a72238f7c763823c28cefb8fff4619004c60097c6485677e458`.
- Next: phone run; look at the icons first (stripes, wrong colours), then at `gl: frame` and `galaxys short`.

## 2026-12-22 — Phone run 0110: jerks are left; the next frame is prepared while the GPU draws (0109)
- **Ran on the phone** (booter `a764b308ee333a72238f7c763823c28cefb8fff4619004c60097c6485677e458`, `docs/hw/logs/phone-ios6-0110.log`, about 174 s, no panic, power off up to "PS_HOLD low", 3456 of 3456 picture samples
  right). The owner: still jerks.
- **What the log says.** Loading textures is nearly out of the way: the first page costs 4 to 60 ms a frame, later pages nothing (one exception, the Spotlight background, 199 ms with SD reads). Up to about 86 s the
  system is still starting (Mail, fairplayd, voiced, launchd; stalls of 0.3 to 2.2 s). After that it is quiet, and a frame at the start of a gesture still takes 35 to 47 ms: SpringBoard 10 to 14 ms, backboardd 17 to
  28 ms, waiting for the GPU 7 to 9 ms, one after the other.
- **Changes.** (1) D-046: backboardd no longer waits for the GPU; the present thread in the kernel does (patch 0109 and the GL plugin). (2) `galaxys gesture N`: one line per gesture with the distances between frames
  and the CPU time per frame. (3) `galaxys prof`: where backboardd and SpringBoard were at each clock tick in gestures, to find what the 17 to 28 ms are. The log so far could not tell.
- **Ran in QEMU** (`docs/logs/qemu-swipes-0109.log`), with a GPU stand-in that takes 40 ms: 192 of the renders of 200 frames were left to the display, the wait per frame went from 18.5 to 0.4 ms (average of frames 11 to
  200; old way in a run beside it), 59 swipes, no panic, no time-out. The complete shutdown passed with the same kernel patch and a plugin that differed only in log lines. A first round ended after 10 frames and had
  not used the new path at all; it was not counted.
- **Not covered by QEMU**: whether pictures are complete and undisturbed (the stand-in draws nothing), the order of a render and the panel copy in a real GPU, and the gain on the phone. By the numbers above it is at
  most the 7 to 9 ms of the wait: frames of about 30 ms, better but not 60 Hz.
- **Built for the phone, on the card, not run yet**: booter `9dd81ce0753af267d77557f2da87c0f26c127ae00fbfda8bdda8b5ed9689c550`.
- Next: phone run; first look for flicker or half-drawn frames, then read `galaxys gesture` and `galaxys prof` and cut down backboardd's CPU time.

## 2026-12-22 — Phone run 0111: the page stood still after a release because vsync messages carried a time instead of a frame number (0110)
- **Ran on the phone** (booter `9dd81ce0753af267d77557f2da87c0f26c127ae00fbfda8bdda8b5ed9689c550`, `docs/hw/logs/phone-ios6-0111.log`, about 141 s, no panic, power off up to "PS_HOLD low"). D-046 works with the real GPU: 796 of
  797 renders left to the display, 0.17 ms wait per frame, no flicker reported. Most distances between frames in a gesture are up to 20 ms, nearly all others up to 37.
- **The owner's observation** decided it: quick swipes to and fro are smooth, after an ordinary swipe the page hangs, but a new swipe works at once. So the picture was not stuck, the movement after the release was.
- **Cause, ours.** In runs 0107 to 0111 most long pauses that begin at a release end 0.03 to 0.07 s after a multiple of 2^32 ns (4.295 s), and those releases lie in the second half of that period. The first 64-bit value of
  a vsync message is a frame counter; we sent the time in ns. `CADisplayLink` skips a tick if the 32-bit signed difference to its last counter is less than its frame interval, and a new link begins with 0: with the top
  bit of the low word set it skipped every tick, for up to 2.1 s. UIScrollView makes a new link at every release. Found by reading the callback in QuartzCore. The jerks worked on in 0106 to 0109 were real, but this was the bigger part.
- **Patch 0110**: the counter is the number of the 16.667 ms period. The gesture line also tells how long the finger was down and what followed the release.
- **Ran in QEMU** (`docs/logs/qemu-swipes-0110.log`), before and after with the same image and settings: the last frame came less than 300 ms after the release in 16 of 40 swipes, now in none of 31 (one more value on the
  new side left out: a stretch of several swipes without any frame, not looked into). No panic in four runs. The new gesture fields have not been seen in a log yet: the report every 10 s kept falling into a swipe.
  One run (start at 149 s, GPU stand-in with 40 ms) is worth nothing, most of its swipes moved nothing; why was not looked into.
- **Built for the phone, on the card, not run yet**: booter `07c97d1691e7ca05abcb38ad3bdf1303fac33104b09a6be1746c73e6d0a4f050`. Copied at the owner's word before the QEMU comparison had ended; it passed afterwards.
- Next: phone run with single swipes 2 to 3 s apart; `then N frames ... last after` in the gesture lines should be some hundred ms every time. Then `galaxys prof` for backboardd's 7 to 10 ms a frame.

## 2026-12-22 — Phone run 0112: the hangs are gone (0110 confirmed on the phone)
- **Ran on the phone** (booter `07c97d1691e7ca05abcb38ad3bdf1303fac33104b09a6be1746c73e6d0a4f050`, `docs/hw/logs/phone-ios6-0112.log`, about 244 s, no panic, power off up to "PS_HOLD low"). The owner: the hangs are gone.
- **The log agrees**: 53 gestures, 23 of them released in the second half of the 4.295 s period, where the movement used to stop. The last frame of those came 336 ms or more after the release. Of all gestures the
  smallest values are 9 and 264 ms; the first is gesture 20, the second pause below.
- No long pause ends at a multiple of 2^32 ns any more. Two pauses of more than 0.3 s that begin at a release are left, both with a busy CPU while the system still starts: 0.33 s at 70 s, and 0.70 s at 87 s
  (SpringBoard 457 ms, backboardd 225 ms, 53 SD reads).
- **Smoothness**: of the distances between frames in 53 gestures 64 % are up to 20 ms, 33 % up to 37 ms, 4 % longer. So it is not a steady 60 Hz yet: every third frame misses one refresh.
- **Profile** (`galaxys prof 2`): backboardd spends 40 % of its time in gestures in the kernel (8711 of 21758 ticks). In user space QuartzCore leads, then libsystem_c (malloc, mutexes) and our GL driver. The names of
  kernel functions from the RELEASE kernel are not reliable (few symbols), so which calls these are is not known yet.
- Next, to choose: backboardd's kernel time for a steady 60 Hz, or D-043 step 6 (GPU for applications, GLES 1.1).

## 2026-12-22 — A real sound driver: WM8994, I2S0 and an endless DMA (0111, D-047)
- **Patch 0111.** The output stream's ring buffer is played by PDMA0 without interrupts, the time stamps come from the place the DMA has reached, the codec makes the clock. Speaker or headphones by the jack
  switch, volume from the controls of VirtualAudio, a short start sound, and the silent device as the fallback. The bit-banged I2C moved to `galaxys_i2c.h`; changing a pin is now safe against a second bus on the same bank.
- **Host tests** (`tools/tests/sound-test.sh`): codec registers through a bit-level I2C model, the DMA program through an interpreter, the clock, the volume and the start sound; 5423 checks, none failed. The battery test
  passes with the moved header (3989 checks).
- **Ran in QEMU** (`docs/logs/qemu-sound-0111.log`): the sound path from mediaserverd to the ring buffer. iOS wrote real samples (loudest 15936 of 32767), 12 system sounds in a row returned, the output went on and off with the IO,
  no panic. A second run with 61 swipes had no panic either. mediaserverd did not write a volume in these runs, so the speaker stayed at -12 dB.
- **Not covered by QEMU**: everything that is hardware. There the codec's registers are an array and the DMA place comes from the clock. Whether anything is heard is open.
- **Built for the phone, on the card, not run yet**: booter `9d9c15201bbdfcf829d00f6ce664a5e90e53389ef3f9f36b7ccfaf5c2e55ee7b`.
- Next: phone run. Two bell notes from the speaker early in the boot mean that the hardware part works; then lock and key sounds from iOS. In the log look for `galaxys sound:`.

## 2026-12-22 — The repository made ready to be public
- Pictures and the phone's personal identifiers are gone from the files and from the whole history, which was rewritten for it: every commit has a new hash, contents are otherwise the same.
- Our own code is under the MIT licence (D-048).
- README rewritten; plan, build guide and hardware notes brought up to date.

## 2026-12-22 — Phone run 0113: codec and DMA work, but no sound: the codec had no master clock (0112)
- **Ran on the phone** (booter `9d9c15201bbdfcf829d00f6ce664a5e90e53389ef3f9f36b7ccfaf5c2e55ee7b`, `docs/hw/logs/phone-ios6-0113.log`, about 95 s of log, no panic). The owner heard nothing.
- **What works**: the WM8994 answers (revision 3) and takes its settings, PDMA0 reads the ring without a fault, I2S0 runs as the slave of the codec's clock.
- **What does not**: the stream ran at 61953 Hz instead of 44100. The driver's own check took that for a fault, before the start sound, and left the silent device in place. So the output stage has not been tried at all.
- **Cause, most likely**: no 24 MHz on XCLKOUT, so the codec's FLL ran free. `OTHERS` read 0 although U-Boot's source sets it: that code is skipped when U-Boot starts from SBL. And Samsung's kernel for this phone also
  sets `CLK_OUT` (source 19, enable bit 0), which the driver did not; in the register dump of 2026-12-19 it is 0x900000, bit 0 off. The FLL settings are the same as Samsung's. Not proven yet, the next log tells: it has the measured clock.
- **Patch 0112**: both registers are set; the master clock is measured through the codec; EPLL / 4 is the second source; the codec's registers go into the log; the start sound is played even at a wrong rate.
- **Ran in QEMU**: (`docs/logs/qemu-sound-0112.log`) with a first clock source that is dead on purpose: the driver saw 0 kHz and 61899 Hz, went over to the second source, measured 44098 Hz and played; then 12 system
  sounds in a row, no panic. A second run with a good first source and 60 swipes had no panic either.
- **Built for the phone, on the card**: booter `853fe7e9d571280f793bdd2fd7b5c2becae45674bb2e6cfbbe57dfc83a8b433f`. Copied at the owner's word before the QEMU runs had ended; they passed afterwards.
- Next: phone run. Two bell notes about 2 s after the kernel starts; in the log `master clock` should say about 24000 kHz and `stream` about 44100 Hz.

## 2026-12-22 — Phone run 0114: the speaker sounds, but the DMA runs free (0113)
- **Ran on the phone** (booter `853fe7e9d571280f793bdd2fd7b5c2becae45674bb2e6cfbbe57dfc83a8b433f`, `docs/hw/logs/phone-ios6-0114.log`, 135 s, no panic). The owner heard the start sound, "somehow strange", and nothing from iOS.
  So codec, amplifier and speaker work.
- **What the log says**: 61943 Hz again with both clock sources, and an impossible "master clock 138624 kHz". The measurement did not see whole rounds of the ring. One speed explains every reading of runs 0113 and 0114
  to the frame or within one: 1846168 frames a second. The DMA did not wait for the I2S (its FIFO stood full at 64 words), and most samples were lost. That was the strange sound; the rate check then kept iOS on the silent device.
- **Correction** to the entry above: 61953 Hz said nothing about the codec's clock, so the missing 24 MHz was not shown to be the cause of the silence. What the clock really is has not been measured yet.
- **Cause**: our PL330 program flushed the peripheral request once, at the start. Samsung's 2.6.35 kernel does it after every word, and Linux today in every turn of the loop. The controller is right: Linux's device tree for this
  phone also uses PDMA0, request 10. The host test had the same wrong idea of the request; it now demands a flush for every word.
- **Patch 0113**: the flush; the bus rate measured without the DMA; the DMA measured often enough to see whole rounds; PDMA1 and a barrier as fallbacks; iOS gets the real device even at another rate.
- **Host tests**: 5435 and 3989 checks, 0 failed. **QEMU**: (`docs/logs/qemu-sound-0113.log`) with a dead first clock source and a first DMA way that runs free, both on purpose: the driver went over to the second of each,
  measured 44099 Hz and played; 12 system sounds in a row, no panic. A second run without faults and with 61 swipes had no panic either.
- **Built for the phone, on the card, not run yet**: booter `9ffd46123634defbd4c984f3943f72e7817ff25920c4cadb2c0fecb338d35d0e`. Copied at the owner's word before the QEMU runs had ended; they passed afterwards.
- Next: phone run. In the log `bus` and `stream` should both say about 44100 Hz.

## 2026-12-22 — Phone run 0115: iOS has sound
- **Ran on the phone** (booter `9ffd46123634defbd4c984f3943f72e7817ff25920c4cadb2c0fecb338d35d0e`, `docs/hw/logs/phone-ios6-0115.log`, 112 s, no panic). The owner heard a clean start sound and then sound in iOS.
- **Measured**: master clock 24000 kHz from the crystal, the codec plays 44098 frames a second, the DMA moves 44113 (the difference is within the measurement). The first way (PDMA0, flush after every word) was enough; no fallback was used.
- **iOS** played three times (14.2, 5.6 and 5.6 s, loudest sample 13090 of 32767); the DMA had no fault and never stood still, at most 64 ms between two looks.
- **Not tried**: headphones; the log shows no volume change either, it stayed at -12 dB.
- Next: volume buttons and headphones on the phone.

## 2026-12-22 — Headphones work; the volume works (0114, phone run 0116)
- **Second phone run of booter 0115** (`docs/hw/logs/phone-ios6-0115b.log`, 185 s, no panic): the owner heard the headphones; the driver saw them at the start and saw them taken out at 88 s, and went over to the speaker.
  The volume slider in Settings changed nothing; the driver stayed at -12 dB.
- **Cause** (CoreAudio 10B329, static): method 2 of the IOAudio2Device user client sets a control, (control ID, new value) -> the value the driver took. We had it as "get" and answered with the old value; CoreAudio compares and
  takes that for a refusal. Old logs already showed it: control 315 came with 1 and with 0. The note of 2026-12-21 that the method arguments still had to be checked was right. Method 6 is (stream ID, active), not a control.
- **Patch 0114**: method 2 stores the value within the limits of the control and answers with it; changes go into the log (`galaxys audio: control`).
- **Ran in QEMU** (`docs/logs/qemu-sound-0114.log`): iOS sets control 314 from 50 to 62 and the driver goes from -12 to 0 dB; 12 system sounds, no panic. The simulated volume keys did not move control 314 there. A second run
  with 61 swipes had no panic either.
- **Ran on the phone** (booter `74809dba8cb0f8539c0a401b4dede46f42df2e2d081cadf728616bd734643d9b`, `docs/hw/logs/phone-ios6-0116.log`, no panic): the owner confirms that the volume can be changed. The log shows control 314
  between 37 and 62 and the codec following from -25 to 0 dB within 40 ms while it plays. The booter was copied at the owner's word before the QEMU runs had ended.
- **Not seen in this log**: the volume buttons (no key event), so their effect is not confirmed; in 0115b the keys reached iOS, but there the volume could not change.
- README brought up to date.
- Next: the volume buttons; tell iOS about the headphone jack.

## 2026-12-22 — iOS is told about the headphone jack (0115)
- **What was missing**: the driver switched to the headphones by itself; iOS kept the route, volume and name of the speaker.
- **Patch 0115**: control 300 has the state of the jack, and a change is sent to CoreAudio's notification port as `{ 300, 'cval', new state }`. Level and mute come from the controls of the present output (306/307 headphones,
  314/315 speaker). After a change the driver is silent until iOS has opened the new output, at most 1.5 s. The jack is also looked at while nothing plays. Lab: `galaxys_jacktest=N`.
- **Mistake on the way**: the first version (booter 0117, `4ddfcca1e212715c51e15ab830bc5ce692b76f8498eea5fd08c5c9f63474c32b`) sent 0 as the new state, because I took it that CoreAudio reads the control again. It does not: it
  compares the third word of the message with the value it knows (CoreAudio 10B329, 0x30e59060). iOS saw headphones only if they were in at the start. That booter was on the card, but there is no phone run of it.
- **Host tests**: 5443 and 3989 checks, 0 failed.
- **Ran in QEMU** (`docs/logs/qemu-sound-0115.log`, simulated jack): each time the headphones go in, iOS mutes the speaker and opens the headphones, and the other way round when they come out; levels are separate (0 dB and -23 to
  -28 dB); 12 system sounds, no panic. Second run (`docs/logs/qemu-sound-0115-plugged.log`): headphones in from the start, 61 swipes, no panic. The GPU tests fail there as always, QEMU has no GPU.
- **Known**: in slow QEMU iOS sometimes needs more than 1.5 s, and the other output's level is used for a moment.
- **Built for the phone, on the card, not run yet**: booter 0118, `b8177d9e3736a5990bc1a8798fe7963be90ffaa3a344f009c8f2d70f49d7d069`.
- Next: phone run: plug and unplug while sound plays, separate volumes, the volume buttons.

## 2026-12-22 — Phone run 0118: iOS follows the headphone jack
- **Ran on the phone** (booter 0118, `b8177d9e3736a5990bc1a8798fe7963be90ffaa3a344f009c8f2d70f49d7d069`, `docs/hw/logs/phone-ios6-0118.log`, 185 s, no panic, clean power off). The owner: seems to work.
- **Jack**: headphones went in and out 8 times. In the 7 changes after iOS had its audio up, it opened the new output after 20 to 250 ms; the 1.5 s limit was only reached at 14 s, before mediaserverd used the device.
- **Levels**: normal sounds use 39 for the headphones (306) and 62 for the speaker (314). The ringtone slider moves both, each on its own curve, the headphones lower (38 and 54).
- **Ringtones** (category 'crnp'): iOS opens the speaker and the headphones at the same time. The driver plays to one, so with headphones in the speaker is silent. Not changed yet.
- **Volume buttons**: 13 presses reached iOS, no control changed. That does not decide it: no sound that uses the ringer level was playing then, and iOS may keep that level until the next one.
  The owner saw the volume display on the screen, so iOS does act on the buttons.
- **Charging**: at 101 and 109 s writing the charger's settings failed (`WRITE FAILED`, registers at their defaults), not seen in runs 0115 to 0116. The cable came off at 107 s and the write worked at 113 s. Probably a loose
  contact at the cable next to the jack; the cause is not shown.
- Next: whether a ringtone is louder or quieter after the volume buttons; ringtones to both outputs.

## 2026-12-22 — Ringtones to the headphones and the speaker (0116)
- **Why**: for ringtones iOS opens both outputs (phone run 0118); the driver played to the headphones only, so nobody else would hear the phone ring.
- **Patch 0116**: both outputs play when headphones are in and iOS has opened both. One common digital level for the louder output, the other is turned down in its own output stage. Only registers that already worked on the
  phone. Outputs off before the pair changes; if the headphones do not start, the speaker plays alone. The registers of each combination go into the log (`codec for ...`).
- **Host tests**: 41500 checks, 0 failed, among them 4000 random changes of both levels: in no step is an output louder than the louder of its old and new level, except at the end of an output stage, near silence. 3989 for charging, 0 failed.
- **Ran in QEMU** (`docs/logs/qemu-sound-0116.log`, `galaxys_bothtest=7`): both outputs went on and off 5 times with the right registers and separate levels, 12 system sounds, no panic. The lab opens both outputs by itself there;
  iOS asking for it has been seen on the phone only. Second run (`docs/logs/qemu-sound-0116-jack.log`): headphones in and out every 20 s, 61 swipes, no panic.
- **Built for the phone, on the card, not run yet**: booter 0119, `44ef1dee1640b76f23eebb8cc39fc2c145fc5e7ff0d61bc1325826060b88a814`. Copied at the owner's word before the QEMU runs had ended; they passed afterwards.
- Next: phone run with a ringtone: both outputs, volume buttons while it plays, plugging and unplugging.

## 2026-12-22 — Phone run 0119: ringtones on both outputs; CommCenterClassic faults in a loop
- **Ran on the phone** (booter 0119, `44ef1dee1640b76f23eebb8cc39fc2c145fc5e7ff0d61bc1325826060b88a814`, `docs/hw/logs/phone-ios6-0119.log`, no panic). The owner: seems to work.
- **Both outputs**: the ringtone at 86 s switched on the speaker and the headphones, common level -12 dB, headphones 15 dB lower. The codec holds the registers that were written (`codec for speaker and headphones`).
- **The log ends at 88.9 s**, the buffer was full. Volume buttons, plugging during the ringtone and the power off are not in it.
- **What filled it**: from 86.9 s on CommCenterClassic[45] faulted 1237 times in 2 s, always with the same registers, pc 0. The caller is `abort()` in libsystem_c: it had sent itself SIGABRT, waited 10 ms, was still alive, blocked
  all signals but SIGILL and SIGTRAP and ran into its end. SIGSEGV is then blocked, so the kernel only marks it, goes back and faults again. The process burns processor time until the phone is switched off.
- **Not known**: why it aborted, and why SIGABRT did not end it (backupd ends that way every time). Not seen in the earlier phone logs. No sign that the sound patch causes it, but it began 0.2 s after the ringtone.
- Next: end a process whose fault signal is blocked, print repeated faults only a few times, and log the signal state once to find out about SIGABRT.

## 2026-12-22 — A process that faults in a loop is ended (0117)
- **Why**: phone run 0119, CommCenterClassic: SIGSEGV blocked, so the kernel marked it and went back to the same fault, 600 times a second.
- **Patch 0117**, three steps: (1) a blocked or ignored signal of a thread's own fault is delivered with the default action; (2) if the same fault comes back a fourth time and the process has no handler for it, SIGKILL;
  (3) if that does not end it either, the thread is terminated. launchd is left alone. A repeated fault is printed 3 times at most. Every `abort()` now logs the signal state and who called it.
- **Likely cause of the lost SIGABRT, not proven**: `check_actforsig` refuses a thread that is marked as aborted, and `psignal_internal` then drops the signal without a word. A thread that sends itself SIGABRT now gets it also then.
- **Ran in QEMU** (`docs/logs/qemu-fault-loop-0117-t*.log`): `galaxys_faulttest` loses the SIGABRT of backupd, which aborts in every boot. The process then reaches the very state of the phone (pc 0, r7 0xffffffe7). Each step was
  tested with the ones before it switched off: ended by signal 10, ended by signal 9, thread terminated. 61 swipes, 12 sounds, no panic.
- The first version called step 2 after `doexception`, which does not come back, so steps 2 and 3 never ran; the test showed it.
- **Built for the phone, not run yet**: booter 0120, `3809fdc5d7ce5e1a4efd1d34f949b975f3d1f86660b9f990b121d99671d11e18`.
- Next: phone run 0120; its log should say why CommCenterClassic aborts.

## 2026-12-22 — 117 kernel patches become 16 (no change in the code)
- **Why**: D-049. Each line of the final sources went to the subject of the patch that wrote it (git blame), then the series was cut by subject.
- **Checked**: old and new series applied with `patch` to the same clean tree give 3919 identical files; the new one applies without fuzz or offsets. `tools/xnu-patches.sh check`: import and export give the same files.
  Both host tests take the new files: 41500 and 3989 checks, 0 failed.
- **New**: `tools/xnu-patches.sh`, `docs/patch-notes.md` (descriptions of all old patches).
- Next: take out diagnostics that have done their work, then look for what makes the system slow.

## 2026-12-22 — Diagnostics gathered in one file and switched off by default
- **Why**: traces from solved problems still ran in the kernel on every system call, message and frame, and were spread over the files of all subjects.
- **Changed**: everything that only measures is in `osfmk/arm/galaxys_diag.c`. What costs time runs only with `galaxys_diag=1`. Traces whose question is answered are gone, with their boot arguments (`galaxys_bklog`, `_valog`, `_msgtrace`,
  `_peek`, `_top`, `_wqtrace`). Crashes, signals and exits of processes are logged as before.
- **New in the diagnostics**: what is read from the card (amount, sizes, how much of it again, for which process), memory pages, and the profile charges the time in "interrupts on/off" to the caller.
- **Ran in QEMU**: `docs/logs/qemu-cleanup-sound.log` (12 sounds, headphones in and out), `qemu-cleanup-swipes.log` (61 swipes), the same with `galaxys_diag=1`; no panic. The processes that end are ones that end in older runs too.
  Host tests: 41500 and 3989 checks, 0 failed.
- **Not run on the phone.** A phone log is shorter from now on; for questions of speed build the booter with `galaxys_diag=1`.
- **New**: [boot-args.md](boot-args.md), all boot arguments.

## 2026-12-22 — The card is announced as solid state: a boot reads 25 MB less
- **Found** with the new card statistics: launchd alone read 43 MB before the other processes started (on the phone that takes from 3.1 to 9.4 s after the start). dyld looks at the header of every library in the shared cache, and XNU, taking the card for
  a disk with heads, read up to 1 MB around every page.
- **Changed**: both card drivers say "Medium Type: Solid State" (D-050, first half).
- **Ran in QEMU** (`docs/logs/qemu-solid-state-before.log`, `qemu-solid-state-diag.log`, both with `galaxys_diag=1`, compared at tick 24): 83.8 MB read instead of 108.3, launchd 21.6 MB instead of 43.3, in 3521 requests instead of 2916.
  Sound and swipe runs without panic.
- **Shutdown** checked with this and the DMA change in the kernel: 12 of 12 (`qemu-shutdown-0121.log` is one of them); 8 of 8 with the code before the clean-up. One earlier run of the clean-up with this change stood still half way: 28 processes had ended,
  something kept the processor busy in system calls for memory and `wait4`. Not seen again, cause not known.
- Next: reads by DMA.

## 2026-12-22 — Card reads by DMA, with the thread asleep (D-050)
- **Why**: in the phone logs of booters 0113 and 0118 about half of the processor's time in the first 90 s goes into the card driver: 20 to 30 % copying the FIFO word by word, about 25 % waiting in a loop.
- **Changed**: `GalaxySSDHCI.cpp` reads 4 KB and more by SDMA into its own 128 KB buffer and sleeps until interrupt 60. One interrupt for one driver in `pe_s5pv210_galaxys.c`: masked when it fires, armed again for the next wait.
  A test at every start compares processor, DMA and DMA with interrupt; without agreement the processor reads as before. Writes and the panic log are unchanged. `galaxys_sd_dma=0` switches it off.
- **Tested** in QEMU against its Samsung SD host controller: `tools/tests/sd-test.sh` takes the driver out of the patches and runs it with lost interrupts, transfer errors, a wrong buffer address, `galaxys_sd_dma=0` and after a panic.
  721 checks, 0 failed. This says nothing about caches and timing of the real chip. The QEMU lab itself has another controller and does not use this driver.
- **Ran in QEMU** with the final 16 patches: sound (12), swipes (61), shutdown 20 of 20, the fault loop test with each of its steps; no panic.

## 2026-12-22 — Phone run 0121: DMA works, iOS draws 17 s earlier
- **Ran on the phone** (booter 0121, `69088c4bfc054e6f635a391c8ce88434af12223807716ce09f544a415f80d80d`, `docs/hw/logs/phone-ios6-0121.log`, 119 s, no panic, ended by a clean power off). The owner: works, perhaps faster.
- **Card**: 128 KB take 21.2 ms by the processor, 12.5 ms by DMA, 11.8 ms by DMA with the interrupt, that is 11.1 MB/s instead of 6.2. The self-test agreed, no lost interrupt, no DMA error later on.
- **Start**, against run 0119: backboardd starts at 9.2 s instead of 16.1, SpringBoard at 17.2 instead of 24.5, backboardd gets its GL context at 44.7 instead of 62.1.
- **CommCenterClassic** did not abort this time; it crashed once during the shutdown.
- **Fault, reported by the owner**: no animation when an app is left with Home. After every such press backboardd logs `CoreAnimation: missing mask layer 0x0` and `serialization error from context`. Not new: the same lines follow Home since
  run 0094.
- Next: find out which layer is missing.

## 2026-12-22 — The missing animation after Home: a surface can be sent to another process
- **Cause**: when an app is left, its picture (640x920) is a surface that SpringBoard hands to backboardd as a Mach port. `IOSurfaceCreateMachPort` makes that port by opening the IOSurface service with the surface's number as the connection type;
  our driver refused every type but 0. The message left without the port, backboardd could not read the layer, and CoreAnimation threw the whole update away, animation included. Speed and drawing by the processor have nothing to do with it.
- **Shown** with breakpoints in QuartzCore's decoder in QEMU: the error is raised by object 0x27 (a surface received by port), the list of ports in the message is empty. Without the fix, three systems, twelve apps opened and left in each:
  10, 9 and 10 refused connections and exactly as many `serialization error` lines.
- **Changed** (`IOS7LabDisplay.cpp`): such a connection is a new small client that keeps one reference to the surface; its method 0 maps the surface into the process that received the port (address 0 if that process has it already, as the library expects).
- **Ran in QEMU** (`docs/logs/qemu-home-before.log`, `qemu-home-after.log`): no refused connection, no error, no panic in the systems with the fix; the number of live surfaces and their memory stay the same over the twelve rounds (the `leaktest` lines, only in
  that test kernel). Swipes (61) and a shutdown without panic. Host tests: 41500, 3989 and 721 checks, 0 failed.
- **Seen** in QEMU (software renderer, `-icount`, because QEMU otherwise needs longer for one frame than the animation lasts): the app shrinks towards its icon while the icons fly in. The GPU path of the phone draws nothing visible in QEMU.
- **New test**: `galaxys_apptest=N`, see [boot-args.md](boot-args.md).
- **Built for the phone**: booter 0122, `6f2b73fff9f7269cf53939f719fdbe607f71db42ace03d0f34c1da93e95ccaaf`. **Not run on the phone.**
- Not done: the library also counts the users of a surface (methods 17 and 18), which the driver still refuses; so far this only costs a line in the log.
- Next: phone run 0122.

## 2026-12-23 — Phone run 0122: apps shrink to their icons again
- **Ran on the phone** (booter 0122, `6f2b73fff9f7269cf53939f719fdbe607f71db42ace03d0f34c1da93e95ccaaf`, `docs/hw/logs/phone-ios6-0122.log`, 94 s, no panic, clean power off). The owner: the animation is there.
- **Log**: three Home presses, no `missing mask layer` and no `serialization error` (four of each in run 0121). The picture of the app reaches the GPU as a surface, without a refused connection.
- **Start** as in run 0121: GL context at 44.9 s (44.7); backboardd at 8.5 s (9.2), SpringBoard at 19.0 s (17.2). Card: 11.8 ms for 128 KB.
- **Seen**: the first Home press came 1.6 s after Notes was started; its picture was taken only 2.6 s after the press, the later ones after 0.4 s. backupd crashes as before (no OTA key bag). The volume buttons were not pressed in this run.
- Next: section 5 of the plan.

## 2026-12-23 — Several fingers, brightness, vibration (D-051)
- **Fingers**: the touch driver follows five contacts of the mXT224 and sends one packet with all of them (`galaxys_touch_packet.h`, used by the phone, the QEMU lab and the host test). With one finger the packet is byte for byte the old one.
- **Brightness**: iOS had no service to set it. The first try, `backlight-control` with `IODisplayParameters`, was found by backboardd, but it sent `brightness` and `FadePeriod` instead of nits; with `new-backlight-architecture` and a
  table for the slider it sends `brightness-nits` for every step of a fade, and 0 when the screen goes off. The panel gets new gamma values over its serial bus (`galaxys_panel.h`). The hook in `mach_msg` for the dark screen is gone.
- **Vibration**: a service named `vibrator`, found by mediaserverd. GPJ1-1 and PWM timer 1 drive the motor.
- **Host tests**: `tools/tests/touch-panel-test.sh` (new) 446819 checks, sound 41500, battery 3989, card 721; 0 failed.
- **Ran in QEMU**:
  - `galaxys_handtest`: Shift held by one finger, three letters typed by another give "QWE", the next letter after Shift is released is a small "r"; a tap with two fingers selects the text (`docs/logs/qemu-hands-0123.log`).
  - Power button: 95 nits, 0, 95, again and again (`docs/logs/qemu-power-0123.log`). The slider in Settings takes it from 95 to 283,
    down to 30 and up to 185, in many steps (`docs/logs/qemu-brightness-0123.log`).
  - The charger's vibration arrives as 400 ms on, 100 ms off, repeated, and is stopped by iOS; the switch "Vibrate on Ring" gives one pulse of 400 ms.
  - Swipes, sound with the headphone switch, and a shutdown: no panic. Notes opened and left twelve times: no panic, no `serialization error`.
- **About QEMU**: its clock runs about twice as fast as the drawing of iOS deserves; taps by the clock can come before the screen they are meant for. `-icount`, or waiting for the picture to change, helps. The same with and without the new services.
- After these runs only the log of the brightness was changed (every change by a quarter instead of every 32nd write); the slider, the swipes and the host tests were run again with it.
- QEMU has neither the panel nor the motor: the serial bus is checked by a model of the panel, the motor not at all.
- **Built for the phone**: booter 0123, `15b9a7dfcd6f9884c53266811c02fe8d083cf937562f4c5ee86f832b7aeabd46`. **Not run on the phone.**
- To look at on the phone: the picture starts at 95 cd/m2, the middle of the slider, not at 300 as before; the slider; colours when dark; the screen off and on; vibration (charger, Settings, Sounds); two fingers.
- Next: phone run 0123.

## 2026-12-23 — Phone run 0123: brightness works; motor and two fingers still to be tried
- **Ran on the phone** (booter 0123, `15b9a7dfcd6f9884c53266811c02fe8d083cf937562f4c5ee86f832b7aeabd46`, `docs/hw/logs/phone-ios6-0123.log`, 85 minutes, no panic, ended by a clean power off).
- **Brightness**: iOS starts with 87 cd/m2. The slider took it up to 255 and down to 34 and was left at about 115. Left alone, the screen dims in steps to 35 or less, is dark 15 s later, and comes back with 115; three times in this run,
  the last time after 78 minutes in the dark. The log shows what iOS asked for, not what the panel showed.
- **Vibration: not tried.** iOS sent only "stop" (once at the start, once at the shutdown). Nothing was asked for when the charger was connected at 285 s, although its sound was played.
- **Correction** to the entry above: the repeated 400/100 ms pattern was called "the charger's vibration". The QEMU logs do not show that: it comes some time after the start with the cable already in, and not when the cable is connected again. What asks for it is not known.
- **Two fingers: not tried, or not seen.** The driver logs the first time that more than one finger is down; there is no such line. Notes was open for five seconds only. The volume buttons were not pressed.
- **Charging**: 14 % to 87 % by the gauge in about 80 minutes with the wall charger, at most 32.2 C.
- **Seen**: five small "arbitrator" daemons fault at 17 s, each after its own exit with status 0. Not new: QEMU logs of 0114 and 0122 have such faults too. backupd and fud crash as before. First frame at 47.5 s (45.6 in run 0122).
- Next: Settings, Sounds, "Vibrate on Ring"; two fingers; the look of the dark levels.

## 2026-12-23 — Phone run 0123b: multitouch, vibration, volume buttons
- **Ran on the phone** (booter 0123 again, `docs/hw/logs/phone-ios6-0123b.log`, 130 s, no panic, clean power off). The owner: multitouch works; vibration and the volume buttons were tried.
- **Multitouch** rests on the owner's word. The driver writes a line the first time that two fingers are down, the line is in this booter, and it is in neither log of 0123. Notes was not opened in this run either. Perhaps it was another start, whose log was not saved.
- **Vibration**: with Settings open, iOS asked for a pulse of 400 ms twice (112.0 and 114.4 s) and sent "stop" 0.5 s after each. The owner felt both pulses: the motor works.
- **Volume buttons in this run**: one press down, one up, both reached iOS, no control changed. No sound was playing at that moment, so this decides nothing.
- **Volume buttons do work**: the answer was already in the log of run 0121 and had been overlooked. With a ringtone playing, control 314 follows the presses within 10 ms: 49, 47, 45 for two presses down, 47 for the next one up, which is -13, -15, -17, -15 dB.
  A fourth press, up, changed nothing. README and plan corrected.
- **Power button**: held for 2 s, then the screen was dark 12 ms after the release; the next press lit it after 5 ms.
- **Charger** connected for 4 s: its sound, no vibration, as in the run before.
- **Seen**: fud and backupd (twice) crash as before.
- Next: the look of the dark levels; then section 5 of the plan.

## 2026-12-23 — Card at 48 MHz (D-052)
- **Changed**: `GalaxySSDHCI.cpp` switches the card to high speed and doubles its clock, with a try-out at every start and a fallback to 24 MHz. The log gives the pins, the delays, the time for 128 KB before and after, and on a failure which step it was.
- **Found by the test**: after a write that broke off in the middle of a block the emulated controller stayed busy and every later transfer failed. The driver reset the command and data lines in one write, which this emulation ignores; now one after the
  other, as Linux does. A failed transfer without DMA now also takes the card out of the transfer (CMD12), which only the DMA path did.
- **Tested**: `tools/tests/sd-test.sh`, 1013 checks, 0 failed. New: a FAT32 partition with the log file; cards that cannot or will not switch; reads that break, reads that are wrong without an error, writes that break, each with one or both sets of delays; a card that
  reads wrong in the new mode; errors later on in a read, a write, the log, and after a panic. The other host tests: sound 41500, battery 3989, touch and panel 446819 checks, 0 failed.
- **Not run in the QEMU lab**: it has another card controller, and nothing else in the kernel changed.
- **Built for the phone**: booter 0124, `ef2f363dcab18ea5cb144e3be315e68ef6c15409ac6d1f9bd5f93c93866925de`. **Not run on the phone.**
- To look at in the log: the line `high speed: clk 0107`, its two times, and any `at high speed failed`.
- Next: phone run 0124.

## 2026-12-23 — Phone run 0124: the card runs at 48 MHz
- **Ran on the phone** (booter 0124, `ef2f363dcab18ea5cb144e3be315e68ef6c15409ac6d1f9bd5f93c93866925de`, `docs/hw/logs/phone-ios6-0124.log`, 157 s, no panic, clean power off).
- **Card**: the first set of delays, the one U-Boot leaves, was taken. 128 KB in 6.6 ms instead of 12.5, that is 19.8 MB/s instead of 10.5. All 8 reads and 3 writes of the try-out were right; no transfer failed later, the driver stayed at 48 MHz to the end.
- **The try-out** costs about 0.15 s of every start.
- **Start**: launchctl at 3.6 s (4.4 in both runs of 0123), backboardd at 7.5 (8.6), first picture of iOS at 44.0 (46.6 and 47.5). The gain is about 3 s: most of the 44 s is not the transfer from the card.
- **Seen**: backupd crashes twice as before; CommCenterClassic crashed once during the shutdown, as in run 0121.
- Next: find out what the rest of the start is spent on.

## 2026-12-23 — A profile of the start (D-053)
- **Why**: 44 s to the first picture of iOS, and the logs do not tell what they are spent on. Nothing is made faster yet.
- **New**: `galaxys_bootprof=<seconds>` in `galaxys_diag.c`, and `tools/bootprof.py`, which turns the log into a report: for each 5 s who had the processor, what the kernel did, what the main threads of SpringBoard and backboardd waited for, and their stacks.
- **Ran in QEMU** (`docs/logs/qemu-bootprof.log`, 120 s profiled, no panic): every tick was placed (0 ms lost), 185 KB of text, functions of the kernel and the shared cache come out by name. The numbers themselves say nothing about the phone:
  the lab's card is so slow that the kernel copies from it most of the time.
- **Built for the phone**: booter 0125, `d219fa3f7fc4e877d4bec7534e73ed6f85286979211d44cf4a6e61b1ed12e76c`, with `galaxys_gl=21 galaxys_bootprof=60`. Host tests: sound 41500, charge 3989, touch panel 446819, card 1013 checks, 0 failed.
- **Not run on the phone yet.** The phone has to stay on for about 1.5 min: the profile is printed after 60 s and must reach the card.
- Next: phone run 0125, then decide what to change.

## 2026-12-23 — Phone run 0125: what the start is spent on
- **Ran on the phone** (booter 0125, `d219fa3f7fc4e877d4bec7534e73ed6f85286979211d44cf4a6e61b1ed12e76c`, `docs/hw/logs/phone-ios6-0125.log`, 153 s, no panic, clean power off). First picture of iOS at 45.3 s, so the profile itself costs little (44.0 s in run 0124).
- **10 s of nothing.** From 21.4 to 31.3 s processor and card are idle. SpringBoard waits for backboardd (`BKSDisplayStart`), backboardd waits for lockdownd (`lockdown_copy_value`, 13.4 to 31.5 s), and lockdownd asks libMobileGestalt for the unique
  device ID, twice, at 5 s each (`MGCopyAnswer(kMGQUniqueDeviceIDData) returned NULL` at 26.3 and 31.3; the same two pauses are in the logs of 0123, 0123b and 0124). The ID contains the Wi-Fi address. The library waits up to 5 s for an
  `IONetworkController` whose parent is called `wlan` or `sdio` and has `local-mac-address`; there is no Wi-Fi driver here. locationd loses 5 s twice in the same way (37.4 and 42.4 s), backupd and atc once each.
- **Text on the screen.** Drawing the kernel log (`vcputc`) takes at least 5.2 s of processor time in the first 40 s, 1.1 s of it before launchd. It is charged to whoever writes, mostly syslogd.
- **cc_fips_test**, Apple's self-test of the encryption library: 2.0 s, and launchctl starts nothing else until it ends (4.2 to 6.2 s).
- **Compressed system files**: at least 1.7 s for unpacking (`inflate_fast`).
- **The card** is no longer what the start waits for: idle with the card at work 1.4 s, most of it before 7 s.
- The rest is a full processor: some 50 daemons start between 7 and 21 s together with backboardd and SpringBoard; the main thread of backboardd was ready to run, but had no turn, for 2.1 s before it asked lockdownd.
- **Shortcomings of the profile**: the table of places was full at about 40 s, so places later than that are missing (the sums for processes, seconds and stacks are complete). Lines of other threads can cut a profile line in two; `tools/bootprof.py` copes with it now.
- Next: a stand-in that gives the Wi-Fi address, and no log text on the screen while iOS starts.

## 2026-12-23 — No waiting for Wi-Fi, no log on the screen after the start of launchd (D-054)
- **Correction to run 0125**: what lockdownd waits for is right, the way out is simpler than thought. libMobileGestalt first looks for `local-mac-address` in a service called `sdio` or `wlan`; it waits for an `IONetworkController` only without them.
- **New**: an empty service `wlan` with the address 02:00:00:00:00:00 (`GalaxySStubs.cpp`); the log is drawn only until launchd starts, `galaxys_screenlog=1` brings it back (`pe_s5pv210_galaxys.c`).
- **Profile**: twice as many places, callers of user code dropped, so that the table should last for the whole time.
- **Ran in QEMU** (`docs/logs/qemu-wifi-address-swipes.log`, unlock and 59 swipes, no panic): "giving up waiting for match" 0 times, 2 in `qemu-cleanup-swipes.log`; the ID is still unknown, as intended. The processes that crash are ones that crashed in older runs too.
  The change of the screen is in the phone's own file and does not run in QEMU.
- **Built for the phone**: booter 0126, `c5ca91172777416bf6bc20ff4f4222e08ba76784f0946b4e583e22cba98bfb16`, with `galaxys_gl=21 galaxys_bootprof=60`. Host tests: sound 41500, charge 3989, touch panel 446819, card 1013 checks, 0 failed. On the card, not run yet.
- Next: phone run 0126; compare the time of the first picture with 45.3 s.

## 2026-12-23 — Phone run 0126: 16 s faster to the first picture, but drawn by the processor
- **Ran on the phone** (booter 0126, `docs/hw/logs/phone-ios6-0126.log`, 67 s, no panic, clean power off). The owner: the system became very slow.
- **Start**: first picture at 29.3 s instead of 45.3. No idle gap any more: lockdownd gets both answers within 10 ms, nobody gives up waiting. The drawing of text is down to 0.8 s, all of it before launchd.
- **Slow, and why**: the GPU driver started at 31 s by a fixed timer of 30 s. backboardd had asked at 29.05 s: "GPU not available … no GL yet: the software renderer stays". From then on it composed every picture with the processor, about half of all
  the time from 35 to 60 s, and until the GPU was up each frame also took 52 ms to be copied to the panel. A fault of ours, hidden as long as iOS was slower than the timer.
- **Change** (D-055): `GalaxySSGX.cpp` starts the bring-up at 5 s (`galaxys_sgx_delay=N`); `gx_open()` in `galaxys_gx.c` lets a process wait, 20 s at most, while the bring-up is due or running, and logs how long it took.
- **Ran in QEMU** (`docs/logs/qemu-gpu-wait.log`), five runs, no panic. GPU at 5 s: "GPU ready", unlock and 59 swipes. GPU started while backboardd waited: waited 6.6 s and 17.9 s, then "GPU ready" and `gl: services ready`.
  GPU later than the limit, two runs: went on after 21.9 s with the software renderer, no hang. The stand-in for the GPU in QEMU draws nothing, so its pixel self-test fails there as in earlier runs.
- **Built for the phone**: booter 0127, `8f43f77a216f95e9523148fd388c2c07be9989623ae25e8324eb1b9cde3882f0`, with `galaxys_gl=21 galaxys_bootprof=60`. Host tests: sound 41500, charge 3989, touch panel 446819, card 1013 checks, 0 failed. On the card, not run yet.
- Not known yet: whether the real GPU comes up as well at 5 s, beside the busiest part of the start, as it did at 30 s.
- Next: phone run 0127; look for "GPU ready", "frames go through the GPU" and the time of the first picture.

## 2026-12-23 — Phone run 0127: the GPU is there in time, first picture at 31 s
- **Ran on the phone** (booter 0127, `docs/hw/logs/phone-ios6-0127.log`, 74.6 s, no panic, clean power off).
- **GPU**: bring-up from 5.96 to 8.54 s in the busiest part of the start, all self-tests passed. backboardd asked at 30.4 s: "GPU ready", `gl: services ready`; it never had to wait. More than 500 frames went to the panel through the GPU, 4.3 ms each on average, all samples right.
- **Start**: first picture at 31.0 s (0126: 29.3, 0125: 45.3). The processor becomes idle at about 54 s; in 0125 it was still fully busy at 60 s.
- **Processor**: backboardd took 0.09 s of the five seconds from 50 s on, 2.2 s in run 0126.
- The first five frames, 31.0 to 32.5 s, were still copied by the processor, 53 ms each. Not looked into.
- **New, seen once**: `tccd` jumped to address 0 at 31.2 s and died (signal 10); launchd started it again at 32.2 s and it ran to the end. In no phone log in git before. backupd died twice (signal 6), as before.
- Next: the owner's word on how it feels; then the next item of the start time or of the plan.

## 2026-12-23 — GPU: sleep, interrupt, pictures in place, first frames, a tick from the panel (booter 0128)
- **Four of the five points of the list for the GPU** (the fifth, GL for applications, follows). Decisions D-056 and D-057.
- **Pictures in place** (`IOS7LabDisplay.cpp`, `GalaxySSGX.cpp`): memory of a process that can only be read is no longer refused. In QEMU all pictures of the home screen are taken as they are, about three of four of them read-only, 0 refused;
  the errors `selector=8 result=e00002be` of the older logs are gone.
- **First frames**: the warm-up, which let the processor copy the first five frames, is removed. The check of the GPU's picture now looks at 2 frames instead of 8, then at one in 3000 instead of 100.
- **GPU off when idle** and **its own interrupt** instead of a look every millisecond, both with a way back by themselves.
- **Tick from the panel** (`galaxys_panel_clock.h`): iOS draws to the panel's pictures instead of to our own 60 Hz.
- **Touch**: the chip is read only when it says that it has something.
- **Measuring**: `galaxys_diag=2`, a line for each gesture without the costly rest. It leaves out gestures with fewer than 3 frames, which in QEMU is nearly all of them.
- **A mistake found by the stand-in in QEMU**: the report of the driver read six registers while the GPU was off. On the phone that would have stopped the bus. All such reads now ask first; no more of them in the later runs.
- **Host tests**: new `tools/tests/panel-clock-test.sh`, 2634523 checks; sound 41500, charge 3989, touch panel 446819, card 1013; 0 failed.
- **Ran in QEMU** (`docs/logs/qemu-gpu-sleep-panel-clock.log`): unlock and 59 swipes in each of two runs, no panic. The GPU fell asleep and woke 64 times. A simulated panel of 57.1 Hz was measured as 57.099 Hz.
  The real GPU, its interrupt and the real panel do not exist in QEMU, so these three are only built.
- **Built for the phone**: booter 0128, `23ddfc6cc54a0b972c15310feea7b4d734b64af7a2bb64e2038db33aa0e75a2b`, with `galaxys_gl=21 galaxys_diag=2`. Not run on the phone yet.
- Next: phone run 0128: "GPU power: asleep ... right" three times, "interrupts:", "galaxys panel: ... Hz", the lines "galaxys gesture".

## 2026-12-23 — Phone run 0128: GPU sleep, interrupt and panel tick work; the picture tears
- **Ran on the phone** (booter 0128, `docs/hw/logs/phone-ios6-0128.log`, 86 s, no panic, clean power off).
- **GPU**: asleep and awake again three times in the test, both fills right each time; switched off for 38 of the first 62 s. Its interrupt is in use, none came for nothing, none was missed. Frames 1 and 2 already went through the GPU.
- **Panel**: 62.462 Hz, as computed (62.46); the counter was never lost.
- **Pictures**: no more refused surfaces (`result=e00002be`: 0).
- **Smoothness**: 1195 frames in 38 gestures: 81 % of the distances up to 20 ms, 14 % up to 37 ms, 5 % longer. Run 0112: 64, 33 and 4 %. Per frame SpringBoard 3.8 ms, backboardd 6.8 ms, others 6.0 ms.
- **Tearing**, reported by the owner. The GPU scales each frame into the only panel buffer while the panel is sending it. It has done so since 0088; until 0127 the tick and the panel drifted against each other and the break moved over the
  screen, now both run in step and it stays in one place. My comments called the frame "on the panel" when the GPU had finished; nobody had asked what the panel was doing at that moment.
- Next: more than one buffer (D-059).

## 2026-12-23 — Three buffers for the panel (booter 0129); OpenGL ES 2.0 for applications begun
- **Tearing** (D-059): the GPU draws into a buffer that the panel is not sending, the panel changes over between two pictures.
- **Applications** (D-058), not finished: bit 2048 of `galaxys_gl`. In QEMU Apple's Maps loads the plugin, gets OpenGL ES 2.0, makes two contexts beside those of backboardd, links four programs and draws. Its picture cannot appear yet:
  `gliBindViewES` and `gliPresentViewES`, which give an application's frame to QuartzCore, are still stubs. Also seen: `glBindAttribLocation` with numbers the driver does not have (error 0x501), and slots 834, 836 and 839. The bit is off in this booter.
- **Host tests**: new `tools/tests/flip-test.sh`, 16000640 checks, no tear; the other five as before, 0 failed.
- **Ran in QEMU** (`docs/logs/qemu-three-buffers-swipes.log`): unlock and 59 swipes with a panel of 62.4 Hz, no panic; 64 frames given to the panel, none replaced before it was shown. The simulated panel does not send a picture, so this only
  tests the order of the steps, not the registers.
- **GPU failure, ran in QEMU** (`galaxys_gpu_fault=2`): the third frame is not finished in time, the kernel goes back to the copy by the processor and the first buffer; the swipes went on, no panic.
- **Built for the phone**: booter 0129, `7e2ff0ff3c7785be8958abd5eb235ff6ec48c382b8f551c1eca0abd500988bfa`, with `galaxys_gl=21 galaxys_diag=2`. Not run on the phone yet.
- Next: phone run 0129: is the break gone. Then the two functions for applications.

## 2026-12-23 — Phone run 0129: no more tearing; short stutters on full pages
- **Ran on the phone** (booter 0129, `docs/hw/logs/phone-ios6-0129.log`, 105 s, no panic, clean power off). The owner: the tearing is gone; small stutters remain when changing to a home screen page full of icons.
- **Three buffers work**, the GPU stayed in use to the end. But 413 of 2048 frames were replaced before the panel showed them: a frame that comes a little late shares its picture with the next one. The panel repeats a picture and then
  leaves one out.
- **Where it happens**: from the present to the finished copy a frame takes 12.1 ms on average, of 16.0. In the gestures where it takes 12.6 ms or more, 23 % of the frames come one picture late, in the others 15 %.
- **The processor** was never idle in the gestures between 30 and 66 s after the start: other processes than SpringBoard and backboardd had 44 % of the clock ticks there. The log does not say which; daemons were still being started and ended.
- `galaxys top` gives numbers that cannot be right (backboardd 0 % while scrolling), in all logs since 0107. Not looked into.
- Next: a queue for the frames (D-060).

## 2026-12-23 — A queue for the frames (booter 0130)
- **Changed** (D-060): four panel buffers; a finished frame waits for its own picture instead of replacing the one before.
- **Log**: each gesture line now ends with the time to the end of the render and the frames never shown and in the queue; "others in gestures" names the processes beside SpringBoard and backboardd.
- **Host tests**: all six, 0 failed; `flip-test.sh` now also counts the frames that are never shown.
- **Ran in QEMU**: 61 swipes with a panel of 62.4 Hz, no panic (frames come too slowly there to wait). With a panel of one picture in 2 s (`docs/logs/qemu-frame-queue-slow-panel.log`): 61 swipes, no panic, 50 frames waited, 43 given to the panel,
  20 left out because more than one came during a picture. With a simulated GPU failure: back to the copy by the processor, no panic (this run was made before the last change, which only adds log lines).
- **Built for the phone**: booter 0130, `ef67ccedc9268f4d6ac83793447f126db2b8b119aae56f2bcd140f0302b52983`, with `galaxys_gl=21 galaxys_diag=2`. Not run on the phone yet.
- Next: phone run 0130: how many frames are still lost, and who has the processor in the first minute.

## 2026-12-23 — Phone run 0130: the queue works, full pages are limited by the GPU
- **Ran on the phone** (booter 0130, `docs/hw/logs/phone-ios6-0130.log`, 149 s, no panic, clean power off). The owner has only handed over the log so far, no word on how it looks.
- **Frames never shown**: 82 of 2047, 4 % (run 0129: 413 of 2048, 20 %). 880 frames waited in the queue for their picture.
- **Frames that come late** are as many as before (50 gestures, 2041 frames: 78 % of the distances up to 20 ms, 17 % up to 37 ms); the queue hides a single one, not several in a row.
- **Full pages**: in the 24 gestures with a render of 10 ms or more the time from the present to the end of the render is 10.9 ms, to the finished copy 13.1, of 16.0; 72 % of the distances are up to 20 ms. In the other 26: 9.0, 11.8 and 83 %.
  backboardd needs 8.8 ms of the processor there, 6.0 otherwise.
- **The processor** is not the limit after the first minute: 4.3 ms of each frame are idle, and still 16 % come one picture late. Before 70 s after the start: 0.5 ms idle, 20 % late. Then MobilePhone, fairplayd, syslogd, atc, launchd and calaccessd
  run beside the gestures.
- **Not explained**: nearly every swipe has one gap of 43 to 54 ms after the finger is lifted. The log does not say at which frame.
- Next, for the owner to decide: let the GPU draw at the size of the panel (480x720) instead of 640x960 and a scaled copy. That is 44 % fewer pixels and no copy.

## 2026-12-23 — iOS draws its frame buffers at the size of the panel (booter 0131, two variants)
- **Changed** (D-061): with bit 4096 of `galaxys_gl` the two frame buffers of iOS hold 480x720 instead of 640x960; our GL plugin converts viewport and scissor while one of them is drawn to. iOS keeps its 640x960. The copy to the panel stays,
  because iOS redraws only what has changed, but it no longer scales.
- **Looked up in QuartzCore first**: it sets the region in four places, has no stencil or depth buffer on these surfaces and never reads the finished picture back with `glReadPixels` or `glCopyTexSubImage2D`.
- **Found in QEMU, fixed**: iOS puts a surface into its framebuffer object once, before it has been on the panel. The first version only looked at that moment and would hardly ever have switched. Now every use of the object looks.
- **A fault of xnu, found in QEMU, fixed**: one run ended early in the start with a panic in `thread_setrun`. `choose_processor` answers "none" for a thread that a lock has raised to a real-time priority, because its deadline 0 is less than the
  start value 1. The two lines are in 0002-arm-kernel-fixes. Seen once; it can happen on the phone as well, no log of the phone shows it.
- **Log**: a line "galaxys gap" for each distance of more than 37 ms in a gesture (four at most): when, how far from the release, when the frame was presented and drawn, and who had the processor from when to when. For the unexplained 43 to 54 ms after the release.
- **Host tests**: new `tools/tests/small-test.sh`, 5773918 checks; the other six as before; 0 failed.
- **Ran in QEMU** (`docs/logs/qemu-small-frame-buffers.log`): both surfaces change at their second use, 61 swipes, no panic, all checked samples right. The GPU of QEMU draws nothing, so this says nothing about how the picture looks.
  With a GPU failure at the tenth frame (`docs/logs/qemu-small-frame-buffers-gpu-failure.log`): off, 61 swipes, no panic. The copy by the processor does nothing in QEMU, so its way through a small picture is only built.
  With the bit off: 39 swipes, no panic.
- **Built for the phone**, not run there yet, the same kernel twice:
  - 0131, `galaxys_gl=4117`: `3a45e5c8f9a44c6dfea18e917cf1da2aeb847bf5c22ac6530be5fc94653a393d`
  - 0131-large, `galaxys_gl=21`, to compare: `9ec7819f136effa4707ff7323c9c59da2fbe0e2239071999f1d5ca7c4b2e4b6e`
- Next: phone run 0131. To look at: thin lines, text, borders of partial redraws, the animation when an application closes. In the log: the time to the end of the render on full pages (10.9 ms in run 0130).

## 2026-12-23 — Phone run 0131: frame buffers at the size of the panel work, a frame costs 2 ms less
- **Ran on the phone** (booter 0131, `docs/hw/logs/phone-ios6-0131.log`, 97 s, no panic, clean power off). The owner saw no faults in the picture.
- **The change** happens at 32.2 s, right after the first frames: 55 ms once for each of the two frame buffers. All checked samples right, no error of the driver, the GPU stayed in use to the end.
- **Compared with 0130** (two runs of it; the second, 88 s, was found on the card):

| | 0130 | 0130, second run | 0131 |
| --- | --- | --- | --- |
| gestures, frames | 50, 2041 | 31, 1058 | 26, 859 |
| present to end of render, ms | 9.9 | 9.9 | 7.8 |
| present to end of copy, ms | 12.4 | 12.0 | 9.9 |
| distances up to 20 ms | 78 % | 76 % | 83 % |
| the same, heavier half of the gestures | 73 % | 70 % | 83 % |
| frames never shown | 4 % | 5 % | 3 % |

  The runs were not the same movements, so small differences mean little. What is clear: gestures with a costly render are no longer worse than the others, the GPU is not the limit there any more.
- **The gap after the release**, now with times. In gestures 18, 19 and 21 to 24, after the start is over, it is 45 to 51 ms long, and for about 30 of them nobody works. SpringBoard runs for a moment some 5 ms after the last frame, backboardd begins the next one
  at about 27 ms. So no work is late: iOS has nothing new to show for two pictures between the last movement of the finger and the first step of the roll-out. Probably its own way from "finger lifted" to "roll on"; not proven, how much of it our touch driver adds is not known.
- **What is left over**: in the first minute other processes have 7.6 ms of each frame (the application itself included), and nothing is idle. Single long waits (126 to 526 ms) are starts of applications.
- `galaxys_gl=4117` is now what the phone runs with.
- Next: OpenGL ES 2.0 for applications (D-058): `gliBindViewES` and `gliPresentViewES`.

## 2026-12-23 — Kernel: a mutex in reused memory gave its waiters a random priority
- **The panic in `thread_setrun`** that ef3ed72 was meant to fix came back in QEMU, with the same registers. The explanation given then was wrong. The priority of the thread was 47837 = 0xbadd, more than there is, so `choose_processor` found no answer.
- **Cause**: `lck_mtx_init` and `lck_mtx_init_ext` of the ARM port set every field of a mutex but its priority. Memory that has been used before holds the mark 0xbaddecaf of zalloc there, and its upper half is the priority. A thread that gets such a mutex while others wait
  for it is raised to 0xbadd: above every real-time thread, until it lets go. If no processor is idle at that moment, the kernel stops.
- **Fixed** in 0002-arm-kernel-fixes: both set it to 0. The test for "no processor" from ef3ed72 stays, its comment is corrected.
- **Checked**: three runs in QEMU without a panic; that is too few to prove it by itself, the fault is seldom (twice today), but the code leaves no doubt. No log of the phone shows such a priority, but the fault is in the common code and can happen there too.

## 2026-12-23 — Applications draw to their windows with OpenGL ES 2.0 (booter 0132)
- **Done** (D-062): `gliBindViewES` and `gliPresentViewES`. The window of an application (`CAEAGLLayer`) hands out IOSurfaces, the GPU draws into them, backboardd puts the finished one into its frame. Bit 2048 of `galaxys_gl`.
- **Also**: `glProgramUniform*`, and the numbers 8 to 15 for vertex attributes, which this chip does not have, are taken as long as the program does not use them. Maps does not.
- **The first run in QEMU** drew the frames, but they would not have been seen: CoreAnimation gave the window a layer of its own in the display controller and left the one we show empty. The display service now says that nothing fits into an overlay.
  After that no frame asks for one any more, and backboardd takes the surface of Maps into its picture.
- **Ran in QEMU** (`docs/logs/qemu-maps-gl-window.log` and two runs before the last change of the log): Maps opens its window, two surfaces, two frames, no error of the driver, no crash of Maps, no panic; 27 swipes in a run
  without an application. Maps stops after two frames, there is no network and nothing moves. The GPU of QEMU draws nothing, all pixels are 0: whether the picture is right and the right way up, only the phone can show.
- **100 ms for each new surface** in QEMU are the making of the surface, not a time-out: iOS asks again every millisecond. It happens up to three times for a window.
- **Log**: frames 1, 2, 3, 10, 50 and every 200th of a window with nine of their pixels. All 0 with a black window: the application's drawing fails; a picture there and black on the screen: it is lost on the way.
- **Host tests**: all seven, 0 failed.
- **Built for the phone**, not run there yet, the same kernel twice:
  - 0132, `galaxys_gl=6165`: `b9799f64e159e2d710aaa9b6a5fbd8907ebeb92b3833c80e15e50d046fdc5429`
  - 0132-noapps, `galaxys_gl=4117`, to compare: `ecf00718315175df9495ba1d96b7f4df0842bfe09bcf523f154580e9f347ab01`
- Next: phone run 0132. Maps: picture there, upright, moves with the finger; back to the home screen and in again; other applications as before.

## 2026-12-23 — Phone run 0132: Maps draws with the GPU
- **Ran on the phone** (booter 0132, `docs/hw/logs/phone-ios6-0132.log`, 95 s, no panic, clean power off). Maps was open from 35 s on, was used from 42 to 69 s, left and opened again.
- **The window works**: more than 200 frames, the samples have the colours of an empty map (background and lines of the grid), no error of the driver, no lost surface. A new surface takes 10 to 30 ms, not 100 as in QEMU.
- **How it looks**: the owner saw the grid of an empty map and no faults. Without a network there is nothing on it that shows whether it is the right way up. But the grid moves the same way as the finger when it goes up (seen by the owner), so it is.
- **Speed of Maps**: in eight gestures inside of it (16.5 s) there are 14 long gaps a second, one for each new picture of the map; between them backboardd shows two more frames. So the map moves about 14 times a second. In a gap Maps itself works
  for 23 to 47 ms, backboardd for about 10, nothing is idle; the GPU needs about 12 ms for a picture. The processor time of Maps is the limit. What it is spent on (Apple's code or our GL library) the log does not say, its profile covers only backboardd and SpringBoard.
  There is no measurement of Maps without the GPU to compare with.
- **Everything else as before**: from 70 s on 83 % of the distances are up to 20 ms (0131: 83 %), a frame is on the panel after 10.6 ms (9.9; not the same movements).
- **The corrected mutex** shows no side effect.
- Next: if Maps is to be faster, sample its processor time like that of backboardd first.

## 2026-12-23 — Wi-Fi, first step: identify the chip, start its firmware, search for networks (booter 0133)
- **What there was to begin with** (D-063): the pins in the device tree of the Galaxy S in Linux, firmware and settings in the Android image of the owner, `IONetworkingFamily` in the tree, our own driver for the same kind of controller.
- **Driver** (0017-wifi, boot-arg `galaxys_wifi`): 40 s after the start it switches the chip on, identifies it, loads the firmware and reads it back, asks for version and address, searches for networks, writes it all into the log and switches the chip off.
  Everything in one go, so that one run on the phone tells how far it gets. An error names the step and the state of the controller.
- **It checks itself**, because some register numbers are from memory and not from a document at hand: the number of the chip and of three of its parts must be the expected ones, and every byte of the firmware is compared, before anything is started.
- **Host test** `tools/tests/wifi-test.sh`: the driver against a model of controller and chip, 9738 checks, 0 failed; single commands failing one after the other end in an error at once. Seven deliberate faults in the driver: six found, the seventh (border of the
  32 KiB window) got a check of its own. The model knows only what the driver knows, so it finds slips, not wrong facts. The other seven host tests: 0 failed.
- **Not run in QEMU**: it has no such chip, and the driver is only in the kernel for the phone. Built for the phone, not run there yet:
  - 0133, `galaxys_gl=6165 galaxys_wifi=7`: `12ced95e14026ee35b5a324faabad92b04c2851bd9ee86f9b05517d233387515`
- **The rest still works**: the QEMU kernel with this patch builds and starts iOS up to SpringBoard, 0 panics (150 s; none of the Wi-Fi code is in it). The phone kernel also builds without the firmware, in a fresh tree; in a tree that was built with it, the build
  stops when the generated header is deleted, because of the old dependency files: use `FRESH=1`.
- 0133 is on the card (hash read back and compared).
- Next: phone run 0133. Leave the phone on for at least a minute, then look for "galaxys-wifi" in the log.

## 2026-12-23 — Phone run 0133: the Wi-Fi chip answers; Home held down by our own driver (booter 0134)
- **Log**: `docs/hw/logs/phone-ios6-0133.log`, 71 s, no panic, clean power off.
- **The chip is alive**: it answers command 5 (3 functions, 2.0 to 3.6 V), takes an address and is selected. Then it does not answer the first read of a register (CMD52, step 5, status 00018001). Why is not known; the log did not have the commands themselves.
- **Fault of 0133, seen by the owner**: Voice Control opened and Home stopped working. At 41.15 s, when the driver switched the chip on, "home down" comes and never "home up". The driver set GPH3-5 to output, low. The device tree of the family (aries) has that pin as
  "wake the Wi-Fi chip"; the one of the GT-I9000 has it as the Home button, and our own button driver uses it so. The two were not compared. No harm to the hardware (the button itself connects the pin to ground), gone after a restart.
- **0134**:
  - does not touch GPH2 and GPH3 at all; `wifi-test.sh` refuses a driver that does, and refuses the one of 0133;
  - the clock after identification would have been 48 MHz, not 24 (the source is 96 MHz, not 48): right now;
  - a register that does not answer is asked up to four times, a piece of memory is moved up to four times;
  - five ways, each from power off, until one works: pauses, a reset first, slower clocks, no feedback clocks, stronger lines;
  - after a failure the last 16 commands with their answers are in the log, and whether the card still answers;
  - lines of the bus go back to what they were when the chip is off.
- **Checked**: `wifi-test.sh` 9105 checks, 0 failed; the model can now be silent after command 7 as the chip was. The other seven host tests: 0 failed. Not run in QEMU: none of the changed code is in that kernel. Built for the phone, not run there yet:
  - 0134, `galaxys_gl=6165 galaxys_wifi=7`: `92887bf89b414d91c68df60ada7cd82a3171528b34febb02befc14698393d5c1`
- Next: phone run 0134, two minutes. Home must keep working; "galaxys-wifi" in the log tells which way worked.

## 2026-12-23 — No start sound (booter 0135)
- The owner wants the start silent. `galaxys_chime` is now 0 by default; 1 brings the sound back. The driver sets path and volume itself when iOS plays something for the first time, so nothing else depended on it. Saves about 0.8 s in the sound driver's own thread.
- Eight host tests: 0 failed (they play the start sound as a function, not the start without it). Built for the phone, not run there yet; the Wi-Fi part is that of 0134:
  - 0135, `galaxys_gl=6165 galaxys_wifi=7`: `75953e11ac2824e01524a38fe9dd80c6d4d0d2d0f21a8622cee3c05249278c04`
- Next: the log of phone run 0134 (Wi-Fi). With 0135: silence at the start, sound in iOS as before.

## 2026-12-23 — Phone run 0134: the firmware of the Wi-Fi chip runs; slanted pictures (booter 0136)
- **Log**: `docs/hw/logs/phone-ios6-0134.log`, no panic, clean power off. Home works again.
- **Wi-Fi**: all five ways identify the chip. At 12 MHz the firmware is loaded without a wrong byte and runs (version 4.218.248.18). Asking for the networks found did not work: the firmware takes questions of at most 1518 bytes, ours had 8000.
  At 24 MHz up to 95 bytes of the firmware were wrong. Every second read of 32 blocks in one command got no data; loading took 64 s because of that.
- **Seen by the owner**: the "+" of a new message and the scroll bars are slanted; the list of wallpapers in Settings is empty.
- **0136**: reads in single pieces, short questions, the search repeated while the chip is busy, events in the log, a table of what kinds of reads work. For the pictures: the "less one" in the row length of a surface taken out of the driver, unless a test at
  the start says otherwise. `34ed30f856152a87d0ee4f024f5f3dd8c64da07ad74293390241fce1cc2cc79c`

## 2026-12-23 — Phone run 0136: networks found; pictures worse, cause understood (booter 0137)
- **Log**: `docs/hw/logs/phone-ios6-0136.log`, 118 s, no panic, clean power off.
- **Wi-Fi: the search works.** Four networks with channel and strength, 6 s after the chip was switched on (loading the firmware: 0.13 s, 0 wrong bytes). Reads of 8 and more blocks in one command still fail now and then, always at the last block; single pieces never do, at 12 and at 24 MHz.
- **Pictures: the change of 0136 was wrong.** Lock screen, navigation bar and buttons, right until then, were broken now (photos of the owner), and "+" was slanted the other way. The test at the start said that neither way is right, and the booter then used the wrong one.
- **What fits both runs**: "less one" is right, but only for rows of a multiple of 16 bytes. The pictures that were wrong in 0134 have rows of 58 pixels ("+", size read from Apple's file) and probably 14 (scroll bars, not checked); gradients with rows of 16 bytes were right. An inference from photos and sizes, not a measurement.
- **0137**: the driver is as before 0136 (`gl-0002` is gone); a picture whose rows are no multiple of 16 bytes is copied into rows the chip works out itself, as has been done with other pictures since long. The test at the start measures rows of 10, 12, 14 and 16 pixels
  and only reports. Expected: 12 and 16 right, 10 and 14 wrong.
- **Not run in QEMU** (no such GPU there). Built for the phone, not run there yet:
  - 0137, `galaxys_gl=6165 galaxys_diag=2 galaxys_wifi=7`: `d8a9c91d771a499667704dd5ff8aadfec981cf32fcf629ea388436f6561dc2f7`
- **Checked**: `wifi-test.sh` 10649 checks, 0 failed, and the other seven host tests, all with the sources of 0136; the kernel part has not changed since.
- **The empty list of wallpapers** is there in QEMU too, where no GPU draws. So it is not the pictures; the cause is being looked for.

## 2026-12-23 — Phone run 0137: pictures right
- **Log**: `docs/hw/logs/phone-ios6-0137.log`, 125 s, no panic, clean power off.
- **Seen by the owner**: the "+" of Messages and the scroll bars are right now, and what 0136 broke is back.
- **Measured at the start**: rows of 10 pixels are read as if they were 9 (150 of 160 pixels wrong); 12, 14 and 16: 0 wrong. So the entry before guessed wrong about 14. "+" has 58 pixels; 10 and 58 both leave 2 when divided by 8, which may be the rule, but only 10 has been measured.
  The copy stays for all rows that are no multiple of 16 bytes: more than needed, but small pictures only.
- **Wi-Fi**: three networks found. Reads of two and more blocks fail now and then, single pieces do not. There is still no Wi-Fi in Settings, and there will not be before the last step of the plan.

## 2026-12-23 — The empty list of wallpapers: folders looked empty to half of iOS (booter 0138)
- **Suspected by the owner**: the system cannot read the files. Right.
- **How it was found**: iOS in QEMU, operated by taps, with a debugger on the code of Settings that collects the wallpapers. It asks for the contents of `Library/Wallpaper` in four places and gets 0 files each time. The call below it, `getdirentriesattr`, returns EINVAL.
- **Cause**: the call has eight arguments. The library of iOS passes seven in registers and leaves the eighth on the stack. The kernel took it from the next register, which is the frame pointer, and refused these "options". The reference port reads the stack for three calls of the threads only.
- **Fix** (0003-ios6-userland): one rule for every call with more than seven argument words. In the table these are `getdirentriesattr`, `process_policy`, `chud` and the three that were right already; the six stubs in the library of iOS were looked at, all have the same form.
- **What else it may change**: everything that reads folders through `CFURLEnumerator` / `NSDirectoryEnumerator` with URLs got nothing until now.
- **Checked in QEMU**: Settings, Brightness & Wallpaper shows the grid with all its pictures; before, a white page. Choosing one, the preview and "Set" work; the home screen shows it. Eight host tests: 0 failed.
- **Booter 0138**, `galaxys_gl=6165 galaxys_diag=2 galaxys_wifi=7`: `629b0cfd0871869c81e3420c370327ac32f35e9d41e3a5d612ed08aeedab5892`

## 2026-12-23 — Phone run 0138: the grid is there, but black (booter 0139)
- **Log**: `docs/hw/logs/phone-ios6-0138.log`, 88 s, no panic, clean power off. The owner sees a black box instead of the grid.
- **Cause**: this time it is the drawing. The grid comes as rows of four thumbnails, 640x158 pixels of 16 bits, `GL_BGRA` with `GL_UNSIGNED_SHORT_5_5_5_1`. The PowerVR driver does not know this pair: `glTexImage2D: error 0x502` for each row.
  QuartzCore uses it for every opaque picture of 16 bits, so the thumbnails of photos are affected as well.
- **Order of the bits**: not guessed. Rows of the grid as shown in QEMU, turned into five possible layouts, were searched for in the memory of the guest: 7 matches for x1R5G5B5 with x = 0, none for the other four.
- **Fix** (`userland/gleng/gx_eagl.c`): these pictures are turned into R5G5B5A1, which the driver knows, while they are loaded.
- **Booter 0139**, same settings: `f8f9e0cd37e681dc2d837ebb9d515236ad43a63399701656a8dbc2cab6feb206`. Built; no such GPU in QEMU, so the phone has to show it.

## 2026-12-23 — Phone run 0139: a wallpaper can be set, but a respring and a hang (booter 0140 to look into them)
- **Log**: `docs/hw/logs/phone-ios6-0139.log`, 91 s, no panic. No `error 0x502` any more: the rows of thumbnails are loaded.
- **Respring at 31.7 s**, right after the lock screen (the apple the owner saw): SpringBoard aborts, `malloc: *** error ... incorrect checksum for freed object`. The thread that aborts was only loading a library; something else had written into freed memory before. No earlier log of the phone or of QEMU has this message.
- **Hang after 66.6 s**: Home was pressed in Settings after a wallpaper had been set. SpringBoard took its picture of the screen, then no more frames; the processor is 99% idle, and the queue of touches and buttons fills up because nobody reads it. The log does not show who waits for what.
- **Neither cause is known.** Whether they belong together, or have to do with the changes of 0138 and 0139, is open as well.
- **Looked at and ruled out**: caches (every flush in our drivers writes back before it drops a line). `process_policy` gets its eighth argument right since 0138, but of the libraries only CoreMedia uses the part that depends on it.
- **Found on the way**: `proc_lf_pidbind` left the lock of a task taken if it did not find the thread. Fixed (0002-arm-kernel-fixes).
- **QEMU**: setting a wallpaper and pressing Home went through, no hang and no crash. A run with the heap checks of libmalloc was meant to find the damage, but the settings never reached SpringBoard, so it says nothing.
- **New diagnostics** (0016-diagnostics, with `galaxys_diag`): when the queue of touches or buttons is full, all threads of SpringBoard, backboardd and mediaserverd are written to the log twice, 5 s apart, with their kernel and user stacks, plus threads of other processes in waits no signal ends.
  When libmalloc reports a damaged object, the memory around it goes to the log. The first was run in QEMU, started by hand; the second has only been built.
- **Booter 0140**, same settings: `556588991878d0fc6ace90cc9d0a16634a4664d430e371c590981b613674b031`. Built, eight host tests: 0 failed; not run on the phone.

## 2026-12-23 — Phone run 0140: why the interface hung after a new wallpaper (booter 0141)
- **Log**: `docs/hw/logs/phone-ios6-0140.log`. No respring; the hang came again after Home. The new snapshot of the threads shows it.
- **Cause**: a deadlock in backboardd. Its drawing thread unmaps the old wallpaper, whose file has been deleted. That was the last user of the file, so the kernel wants to take the file apart and waits until nobody uses its pages. They are wired for our surface of the same picture, and the same thread would have released that surface next. SpringBoard waits for backboardd.
- **Fix** (0007-display): a surface that wraps a picture holds the file of the picture, and lets go of it last.
- **Booter 0141**, `galaxys_gl=6165 galaxys_diag=2 galaxys_wifi=7`: `ebfce1f71f377f7cefda6d2b88d3c2b62826625a61946ad69cc2dcf03b00f9d6`. Eight host tests: 0 failed. The test program meant to show the deadlock in QEMU did not hang the old kernel either, so it proves nothing.

## 2026-12-23 — Phone run 0141: no hang, but a band on the slider and a respring (booters 0142 and 0143)
- **Log**: `docs/hw/logs/phone-ios6-0141.log`, 113 s, no panic. No thread is stuck any more, the surfaces of the wallpaper are given back.
- **Seen by the owner**: a dark band across the knob of the lock screen. After Home a short stop, a black screen, and the interface started again; the band was gone then.
- **In the log**: backboardd dies at 78.5 s, 0.6 s after Home, while it walks its list of layers: a pointer in the list is 0.
- **The band** is, as far as the photo can be measured, one page of 4 KiB of the picture of the knob (120x94, surface 16), read as zeros.
- **Found**: a page that a program has changed could be thrown away. iOS has no swap file here; when memory runs short, the kernel frees pages nobody has written to. Whether a page was written to is asked from the pmap, and ours never recorded it. New pages of zeros are kept apart and were safe, others were not. The next access gets zeros or the old contents of the file.
- **Fix** (0002-arm-kernel-fixes, D-064).
- **Checked in QEMU**, one run each, a program that takes more and more memory:
  - before: after 288 MiB more than twenty processes die (backboardd, configd, SpringBoard, lockdownd, ...), many at addresses near 0;
  - with the fix: no bad access up to 304 MiB, then the kernel ends the program that took the memory, as it should.
  - 0 bad accesses before the shortage in both. The pages of wrapped pictures, which the test compares itself, were right with both kernels.
- **Not proven**: that this is the cause of the band and of the crash. When backboardd died, 23628 pages (92 MiB) were free, and nothing in the log says that memory had been short before. The broken heap of run 0139 is open in the same way.
- **Looked at and ruled out by reading**: the flushes of the TLB (all of it at each change of the process), the cache modes (the kernel's own map is write-through like those of the programs).
- **New diagnostics** (0016-diagnostics): the kernel remembers the pages of each wrapped picture and reports a page that was zeros from the beginning, that became zeros later, that the program has exchanged, or where the GPU was given another one. If a band comes without such a line, it is the page table of the GPU.
  `galaxys mem` lines every 10 s show how much memory is left and how many pages were freed. Tried in QEMU with a program that clears a page: both cases it can make were reported.
- **Found on the way, not changed**: `pmap_set_cache_attributes` takes a lock with a number that is never set.
- **Booter 0142** (the fix only) was not used. **Booter 0143**, same settings: `e33eb03016d7a8ed2a024312d955696464583d9c985e6441b8d1b9b73047b42f`. Built, eight host tests: 0 failed; not run on the phone.
- **Next**: run 0143 on the phone the same way (lock screen, new wallpaper, Home), then joining a Wi-Fi network.

## 2026-12-24 — Phone run 0143: a new wallpaper and Home without a hang or a respring
- **Log**: `docs/hw/logs/phone-ios6-0143.log`, 79 s, no panic, clean power off. The owner: the hangs seem to be gone.
- **Same steps as in 0140 and 0141**: a new wallpaper, then Home at 57.8 s. backboardd and SpringBoard live until the power off. Of the crashes only the known ones are left (backupd twice, CommCenterClassic at the shutdown).
- **D-064 is not what made the difference here**: `looked at to free 0` in every `galaxys mem` line. Memory was never short, at least 21928 pages (86 MiB) free, much the same as when backboardd died in 0141. So the band and that crash had another cause, and it is not known. One good run does not show that it is gone: 0140 had no respring either.
- **Watched pictures**: no page became zeros. Pages "zeros when wrapped" are all the second page of a picture, most likely empty rows at its top. "Another page in the program" for surface 22: iOS replaced the picture by surface 23 and gave its memory back a moment before the surface; harmless. "The GPU was given another page" for surface 25 is a false alarm of the same kind: the address belongs to surface 185 by then.
- **Another guess tested and dropped**: that changes made to a file through mmap got lost without the mark of D-064. In QEMU they reach the disk with the kernel before and after it.
- **Next**: keep the watch in the coming booters; if the band or a respring comes again, its lines tell which way to look. Then joining a Wi-Fi network.

## 2026-12-24 — Wi-Fi: joining a network (booter 0144, not on the phone yet)
- **Done** (D-065): `wifi.txt` on the card holds name and password; the card driver reads it. After the search the driver looks up what the network wants, gives the firmware cipher, key and name, reports each event, and then asks the network for an address (DHCP). The address is not taken; the chip is switched off afterwards. Boot argument `galaxys_wifi=15`.
- **Fault found on the way**: events and network frames have 4 bytes in front. In the kind the 2010 firmware should use, the last of them is the strength of the signal, not an offset (open Linux driver of that time). We took it for an offset, so every event so far was dropped; run 0143 counted one and printed none. Both kinds are understood now.
- **Also new**: we no longer send more than the chip has said it takes. The timing of block reads is gone from the driver, its answer is known (single reads only).
- **Checked**: against the model of the chip (`wifi-test`, 10737 checks): right and wrong password, WPA and WPA2, open and unlisted network, firmware that cannot make the key or does not tell, no answer to DHCP. The key against the two examples of IEEE 802.11i. Reading the file in `sd-test` (1016 checks). All eight host tests: 0 failed. QEMU, one boot: iOS up to CrashHousekeeping, no panic, no bad access; it has no Wi-Fi chip.
- **Not known** before the phone run: whether this firmware takes `sup_wpa` as we send it, and whether the chip really uses the kind of header we expect.
- **Booter 0144**: `local/booters/booter-0144-9e0d40b8.bin`, SHA-256 `9e0d40b89bb15adff95e00ee2fc6a2cb4e04f2c32f46559ea23ec844e911ebc0`.
- **Next**: phone run with `wifi.txt`; then `en0`.

## 2026-12-24 — Phone run 0144: the phone joins a Wi-Fi network
- **Log**: `docs/hw/logs/phone-ios6-0144.log`, 194 s, no panic, clean power off.
- **Joined at the first try**: the network of the card was found at -79 dBm (WPA2, AES); admission about 2.8 s after the order to join, keys in place 60 ms later (`event 46 (keys), status 6`). The firmware does the WPA part and makes the key itself; the two other tries were not needed.
- **Data in both directions**: the question for an address that wants its answer sent to all got an offer after 25 ms. 54 Mbit/s, 11546 commands, none repeated, no bad frame. The events are read now, in the older kind of header, as expected.
- **Open**: the first question, which wants its answer sent to our address alone, got none in 2.5 s, and no frame for us alone was counted in the whole run. It was one question right after joining, so it may have been lost, or frames for one station do not arrive. That has to be known before `en0` is of use: ordinary traffic is of that kind.
- **Rest of the system**: no respring, no hang; backupd twice, CommCenterClassic at the shutdown, as before. Memory was never short. Page watch: addresses used again (surfaces 5, 131), no page became zeros.
- **Next**: `en0` (step 3 of the plan), with a test of frames for us alone (ARP and echo with the router) in the same booter.

## 2026-12-24 — en0: iOS gets an address and a page from the internet, in QEMU (booter 0145, not on the phone yet)
- **Done** (D-066, patches 0017-network and 0018-wifi): the network family is compiled, `en0` exists, the Wi-Fi driver carries its frames for as long as the network lasts and joins again afterwards. Boot argument `galaxys_wifi=31`; `wifi.txt` as before.
- **In QEMU**, with the network card of the emulated board in place of the Wi-Fi chip:
  - configd names the interface, makes a service for it and gets an address by DHCP;
  - a test program looks up a name and fetches a page: `HTTP/1.1 200 OK`;
  - connection taken away on purpose, several times: configd drops the address, and has it again after the connection is back; the page comes after that, too. No panic.
- **Found on the way**:
  - configd could not name the interface: `IONetworkStack` was started for the HTC HD2 only;
  - configd did not notice lost connections until the interface declared a medium;
  - in one run configd stopped watching the network because its event socket was empty when it read it. Cause not known; such a read is harmless now and gets logged. That configd takes the answer of 0 bytes was tested by giving it on purpose; the real case did not come again.
- **Checked against the model of the chip** (`wifi-test`, 10813 checks): 2000 frames of all sizes each way for both kinds of header, a command that fails in between, the network that ends it, a chip that no longer answers, a router whose answers do not arrive. All eight host tests: 0 failed.
- **Only the phone can tell**: whether frames for us alone arrive (open since run 0144), how fast it is, and what the polling costs. The log has `router: N answers to 5 questions` and every 10 s a `traffic:` line; no addresses in either.
- **Not there yet**: a Wi-Fi sign in the status bar and the page in Settings (step 5); iOS takes the interface for a cable.
- **Booter 0145**: `local/booters/booter-0145-dbe7f281.bin`, SHA-256 `dbe7f2818d1a7069b25266ee3992aed1e4258b0eff120de685feb4b6e70e6fd7`.
- **Next**: phone run; the log may contain addresses in lines of iOS itself, so it is checked before it goes into git.

## 2026-12-24 — Phone run 0145: iOS is on the internet over Wi-Fi
- **Log**: `docs/hw/logs/phone-ios6-0145.log`, 95 s, no panic, clean power off. One address of the home network is masked.
- **Seen by the owner**: Google opened in Safari.
- **Frames for us alone arrive** (open since run 0144): the router answered 4 of 5 questions; the way out, handing over everything the chip hears, was not needed. Up to the power off 285 frames for us, none odd, none bad.
- **Times**: joined at 13.8 s after the start of the kernel at the first try (-70 dBm), `en0` up at 14.3 s, before the lock screen.
- **For step 4**: the interrupt line of the card was up in each of the 368 looks that found a frame, and down in all 21249 others. 84 looks made without a sign from the chip found nothing. So interrupts can take the place of polling.
- **New, open**: `imagent` (iMessage) uses more and more processor time, 5 % at 40 s, 91 % at 80 s in the `galaxys top` lines. In run 0144, without a network, it did not. Those lines have been doubtful since 0107, but the long gaps in the gestures name `imagent` as well. Cause not known.
- **Also seen**: iOS refuses the certificate of `configuration.apple.com` (error -1202). Cause not looked into.
- **Known crashes only**: backupd twice, CommCenterClassic at the shutdown. No empty read of configd's event socket.
- **Not tried**: Maps, a lost connection on the phone, the speed.
- **Next**: `imagent`, then interrupts instead of polling.

## 2026-12-24 — why imagent ate the processor (D-067, booter 0146)

- **Repeated in QEMU** once the network was up, 8 to 33 % in bursts. Samples of its running threads: most stood at one and the same instruction in libxpc.
- **Cause, two mistakes of the kernel.** libxpc calls `mach_vm_read`; the kernel refused the message (-304), because programs send 64-bit addresses in the `mach_vm_*` family and the kernel was built with 32. libxpc then ends its program with a `trap` instruction; the kernel took that for the first floating-point instruction of the thread and ran it again, for ever. Each thread that got there kept spinning, hence the growth.
- **Done** (patches 0002, 0003, 0016): a table that translates the messages of 17 calls, 64-bit fields in two answers of `task_info`, undefined instructions are decoded, three cache functions that only stopped the kernel now work, a log line for each kernel call refused because of its layout.
- **Checked on the host**: `tools/tests/mach-vm-wire-test.sh` (new) 2639 checks, the eight older tests, none failed.
- **Ran in QEMU**: a test program makes the calls itself; all give the right data, a value above 4 GB is refused. With only the second mistake repaired `imagent` crashed twice instead of spinning. With both repaired: 270 s with network, `imagent` appears once in 48 `galaxys top` lines, with 1 %, no crash of it, no refused call, no panic.
- **Built, not yet run on the phone**: booter 0146, SHA-256 `df844d03364c5f4bb4a5dc1c8d1751991af5ed6f3f601ae83b48bdb110170b4d`.
- **To look at in the phone log**: `imagent` in the `galaxys top` lines, `galaxys: kernel call`, and programs that used to spin unseen and now end with "usermode undefined instruction".
- **Next**: the phone run, then interrupts instead of polling for Wi-Fi.

## 2026-12-24 — Phone run 0146: imagent is quiet
- **Log**: `docs/hw/logs/phone-ios6-0146.log`, 223 s, no panic, clean power off. Addresses of the home network are masked.
- **imagent**: not once in the 22 `galaxys top` lines (91 % at 80 s in run 0145), and not in the gaps of the gestures, where it held the processor for 1098 ms in sum before. It did not crash.
- **The repaired calls**: no kernel call refused because of its layout, no program ended by an undefined instruction.
- **Gestures**: 51 with 1029 frames; 81 % of the frames within 20 ms (77 % in run 0145), the median of the longest frame of a gesture 49 ms (93 ms), other programs take 6 ms a frame (16 ms). The two runs were not used in the same way, so these numbers only show the direction. The longest frame is still 588 ms.
- **Wi-Fi**: joined at the first try, `en0` up at 18.9 s (14.3 s in run 0145: the first address question got no answer and cost 2.5 s). 5 of 5 answers from the router to us alone. 719 frames in, 463 out, none odd, none bad; the connection held to the power off, although the firmware looked for a better station 11 times and found none.
- **For step 4** again: the interrupt line was up in all 673 looks that found a frame, down in all 50448 others.
- **Known crashes only**: backupd once (at 41 s), CommCenterClassic at the shutdown.
- **Doubtful**: `galaxys top` shows 98 to 99 % idle even while applications are started; what it says about idle time cannot be right.
- **Not tried**: a lost connection (none in the log), the speed.
- **Next**: interrupts instead of polling for Wi-Fi.

## 2026-12-24 — Wi-Fi waits for the interrupt of the chip (D-068, booter 0147)

- **Done** (patches 0017, 0018): the thread of the driver rests until iOS has a frame or the card raises its interrupt line (SDHCI1, interrupt 59), instead of looking every 1 to 10 ms. A look every 200 ms stays, and three ways back to polling if the line proves unreliable. `galaxys_wifi` bit 32 switches the interrupt off.
- **Also**: news of the chip that come without a frame are confirmed; before they would have kept the line up.
- **Checked on the host**: `wifi-test` has the interrupt line in its model now, and six runs of 300 frames: all as it should be, a controller that does not pass the interrupt on, a line that never comes, one that is always up, polling by choice, a wake-up signal without a frame. No frame lost in any; in the good runs 603 looks where polling needs 3603. 10881 checks, none failed; the eight other tests, none failed.
- **Ran in QEMU**: the shared part (`GalaxySNet.cpp`) with the emulated network, 297 frames out, 251 in, none dropped, no panic. The interrupt itself cannot be tried there, the emulated board has no such chip.
- **Built, not yet run on the phone**: booter 0147, SHA-256 `6dff0bcd17df78d546ae3909a0406df63d830f42a1502bace506ca1542051ecf`.
- **To look at in the phone log**: `traffic: waiting for the interrupt of the card`, then in the `traffic:` lines "calls" (interrupts), "for nothing", "late", "unheard" and "awake" (time the thread worked); "back to looking all the time" would mean that it went back to polling.
- **Next**: the phone run; then DMA and the sleep of the radio, or Apple80211 for Settings.

## 2026-12-24 — Phone run 0147: the interrupt of the chip works
- **Log**: `docs/hw/logs/phone-ios6-0147.log`, 220 s, no panic. Its last seconds are missing, as in runs 0132, 0134 and 0144; the shutdown itself went as usual. Addresses and the names of web sites are masked.
- **Interrupts**: 21652 calls of the chip, 1 for nothing, no frame without the line, no line without an interrupt. The driver never went back to polling.
- **Load**: when nothing happens the thread works 4 ms in 10 s and looks 77 times (2100 to 3400 times in run 0146). In the whole run it was awake for 20.6 s of 201 s, nearly all of it while pages were loading; that part is the processor moving the data itself, which DMA would take over.
- **Traffic**: 25074 frames in, 20565 out (719 and 463 in run 0146), none odd, none bad. Up to 316 frames in a second came in, averaged over 10 s.
- **Known only**: backupd twice, CommCenterClassic at the shutdown; backboardd restarted SpringBoard once at 18 s because it was up first (also in run 0136).
- **Not tried**: a lost connection (none in the log).
- **Next**: what `wifid` asks of a driver (Apple80211), so that Settings show Wi-Fi.

## 2026-12-24 — Settings show Wi-Fi (D-069, booters 0148 and 0149)
- **Done** (patches 0010, 0017, 0018): `wifid` finds a Wi-Fi interface, asks it for a search and gets the networks of the chip; it can order to join and to leave. New host test `air-test` (24051 checks); `wifi-test` now also ends a connection on request and joins on (10894 checks); the eight others, none failed.
- **Ran in QEMU** with invented networks: `wifid` searches and reads the list, Settings show the line "Wi-Fi, Not Connected". The page with the list was never reached there: the emulated finger is unreliable. Several runs went into that for nothing; the phone is the quicker test.
- **Ran on the phone**, booter 0148, SHA-256 `2d55d490316ab3b3ef8617883ac84b2acab01959fb213e69a7d4053abcc684b6`, log `docs/hw/logs/phone-ios6-0148.log`: Wi-Fi is in Settings, but the list stays empty, although every search of the chip finds 3 to 5 networks (-66 to -88 dBm) and `wifid` fetches them. No panic. Joining could not be tried.
- **Probable cause**, from the log and the code of iOS, not yet proven: request 106, the limits of the signal, was answered "not supported"; Settings then take +10 as the least signal and drop every network.
- **Built, not yet run on the phone**: booter 0149 with an answer to 106 (shown from -90 dBm), SHA-256 `cb00589726a42f811640517eb6d3f1be5d6c40b3fb1633f4457e16d5b5a7ca4d`.
- **To look at**: the list in Settings; then `[galaxys-air] join`, `[galaxys-wifi] joined` and an address for `en0`.
- **Next**: the phone run of 0149.

## 2026-12-24 — Phone run 0149: the networks are there, the password is "incorrect"; the keychain (D-070, booter 0150)
- **Phone run 0149**, log `docs/hw/logs/phone-ios6-0149.log`, no panic: Settings list the networks, so the missing limits of the signal were the cause of the empty list. Joining ends with "incorrect password".
- **Cause**: no order to join (request 20) ever reached the driver, so neither the chip nor the network refused anything. `wifid` saves the password in the keychain and reads it from there. Our AppleKeyStore refused to wrap the key of the item, nothing was saved, and `wifid` had no password to join with. Read from the log and the code of `wifid` and securityd.
- **Done** (patch 0010): AppleKeyStore wraps and unwraps the keys of keychain items. It protects nothing, see D-070.
- **Removed** (patches 0017, 0018) on the word of the owner: `wifi.txt` and joining by it. On the phone `en0` is always Wi-Fi; boot-arg `galaxys_wifi=23` now.
- **Checked on the host**: all ten tests, none failed (`wifi-test` 10858 checks: those of the text file are gone).
- **Ran in QEMU**: a test program saves a password as `wifid` does, reads it, changes it, reads it again. The log shows securityd wrapping and unwrapping in just that order, no request refused. The program's own lines did not get into the log, so that the text read back is the same was not seen directly. No panic.
- **Built, not yet run on the phone**: booter 0150, SHA-256 `f4aba119fed7124b74873b90de636ded49fcfad95291d2e41a7ac50894aa880d`.
- **To look at in the phone log**: `keystore: selector 10 from securityd (wrap a key)`, `wifid asks: set 20`, `[galaxys-air] iOS wants it so`, then what the chip says to it and whether `en0` gets an address.
- **Perhaps next**: `wifid` also asks whether the phone was unlocked since the start (selector 7, still refused); joining a known network by itself after a restart may depend on it.

## 2026-12-24 — Phone run 0150: no Wi-Fi in Settings, a mistake of ours (booter 0151)
- **Phone run 0150**, log `docs/hw/logs/phone-ios6-0150.log`, no panic: Wi-Fi is missing in Settings, so joining could not be tried. The chip, `en0` and `wifid` work as in run 0149, `wifid` gets four networks.
- **Cause**: with `wifi.txt` the boot-arg `galaxys_air=1` was dropped from the phone. A second place still read it (`GalaxySStubs.cpp`) and told iOS "no-sdio-devices", which means "this device has no Wi-Fi". QEMU was started with the boot-arg and could not show it.
- **Done** (patch 0010): on the phone that place looks at `galaxys_wifi` (bit 16, the driver stays on).
- **Checked**: the ten host tests, none failed; the name `galaxys_air` is not in the phone kernel any more, so nothing else there depends on it.
- **Built, not yet run on the phone**: booter 0151, SHA-256 `a5087f062f0dea9d061da48a52bf007d21131cc2c120575ffd36c8aa2c6b8fb3`.
- **To look at**: no line `no-sdio-devices = 1` near the start of the log; then as for 0150, joining with the password.

## 2026-12-24 — Phone run 0151: the phone joins, iOS says "unable to join" (booter 0152)
- **Phone run 0151**, log `docs/hw/logs/phone-ios6-0151.log`, no panic: Wi-Fi is back in Settings, the keychain keeps the password, `wifid` orders the driver to join, and the chip is in the network after 0.45 s, twice (keys accepted, the router answers, 48 Mbit/s). Settings show "unable to join" all the same.
- **Cause**: `wifid` asks the driver with request 103 which network it is in. Ours answered "not supported", so iOS was in no network as far as it knew.
- **Second mistake of ours**: the event "the connection has changed" went out without its five numbers (up or down, signal, reason); `wifid` threw it away.
- **Done** (patch 0017): request 103 is answered like an entry of the list of networks, with the signal of now; the event carries its numbers. The emulated board now behaves more like the phone: no frames outside a network, a second for joining.
- **For the next log** (patch 0016): on the phone the messages of `wifid` and Settings go into the log. The kernel replaces names of the networks it knows and IP and MAC addresses by x's first. After each order to join the driver logs again what `wifid` asks.
- **Ran in QEMU**, without the screen: a test program saves a password, joins an invented network through MobileWiFi as Settings do, and asks which network iOS is in. Before: joined without an error, "in no network", with the old event and with the new one. With request 103 answered: in the right network for the 10 s it looked, and `en0` gets an address. Settings themselves were not run there.
- **Checked on the host**: the ten tests, none failed (`air-test` 24070 checks, new ones for request 103, the event and the x's).
- **Built, not yet run on the phone**: booter 0152, SHA-256 `56612b2e56abbfe97ae9af170f0d81d188d7fcd5df00d5d9b72c1ac5c53ad094`.
- **To look at**: `wifid asks: get 103 ... -> 0` after joining, an address for `en0`, whether the network is joined again after a restart.

## 2026-12-24 — Phone run 0152: iOS joins the network by itself after a restart (booter 0153)
- **Phone run 0152, first log** `docs/hw/logs/phone-ios6-0152-wrong-password.log`: Settings say "unable to join". The router took the phone in and turned the key down, five times out of five, always after 3.9 s (event 46 status 8 reason 14, then event 6 reason 15). The keychain replaced a saved password in this run, which Settings only do when the typed one differs, so most likely a slip in typing; the second log agrees with that.
- **Phone run 0152, second log** `docs/hw/logs/phone-ios6-0152.log`, no panic: after a restart, without Settings being opened, `wifid` reads the password out of the keychain, orders the driver to join 23 s after the start, and is in the network 0.44 s later (WPA2/AES, 54 Mbit/s). The router answers and frames go both ways: 1091 out, 1397 in within 30 s. The log does not cover the joining from Settings before that restart, and Safari was not opened in it.
- **Two mistakes of ours seen in the first log**, both corrected (patches 0017, 0018):
  - a key turned down was reported as 2, "failed"; now as 8, which `wifid` turns into -3912, and Settings ask for the password again;
  - after telling iOS "failed" the driver went on trying the same key by itself. Now an order that failed is over; only a connection that was there and got lost is tried again. A wrong key gets two tries instead of three.
- **Ran in QEMU**, without the screen: the test program joins with a wrong password (error -3912, in no network), then with the right one (error 0, in the network for the 10 s it looked).
- **Checked on the host**: the ten tests, none failed (`wifi-test` 10864 checks, new ones for a key turned down as the phone saw it).
- **Built, not yet run on the phone**: booter 0153, SHA-256 `6b142843705905bc822f850ffc81476f787646156bc575aa80059584bee2b016`.
- **Seen, not looked into**: once there is a network and the charger is connected, `softwareupdateservicesd` starts and something asks appldnld.apple.com; perhaps iOS fetches its own update. It must not be installed on this phone.

## 2026-12-24 — iOS does not update itself, accelerometer, backupd (D-071, D-072, booter 0154)
- **Updates of iOS off** (patch 0004, D-072): the kernel puts the two update services on launchd's list of switched-off jobs. Ran in QEMU: in the first start the list is written, in the second launchd does not know the two services, others are there. The first start with 0154 is therefore still not covered.
- **A mistake of ours on the way**: written with the rights of the process that was just starting, the list was refused (error 13), since it belongs to root; now with the rights of the kernel.
- **Accelerometer** (patch 0019, D-071): driver for the BMA023 and a HID event service that CoreMotion finds. The first event was too short for iOS (44 instead of 52 bytes), which its log said.
- **Ran in QEMU** with an invented phone that turns every 6 s, without the screen: a test program gets the acceleration from CoreMotion, and the orientation from the class that backboardd uses; face up, portrait, upside down, left and right are all recognised. The bus and the chip itself are not there in QEMU.
- **backupd** (patch 0010): it killed itself twice in every start, because AppleKeyStore answered request 23 (the UUID of the key bag for backups over the air) with a general error. It takes only "not found" for "there is none", read from its code. Ran in QEMU: before, two crashes; now it ends with status 0. In one of two runs it was started once more afterwards; whether launchd keeps doing that was not seen.
- **Correction**: fud and tccd do not crash, at least not in the second log of phone run 0152: fud ends with status 0, tccd is stopped by launchd.
- **Checked on the host**: eleven tests, none failed; the new `motion-test` (3088 checks) runs the driver against a model of the chip on its two wires. Three mistakes put in on purpose were all found.
- **Built, not yet run on the phone**: booter 0154, SHA-256 `045300d924d86d20aa34580e05a5be653ea9d70c50336eda82e4bd56dccab20c`.
- **To look at**: `[galaxys-motion] chip at 38: answers, number 02`, then `first value for iOS`; whether Safari turns, and to the right side. If the picture is turned wrongly, the chip lies differently on the board than assumed. `updates of iOS: off` from the second start on. No crash of backupd.

## 2026-12-24 — Power button is fine; the radio of the Wi-Fi rests (D-073, booter 0155)
- **Power button**: the note "a short press reacts slowly" is older than booter 0123, since which iOS switches the screen itself. In the phone logs 0123b, 0124, 0128, 0129 and 0141 the screen goes dark 11 to 12 ms after the release and lights up 5 ms after the press. Nothing to correct, note removed.
- **Radio** (patch 0018, D-073): may sleep between the frames, 5 s after joining.
- **Checked on the host**: eleven tests, none failed (`wifi-test` 10905 checks, new ones for the rest: not before 5 s, off for joining, not at all after three broken connections). QEMU has no such chip, so it was not run there.
- **Built, not yet run on the phone**: booter 0155, SHA-256 `c565bfc491fce6b29f5c877944a9be5710c54123e3f93a4f2cd9eda421065dad`. It contains everything of 0154.
- **To look at**: `the radio rests between the frames: mode 2, answer 0`; whether the connection holds for a quarter of an hour with the screen off, whether pages still open quickly, and how many percent of the battery an hour takes compared with 0154.

## 2026-12-24 — Phone run 0154: the accelerometer works, backupd does not crash
- **Phone run 0154**, log `docs/hw/logs/phone-ios6-0154.log`, 351 s, no panic, ends with a normal power off. At least the second start with this booter: the list against updates was there already.
- **Accelerometer**: the chip answers at 0x38 (number 02, version 12). iOS asks every 100 ms while it needs it, then 0, and the chip sleeps: 364 values, none lost, no error. The owner reports that it works, so the axes are as assumed in D-071.
- **Updates of iOS**: neither of the two update services was started.
- **backupd**: request 23 answered "no such key bag", ends once with status 0 at 62 s and is not started again. No crash of it, fud or tccd.
- **Wi-Fi**: joined by itself 23 s after the start, in 0.43 s, and held until the power off, 322 s. No bad frame, no missed interrupt. About 53 thousand frames came in between 84 and 134 s, more than a thousand a second; the driver needed about 0.3 ms per frame.
- **What was that download?** Roughly 75 MB, judging by the number of frames. Not an update: those services are not there. Most likely a voice for VoiceServices: `vsassetd`, which fetches voices over Wi-Fi by itself, was started at 32 s. The log does not name the file.
- **Not seen in this log**: a wrong password, the router off and on again, the battery without a cable for an hour.
- **Next**: phone run 0155 (the radio rests), smoothness and start time.

## 2026-12-24 — Phone run 0155: the radio rests, the connection holds
- **Phone run 0155**, log `docs/hw/logs/phone-ios6-0155.log`, 374 s, no panic, ends with a normal power off.
- **The radio rests** (D-073): `mode 2, answer 0` 5 s after joining. The connection held from 24 s until the power off, 344 s, without a break, a bad frame or a new join; signal around -75 dBm.
- **With the screen off** twice, for 63 and 111 s: the connection stayed, and a page was fetched in Safari a few seconds after the screen came back.
- **What the driver itself costs**: 361 ms of work in 344 s.
- **Not seen in this log**: whether the battery lasts longer (the charger was connected until the end), a quarter of an hour with the screen off, the router off and on again.
- **Next**: the whole panel without black bars (D-074).

## 2026-12-24 — iOS on the whole panel (D-074, booter 0156)
- **Changed** (patches 0005, 0007, 0008, 0012, 0013, 0019 and the GL plugin): with `galaxys_tall=1` iOS gets a screen of 640x1064 instead of 640x960; the panel shows it at 480x798 in the same proportions, without the bars above and below.
- **Ran in QEMU, without looking at the screen**: GraphicsServices reports 640x1064 pixels and 320x532 points, UIKit a screen of 320x532 points; the first frames went through the GPU path at the new size, 3840 of 3840 samples right. The emulated display shows only 1024 rows. The layout of the home screen and of the applications was not looked at.
- **A mistake of the test on the way**: in the first run it asked before SpringBoard had published the size of the screen and got the fallback of 320x480. The test now waits for that.
- **Checked on the host**: eleven tests, none failed. `small-test` and `touch-panel-test` now check both heights; for 960 the touch rows are the same as with the formula used until 0155.
- **Built, not yet run on the phone**: booter 0156, SHA-256 `070bdfa01cd00c6c77b4f85f613146269fa6b8384276844160a6b7d1e1623a2e`, with `galaxys_tall=1`. Back to the bars: booter 0155.
- **Known gap**, from the log of SpringBoard in QEMU: it puts the height into the names of some pictures and does not find `FolderSwitcherBG-532h@2x` and `BulletinListLinen-532h@2x`. The linen behind folders, the row of running applications and the notification centre may be missing. Not corrected yet.
- **To look at**: five rows of icons on the home screen; lock screen, dock, wallpaper, status bar; touch at the upper and lower edge; keyboard; applications one by one; whether it is as smooth as before (11 % more pixels).

## 2026-12-24 — Phone run 0156: the whole panel works, applications still have bars
- **Phone run 0156**, log `docs/hw/logs/phone-ios6-0156.log`, 257 s, no panic, ends with a normal power off.
- **The whole panel** (D-074): the owner reports that the system looks right on the full screen. All compared samples right, with large and with small frame buffers (3840 of 3840). The panel showed 11754 pictures, none lost.
- **Not right**: the stock applications are still shown at the old size between two bars. D-074 said the opposite; that was my misreading of SpringBoard's code, corrected there.
- **Wi-Fi**: joined in 0.43 s, the radio rests, held until the power off.

## 2026-12-24 — Applications on the whole screen (booter 0157, D-075)
- **Why the bars**: SpringBoard shows an application on a high screen without bars only if it has a start picture with `-532h` in its name. The applications of an iPhone 4 have none.
- **Change**: when SpringBoard starts, the kernel changes one comparison in its memory, after checking that the code around it is the known one. Nothing on the card changes. `galaxys_tall=2` keeps the bars. New lines in the log: `applications get the whole screen` at the start of SpringBoard, and for every application whether it starts between bars.
- **Checked in QEMU**, `galaxys_tall=1` and `=2` side by side: with 1 the change is made at both starts of SpringBoard, which keeps running; with 2 nothing is touched; no panic. The first SpringBoard ends with signal 15 in both, as before.
- **Not checked**: no application was opened, the taps of the test hit no icon. Whether the applications fill the screen is for the phone to show. The start picture may be cut or shifted for a moment, because it is still the one for 480 points.
- **Host tests**: eleven, 0 failed. Booter 0157, SHA-256 `d8daf4966f145142e2507dc817888d00f9e723b12436d3aef14cf86865886520`.
- **Next**: phone run 0157.

## 2026-12-24 — Phone run 0157: applications fill the screen, two are wrong
- **Phone run 0157**, log `docs/hw/logs/phone-ios6-0157.log`, 210 s, no panic; the log stops without a power off.
- **Bars gone**: the owner opened many applications and almost all look normal. The log has fourteen of them, each "on the whole screen".
- **Reminders is broken**: black, with a title cut off at the right edge. Above 480 points it loads `background_2only_-568h.png`, which an iPhone 4 does not have, and takes the size of its whole view from that picture.
- **Compass**: the wooden background is shifted against the compass, with white above and below. The background is centred, the compass is tied to the top, and it is moved only if the screen has exactly 568 points.

## 2026-12-24 — Reminders and Compass on the high screen (booter 0158, D-076)
- **Change**: a table of changes in memory, each with a checksum of the code it expects: four places in SpringBoard, two in Reminders, two in Compass.
- **Checked in QEMU** with a small program that lets SpringBoard open both: every change was made (4 of 4, 2 of 2, 2 of 2), no panic. A picture of Compass is right: background and compass fit, nothing white. The missing pictures of folders and of the notification list are no longer reported.
- **Not shown**: Reminders started, but the picture taken of it was completely black, without the status bar too, so it says nothing about the application. backboardd ended it later, when Compass had been opened, for taking too long to go to the background; the emulator is slow, so the phone has to show whether that means anything.
- **Host tests**: eleven, 0 failed. Booter 0158, SHA-256 `cc03e538443d67c5fcc2cbd50a6d695fe07bcb5d07f47639f55d760ff8178820`, is on the card.
- **Next**: phone run 0158; then smoothness and start time.

## 2026-12-24 — Phone run 0158: Reminders and Compass work, the notification list never opened
- **Phone run 0158**, log `docs/hw/logs/phone-ios6-0158.log`, 95 s, no panic, ends with a normal power off. All changes in memory made: SpringBoard 4 of 4, Reminders 2 of 2, Compass 2 of 2.
- **Reminders and Compass** work, as the owner reports.
- **The notification list** cannot be pulled down, and never could, also before the high screen.
- **Cause**: SpringBoard takes the touches for its system gestures not from the usual events but from its own connection to the HID system, where it asks for a device with the usage 13/12 (multiple point digitizer). Our panel called itself 13/4 (touch screen), so SpringBoard got nothing.
- **Change** (D-077): the panel is now 13/12, in the phone driver (patch 0008) and in the lab driver (patch 0019).
- **Booter 0159**: `b3c4766a736fec2c5d3e2f83b6a0a2c6f59376b0294398d1e714dd822209d04b`. 11 host tests, 0 failed. In QEMU no panic, but the pictures taken there still showed the text console, so they say nothing about the notification list.
- **Phone run 0159**, log `docs/hw/logs/phone-ios6-0159.log`, 62 s, no panic, normal power off. The owner reports that the notification list opens.
- **Not checked**: whether the second path of touches costs smoothness. The log has 13 gestures, too few and too different from the earlier ones to compare.
- **Next**: smoothness (long first frames of a gesture) and the time to the first picture, 33 s in this run.

## 2026-12-24 — Smoothness: the services got in between the frames (booter 0160)
- **From the log of run 0159**: 13 gestures, 4 of them with one frame of 205 to 480 ms, and gaps of 46 to 49 ms in which backboardd and SpringBoard have the processor for about 15 ms and services such as atc, MobileMail and UserEventAgent for the rest. The processor is never idle.
- **New in `galaxys_diag=2`** (patch 0016): lines "galaxys wait". For each thread of the two programs: how often and how long it was ready to run while somebody else had the processor, its priority then, who ran meanwhile, and who ended its sleep. The gap lines say how much of the gap was such waiting.
- **Found in QEMU**: the threads of backboardd have the priority 31, the same as the services, and sink to 4 under load. In the first report of a run threads of backboardd waited up to 3 s for a turn.
- **Change** (D-078, new patch 0020): timeshare threads of backboardd and SpringBoard do not sink below 33.
- **Compared in QEMU**, two runs side by side, swipes: the services ran for about 0.15 to 0.2 s while the interface was ready, in each of the first two reports; without the change 7 s or more in the first and 0.7 s in the second. The runs do not do the same things at the same time, so this shows the direction, not the size. No panic. Long waits remain where the two programs compete with each other.
- **Fault in the new measurement**, corrected before the booter was built: a wait of nearly nothing could be printed as 4294967 ms.
- **Booter 0160**: `5c8ed172d336fc118b0b8c9b3a8f54c615d0a88232b8d1d880b936bc1c4145a8`. 11 host tests, 0 failed. On the card, not run yet.
- **Start time**: SpringBoard starts at 15.6 s and the first picture comes at 33 s; in between it shares a full processor with the services that start. The same change should help there; the next run will tell.
- **Next**: phone run 0160: the "galaxys wait" lines, the gaps, the time of the first picture (33.1 s in run 0159), and whether any service starves.

## 2026-12-24 — Phone run 0160: the priorities were not what held the frames up
- **Ran on the phone**, 115 s, 37 gestures, no panic (`docs/hw/logs/phone-ios6-0160.log`, addresses and names of web sites masked). Both programs got the limit of 33. Wi-Fi joined.
- **No gain in the swipes.** Home screen swipes with a full processor (picked by a rule of thumb: SpringBoard at work, 20 frames or more, finger down for less than 350 ms), share of frames up to 20 ms: 84.8 % (0157), 78.5 % (0158), 84.1 % (0159), 77.0 % (0160). That is within the spread of the runs before, at its lower end.
- **No clear gain in the start.** First picture at 31.8 s; before 30.8, 31.8 and 33.1 s.
- **Why.** 68 gaps; in 41 of them the interface was ready and not run for less than 5 ms, while other programs ran for some 30 ms. So it was asleep, waiting for something, and the services filled the time. The entry before this one blamed the services from the 0159 log, which could not tell the two cases apart.
- **The new number is too high**: "ready and not run" also counts threads of SpringBoard that are in the background (priority 4). It is an upper bound.
- **A pause when the finger lifts**: in 19 of 37 gestures a gap of about 50 ms starts within 40 ms of the release (0159: 6 of 13). Six of them have 12 to 34 ms of idle processor, so more speed alone does not remove these. In nine backboardd does not begin before 26 to 28 ms. What it waits for is not known.
- **In Settings** the gaps are about 51 ms with no idle time: backboardd and SpringBoard 20 ms, everything else 29, a good part of it Settings itself. That is processor work.
- **The end of the log is missing**: it stops 1.6 s after backboardd ended, without "power off". Run 0158 ended the same way, and the start after it (0159) replayed the journal of the file system and locationd spoke of an unclean shutdown; 0159 has the line and the start after it was clean. So the shutdown of 0160 was probably not finished either. Whether it hung or the power was cut early is open.
- **Next**: the processor at its rated 1 GHz instead of the 800 MHz that U-Boot leaves (voltage first), and who wakes backboardd after the finger lifts.

## 2026-12-24 — The pause when the finger lifts: what is known, and a record of every step (booter 0161)
- **The chip reports the release late.** In all 32 timelines of runs 0108 to 0119 that contain a release and what came before it, the release comes 41 ms or more after the last report of the finger (mostly 41 or 46; reports come about
  every 16 ms). These are only the pauses of 60 ms and more, so this need not hold for every swipe. The configuration in the chip's memory has "detect 2" (TCHDI of T9), by its name the number of further scans that must agree.
- **What iOS does after it** (read in UIKit and QuartzCore): UIScrollView makes a new display link and notes the time; a tick whose time is not at least 1 ms later moves nothing. Our first tick after switching on carries the time of the
  last picture, so it is always lost, by design harmless. The next one should move the page.
- **What does not fit**: in the pauses of run 0160 with an idle processor the first movement came with the third tick, not the second. Not explained.
- **New in `galaxys_diag=2`**: lines "galaxys lift" with every step around a release (reports of the chip, events, ticks on and off, pictures handed over, drawn, shown, who has the processor), for up to 12 gestures, some without a pause for
  comparison. The gesture line also says how long after the last report the release came.
- **On trial**: "detect" is set to 1 in the chip's RAM, `galaxys_touchdi=2` leaves it as it was. Possible harm: a finger that is seen to lift for a moment in the middle of a movement.
- **Booter 0161**: `59532a4ac815c5d9ccfc7beebd70add68ba3fb59f329fb95808e0ca77185f002`. 11 host tests, 0 failed. Not run on the phone. The chip is not in QEMU, so its new setting is untested.
- **Next**: phone run 0161: the "galaxys lift" lines, "the release came N ms after the last report", and whether swipes break off.

## 2026-12-24 — Phone run 0161: the pause when the finger lifts, one part of it ours (booter 0162)
- **Ran on the phone**, 133 s, 29 gestures, no panic, first picture at 30.3 s, complete shutdown to "power off" (`docs/hw/logs/phone-ios6-0161.log`, addresses and names of web sites masked). The start says that the shutdown of 0160 was not clean.
- **Cause, ours** (since 0107): backboardd switches its ticks off when nothing moves and on again 2 to 20 ms later. Our driver kept the number of the tick it had planned, not of the last one it had sent. A planned tick that was cancelled counted
  as told, so the next picture was left out. In 9 of 10 recorded pauses of about 50 ms this cost 13 to 16 ms (calculated from the "galaxys lift" lines).
- **This also explains the open question** of the entry before: the page does move with the second tick of SpringBoard; backboardd drew it one picture late.
- **Fix** (patch 0007): `gpk_next` in `galaxys_panel_clock.h` counts from the last tick that went out; the numbers are now read and set under the lock. New part of `panel-clock-test`: with the old rule 13052 checks fail, with the new one none.
- **The release itself comes late**: 40 to 45 ms after the last report of the finger in all 29 gestures. "detect" 1 instead of 2 was accepted by the chip and changed nothing, so it is out again, with `galaxys_touchdi`. What sets this time is not known.
- **Not this cause**: longer pauses in gestures 1 (136 ms), 12 (389 ms) and 17 (332 ms); in 12 and 17 SpringBoard itself worked for 219 and 119 ms.
- **Booter 0162**: `f258d80730da2ef36082bef858cad9397c3170892d05e6dcadfb456f9a304e44`. 11 host tests, 0 failed. Not run on the phone.
- **Next**: phone run 0162: the pauses after a release should go from about 50 to about 35 ms.

## 2026-12-24 — Phone run 0162: the pause after a release is shorter
- **Ran on the phone**, booter 0162, 136 s, 38 gestures, no panic, first picture at 30.5 s (`docs/hw/logs/phone-ios6-0162.log`, addresses masked). The owner finds the system more responsive.
- **Result**, 0161 -> 0162: longest gap between two pictures after the release, median of the gestures, 47 -> 34 ms; gestures with a pause over 37 ms right after the release 22 of 29 -> 7 of 38.
  The backboardd tick now follows within about 1 ms when a picture had begun meanwhile. The share of frames up to 20 ms did not change (80.7 -> 79.8 %), up to 37 ms 96.8 -> 98.3 %.
- **What is left of it** is mostly the late report of the touch chip (40 to 45 ms after the last one, see run 0161).
- **Long gaps of 100 to 400 ms**: 7 in 5 gestures. In the four longest SpringBoard itself worked for 61 to 196 ms; in one of them locationd took 113 ms more. That is processor work, not waiting.
- **Shutdown, open**: the log ends 2.9 s after backboardd, without "power off"; 0158 (0.4 s) and 0160 (1.6 s) likewise, and the starts after those two had to replay the journal of the data partition. A complete shutdown takes 4.3 to 5.1 s
  after backboardd (0155, 0156, 0159, 0161), with the screen already black. The log goes to the card every 5 s, so either the power was taken away in that time or the kernel stood still; the log cannot tell which. The start of 0162 was clean:
  "unclean shutdown" from locationd alone is no proof, the message also came after the complete shutdown of 0161, no journal was replayed.
- **Next**: the owner waits half a minute after the screen goes black and says whether the phone goes off by itself; then the processor clock of 1 GHz.

## 2026-12-24 — The microphone (booter 0163)
- **What it is**: the sound driver now records from the main microphone: codec path, supply, a second endless DMA into iOS's own input ring, on only while iOS uses the input (D-079, patch 0010). The driver also has the receiver at the ear, which iOS
  chooses while an application plays and records.
- **Ran in QEMU, with an invented input** (a triangle wave written by the driver, QEMU has no codec): a small program recorded through Audio Queue Services. Route "MicrophoneBuiltIn", the microphone went on and off by itself, the frequency was right.
- **Too loud at first**: the recording was clipped. iOS multiplies the microphone of an iPhone 4 by ten (128 becomes 1267, 1920 becomes 18995). The codec now gives 20 dB less than in Samsung's kernel.
- **Silence in the recordings, open**: 7 of the 8 last recordings have stretches of silence, up to two thirds of the frames; one of 11 s has none. The times of the buffers have no gaps. The driver's ring held the wave all the time, so the silence arises above it.
  A bigger distance between iOS and the DMA (2048 frames instead of 256) did not help. Probably iOS does not keep up in the slow emulator; not proven, the phone has to show it.
- **Fault found on the way**: when the driver looked at the DMA later than a whole round of the ring (371 ms), it lost that round and iOS's clock stayed behind. Now the time says how many rounds have passed. On the phone the longest time between two looks in the
  logs is 89 ms, so it cannot have done harm there.
- **Tests**: `sound-test` has an interpreter for the recording DMA program, a model of the cache (without dropping the cache iOS would read old sound, with it none), the codec settings and late looks: 71048 checks, 0 failed. All 11 host tests, 0 failed.
- **Not checked**: the real codec, the real microphone, its loudness and the receiver. Register values follow Samsung's kernel and the Linux headers.
- **Booter 0163**: `e185264626e16b8ba1171fcfe3d6b6f20dd24c1348ec18c9a49cdae2036ea8d4`. Built, not run on the phone.
- **Next**: Voice Memos on the phone; the lines "galaxys mic" say how loud the input was and whether the DMA kept pace. Then the light and proximity sensor.

## 2026-12-24 — Phone run 0163: the microphone works
- **Ran on the phone**, 120 s, no panic, complete shutdown to "power off" (`docs/hw/logs/phone-ios6-0163.log`, addresses masked). The owner recorded and played with Voice Memos: "seems to work".
- **From the log**: one recording of 15.4 s, 680064 frames, the input 53 to 61 frames behind the output all the time, 64 allowed for. Loudest sample 1499 of 32768 before iOS multiplies it by ten, so about 15000 after it: neither quiet nor clipped.
  The microphone went on with the recording and off after it. The codec read back the values that were written.
- **Receiver**: chosen for a moment at the start of playing, then iOS went over to the speaker. Whether it can be heard is not checked.
- **The silence seen in QEMU**: the owner reported no gaps. The log cannot show them.
- **Shutdown**: a second run of 0162 (292 s, not published) and this one both went to "power off". So three runs of 0155 to 0163 are cut off at the end and the others are complete; still open, less likely a fault that happens every time.
- **Next**: light and proximity sensor.

## 2026-12-24 — Light and proximity sensor (booter 0164), phone run 0164: automatic brightness works
- **Built** (D-080, new patch 0021): the chip GP2AP002 as two HID services, one for light and one for proximity, off until iOS asks. The ADC is shared with the battery driver. Host test `light-test`, all 12 host tests 0 failed.
- **Ran on the phone**, booter 0164 `8f4452fcdad1f0a9f992045a3187071495704495fa467d930290b26df857902a`, 135 s, no panic (`docs/hw/logs/phone-ios6-0164.log`, addresses and names of web sites masked).
- **Light works**: the chip answers at 44. iOS switched the light on by itself, 180 values, none lost, no errors, 2 to 10828 lux. At 2 lux the panel went to 34 nits; when the light came at 50 s, iOS took it to 86 nits in four steps within three seconds.
  Battery temperature, memory card, accelerometer and microphone (a recording of 11 s) as before.
- **Proximity did not work in 0164**, found in QEMU: backboardd takes a proximity service only if it has the property `Placement` = 1, ours had none, so iOS never switched it on. Corrected in the patch.
- **Ran in QEMU with the correction**: on the lock screen iOS switches the sensor on by itself, "near" and "far" arrive, the picture stays. A test program that asks for the mode "at the face" gets the state, and iOS turns the screen off when something is near.
  It asked on the lock screen, which applications do not do; there the screen then went on and off several times. How it behaves on an unlocked screen is not checked.
- **A guard**: iOS drops all touches while something is near. "Near" is now believed only after the sensor has once said "far". Built and tested on the host, not run on the phone yet.
- **Shutdown**: the log ends 2 s after backboardd, without "power off", like 0158, 0160 and 0162. The probable reason comes from the owner: the card was taken out too early. A complete shutdown needs 4 to 5 s after the screen goes dark. Not a fault of the port, closed.
- **Next**: magnetic compass (Yamaha YAS529). The booter with it also brings the corrected proximity sensor.

## 2026-12-24 — Magnetic compass (booter 0165): built, iOS gets the field in QEMU, no heading there yet
- **Built** (D-081, new patch 0022): the chip YAS529 as a HID service. Booter 0165 `966250fabcc2058e7fce486dbb1b422978d04953202c4f668e50d26883b1b3ac`, written to the card on the owner's word. It also brings the corrected proximity sensor with its guard. Host test `compass-test`, 4146 checks; all 13 host tests 0 failed.
- **Ran in QEMU** with a simulated field: CoreMotion gives an application the values exactly as they were sent. locationd starts the sensor for a heading and takes all values, 0 lost, 0 errors, and starts the accelerometer beside it.
- **Does not work in QEMU yet**: in 110 s an application got no heading, also with a phone that really turns, where field and gravity fit together. The reason is open. It is not a wait for a gyroscope: without one locationd takes its other calibration.
- **Not known**: whether the real chip answers, and how it sits on the board. The first run on the phone writes pairs of field and gravity into the log for that; until they are evaluated the direction may be wrong.
- **Next**: phone run 0165 (compass, proximity on the lock screen); find out why the heading is missing in QEMU.

## 2026-12-24 — Compass, phone runs 0165 and 0166: the arrow moves
- **Phone run 0165** (`966250fa…`, 128 s, no panic, complete shutdown): the chip answers at 2E with the number 40. 1760 values, none lost, no errors. The owner: the arrow does not move.
  The values are good: they lie on a sphere of 40 uT, spread 2.6 uT, around an offset of about 590 uT that belongs to the phone and the chip. The pairs of field and gravity give position 8.
  The proximity sensor was switched on by iOS and told near and far, 10 values.
- **Why no arrow, a correction**: the entry before this one says that iOS does not wait for a gyroscope. That was wrong. With its own log switched on, locationd says `gyro (1)`: it takes that from a table by model, not from the sensors. One byte changed in its memory, then `gyro (0)`.
- **Ran in QEMU with the change** and with the offset measured in the phone: after 45 s of tumbling iOS is calibrated to 10 degrees, takes the offset away completely, and the heading follows the turning phone.
- **Phone run 0166** (`eae112f596a98fc9f29673809113ef15532f517028d1379c588e0a5385edc28a`, 88 s, no panic, complete shutdown): position 8, 1075 values in 28 s, none lost, no errors. The owner: the arrow moves; a few times it fell into "interference" and came back after calibrating; in between it stopped.
- **Known fault, left open on the owner's word**: the stops and the interference. The large offset alone is not the reason, with it the calibration works in QEMU. Whether the arrow points exactly north was not compared.
- **Next**: USB.

## 2026-12-24 — Refactoring of drivers, boot arguments and host tests: no change in behaviour intended
- **What**: D-082. The code the drivers had several times is in `galaxys_service.h`, `galaxys_sensor.h` and `galaxys_hid_event.h`; the walk over a user stack in `galaxys_diag.c` and the DMA program of the sound exist once. Three boot arguments are read once instead of
  in every early system call, MIG call and mach_vm trap. The host tests share `tools/tests/lib.sh`; `run-all.sh` runs them at the same time.
- **Built**, both kernels fresh from the patches: phone 7762340 bytes (before 7774220), QEMU 7450056 (before 7447648). `xnu-patches.sh check` passes.
- **Host tests**: 13, 0 failed, with the same numbers of checks as before. A fault put into the common packet head or into the I2C is found by the tests of all users.
- **Ran in QEMU**, old and new kernel side by side: iOS starts, no panic; accelerometer, light, proximity and compass are switched on by iOS and by the test programs and deliver; battery, sound and the GPU's way to the panel log the same.
- **Looked like a fault, is none**: the light sensor lost 4 values with the new kernel and none with the old one. Repeated twice each with four emulators at once: old 25 and 0 lost, new 0 and 46. backboardd waits seconds for the processor there and the queue runs full.
- **Not seen**: a picture of the interface; the screenshot of the lab shows the console with both kernels. The gain in speed is not measured.
- **Not run on the phone.** The I2C and the pins of the real chips are only covered by the host tests with models.
- **Booter 0167**: `ef997db21280d1e9e9e202ae24e664ed0e2f710d073f51a903ba1cd107934d75`, boot arguments as in 0166. Written to the card on the owner's word, not run on the phone yet.
- **Next**: phone run 0167: sensors, battery, sound, Wi-Fi, shutdown.

## 2026-12-24 — Phone run 0167: the refactored kernel works
- **Ran on the phone**, booter 0167, 91 s on battery, no panic, no crash report, complete shutdown to "power off" (`docs/hw/logs/phone-ios6-0167.log`, one name of a web site masked).
- **From the log, as before the refactoring**: all four sensor chips answer. iOS switched on light (2 to 3 lux in the lines), proximity ("far") and the accelerometer (59 values, none lost, no errors). Battery 68 %, temperature 37 C. Sound played for 5.6 s, not clipped.
  24 gestures, pictures through the GPU. SpringBoard started at 14.7 s; in the runs 0157 to 0166 it was between 11.6 and 15.6 s, so that says nothing about faster or slower.
- **New**: the Wi-Fi network refused the first try (greeting, status 2) after 670 ms; the second try joined, address and router good. Not seen in the saved logs 0140 to 0166. The signal was -74 dBm, -65 in run 0166; that is the likely reason, not proven.
  The refactoring changed only how that driver reads the clock.
- **Not exercised in this run**: compass (the chip answered, iOS did not ask for it), "near" of the proximity sensor, recording, headphones, charging.
- **Next**: these five in one of the next runs; USB.

## 2026-12-24 — USB (booter 0168): built, iOS answers a computer in QEMU, the controller itself is not tried
- **Built** (D-083, new patch 0023): the phone shows itself at the cable as an iPhone 4 and carries usbmux; the kernel's log can be read at port 5140 without taking the card out. For the computer: `tools/galaxys-usb.py` (devices, log, info, forward).
  Booter 0168 `3239730649672a83b9bb924b799e19f6ff610fc1278067402a82438a438eb5fd`, boot arguments as in 0167. Not written to the card yet.
- **Ran in QEMU**, usbmux over the second serial port (`docs/logs/qemu-usb-mux.log`): lockdownd answers and gives iOS 6.1.3, 10B329; six connections at once and thirty one after the other work, also after the computer starts anew; a closed port is refused.
  A text of 200000 bytes arrives without a wrong byte. While iOS was still starting, lockdownd let the first question wait 40 s; the second try was answered.
- **Ran in QEMU, second run**, with simulated chips: the battery driver finds the computer at the cable, switches the two regulators on, off when it is unplugged, and on again.
- **Host tests**: two new ones, `usb-test` (300933 checks, the controller against a model with a computer that enumerates, resets in the middle, unplugs) and `usbmux-test` (141174 checks), `charge-test` extended by the power of USB with a disturbed bus. All 15 tests 0 failed.
  In the full run `usbmux` first did not compile, a slip in the test itself; corrected and run again with `usb` and `charge`. Twelve faults put into the two files on purpose are all noticed.
- **Not proven**: QEMU has no such controller. Clock, PHY, regulators, interrupt and the enumeration by Windows are only checked against models made from the same facts as the driver. lockdownd's reaction to the message "a computer is there" was not looked at.
- **Next**: phone run 0168 at the computer with a data cable. On Windows the service "Apple Mobile Device Service" must run.

## 2026-12-24 — USB, phone run 0168: Windows sees an iPhone, the log comes over the cable
- **Ran on the phone**, booter 0168, the cable at the computer from the start. The controller answers, the computer enumerates it at high speed 0.4 s after the power comes on, configuration 3, as Apple's driver wants it.
- **Through Apple's own service on Windows**: `galaxys-usb.py info` gives iOS 6.1.3, 10B329. `galaxys-usb.py log` brings the kernel's log of the running phone, 167454 bytes, and goes on with it (`docs/hw/logs/phone-ios6-0168-usb.log`, addresses masked). No panic, battery charging meanwhile.
- **Exclamation mark in the device manager**: only at interface 0, the empty place where an iPhone has its pictures (PTP). Windows has no driver for it (code 28). Harmless, left as it is.
- **The service needs patience**: started 26 s after the phone had come, it said "no devices" for about 70 s; then the phone appeared by itself.
- **A fault in a log line**: it shows LDO8 as 00. The driver switches the power on only after the register read 3.3 V, one register at a time; the line reads six registers in one go, and the chip probably does not count on through them. To be read singly in the next booter.
- **Not tried**: pulling the cable out and in, pairing, iTunes, large transfers, shutdown with the cable in.
- **Next**: unplug and plug in again on the phone; then Bluetooth.

## 2026-12-24 — USB: the cable out and in works; Windows resets the phone now and then, a remedy is built (booter 0169)
- **Ran on the phone**, 0168, the same start, 870 s in the log: the cable pulled and put back 8 s later. The phone notices it at once, stops the controller, takes the power away 2 s later, and is back on the bus 0.3 s after the power returns. iOS answers again. No panic.
- **Found in the log**: with the cable in, the computer reset the phone 11 times in 14 minutes. It is back after a quarter of a second, but every connection breaks; one log came over cut off after its first packet, without a word about it.
- **Where it comes from**: all 11 lie on a grid of 5 s since the configuration. Apple's driver for Windows (`AppleLowerFilter.sys`) asks every 5 s which configuration the phone prefers (request C0 45, one byte) and resets the port if the answer is not the one it has chosen.
  A refusal counts as 3, which is right. We refused each time, and about one refusal in fourteen seems to have reached it as something else. Why is not known.
- **Remedy, built**: the phone answers 3. If a reset still comes, the log shows the last eight requests with the state of endpoint 0. The log line of the USB power reads LDO8 singly.
- **The computer's program**: `log` goes on after a break where it stopped, and says so if the phone has started anew. Checked with 300 logs cut at random places.
- **Booter 0169**: `bdd5f775cfc92109010c292c53c356ab701fcc3965a9a164b171cebc4caaf80d`, boot arguments as before, written to the card on the owner's word. All 15 host tests 0 failed. Ran in QEMU: iOS starts, no panic, the USB power goes on, off and on with the simulated cable.
  The answer itself is only checked against the model of the controller: QEMU has none. Not run on the phone yet.
- **End of phone run 0168** (log from the card): cable out at 905 s, complete shutdown to "power off" at 920 s, no panic. Shutting down with the cable in is still not tried.
- **Next**: 0169 at the computer for some minutes; then Bluetooth.

## 2026-12-24 — USB, phone run 0169: no more resets, iTunes sees an iPhone; connections wait for iOS (booter 0170)
- **Ran on the phone**, booter 0169, the cable in from the start, 641 s in the log (`docs/hw/logs/phone-ios6-0169.log`): not one reset by the computer, in run 0168 there were 11 in 14 minutes. With about 127 questions of Apple's driver in that time this is no luck: the answer 3 was the remedy. No panic. LDO8 now reads 30, 3.3 V.
- **iTunes**, started by the owner, shows an iPhone and stops at the activation, because there is no SIM card. In the log it talks to lockdownd in dozens of connections, and iOS starts afcd, atc, notification_proxy and backupd for it; two of the services were reached at ports of their own.
  Activation needs the modem and is not pursued. "Restore" and "Update" in iTunes are not to be pressed: they ask iOS for a recovery mode that does not exist here.
- **Found**: with the cable in at the start, Apple's service asks for lockdownd at 3.7 s, before 127.0.0.1 exists, was refused (error 49) and did not ask again by itself.
- **Booter 0170** `1d5c34baf590a87af511ca5e8d43cecd775a77d78d20b7892291eecc6b85e572`: in the first minute no connection is refused, the kernel tries again every quarter of a second until somebody listens. Built, all 15 host tests 0 failed.
  Ran in QEMU: three connections opened before iOS was up were taken after 18 s and answered once lockdownd ran; a port nobody serves is refused after the first minute. Not on the phone yet.
- **Not tried**: shutdown with the cable in, large transfers, whether iTunes gets on without a SIM card.
- **Next**: Bluetooth; 0170 on the way.

## 2026-12-24 — Bluetooth: the chip runs, BTServer waited for ever because of a fault in the kernel (booters 0171 to 0175)
- **Built** (D-084): the kernel's part between iOS and the BCM4329, with its own host test and a model of the chip for QEMU (`tools/tests/bt-chip.py`).
- **Phone run 0171**: the phone seemed to hang. BTServer took 98 % of the processor: it reduces the fraction of the time base with a loop that never ends for 1/1. One byte changed in its memory. I had first blamed the slowness of QEMU for the missing commands; that was wrong.
- **Phone run 0172**: the first commands are answered, but nothing after the switch to 3000000 baud. With the usual clock of 66.7 MHz the divider is 0, and the line then sends nothing at all. Remedy: a clock of its own, 111 MHz.
- **Phone run 0173**: the chip takes the firmware of the Galaxy S and answers within 0 to 1 ms; a loop-back test of the line gives 200 of 200 bytes.
  The first start of BlueTool ran into its limit of 10 s, the second went through. Then BTServer opened the port and said nothing for at least 90 s; the settings showed the waiting wheel.
- **Why the start is slow**: BlueTool writes its firmware byte by byte, and the driver woke its thread for each. Now only at the end of a packet or after 256 bytes.
- **Why BTServer was silent**: found in QEMU with a snapshot of its threads. It waits for a timer of 0.5 s; the thread of the timers woke every 0.5 s and was told "woken" instead of "time is up", so the timer never ran. The fault is in the kernel and concerned every program (D-085).
- **Booter 0174** `734954608655e2935d72d0fe95c98a116dddf59e9cbad26317d1ce1ddd72143e`: faster start and the snapshot, built, never on the card.
- **Booter 0175** `ab08556e5c536052e7f2b267befce84348ca8cc47b5e87f75e0f0f7b1509b944`: with D-085, written to the card on the owner's word. All 16 host tests 0 failed. Not run yet.

## 2026-12-24 — Bluetooth, phone run 0175: the switch works, a computer finds the phone
- **Ran on the phone**, booter 0175, 285 s in the log over the cable. BTServer speaks 0.5 s after it has opened the port, as it should; all commands succeed. The switch in Settings goes on, the waiting wheel is gone. No panic.
- **Found by others**: with the Bluetooth page open, the computer's own Bluetooth finds a phone called "iPhone" in two searches of two.
- **Finds others**: iOS searches in rounds of 5 s; two answers of a device came in (at 158 and 163 s), otherwise nothing. The owner saw no device in the list. Whether one was there to be found, and whether the two answers reached the list, is open.
- **Ran in QEMU**: the same start of BTServer against the model of the chip.
- **The start is still slow**: BlueTool needed three attempts on the phone, 18 to 53 s after the start. The third went through in 2.1 s. Why the first two did not is to be looked at.
- **Next**: a device that is surely in pairing mode; pairing; the first two attempts of BlueTool.

## 2026-12-24 — Bluetooth: why a second phone does not show up in the list
- **Seen on the phone**, still run 0175: the owner made a second phone visible. The computer finds it, and from then on the chip brings an answer in nearly every round of the search (514 to 537 s). iOS never says "found device".
- **After that the log is blind**: the driver writes at most 60 lines about events, and the ends of the searches had used them up. To be changed in the next booter.
- **Read in BTServer's code**: the settings page does not look for everything but for devices that fit one of the iPhone's own services (mask 0xFFFFD7BF). Each service judges by the announced service or the class: loudspeakers and headphones (110B, or the class for sound), hands-free sets (111E), keyboards and the like (1124, or their class), Apple's accessories.
  An ordinary phone or a laptop fits none of these, except for sharing its network, and that service seems to be the one the mask leaves out. So iOS drops it without a word, probably as on a real iPhone. Not proven by a device that does fit.
- **Corrected**: weak reception or trouble from Wi-Fi, which I had suspected, is not needed to explain the empty list. One laptop was heard only twice in 54 rounds, it may be far away.
- **Booter 0176** `1a3d70a99ac269285c9114dd15afcc87ccb6bd68e4b693653fdcd54fe4531be6`: BlueTool gets more than its 10 s, so that the first attempt can succeed; the log gives class and loudness of what is found. Built, all 16 host tests 0 failed, run nowhere yet.
- **Next**: headphones, a loudspeaker or a keyboard in pairing mode; pairing begun by the other phone.

## 2026-12-24 — Bluetooth, phone run 0175: headphones are found, pair and connect
- **Ran on the phone**: with headphones in pairing mode iOS says "found device" 13 s after the page was opened. Tapped at 896.2 s, paired at 901.5 s, all four services connected by 902.8 s: hands-free, music, remote control, accessory. This confirms what was read in BTServer: a device that fits a service is listed. No panic.
- **iOS moves the sound over**: at 903.4 s mediaserverd mutes the loudspeaker, and gives it its voice back when the headphones go. They went at 916.3 s because the owner switched them off.
- **Not checked**: whether music is heard in the headphones. It goes over the same serial line as the commands, so nothing should be missing for it. Only the sound of calls (SCO) uses separate lines, which are not wired.
- **Booter 0177** `74361960a0854a2bdddd18c32613fb066ab8cd60ab37c5ba91b5bc7b5a986e0f`: as 0176, and the log no longer goes blind. Searches are left out of it; it tells why a link closed and every 10 s how much data went through and what is piling up. Built, all 16 host tests 0 failed, not run yet.
- **Next**: play something with the headphones connected; connect again after a restart.

## 2026-12-24 — Bluetooth, phone run 0177: Voice Memos does not play in the headphones
- **Ran on the phone**, booter 0177, 142 s in the log over the cable. BlueTool goes through at the first attempt, BTServer has the port at 41.3 s instead of 53.6 s. Still slow: 20 s of that is BlueTool while everything else starts. No panic.
- **The headphones came back by themselves** and were taken, but only as a hands-free set; the music service was not connected this time. When iOS had begun the connection (run 0175), all four were. Why is open.
- **Voice Memos**: the owner heard nothing, the slider stopped after a second and went back. mediaserverd waits 3 s for the sound line of the hands-free set, gives up ("error setting kBluetoothAudioDevicePropertySCOIsEnabled") and does not start playing; three attempts, the same each time.
  An application that may use the microphone gets the channel of calls, not that of music. BTServer did not even ask the chip for such a line.
- **Ahead**: the channel of calls needs the sound lines between chip and codec, or BTServer's other way: it can carry this sound over the serial line ("Set audio path to sco over hci"). Belongs to the calls.
- **Corrected**: Voice Memos was the wrong thing to test music with; I had proposed it. Whether music plays is still not known.
- **Next**: with all four services connected, play something without a microphone in it.

## 2026-12-24 — Bluetooth: a ringtone does not play in the headphones either; BTServer's own log (booter 0178)
- **Ran on the phone**, still booter 0177, log to 261 s. The ringtone came out of the loudspeaker (8.6 s, loudest sample 22783), nothing went to the headphones. They were still connected as a hands-free set only, from the start of the phone on; the log shows no new pairing. So this says nothing yet about music, and iOS may keep ringtones on the loudspeaker anyway.
- **Open**: why the music service is not connected when the headphones come back by themselves. SpringBoard and Preferences only get "failed with error 1" and "error 307".
- **New for that**: `galaxys_bt`, bit 8. BTServer writes its messages to an output that leads nowhere, and only the serious ones. One byte of its code, changed in memory, raises the level from 2 to 6, and write() copies the lines into the log of the kernel. They hold names and addresses, so such a log stays local.
- **Built, not run** (neither QEMU nor phone): booter 0178, SHA-256 `f4423281be41df01b52e0590436e97fbcff60be38066576e0f0cb76a8f4a4a68`, with `galaxys_bt=9`. All 16 host tests pass; none of them covers the new messages.
- **Next**: run 0178, let the headphones connect by themselves, then forget them and pair anew, and compare; then play something from Safari.

## 2026-12-24 — Bluetooth, phone run 0178: why music is not connected when the headphones come by themselves (booter 0179)
- **Ran on the phone**, booter 0178, 430 s of log. The messages of BTServer arrive, 1102 lines by 297 s. No panic.
- **Headphones open the link themselves** (83 s and 213 s): only the hands-free set. 5 s later BTServer wants to add music ("Forcing connection of A2DP AVRCP after incoming connection of only HFP") and asks the headphones what they offer; the first time it tried three times, 6 s each, without an answer, the second time it was cut short by the unpairing. In the first link 44 bytes went out after that and none came in.
- **The phone opens the link** (254 s, after forgetting and pairing anew): all four services within 4 s, AAC at 256 kbit/s agreed for music.
- **What differs**: on links from outside the key of the link is renewed (event 30) 1.6 and 1.7 s after the encryption begins, and nothing comes from the headphones after it. Run 0177 had the same event. On the link the phone opened it does not occur.
- **Suspected, not shown**: the renewal is part of an attempt to change who leads the link, and the chip or the headphones have a different key afterwards.
- **Change**: the chip asks for the lead when it takes a link from outside, before there is a key; one byte of the command 0409. `galaxys_bt=16` leaves it as iOS wants it. The log now has the contents of commands and events about roles, encryption and power saving (no addresses, no keys), and how many packets the chip has got confirmed.
- **Loudspeaker again**: with music connected something was played for 2.2 s at 297 s, and it came out of the loudspeaker. Probably a ringtone; which programs iOS sends to the headphones is to be seen with Safari.
- **"This accessory is not supported by iPhone"**, seen by the owner: `iapd` is the program with this message, and it starts at 260.8 s, right after the service for accessories (0x80) was connected. The headphones are much younger than iOS 6. Not looked into further; sound does not need that service.
- **Built, not run**: booter 0179, SHA-256 `8ed004856fb7b69b8dbda2782ff85e3781b0336337e81cf1207a1d1a523c62a0`, with `galaxys_bt=9`. All 16 host tests pass, the one of Bluetooth with 316544 checks.
- **Next**: run 0179, let the headphones connect by themselves; if music is connected, play a tune from Safari.

## 2026-12-24 — Bluetooth, phone run 0179: music plays in the headphones
- **Ran on the phone**, booter 0179, 334 s of log. No panic.
- **The change works**: the headphones opened the link themselves (63.7 s), iOS wanted to follow, the chip asked for the lead and got it (event 12, role 0). The key was not renewed (no event 30), and all four services were connected 10 s later, without a touch on the phone. One link so far; in the two of run 0178 without the change music never came.
- **Music**: a tune of 60 s from a computer, opened in Safari, was heard by the owner in both sides, then right, then left, which is how the tune is made: the sides are not mixed up. The volume buttons work. About 75 KB in 10 s go out, nothing piles up for the chip.
- **Does not work: pause from the headphones.** The owner hears a stop of a fraction of a second, then the music goes on. BTServer does receive "Pause", three times, and each time "Play" about 2 s later; whether that is a second tap or sent by the headphones on their own is not known. The amount of data has a gap of about 0.4 s around two of the pauses, so iOS seems to stop and to start again by itself. Pause on the page in Safari works. Cause open.
- **Next**: the same with the play button in the bar of running applications: does it hold there? That tells whether the fault is on the side of iOS or only on the way from the headphones.

## 2026-12-24 — Bluetooth, phone run 0179: the pause from the headphones reaches iOS, and iOS goes on playing
- **Ran on the phone**, same start, log to 481 s. One double tap at 460.3 s: BTServer receives one "Pause" and nothing else from the headphones in the next 20 s. For iOS the state stays "playing", and the data goes on at the usual rate until the owner pauses on the screen at 470.9 s. So the headphones do not start the music again; the "Play" commands of the earlier part belonged to further taps.
- **The way of the command** (read in the programs, not seen at work): BTServer passes it to MediaRemote as "pause", but the players of MediaPlayer.framework that listen for it do not tell "pause" from "play": `MPMoviePlayerControllerNew _simpleRemoteNotification:` and `UIMoviePlayerController _simpleRemoteNotification:` both switch over to the other state.
- **Suspected, not shown**: Safari's player gets the command twice, stops and starts again. That fits the short stop the owner hears. Nothing found so far that the kernel has to do with it; whether a real iPhone 4 does the same with Safari is not known.
- **Left open**, small. When a booter is built for something else: `MRLogEnabled` in `com.apple.mediaremote.plist` makes every program log the commands it gets, which would show the double delivery.
- **Bluetooth so far**: switch, search, pairing, connection by itself, music, volume. Missing: sound of calls and of Voice Memos (with the calls), the slow start of the chip (about 20 s), this pause.
- **Next**: deep sleep.

## 2026-12-24 — Sleep, step 1: iOS sleeps and wakes up on the phone (booter 0180); Wi-Fi does not come back by itself
- **Done** (D-086, patch `sleep`, only with `galaxys_sleep=1`): IOKit may put the system to sleep, `AppleARMCPU::haltCPU` waits for Home, Power, the power chip or the USB switch with all other interrupts masked, the uptime stands still, the calendar is moved on, the button that woke the phone reaches iOS. No sleep with a cable in. New host test `sleep-test`; all 17 host tests pass.
- **Ran in QEMU** (`galaxys_sleep=5121`, woken after 20 s each time): iOS went to sleep again and again, no panic. After the phone run, as the owner wanted the booter at once.
- **Ran on the phone** (0180, `e70fc11b…`): asleep 15 s after the screen went dark, twice. First sleep 160.1 s, ended by Power; second 78.1 s, ended by plugging in the cable (GPH2-7, the USB switch). The screen was on again within 0.1 s of the button, about 1 s after the cable. No panic. Log: `docs/hw/logs/phone-ios6-0180-sleep.log`.
- **What is on while iOS sleeps** (for step 2): the power domains of video, display, TV, camera and sound (0xbb) and nearly all clocks. Only the GPU is off. One interrupt was waiting, closed: number 23 of VIC2, the ADC according to Linux.
- **Fault, seen by the owner: Wi-Fi did not come back.** Two causes:
  - The chip slept in the network. After the first sleep it lost the network, found it again by itself, and then did not answer the driver any more (search failed at step 40); the driver switched its power off and on, and the network was there 16 s after the wake-up, when the owner had opened the Wi-Fi settings.
  - After a loss the driver goes back into the network by itself, and wifid orders the same network at the same time. The driver cut the new connection to carry out the order, wifid saw a loss and ordered again: a circle of 5 s that did not end (second sleep).
- **Changed for 0181**: the driver leaves the network before the sleep, which also lets the radio go off, and enters it right after without a search; an order for the network we are in or going to is answered as done (patch `wifi`, `air_same`, tested on the host). **Built**, `7fdd3413…`, not run yet; the Wi-Fi part cannot run in QEMU.
- **Not done**: the double tap for the pause; no headphones were connected in this run.
- **Next**: phone run 0181, then step 2, the processor without power.

## 2026-12-24 — Sleep, step 1 done: Wi-Fi comes back by itself (phone run 0181)
- **Ran on the phone** (`7fdd3413…`), two sleeps: 48.9 s ended by Power, 14.3 s ended by the cable. Both times the driver was out of the network before the sleep and in it again about 0.6 s after the wake-up, with an address 0.3 s later. wifid ordered the same network a second later, was told that we are in it, and the connection stayed. No panic. Log: `docs/hw/logs/phone-ios6-0181-sleep.log`.
- **Next**: step 2 of D-086, the processor without power.

## 2026-12-24 — Sleep, step 2: the processor without power (booter 0182, not run on the phone yet)
- **Done** (D-087, patch `sleep`, `galaxys_sleep=3`): `galaxys_cpu_off.s` saves and restores the processor; the kernel naps in deep idle for a
  second at a time, with the slow clock (RTC) as alarm and as clock; buttons as interrupts; panel in standby, display controller stopped, cards'
  clocks off, video decoder, TV and camera parts without power. `sleep-test` checks the arithmetic of the slow clock. All 17 host tests pass.
- **Ran in QEMU** (`galaxys_sleep=5123`): three sleeps of 20 s. 600 times the registers of the processor were spoiled on purpose and the way back
  was taken through the physical address; iOS went on each time, no panic. QEMU has none of the power hardware, so what the phone does is open.
- **Built** for the phone: `be3ef19d…`.
- **What to look at in the log**: "the processor was off N times", what woke it, whether the timer of the timebase went on, or the reason why it
  kept its power.
- **Possible faults**: the phone does not come back (hold Power until it restarts), the panel stays dark after the standby.
- **Next**: phone run 0182, then the battery: how much a long sleep takes.

## 2026-12-24 — Phone run 0182: the processor kept its power, the sound was in the way (booter 0183)
- **Ran on the phone** (`be3ef19d…`): two sleeps, 105.9 s ended by Power and 37.3 s ended by the cable, both as in step 1. "The processor kept
  its power: 4": a DMA channel was busy. So deep idle itself has **not been tried** yet. Wi-Fi came back by itself both times; the first question
  for an address got no answer once per wake-up, the second did, which took 2.5 s. Log: `docs/hw/logs/phone-ios6-0182-sleep.log`.
- **Cause**: the DMA of the sound runs for ever by design, silence included, because iOS takes the time of the sound from it (D-047).
- **Changed for 0183**: for the sleep the I2S stops asking, the DMA waits where it is and goes on after the wake-up; the uptime stands still in
  between, so both stay together. The kernel then checks that no channel moves. The slow clock is no longer started anew for every nap, its tick
  runs on. All conditions are looked at before giving up, and the log has the numbers. **Built**, `b28d178d…`; 17 host tests pass, `sleep-test`
  covers the new arithmetic. Not run on the phone, and the new parts cannot run in QEMU.
- **Open**: does iOS keep the phone awake while music plays with the screen dark? Not tried yet; if it does not, the sleep has to be refused then.
- **Next**: phone run 0183, with music in it.

## 2026-12-25 — Modem, step 1: the kernel starts it and asks it what it is (booter 0184, not run on the phone yet)
- **Taken out of turn** at the owner's wish. Booter 0183 (deep sleep) still waits for its phone run.
- **Found out** (D-088): how the modem is started and what it says, from open sources; its chip is of the family that the iPhone 4 has, and its
  program holds nearly all AT commands of `CommCenterClassic`. Missing there: `+XDRV`, `+XSIGSTR`, `+XNONCE`, `+XTRLEV` and some more.
- **Done** (patch `modem`, only with `galaxys_modem`): the start, the settings out of a copy in memory, an interview with version, SIM card, network
  and 80 AT commands. The card driver can read a file of the FAT partition that lies in pieces.
- **Checked on the host**: `modem-test` (new, 23154 checks), `sd-test` with files in pieces; all 18 host tests pass.
- **Built** for the phone: `9545b502…`, with `galaxys_modem=15 galaxys_sleep=0`. **Not run**: QEMU has no modem, so whether it starts is open.
- **For the run**: two more files in the root of the card, `galaxys-modem.bin` and `galaxys-nv.bin`; a SIM card for the network part, without a PIN.
- **What to look at in the log** (`[galaxys-modem]`): the answer of the ROM, `12341234`, `abcdabcd`, "the program runs", its version, "is a terminal".
- **Next**: phone run 0184.

## 2026-12-25 — Phone run 0184: the modem runs, in the network's reach; its terminal was closed (booter 0185)
- **Ran on the phone** (`9545b502…`): the first start succeeded. The ROM answered at once, the loader was taken in 2.9 s, "ready" came 3 ms later,
  program and settings were in place after 5.7 s (no wrong word), taken after 3.9 s more. 31 s after the start of the kernel the modem ran:
  version `I9000XXJVK`, board "MP 1.500". No lost message, no crash. Log: `docs/hw/logs/phone-ios6-0184-modem.log`.
- **Radio**: on ("0107: 02"), it found a 3G cell 23 s later and stands there for emergency calls only, with one to three bars.
- **SIM card**: the modem says that there is none (`0501: 80`). Open whether one was in the phone.
- **Settings**: at its start it writes all 512 KB of them once, and a few bytes later; into the copy in memory.
- **AT commands**: no answer on any channel. The reason was found in the program of the modem: the terminal on channel 25 opens only after
  "terminal ready" (D-088, addition).
- **Changed for 0185**: the driver opens the terminal, asks the 80 commands there, and logs what the terminal says by itself. The search on the
  other channels is gone. `modem-test` has the terminal that opens. All 18 host tests pass. **Built**, `ee4d2480…`, not run yet.
- **Next**: phone run 0185 with a SIM card.

## 2026-12-25 — Phone run 0185: the modem takes AT commands and sees the SIM card
- **Ran on the phone** (`ee4d2480…`). The modem started at the first attempt again. Log: `docs/hw/logs/phone-ios6-0185-modem.log`.
- **SIM card**: seen, kind 2, waiting for its PIN (`0501: 03 01`, `+CPIN: SIM PIN`). So in run 0184 there was none in contact. No PIN was tried.
- **The terminal opened** with `0d0f 04 01` as EXEC; as SET it is refused (`8001: 0d0f 03 0180`). 1 s later: `AT`, `OK`.
- **82 commands asked**: 46 of them were taken, 16 want the PIN first (`+CME ERROR: 11`), `+CSCA?` fails without it too, 17 are unknown, 2 got no answer. The list of its commands
  (`+CLAC`) has about 230. It also speaks by itself: `+CREG`, `+CGREG`, `+XCIEV`.
- **Meaning**: iOS can talk to this modem nearly as to its own. What is missing is in D-088.
- **Not shown yet**: the network with the PIN given, calls, messages, data; CommCenter has not talked to the modem.
- **Next**: step 2, the device files and the service that CommCenter looks for.

## 2026-12-25 — Modem, step 2: iOS talks to it (booter 0186, not on the phone yet)
- **Built**: booter 0186 (`b802a93c…`, `galaxys_modem=25`); 19 host tests pass.
- **CommCenter taken apart**: which files, ioctls and services it wants and what it says over them (D-089).
- **New in the kernel**: `galaxys_lines.h` (the lines, the multiplexer, commands answered here), `GalaxySBaseband.cpp` (device files, ioctls, two services),
  `galaxys_hide.h` (the mask for the log, now shared, also hides a PIN of four digits). Patch 0027.
- **The modem starts earlier**: 3 s after the root file system instead of 15 s, and the interview no longer waits where the answer is there.
- **Host tests**: `lines-test` (new, five kinds of pretend modems: with a multiplexer, refusing it, silent, with too few lines, without one), `modem-test`.
- **Ran in QEMU** with a pretend modem on the fourth serial port (`AT=<port>`), without looking at the screen. Found and repaired there, each would have cost a run on the phone:
  - CommCenter wants 12 lines with numbers up to 13, there was room up to 11, and it ends itself if one is refused; the same if `TIOCFLUSH` fails.
  - `+CFUN=6` and `7` are about the menu of the SIM card, not about the radio.
  - "The modem runs" at the same moment as the first answer looks like a crash to it.
- **Result in QEMU**: with a locked card "SIM is PIN-locked" and the request for the PIN dialog; without a PIN registered, name of the operator, 5 bars; a second start
  from the same card and a modem that comes late work too.
- **Not shown yet**: anything of this on the phone.
- **Next**: booter 0186 on the phone with the SIM card: does iOS ask for the PIN, and does the operator appear?

## 2026-12-25 — Phone run 0186: the modem's own multiplexer makes its terminal dumb (booter 0187: one command at a time)
- **Booter**: 0186 (`b802a93c…`), log over the cable, [excerpt](hw/logs/phone-ios6-0186-modem.log).
- **Works on the phone**: the modem runs 20 s after the start of the kernel, it sees the SIM card and hears cells (from -112 up to -91 dBm). CommCenter loads, finds our device files and services, opens the first line and pings.
- **Does not work**: the ping gets no answer, so CommCenter never came to the SIM card; no request for the PIN, no operator.
- **Why**: `ATE0` was answered in 10 ms, the next command, `AT+CMUX=0,0,,1500`, not at all. Nothing written after it was answered either. Shut and opened again
  the terminal said `OK` once and fell silent for good. Without that command 82 others were answered in run 0185. That it waits in frames of its own kind is a guess.
- **Changed (0187)**:
  - The multiplexer is not asked for any more (`galaxys_modem`, bit 32, brings it back). One command at a time from the start.
  - An answer is awaited for 6 s instead of 30 s where neither the card nor the network has to be asked: some commands get none.
  - The line `cl1` of locationd (cells for finding the place) is answered by the kernel and no longer stands in the way.
  - Three commands without an answer: the terminal is opened anew. Dumb after that too, or the modem has given up: the modem is started anew, three times at most.
  - The log shows what the terminal says when nobody expects it.
- **Checked**: 19 host tests pass (`lines-test` knows a terminal like this one now); in QEMU with the pretend modem CommCenter asks for the PIN with a locked card, and without a PIN it registers and draws 5 bars, all over one line. The new start of the modem is only built, the lab has no modem to reset.
- **Built**: booter 0187 (`ec9c7369…`). **Next**: the same run as before with it.

## 2026-12-25 — Activation, first try: lockdownd says Activated (booter 0188, replaced by 0189 below)
- **Owner asked to activate the system.** Done in D-090: the table of changes in memory (D-076) gets an entry for `lockdownd`
  of 10B329. At Mach-O header offset `0x1ae7c` (64 bytes, CRC32 `0xb89e7e4b`), offset `+0x20`, `02 46` (`mov r2, r0`) becomes
  `01 22` (`movs r2, #1`): the answer to MobileGestalt's `ShouldHactivate` is 1. lockdownd then takes its own short circuit to
  Activated. The card is not changed. `galaxys_activate=0` leaves it as before; the default is on.
- **Ran in QEMU** (realview-pb-a8, kernel rebuilt from all 28 patches), without a modem: `galaxys: lockdownd: 1 of 1 changes
  made in its memory`; lockdownd: `has_telephony: false, should_hactivate: true`; SpringBoard first says `lockdown says the
  device is: [Unactivated], state is 1`, then four times `[Activated], state is 3`; no panic in 180 s, the interface and the GPU
  carry on (`docs/logs/qemu-activation.log`). With `galaxys_activate=0`: no change in lockdownd, `should_hactivate: false`,
  SpringBoard stays `[Unactivated], state is 1` (`docs/logs/qemu-activation-off.log`). All 19 host tests pass.
- **Built for the phone**: booter 0188 `bf5caff4fff145758efd76fa806fe821e797c6d45268721502b8e2884e889ba0`, with the
  arguments of 0187 plus `galaxys_activate=1`; it also carries the modem change of 0187 (not run on the phone yet).
- **Not known**: what iOS on the phone does with the activated state (the lab has `has_telephony: false`, a real baseband is
  there); there is no Apple activation record or ticket; iTunes after the change is not tried.
- **Next**: copy booter 0188 to the card and run as 0187 was planned (same files, SIM card); look for
  `lockdown says the device is: [Activated], state is 3` in the log, and at the modem flow.

## 2026-12-25 — Activation by Legacy-iOS-Kit's lockdownd patch (booter 0189, not on the phone yet)
- **The owner suggested Legacy-iOS-Kit.** Its hacktivation for iOS 6.1.3 (commit `63179c3b`: `hacktivate_prepare`,
  `device_hacktivate`) is the bsdiff patch `Down_iPhone2,1_6.1.3_10B329.bundle/lockdownd.patch`, written over
  `/usr/libexec/lockdownd` (the original as `lockdownd.orig`); on a phone it wants a jailbreak with SSH or its custom IPSW.
  The patch applies to our `lockdownd`. Applied with the tool's `bspatch`, it changes six code bytes and twenty bytes of
  CodeSignature.
- **Done in D-090 instead of the first variant.** The table of changes in memory (D-076) gets the two code changes of that
  patch at header offsets `0xe1e8` and `0xe214`: `bne` -> `b` past the record check, and `bl 0x1bca0` (the `should_hactivate`
  accessor) -> `movs r0, #1` twice, so the following test always branches to lockdownd's own short circuit to Activated.
  Checksums and bytes are in D-090. The twenty CodeSignature bytes are not needed in our kernel. `galaxys_activate=0` off.
  The first variant is kept as `local/booters/old-0188-bf5caff4-should-hactivate.bin`; booter 0189 replaces it.
- **Ran in QEMU** (realview-pb-a8, kernel built from all 28 patches): `galaxys: lockdownd: 2 of 2 changes made in its memory`;
  lockdownd still says `has_telephony: false, should_hactivate: false` (that flag is left alone); SpringBoard first says
  `[Unactivated], state is 1`, then four times `[Activated], state is 3`; no panic in the 180 s log, the interface and the GPU
  go on (`docs/logs/qemu-activation.log`). With `galaxys_activate=0`: no change in lockdownd, `should_hactivate: false`,
  SpringBoard stays `[Unactivated], state is 1` (`docs/logs/qemu-activation-off.log`). All 19 host tests pass.
- **Built for the phone**: kernel `e6c3ba69…`; booter 0189
  `ba5f7494ce48629e6c84fe5ab8685636687c318ff3667b8ec476c08112e17fc5`, with the arguments of 0187 plus
  `galaxys_activate=1`; it also carries the modem change of 0187 (not run on the phone yet).
- **Not known**: what iOS on the phone does with the activated state (the lab has `has_telephony: false`, a real baseband is
  there); there is no Apple activation record or ticket; iTunes after the change is not tried.
- **Next**: copy booter 0189 to the card and run as 0187 was planned (same files, SIM card); look for
  `lockdown says the device is: [Activated], state is 3` in the log, and at the modem flow.

## 2026-12-25 — Phone run 0187: iOS takes the PIN and enters the network, for a minute (written down after the activation above, the run was before it)
- **Booter**: 0187 (`ec9c7369…`), log over the cable, [excerpt](hw/logs/phone-ios6-0187-modem.log).
- **Works on the phone, for the first time**: the terminal answers all of CommCenter's start; "SIM is PIN-locked", the window for the PIN, the PIN typed by the owner is taken at once;
  the SIM card is ready 58 s after the start of the kernel, 65 s: registered, roaming. This was without activation, which therefore does not decide it.
- **Does not work**: 57 s later the registration is gone, 15 s after that CommCenter resets the modem ("AT response timeout"). No name of the operator, one bar that never changes.
- **Read out of the log**:
  - `+XCFC` gets no answer, and all lines waited 30 s for it.
  - `+COPS=0` ("choose a network by yourself") came when the modem had already chosen. 30 s later it had lost the network, after 36 s it answered with an error. The questions for the
    name of the operator come after this command and were never put.
  - A command waits in the line of the others, but CommCenter's patience (45 s) counts from the moment it has written it. So a long one of one line brings down another.
  - After the PIN the modem says `+XLOCK`, `+XSIM: 7` and an `OK` nobody asked for. We took it for the answer of `+XPINCNT`, and for 7 s every answer went to the question after its own.
  - No message about the strength (`0706`) came after `+XMER=0`; in run 0186, without that command, they came.
  - After the reset the modem did not know `+XSIMSTATE`, `+XMER`, `+XREG` any more. Between lie `+XLOG=2` and the shutting of the terminal; which of the two it was is not known, both are avoided now.
- **Changed (0190)**: see the second addition to D-089. CommCenter's lines that come each second are left out of our log, up to 4000 others are kept.
- **Booter 0190 also has the activation of 0189** (D-090), which has not been on the phone either.
- **Checked, host**: the tests of the lines have the cases of run 0187 now (an `OK` too many, `+COPS=0`, a silent modem, a reset with a healthy terminal): 41871 checks, 19 test programs, 0 failed.
- **Checked, QEMU with the pretend modem** (no phone, no real modem): without a PIN CommCenter registers, asks the name of the operator and gets it, shows 5 bars; with a PIN it asks for it;
  no reset in 245 s, no panic; lockdownd goes from Unactivated to Activated in the same runs. The run of a build before, the same but for one question in the list of those that need data,
  had CommCenter reset the modem once for new settings of the carrier bundle: 3 s later the lines were ready again and it registered again.
- **Not known before the phone has run it**: whether the real modem keeps the network now, answers `+CSQ`, and still knows its commands after a reset. Data is refused by the network (`+CGREG: 3`).
- **Booter 0190**: built, `local/booters/booter-0190-a8038d5e.bin`, SHA-256 `a8038d5e05036fd04c7f775552aeda63b27881fe36fd2c90e10f0b56ffec21d0`, boot arguments as in 0189. **Not run on the phone yet.**
- **Next step**: phone run: PIN, name of the operator and bars for some minutes, an incoming call (without sound), activation in Setup; log over the cable.

## 2026-12-25 — Phone run 0190: the network stays, and the phone is activated
- **Booter**: 0190 (`a8038d5e…`), log over the cable, 370 s, [excerpt](hw/logs/phone-ios6-0190-modem.log).
- **Works on the phone**:
  - PIN taken at 55 s, SIM card ready at 63 s, registered (roaming) at 71 s, and it stayed so to the end of the log, 5 minutes, through several changes of the cell. No reset, no panic.
  - The strength is alive: the modem tells it by itself (`0706`), iOS draws 3 and 4 bars. `AT+CSQ` was never needed.
  - Activation (D-090): lockdownd takes its short circuit, SpringBoard says `[Activated], state is 3`.
- **Does not work**: no name of the operator. The modem answers `+XCOPS=7` with an empty name and `+XCOPS=9` with an error; its name has to come from somewhere else (`+COPS=3,0` perhaps).
  Data is still refused by the network (`+CGREG: 3`).
- **Not seen**: there is no incoming call in the log; whether somebody called is not known.

## 2026-12-25 — The processor at 1 GHz instead of 800 MHz (D-091, booter 0191)
- **Done**: `galaxys_cpu=1000`, patch 0029. The battery driver raises the voltage of the processor to 1275 mV, then the PLL goes from 800 to 1000 MHz while the processor runs from the other one.
- **Checked, host**: the new test `cpu-clock` runs the kernel's code against a model of the clocks: after every single write the processor, the memory bus and the GPU are within their limits, the
  memory is refreshed often enough and nobody hangs on a PLL that is not locked; a PLL that does not lock, a status that never ends, 13 unknown states of the clocks; the voltage for all pins and
  values. 6898 checks. The test of the charger knows the new allowed write, and only that one. 20 test programs, 0 failed.
- **Checked, QEMU**: only the step with the voltage, against the model of the power chip (1200 to 1275 mV); there are no such clocks. **Not proven anywhere yet: the change of the PLL itself.**
- **Not known**: which voltage the loader leaves. The log will say it, also the measured clock before and after (`[galaxys-cpu]`).
- **Booter 0191**: built, `local/booters/booter-0191-a2263076.bin`, SHA-256 `a2263076d377d61c1f68986252662994b776f951de6b243c2fe1bcffe89cd004`; arguments as in 0190, with `galaxys_cpu=1000` and
  without `galaxys_activate=1`, which is the default. **Not run on the phone yet.** The way back is booter 0190 on the card.
- **Next step**: phone run: does it start, the two measured clocks, temperature of the battery, half an hour of use; then the name of the operator.

## 2026-12-25 — Phone run 0191: the processor runs at 1 GHz
- **Booter**: 0191 (`a2263076…`), log over the cable, 118 s, [excerpt](hw/logs/phone-ios6-0191-cpu.log).
- **Proven on the phone**: measured 799 MHz before and 1000 MHz after, with 1275 mV; the loader had left 1200 mV. The clocks of the memory bus and the GPU are as before. No panic, no program
  ended by a fault, the modem registers as in 0190.
- **What it brings**: gestures with 10 frames and more, median processor time for a frame 15.7 ms, 21.6 ms in 0190; 53 frames a second, 41 in 0190. 27 gestures against 10, and not the same
  ones, so the direction is certain, the size is not. Setup of iOS up to CommCenter's "Initialized": 24.3 s, 26.7 s before.
- **Temperature** of the battery: 32.3 C at the start, 39.4 C after a minute, 39.5 C at 73 s. In 0187 it was 30.9 and 36.2 C. The charger stops charging when the battery is too hot (D-042).
- **Not known yet**: how it behaves after half an hour, and how much longer or shorter the battery lasts. Again no incoming call in the log.

## 2026-12-25 — Codes such as *100#, and the name of the network (addition to D-089, booter 0192)
- **Seen on the phone** (booter 0191, second log, 275 s): `*100#` ends with "Error performing request". iOS sends `ATD*100#`, the modem says `ERROR` 20 to 30 ms later, twice. So the
  network was never asked.
- **Done**: such a dial string becomes `+CUSD=1,"...",15` in hexadecimal digits, and once more in plain letters if the modem refuses that. The kernel asks for the name of the network and puts
  it in place of the empty one. The log hides what the network says: only the length and the kind of the letters are shown; a `**04` with a PIN is hidden as well.
- **Checked, host**: both ways, a refusal of both, a code that is too long, a call with a prefix (`*31#...;`) and a change of the PIN that stay as they are; the name after a loss of the
  network. About 44300 checks, 0 failed; 20 test programs, 0 failed.
- **Checked, QEMU**, against the pretend modem: iOS gets the name with `+XCOPS: 7` and tells its programs about it (`kServiceProviderNameNotification`); no panic, no new error. This was the build before
  the last change of the masking. The codes were not dialled there.
- **Not known**: whether this modem takes `+CUSD` with a text, in which of the two ways, and whether the network answers; whether it knows the name with `+COPS=3,0`.
- **Temperature** at 1 GHz in the same log: at most 39.8 C, 37.4 C after four minutes, no panic.
- **Booter 0192**: built, `local/booters/booter-0192-d9cfefd4.bin`, SHA-256 `d9cfefd4ee1b3df9994cc9a7a48e9900107a908461655cdf0090b8d14403a4da`; arguments as in 0191. **Not run on the phone yet.**
- **Next step**: phone run: PIN, wait for the network, look for its name in the status bar, dial `*100#`; also one call to the phone and one from it.

## 2026-12-25 — Phone run 0192: the network answers *100#, iOS shows an empty window; the answer read from the IPC message (booter 0193)
- **Booter**: 0192 (`d9cfefd4…`), log over the cable, 138 s. Not published, it holds the network of the SIM card; what matters is here.
- **Proven on the phone**: `+CUSD` with hexadecimal digits is refused after 2.3 s (`+CME ERROR: 100`), with plain letters it is taken, and the network answers 6 s later. iOS ends the request with
  `kUssdNotification` and `kUssdComplete`, no error any more. The modem gives a name for `+COPS=3,0`, and iOS gets it; whether it is a name or a number the masked log does not tell.
- **Does not work**: the window with the answer is empty. The modem says `+CUSD: 0,"…",72` with ten characters: the bytes of a text with two bytes for each letter, most likely cut at the first zero.
  iOS expects hexadecimal digits. The IPC message `0C0A`, 261 bytes, comes 5 ms earlier.
- **Done**: the text is taken from that message and given to iOS in the form it reads (found in its library: digits, then the alphabet by the number after the text); codes go over in plain letters at
  once; answers to menus too; the name in digits.
- **Checked, host**: both widths of the length, rubbish after the text, no length at all, a text that differs, seven-bit letters, 300 random messages. About 73500 checks, 0 failed; 20 test
  programs, 0 failed.
- **Checked, QEMU**, pretend modem: the name goes to iOS in digits; no panic. Codes were not dialled there, and there is no IPC.
- **Not proven**: that `0C0A` holds the whole text. The log of the next run says in which way it was found (`the network has answered`).
- **No call** in the log, neither in nor out.
- **Booter 0193**: built, `local/booters/booter-0193-10bec4da.bin`, SHA-256 `10bec4da7ef01d72e5c2402abc825fc6023d550b9403f18685401b34b3c28778`; arguments as in 0192. **Not run on the phone yet.**
- **Next step**: phone run: `*100#`, the name of the network, a call in each direction.

## 2026-12-25 — Phone run 0193: the answer to *100# can be read; one letter too many, still no name of the network (booter 0194)
- **Booter**: 0193 (`10bec4da…`), log over the cable, 161 s, not published. A photo of the owner shows the window (not in git).
- **Proven on the phone**: `*100#` works: the network answers 4.5 s after the call button, and iOS shows the text, Russian letters included.
- **Two faults**: one strange letter after the text, and no name of the network in the status bar.
  - The letter: `0C0A` begins with 25 for a text of 24 bytes; the length was not recognised, so everything up to the end of the message was taken (132 bytes).
  - The name: the modem does tell one, but it was given to iOS as the name of the seller of the SIM card. For the network iOS asks with `+XCOPS=9`, the modem says `ERROR`, and iOS gives up.
- **Done**: the length of `0C0A` is used; the kernel answers the questions about the name of the network itself once it knows the name (D-089).
- **Checked, host**: 75049 checks of the lines, 0 failed; 20 test programs, 0 failed.
- **Checked, QEMU**, the pretend modem now says `ERROR` as the real one: iOS goes through all six questions and sends `kOperatorNameNotification`, for the first time. No panic.
- **iTunes** shows the phone with its summary page (iOS 6.1.3, capacity, battery), as an "iPod touch" without a serial number. Nothing was synchronised, backed up or restored.
- **No call** in the log, neither in nor out.
- **Booter 0194**: built, `local/booters/booter-0194-457314a7.bin`, SHA-256 `457314a7b12963b4c14f8dd8eb0ce7b31de7a045458497c345e2181fc3c091a2`; arguments as in 0193. **Not run on the phone yet.**
- **Next step**: phone run: the name in the status bar, `*100#` without the extra letter, a call in each direction.

## 2026-12-25 — Phone run 0194: the name of the network and *100# work
- **Booter**: 0194 (`457314a7…`), log over the cable, 117 s, not published.
- **Proven on the phone** (seen by the owner, and in the log): the name of the network stands in the status bar; iOS gets it 4.7 s after it asks for the first time, and goes through all six
  questions; `*100#` is answered after 3.6 s, the text has its 24 bytes and nothing behind it.
- No panic, no reset of the modem, no command without an answer. 999 MHz, the battery at 38.6 C at most.
- **Calls, messages and data will not be tried on the phone for now**: the SIM card is in roaming, where each of them can cost money. What is written for them can only be checked against the pretend
  modem and must be called unproven.
- **Next step**: the owner decides. Open without the SIM card: the first run of deep sleep (booter 0183), half an hour at 1 GHz, the camera.

## 2026-12-25 — Phone run 0183: deep sleep works
- **Booter**: 0183 (`b28d178d…`, `galaxys_sleep=3`, from before the modem), log over the cable, 376 s, [excerpt](hw/logs/phone-ios6-0183-deep-sleep.log).
- **Proven on the phone**: one sleep of 74.9 s, ended by Power. The processor was without power 75 times and came back 75 times; it never stayed on. The naps last a second by design (D-087):
  then the kernel looks at the buttons. The clocks agree: a nap of 999 ms by the slow clock was 999 ms for the timer.
- **After it**: the panel is lit at once, Wi-Fi is back in the network after 0.6 s, touch, light sensor, GPU and sound work. No panic.
- **Sound with a dark screen**: iOS keeps the phone awake. 136 s were played in one piece, two minutes of them in the dark; nothing had to be changed for it.
- **Not tried**: a second deep sleep in the same run, waking with Home, a sleep of hours. **Not known**: how much the battery gains; 89 % before and after says nothing after 75 s.
- **Next step**: deep sleep together with 1 GHz (back to 800 MHz before it) and with the modem, which has to wake the phone.

## 2026-12-25 — Deep sleep together with the modem and 1 GHz, and the microphone of Voice Memos (booter 0195, not run on the phone yet)
- **Sleep and modem** (D-092): the modem stays in its network. Its words end a nap of the processor, not the sleep: the kernel hears it out with interrupts off and goes on sleeping. A call, a short message or
  an answer of the network wakes iOS; everything else waits for the morning.
- **Sleep and 1 GHz**: 800 MHz for the time of the sleep, 1 GHz after it, measured again after every wake-up.
- **Voice Memos**: the picture of the microphone was missing because its library asks for `mic-568h.png` on every screen that is not 480 points high. Now it gets `mic.png`, and the view lies 24 points lower.
- **Checked on the host**: `modem-test` (new: 60 nights against the pretend modem, with small talk, settings that it writes, RING in two pieces, too much text, its end in the night), `cpu-clock-test` (down and up
  20 times, and the ways down that fail), `sleep-test`; all 20 programs pass.
- **Ran in QEMU**: only the change of a constant string in the shared cache, tried on SpringBoard for the test. It has the new string, all programs started after it the old one, at two different places of the
  cache. A first version did not know that the cache is moved at every start and would have changed nothing.
- **Not run anywhere**: the sleep with modem and 1 GHz (QEMU has neither), and the picture of the microphone itself.
- **Built** for the phone: `cbcd6dc5…`, with `galaxys_sleep=3 galaxys_modem=25 galaxys_cpu=1000`.
- **What to look at in the log**: "slept through" with the messages by kind, "the processor to 800 MHz for the sleep", "after sleep 1: measured", "the processor was off", "VoiceMemos: 2 of 2 changes".
- **Next**: phone run 0195 without a cable: two sleeps of some minutes, then name and strength of the network, `*100#`, Voice Memos.

## 2026-12-25 — Phone run 0195: deep sleep with the modem and 1 GHz works
- **Ran on the phone** (`docs/hw/logs/phone-ios6-0195-sleep-modem.log`, log over the cable), booter `cbcd6dc5…`. No panic, no restart of SpringBoard.
- **Two deep sleeps**: 230.1 s, ended by Power, and 191.2 s, ended by Home. The processor was off 230 and 247 times and never stayed on by mistake.
- **Clock**: 800 MHz for both sleeps, 1000 MHz measured after both.
- **Modem**: in the first sleep it said nothing. In the second it had 18 messages in 55 turns, none of which woke iOS; 448 bytes of its terminal were kept and handed over, none lost. After both sleeps
  CommCenter found it registered within a second, and `*100#` got its answer after the second one.
- **Wi-Fi** was back 0.6 s after both.
- **Voice Memos**: "2 of 2 changes made in its memory". The owner saw the microphone in its place.
- **Not covered**: a wake-up by a call or a message (the SIM card is in roaming), sleeps of hours, what the battery gains.
- **Fault found, older than this booter: the charger's settings are sometimes not taken.** After the cable went in, `WRITE FAILED` four times, CHGR stayed at its defaults `0a 80`. In all logs kept, the first try failed
  at 8 of 38 plug-ins, the earliest in run 0162, so neither the sleep nor 1 GHz is the cause; it was in the logs of 0184 to 0192 and had not been noticed. Mostly a later try worked, but after five the driver
  leaves the charger alone until the cable goes out.
  - The bus is fine: 14 ms after such a failure the same chip took the switches of the USB power. Why it refuses these two registers is not known; the log does not say which step failed.
  - What it means: the phone still charges, with the 475 mA of the chip (wrong, see run 0196: it hardly charges). But our stop when the battery is too hot, too cold or full does not work then.
- **Next**: say in the log what the chip answered, and go on trying instead of giving up.

## 2026-12-25 — The charger's settings are tried until the chip takes them (booter 0196, not run on the phone yet)
- **Why**: run 0195, and 8 of 38 plug-ins in the older logs: the MAX8998 does not take CHGR1 and CHGR2, and after five failures the driver left them alone (D-042, addition).
- **Changed** (patch 0009): three tries per look, 5 ms apart; a look every 2 s for the first 15 failures, then every 20 s until the cable goes out. The write and its checks are as before.
- **In the log** when it fails: for both registers the old and the wanted value, the step (4 to 6 the bus, 7 no answer afterwards, 8 everything acknowledged and still another value) and what the chip has; then, 20 ms
  later, both registers again, IRQ1/IRQ2 (did the cable come and go?) and STATUS1/STATUS2. All of it for the first three looks, then for every 30th. "taken at look N" when it works.
- **Checked on the host**: `charge-test` with a chip that acknowledges and ignores 0 to 7 writes, and with the bus disturbed at every point of a write; 23760 checks. All 20 programs pass.
- **Ran in QEMU** with the battery model (`galaxys_battery_sim=1`), which ignores the first seven writes: taken at the second look, 2 s later. The start of iOS as before, no panic.
- **Built** for the phone: `f29e9b5e…`, arguments as 0195.
- **Not known**: why the chip refuses. The log of a failed plug-in should tell.
- **Next**: phone run 0196, put the cable in and out several times.

## 2026-12-25 — Phone run 0196: what the charger chip answers when it refuses
- **Ran on the phone** (`docs/hw/logs/phone-ios6-0196-charger.log`), booter `f29e9b5e…`, eight plug-ins at a computer without a restart. No panic.
- **Six were good at the first try. Two were refused**, always at step 8: the chip acknowledges the address, the register and the value, and still has its defaults `0a 80`, also 20 ms later. So the bus and the write
  are right, and the chip does not store the value.
- **Trying again did not help in this run**: refused for at least 4 s, until the cable went out; the next plug-in was good. In older runs (0162, 0184, 0186, 0187) a later try did work with the cable in.
- **The battery hardly charges meanwhile.** In all logs, 3 to 60 s after the plug-in, its voltage is 102 mV above that without a cable when the settings are taken (13 readings, median), and 45 mV below when they
  are refused (9 readings). STATUS2 says "charging" in both cases. The entry about run 0195 said that it charges with 475 mA; that was read from the defaults and is wrong.
- **The connector of this phone is worn out** (owner). It fits: four of the eight connections were gone again within 4 s, and both refusals came 2 s after such a loss. The chip sees a voltage, but probably gets too
  little power to start its charger. Against a loose contact as the only reason: no new event of the cable in IRQ1 between two looks of a refusal. So this is likely, not proven.
- **Decided**: nothing more in the driver. It goes on trying, which catches the case where the contact gets better, and the log tells. iOS may show "charging" while the chip refuses.

## 2026-12-25 — Camera, first step: the kernel switches it on and takes pictures (booter 0197, not run on the phone yet)
- **Plan**: D-093. iOS keeps its own camera plug-in; our kernel will answer in the place of Apple's driver. This first step does not touch iOS at all.
- **New** (patch 0030, only with `galaxys_camera=1`): 60 s and 100 s after the start the kernel switches the seven supplies of the camera at the back on, wakes the CE147 on its two wires, asks for its versions, starts
  the preview and lets FIMC0 write pictures of 640x480 in the format of iOS (420v) into memory for 1.5 s. First round: also the colour bars of the capture unit itself and 720p scaled down. Second round: only 640x480.
  Then everything goes off again, also after a failure.
- **In the log**: the switches and voltages before and after, the answers of the chip (or, if it is silent, the level of the wires and which addresses answer), number and distance of the pictures, the state of the
  interrupt, brightness per picture, and two small pictures. If no picture comes: how often clock, line and frame wires change.
- **The MAX8998 also feeds processor and memory**, so its filter lets only these seven supplies through, each with one voltage; battery driver and camera take turns with a lock.
- **Checked on the host**: new `camera-test` (4088 checks: wires against a model of the chip, registers against the values of Samsung's driver); `charge-test` with the bus disturbed at every point while the supplies go
  on and off (55768 checks): processor, memory and panel are never touched. All 21 programs pass.
- **Ran in QEMU**, two starts of 130 s: iOS starts as before, no panic. QEMU has neither the camera nor the power chip, and the argument was not set there: this only shows that the changes do no harm.
- **Built** for the phone: `6db77228…`, arguments as 0196 plus `galaxys_camera=1`.
- **Next**: phone run 0197 with the camera towards something bright and colourful.

## 2026-12-25 — Phone run 0197: the camera at the back works for the kernel
- **Ran on the phone** (`docs/hw/logs/phone-ios6-0197-camera.log`, without the small pictures), booter `6db77228…`. Both rounds good at the first try, no panic, iOS went on.
- **The supplies**: all seven on, and off again after each round; the switches of processor, memory and panel read the same before and after (`2b 50 10`).
- **The CE147 answers** at 3C, takes all commands, and its preview runs 0.5 s (640x480) or 0.7 s (720p) after the command. With the 0.7 s it needs to wake up, the first picture is there about 1.5 s after power on.
- **The pictures**: 45 in 1.5 s, one every 31 to 34 ms, so 30 per second; no overflow in the capture unit. 720p scaled to 640x480 runs as fast. The interrupt of FIMC0 is bit 5 of VIC2, as expected.
- **What is on them**: the small pictures show a real scene, a lit screen in a dark room, sharp, upright and in the same place in all of them. The colour bars of the capture unit come out right too.
- **Not checked**: whether blue and red are in the right order (the scene was one blue screen), focus, bright light, long running, the front camera. iOS does not know about the camera yet.
- **Next**: step 2 of D-093, the service `AppleH3CamIn`, in QEMU with a drawn picture.

## 2026-12-25 — Camera, steps 2 and 3: the service for iOS (booters 0198, 0199, 0200; 0200 not run on the phone yet)
- **New** (patch 0031, `galaxys_camera=2`): the service `AppleH3CamIn` for the camera plug-in of iOS, joined with the real camera on the phone and with a drawn picture in QEMU (or with bit 2, value 4);
  IOSurfaces in the formats of cameras (two planes) and with values; the entry `arm-io/isp` with `camera-rear` in the device tree, without which the Camera application does not even ask.
- **Phone run 0198** (`56a1fd1d…`): only the closed iris. iOS opened the service, set it up and closed it again, about ten times in 3 s; the camera was never switched on. **Cause**: the media server also needs
  `AppleM2ScalerCSCDriver`, the unit that makes the picture of the preview out of the one of the camera.
- **New for that**: this service too. It scales, turns and converts on the processor. It is there for `mediaserverd` only, so nothing else of iOS changes its way of drawing.
- **Phone run 0199** (`21ffae1d…`, `docs/hw/logs/phone-ios6-0199-camera.log`): the iris again, but iOS switches the camera on and it runs 0.7 s after the command. No panic. Then iOS gave up without asking for a
  picture, for two reasons, the same as in QEMU: seven surfaces of 2592x1936 (7.5 MB each) fill the 64 MB we have for surfaces, and we refused one in the format `bgg4` (what the sensor says, before any processing).
- **Changed for 0200**: `bgg4` surfaces are given (only memory: nothing is written into them, and the scaler refuses them). The size of a photograph is in a file of iOS, `AVCaptureSession.plist`; whoever reads it gets
  640x480 instead of 2592x1936 from the kernel, which is what our camera delivers. The card is not touched. Photographs therefore have 640x480 for now.
- **Checked on the host**: new `planar-test` (4419 checks: layout as the library of iOS reads it, copies, the scaler against a plain model). All 22 programs pass.
- **Ran in QEMU**, two runs of 280 s without a panic. In one the Camera application got 30 drawn pictures in about 2 s and the scaler made pictures of 640x852 of them; one took 0.15 s there. The other run ended before
  the camera was opened. What the screen showed was not looked at.
- **Built** for the phone: `51b3173a…`, arguments as 0196 plus `galaxys_camera=2`.
- **Not known**: whether the picture is on the screen, how fast the scaler is on the phone, the order of blue and red, the direction of the picture, whether a photograph can be taken.
- **Next**: phone run 0200, the Camera application.

## 2026-12-25 — Phone run 0200: the Camera application shows the picture, much too slowly
- **Ran on the phone** (`docs/hw/logs/phone-ios6-0200-camera.log`), booter `51b3173a…`. **Seen by the owner**: the picture of the camera at the back, the right way up. It came late, jerked, and from time to time it
  trembled and moved to the side although the phone was held still. After leaving the application and opening it again the phone seemed to hang. No panic.
- **Slow**: the scaler needed 73 to 88 ms for each picture of 640x852, so 7 to 10 pictures of the 30 per second got through. It went the general way, point by point, with the quarter turn that the preview needs.
- **The hang**: the kernel went on, and the camera gave its 30 pictures per second to the end of the log. But the thread of the media server that waits for the scaler has a high fixed priority and kept the processor:
  50 to 66 threads stood in the queue, and the interface was "ready and not run" for 150 ms at a time. Leaving the application the first time took 9 s from the button; the second time the button had no effect within
  60 s. So starved, not stuck; that it is only this is likely, not proven.
- **The trembling**: one fault found that fits. CoreVideo asks `IOSurfaceIsInUse()` before it takes a buffer again, and that reads word 3 of the control page, which we never wrote. So the scaler could write the next
  picture into the buffer that was being shown.

## 2026-12-25 — Camera: a faster preview, buffers in use are left alone (booter 0201, not run on the phone yet)
- **The scaler** (patch 0031) has a way of its own for a quarter turn between two 420 pictures: strips that fit into the first cache, equal lines copied. 7 times as fast on the PC (0.26 instead of 1.85 ms).
- **15 pictures per second**, as iOS asks for in its call, instead of the camera's 30. `galaxys_camera` bit 3 (value 8) gives all 30.
- **The number of users of a surface** is kept: methods 17 and 18, once for each program, taken back when the program gives the surface up or ends.
- **Measured in the log**, numbers only: time per copy, age of a picture when it is ready, order of the pictures, a source written or a target in use during the copy, time in the texture copies of the GL plug-in, and by how
  much a picture has moved as a whole against the one before, in the surfaces that iOS gets. That tells whether a jump comes from the camera or from later.
- **Checked on the host**: `planar-test`, 4562 checks (the quick way point by point against the definition; the shift of a moved picture). All 22 programs pass.
- **Built** for the phone: `e44be46c…`, arguments as 0200.
- **Ran in QEMU**, twice, without a panic: the Camera application got drawn pictures, one run made 300 copies, none out of order. QEMU has no GPU.

## 2026-12-25 — Phone run 0201: the preview goes round between old pictures
- **Ran on the phone** (`docs/hw/logs/phone-ios6-0201-camera.log`), booter `e44be46c…`. **Seen by the owner** (a video): with the phone held still the preview changes several times a second between the picture of now and one
  from before, taken when the phone pointed somewhere else.
- **Better**: 8 ms for a copy instead of 73 to 88, 434 copies for 435 pictures, none out of order, 16 ms from the picture to the finished copy. The home button closed the application within 3 s.
- **The cause**: the four surfaces of the preview were copied into textures when iOS handed them over, and it does that once. On an iPhone the texture is the memory of the surface. The log shows it: 32 textures loaded at frame
  800 of the display and still 32 at frame 1100, while 15 pictures per second came in. So the display went round between four pictures that never changed. The "trembling" of run 0200 was most likely the same.

## 2026-12-25 — Camera: the GPU reads the preview where it is (booter 0202, not run on the phone yet)
- **The GL driver takes pictures of 8 and of two times 8 bits in place** (`patches/sgx/gl-0002-video-planes.patch`), as it did with those of 16 and 32 bits, and the plug-in hands them over (`surface_format()` in
  `userland/gleng/gx_eagl.c`). The preview fits: rows of 640 bytes, both parts start at a multiple of 64 bytes, and memory is written through, so the GPU sees what the processor wrote. The copy into textures is gone too.
- Masks of 8 bits and rows of odd length are copied as before.
- **Checked on the host**: all 22 programs pass, none of them reaches the GPU. **Built** for the phone: `e77ed84b…`, arguments as before.
- **Next**: the quarter turn (8 ms of the processor for each picture) goes to the GPU as well. The transfer queue with which the kernel scales the frames for the panel can turn a picture by itself.

## 2026-12-25 — Phone run 0202: the preview is right; taking a photograph stops the camera
- **Ran on the phone** (`docs/hw/logs/phone-ios6-0202-camera.log`), booter `e77ed84b…`. **Seen by the owner**: the preview seems to work. No panic.
- **The fix of 0202 holds**: the GPU reads the surfaces where they are (`format 0x1909` and `0x190a`), no more copies into textures. In the second session 653 copies of 8.0 ms each, ready 15 ms after the picture, none out
  of order, none left out.
- **New fault**: with a photograph at 66 s the preview stopped, and opening the Camera again did not help. At 97 s the media server killed itself, a new one started, and the camera worked again.
- **The cause**, from the back trace of the media server and the code of Celestial: a photograph asks whether the JPEG encoder takes 420 pictures. Without the service `AppleJPEGDriver`, `__initalizeService()` calls
  `pthread_once()` for itself out of itself and waits for ever. With the service there it does not.
- The look back at the photograph (420 to BGRA, 512x384) took 845 ms in the scaler.

## 2026-12-25 — Camera: the GPU turns the preview, and our own maker of JPEG files (booter 0203)
- **The quarter turn on the GPU** (`GalaxySSGXTQ.c`, `GalaxySScaler.cpp`): two transfers per picture, with a transfer context of its own. At the first picture both turns are tried with a picture of slopes and compared with what
  the processor makes of it; only if they agree does the GPU do the work. If it fails later, the processor goes on. `galaxys_camera` bit 4 (value 16): always the processor.
- **`AppleJPEGDriver`** (`GalaxySJpeg.cpp`, `galaxys_jpeg.h`): baseline JPEG, 4:2:0, on the processor, from all the picture formats of the camera and from a part of a picture. Reading files is refused; ImageIO then does it by itself.
- **The look back** has a quick way (420f to BGRA).
- **Checked on the host**: new `jpeg-test` (301 checks: every file is read again by a reader written after the standard; 61 files were read by libjpeg too), `planar-test` 4590 checks. All 23 programs pass.
- **Built** for the phone: `518398fb…`.

## 2026-12-25 — Phone run 0203: the GPU turns the pictures; a photograph gets one step further
- **Ran on the phone** (`docs/hw/logs/phone-ios6-0203-camera.log`), booter `518398fb…`. No panic.
- **The GPU passed the test at the first try**: 0 of 823296 bytes wrong for both turns, with the filter between the points. It turned all 710 pictures; the processor needs 0.37 ms for each instead of 8 (7.1 ms from asking to the
  finished picture, most of it waiting without work).
- **Seen by the owner**: the camera hangs when a photograph is taken. This time the media server did not stop: pictures kept coming, and leaving the application worked. Celestial asked for a surface with nothing but a number of
  bytes (204800, format `JPEG`) for the file, and we refused it because it had no width and height.

## 2026-12-25 — Camera: surfaces that are only memory (booter 0204, not run on the phone yet)
- A surface with a number of bytes and no size is given now (`gpl_memory()`); the scaler and the maker of files refuse it as a picture.
- **Checked on the host**: `planar-test` 4599 checks, all 23 programs pass. **Built** for the phone: `b3fad326…`, arguments as before.
- **Not known**: whether the photograph is made and saved; focus; photographs in full size; the front camera.

## 2026-12-25 — Phone run 0204: the camera takes photographs
- **Ran on the phone** (`docs/hw/logs/phone-ios6-0204-camera.log`), booter `b3fad326…`. **The owner**: it works. No panic, the media server ran through.
- **Two photographs** of 640x480: files of 97822 and 99427 bytes, taken over by `assetsd`; the application then read one of them again. The camera was closed and opened again between them.
- **The GPU** passed its test again (0 bytes wrong) and turned all 465 pictures of the preview, 0.39 ms of the processor for each.
- **Slow places**: making the file took 803 ms the first time and 179 ms the second, the look back 94 and 208 ms. The same code needs far less by its work, so most of that is probably waiting for the processor; not measured.
- **QEMU**, one run with the volume button as the shutter: no photograph there, and the media server was killed three times. The reason was not looked into; the phone does not show it.
- **Not done**: focus, photographs in full size, the front camera, video. The order of blue and red was not asked about.
- **Next**: these, or the slow places first.

## 2026-12-26 — Camera: focus, and photographs in full size (booter 0205, not run on the phone yet)
- **Focus** (`galaxys_photo.h`): iOS names a window and says "now" (methods 21 and 11); the chip searches by itself, in the middle or around that point, and is asked once per picture how far it is. The answer goes back in
  the facts about the pictures. In run 0204 iOS asked again every two seconds because nothing ever answered.
- **Photographs in full size**: the chip takes them (2560x1920), makes the JPEG file and sends it through the capture unit into memory. iOS goes on believing in 640x480 and gets the last picture of the preview meanwhile. If a
  step fails, the file is made of the small picture as before. The reasons are in D-093.
- **Checked on the host**: new `photo-test` (40 checks: the lens against a model of the chip, files with the parts of a real camera, cut off and broken ones). All 24 programs pass.
- **Ran in QEMU** with a drawn picture of 2560x1920 (no real camera there, and no search for the focus: iOS did not ask for one): Celestial asked for 204800 bytes, got memory of 2560000 and took files of 83 to 86 KB in full size,
  in both runs. The preview stood still for 1.2 s. No panic, the media server ran through. The first presses of the button did nothing, so slow is the emulator. The runs ended before the application had read a file again.
- **Built** for the phone: `25203bc9…`, arguments as before; it is on the card.
- **Not known**: everything about the real chip, that is the search for the focus, the photograph, its file, and whether the preview comes back.
- **Next**: the phone run; then the front camera.

## 2026-12-26 — Phone run 0205: the lens works, the photograph in full size does not come
- **Ran on the phone** (`docs/hw/logs/phone-ios6-0205-camera.log`), booter `25203bc9…`. No panic.
- **The lens**: 12 searches, 9 of them "sharp" after 0.7 to 0.8 s (two took 3 s), one of them at the point that the owner touched. Three ended with the state 4 after a tenth of a second.
- **Seen by the owner**: the focus jumps all the time. The log agrees: iOS begins the next search as soon as one has ended. The reason, from the code of Celestial: it remembers the sharpness only from a picture that says "the
  lens is stable" (byte 194), and we never said so. Without that number every picture looks like another one.
- **The photograph**: the chip took all commands, but the state for "the file is ready" stayed at 7 for 3 s. We went back to the small picture as planned; the file was saved and read again. When the camera was closed the chip did not stop
  its preview any more. Likely reason: we chose "the file gets EXIF with a place" and never told the chip any of it. Not proven.

## 2026-12-26 — Camera: the focus comes to rest, a second try at the photograph (booter 0206, not run on the phone yet)
- **Focus**: iOS now gets "stable" and a number for the sharpness, made from the middle of the picture (`galaxys_photo_scene.h`). It stays the same until the picture has really become another one for five pictures in a row, much
  sharper, softer, brighter or darker. The state 4 has to last for a second before it counts as "not found".
- **The photograph**: the chip is told everything that Samsung's driver tells. The log now has every change of the chip's state with its time. If a photograph fails, the chip is switched off and on, and the next photograph tries the next of
  five ways; the first that works stays.
- **Checked on the host**: `photo-test`, now also with a model of how iOS decides: no new search over noise and a shaking hand, exactly one after each real change. All 24 programs pass. **Built** for the phone: `f58ae95f…`.
- **Next**: the phone run, with about five photographs.

## 2026-12-26 — Phone run 0206: the focus rests more, the photograph still does not come
- **Ran on the phone** (`docs/hw/logs/phone-ios6-0206-camera.log`), booter `f58ae95f…`. No panic.
- **The lens**: 18 searches in 80 s, 16 sharp, 2 not found; before it was one a second. Six times the log says that the picture had become another one. But some searches still followed right after another without that.
- **Why** (read out of Celestial): iOS remembers the sharpness together with the place of the lens, and only if the place is another one than before. We always gave the same place.
- **The photograph**: four ways, four times the same. After "take the picture" (0x74) the state of the chip never leaves 0, not even in 1.5 s; after "make the file" (0x8F) it is 7 and stays so for 4 s. So probably the chip never
  takes the picture and has nothing to make a file of. Two other drivers for chips of this family have the same order of commands as ours; the power, the clock and the order of switching on are the same as Samsung's, too.
- **The owner** hears a click while a photograph is taken. There are two things that can click: iOS plays the sound of its shutter (the log shows it), and our switching off and on after a failed photograph lets the lens drop.

## 2026-12-26 — Camera: the chip can be spoken to from the computer (booter 0207, not run on the phone yet)
- **Port 5141 at the cable** (`galaxys_camera` bit 64, `tools/galaxys-usb.py camera`): commands for the chip of the camera, one a line, while iOS does not use the camera. So orders of commands can be tried without a new booter for each.
- **Focus**: the place of the lens that iOS is told changes with every search. The log says when each search came and what iOS had been told.
- **The lens** is let down gently before the power goes (Samsung's mode 8).
- This booter takes photographs of 640x480 as in 0204 (`galaxys_camera=98`), until the way for the large one is known.
- **Checked on the host**: `photo-test` with 54 checks, all 24 programs pass. **Built** for the phone: `d5b54338…`.
- **Next**: the phone at the cable, and trials.

## 2026-12-26 — Phone run 0207: the chip of the camera makes a photograph of 2560x1920
- **Ran on the phone** (`docs/hw/logs/phone-ios6-0207-camera.log`), booter `d5b54338…`, with commands from the computer over port 5141. No panic.
- **The photograph**: we had stopped the preview of the chip first. Samsung only stops the capture unit of the phone; the chip goes on. With the preview running "take" (0x74) works: 0.47 s to take, 0.25 s to make the file, 0.13 s to
  send it, 0.69 s until the preview runs again. Five photographs in a row came. One file was fetched to the computer and decodes: 2560x1920, black, since the phone lay on its back. The states of 0x6C: 8 preview, 1 takes, 6 makes the file,
  0 done, 7 waits for a picture that never comes.
- **While the lens moves** the chip answers "take" and "lens down" but does neither. After "stop" (0x35) the lens needs about 60 ms.
- **The click**: the owner heard it when the camera was left with the picture out of focus. The log agrees: "the lens does not go down" twice, both times in the middle of a search. With the wait after "stop" the lens went down
  three times out of three, in 80 ms.
- **The focus**: each start of the camera now has two searches one after the other, then the lens rests until a touch. The log never said "another picture" in this run.
- The first try to connect failed: Windows saw the phone, Apple's service did not. After the cable was put in again it worked. Cause not known.

## 2026-12-26 — Camera: photographs in full size as tried out (booter 0208, not run on the phone yet)
- The driver now takes the photograph in that order, waits for the lens to rest, and tries again if the chip did not begin. The five ways of 0206 are gone. The lens goes down gently in the middle of a search too.
- **Checked**: the file from the phone goes through our code for files and still decodes, 160842 bytes. All 24 programs on the host pass. **Built** for the phone: `3d09314f…`.
- **Next**: photographs of something bright, taken by iOS: saved, opened, turned the right way; the click; does the lens search again when the camera looks at something at another distance?

## 2026-12-26 — Phone run 0208: photographs in full size out of iOS
- **Ran on the phone** (`docs/hw/logs/phone-ios6-0208-camera.log`), booter `3d09314f…`. No panic.
- **Photographs**: four of four came, 2560x1920, 1.4 MB each; iOS stored them and read them again. From the button until the preview runs again: 1.4 s. The owner finds the pictures fine, a little soft, as the glass over the lens of this phone is scratched and dull.
- **Focus**: 21 searches in 72 s, all ended sharp. The camera noticed another picture 7 times and searched again without a touch, which had not been seen in 0207.
- **What is not right**: iOS often wants the next search 0.2 s after the last one, up to three times more, though we tell it that the picture is the same. Why is not found: the numbers we give should lie inside of what iOS accepts.
- **The click**: the owner did not hear it any more. In the log the camera was left only once, while the lens rested, so leaving in the middle of a search is proven by the trials over the cable only.

## 2026-12-26 — Camera: the lens does not search twice for the same picture (booter 0209, not run on the phone yet)
- For 3 s after a search the lens stays where it is when iOS wants another one, unless a finger pointed somewhere or the picture became another one. iOS is told for five pictures that the lens moves, so that it gets its answer.
- **Checked**: all 24 programs on the host pass. **Built** for the phone: `b07d5be9…`, written to the card. A run in the emulator was still going on when this was written.
- **The owner's decision**: the camera works, that is enough for now. Left for later: the front camera, video, 30 pictures per second, why iOS wants the second search, and to see on the phone that 0209 still searches by itself when
  it should. The port for commands to the chip (bit 64 of `galaxys_camera`) is still open in 0209; close it in a normal booter.

## 2026-12-26 — The modem no longer takes the card away from iOS; a booter without the debugging (0210, not run on the phone yet)
- The run of 0209 in the emulator has ended meanwhile: photographs taken in both runs, no panic.
- **Found in the log of phone run 0208**: nothing at all is written between 11.5 s and 16.1 s of the start, which is when the program of the modem goes from the card into its memory (6.2 s for 10 MB, about 1.6 MB/s; the card gives 19).
  SpringBoard was started at 12.3 to 15.3 s in four runs without the modem or with a late one (0155, 0163, 0181, 0183), and at 17.0 to 21.3 s in five with it (0190, 0191, 0196, 0204, 0208). The FAT32 partition has clusters of one sector, and our
  code read the table once for each of the 20480 clusters.
- **Changed** (D-094): one sector of the table is kept, so 161 reads instead of 20480; the card is free for a moment after every 128 KB; the program is copied without waiting for each word. The log says how long reading and copying take.
- **The debugging is off** in the arguments of the booter: `galaxys_diag`, the messages of BTServer (`galaxys_bt` bit 8), CommCenter's log (`galaxys_modem` bit 16), the port of the camera (`galaxys_camera` bit 64). For one run
  `galaxys_bootprof=45` is on: it shows what the rest of the start is spent on.
- **Checked**: 25 programs on the host, among them the new `fat-test` (files laid out by chance) and `sd-test` (the driver itself reads a file in pieces, with an error on the way too). **Built** for the phone: `fbb43ed2…`.
- **Next**: phone run 0210: start time, does the modem still enter its network; then a night of sleep and an hour at 1 GHz.

## 2026-12-26 — Phone run 0210: SpringBoard starts eight seconds earlier, the first picture five
- **Ran on the phone** (`docs/hw/logs/phone-ios6-0210-start.log`), booter `fbb43ed2…`. No panic.
- **The start**: the modem has its program after 3.7 s instead of 6.2. SpringBoard was started at 12.2 s (20.7 in 0208), the first picture came at 32.1 s (37.5 in 0208; 30.5 to 41.3 in other runs).
- **Where the time goes**, 5 to 45 s: the processor is busy nearly all the time. Of the kernel's own work the unpacking of compressed files is the largest piece (2.0 s in `inflate_fast`, 3.8 s with all that belongs to it), then copying, page
  faults and the change of threads. `cc_fips_test` takes 1.65 s during which launchd starts nothing. After that some sixty services start within two seconds.
- **The camera** (the change of 0209): six searches, all sharp, and six times the lens stayed where it was. A photograph of 2560x1920 in 1.4 s.

## 2026-12-26 — What was slow on this phone, first round (booter 0212, not run on the phone yet)
- The owner asked for a look at the whole port: its base was written for another phone. D-096 has the list, what was done, and what was not.
- **A fault found on the way**: every page is mapped as "global", but a changed page of a program was taken out of the TLB by the number of its address space, which leaves global entries alone. An old entry could live on until the next change of
  the process. Now it goes by its address.
- **Changed**: blocks of compressed files stay in memory for a while, a new `inflate_fast`, TLB by single pages, the kernel's program in pages of 64 KB, no `cc_fips_test`, nineteen services wait for the first picture, one line of text on the screen
  instead of all of them, no needless cleaning of the cache before the card is read, faster copying (`bcopy`, the modem's program). lockdownd, securityd and launchd have a floor for their priority (D-095).
- **Checked on the host**: 26 programs, all good. New is `unpack-test`: the kernel's zlib against that of the computer, with broken data too, and the kept blocks with eight threads. `sd-test` now wants the cleaning of the cache after
  each read, and the one before only without the speed-up.
- **Ran in QEMU**, with and without the speed-ups, no panic: 99 pages of 64 KB for a program of 6456 KB; of 2001 questions for compressed files 813 were answered from memory; the services waited and then went on one by one. How much faster
  the phone is cannot be seen there.
- **Built** for the phone: `9791083f…`, written to the card.
- **Next**: phone run 0212: SpringBoard and the first picture against 12.2 s and 32.1 s. The log also has a measurement of small writes with write-through and write-back memory, for the next decision.

## 2026-12-26 — Phone run 0212: everything runs earlier, but the first picture comes later
- **Ran on the phone** (`docs/hw/logs/phone-ios6-0212-start.log`), booter `9791083f…`. No panic. The first picture at 35.8 s, after 32.1 s in 0210.
- **Better**: launchd's services start at 4.8 s instead of 7.4 (no `cc_fips_test`), SpringBoard for the first time at 9.7 s instead of 12.2, the modem has its program after 2.5 s instead of 3.7. 106 pages of 64 KB for the kernel.
- **Worse, our own fault**: `misd` was among the services that wait. SpringBoard asks it (`com.apple.MobileInternetSharing`) whether the network is shared, and stood in that question from 17.7 to 30.6 s, with the processor 70 to 90 % idle.
- **Worse, by chance**: SpringBoard was there so early that backboardd took it for one left over from before, and stopped it (10.1 s). launchd waits for 5 s before it starts it again: 15.2 s.
- **Memory, write-through and write-back**: 16384 words here and there 407 and 82 us, 16384 counters 794 and 246 us, calls the same; but copying within 1 MB 712 and 1213 us. So write-back is no gain for everything.

## 2026-12-26 — The two waits are gone (booter 0213, not run on the phone yet)
- The list of the services that wait has twelve names instead of nineteen: none that SpringBoard or backboardd name. If the processor is idle, all of them go at once, not one every 0.7 s.
- The first backboardd after the start leaves a SpringBoard that is already there alone (a change in its memory, as for other programs; D-096).
- The measurement of the memory has a third way: write-back that does not fetch a line for a write.
- **Checked**: 26 programs on the host. **Ran in QEMU** up to the first picture, no panic; there backboardd is first, so the case of the phone is not proven. **Built** for the phone: `5f326f67…`.
- **Next**: phone run 0213. Without the two waits the first picture should come at about 18 to 20 s.

## 2026-12-26 — The GPU driver: less work for each frame, OpenGL ES 1.1, missing functions (booter 0214, not run on the phone yet)
- The owner asked for the same kind of look at the GPU driver, and for a driver that is as complete as possible. D-097 has the decisions, `docs/hw/gpu-gles.md` the details.
- **Looked at first**: the profile of backboardd in phone run 0207 and all phone logs. Only backboardd, Safari and Maps have ever used the GPU, and none has called a function that is missing. So the speed is what can be noticed;
  OpenGL ES 1.1 and the new functions are for programs from outside.
- **Changed, speed**: the driver writes down what it draws into, instead of a search through all surfaces after each frame; the kernel no longer measures its stack, clears 4 KB and searches a list at every call; no asserts and traces; errors
  are asked for once a frame; light mutexes; vertices copied with NEON.
- **New**: IMG's driver for OpenGL ES 1.1 beside the one for 2.0 (208 objects, 1.9 MB instead of 1.5), fences, sync objects, occlusion queries, texture storage, buffer ranges, framebuffer objects with samples. They are not named in the
  extension string yet.
- **Checked on the host**: 27 programs, all good. New is `gl-lock-test`: the mutexes and the list with threads that get in each other's way.
- **Ran in QEMU**: five runs up to the first picture, no panic. The two with the last version show frames going through; in one of them the tests of the plugin ran to their end, OpenGL ES 1.1 too, without a GL error. **QEMU has no GPU: nothing was
  drawn, and every comparison of points failed there as it must.** Whether 1.1 and the samples draw what they should, and how much faster a frame is, only the phone can say.
- **Not explained**: in the first of the five runs backboardd ended with signal 4 in iOS's plugin for the light sensor, before our plugin was loaded, and was started again. The address holds a good Thumb instruction, but the processor was in ARM
  mode. It did not come back in the four other runs. If a phone log shows it, look at the ways back from the kernel after a VFP trap.
- **Built** for the phone: `30791a90…`, with `galaxys_gl=6165`, so the tests of the plugin run once at the start.
- **Next**: phone run 0213 or straight 0214, which contains it: the start, "gl test ES 2.0" and "ES 1.1" PASSED, the lines "N calls in M ms", processor time of backboardd per frame against 5.9 to 7.3 ms.

## 2026-12-26 — Phone run 0213: the first picture at 24.1 s, eleven seconds earlier than in 0212
- **Ran on the phone** (`docs/hw/logs/phone-ios6-0213-start.log`), booter `5f326f67…`, 155 s, then switched off properly. No panic, no crash of backboardd.
- **The start**: SpringBoard starts at 9.4 s and only once; the first picture comes at 24.1 s (35.8 in 0212, 32.1 in 0210). The estimate was 18 to 20 s. The twelve services waited and went on between 27 and 32 s.
- **What is left before the picture**: from 5 s on the processor has hardly anything to spare. 1.1 s of lockdownd are arithmetic in `libcorecrypto` (5 to 10 s); SpringBoard's main thread stands still for 3.3 s between 10 and 15 s and 1.3 s
  between 15 and 20 s, about half of it for pages from the card; `inflate_fast` takes 1.0 s from 5 to 25 s.
- **Memory**: the third way, write-back that does not fetch a line for a write, is the best of the three for clearing 1 MB (524 us, 701 with write-through), and still slower for copying (945 and 700 us) and blending (3725 and 3249 us).
  Small writes gain most, as before (407 and 82 us).
- Booter 0214 is on the card now.
- **Next**: phone run 0214.

## 2026-12-26 — Phone runs 0214 and 0215: vertices from the wrong place, repaired; the GPU driver passes its tests on the phone
- **0214** (`docs/hw/logs/phone-ios6-0214-gl.log`), booter `30791a90…`: the tests of the plugin passed, but the interface was a heap of wrong triangles, and at 29.2 s backboardd ended with signal 10 in `DrawVertexArray`.
- **Cause, our own fault**: the NEON copies of vertices in `gl-0003` multiplied the stride by four. The driver gives it in bytes. So every vertex but the first of each call came from somewhere else, at times from behind the end of the memory.
- **Why no test saw it**: these copies are only used when there is something between the vertices, as iOS has it. The vertices of all our tests followed each other directly, and QEMU draws nothing.
- **Now** (0215): the stride as it is. The plugin compares all copies of vertices with a plain loop, 19640 cases of size, stride and count; that needs no GPU, so QEMU checks it too. The picture with samples is drawn from vertices with something in between.
- **0215 ran on the phone** (`docs/hw/logs/phone-ios6-0215-gl.log`), booter `faa27e27…`: the owner says the picture is right again. All tests passed: copies, OpenGL ES 2.0, framebuffer objects with samples, OpenGL ES 1.1. No panic, no crash. Maps used the
  GPU as before. First picture at 25.3 s, about half a second of it for the tests.
- **Speed**: the driver spends 111 to 199 ms in the kernel for 2000 calls, 0.7 to 1.8 % of the time that passed. After the first 200, a flush waits 85 to 139 us on average (244 to 262 us in run 0213, though other things were done there). **What a frame costs backboardd
  was not measured**: the lines about gestures need `galaxys_diag=2`.
- **Next**: `galaxys_gl=6160` (no tests at the start) and one run with `galaxys_diag=2` to compare with 5.9 to 7.3 ms; the names of the new extensions may now be reported, one at a time.

## 2026-12-26 — The touch panel without waiting; booter 0216, built, not run on the phone yet
- The owner asked for another look at the touch driver, because it seems greedy. It is: a timer 100 times a second for ever, 250 times with a finger down, and about 0.45 ms of waiting for every message of the chip (from the bus clock and the number of bytes, not measured).
- **Now** by interrupts, D-098: the panel, its I2C bus byte by byte, and the buttons. The timer is down to 10 looks a second and is the safety net.
- **Measured from now on**: with `galaxys_diag` the driver says after a touch, once it has 200 messages, how many messages, calls, bytes and reports there were and how long the processor was at it in the interrupts and in the thread. The same line comes with
  `galaxys_touchirq=0`, so both ways can be compared on the phone. Entering and leaving an interrupt is not in these numbers.
- **Checked**: `touch-bus-test`, a model of the controller and of the chip: messages of 1 to 16 bytes, no answer at every place, a transfer dropped at every byte, calls that come too early. 28 host tests, 0 failed. Built. The interrupts themselves have no
  test before the phone: QEMU has another touch driver.
- **Booter 0216** `076ca9ae91c963e342fbd418bce5e37580339db16b3600dd0c4d990bb9d6bc03`: `galaxys_gl=6160` (no GPU tests at the start), `galaxys_diag=2` (what a frame costs), without `galaxys_bootprof`.
- **Next**: phone run 0216. To see: touch with several fingers, the buttons, both after a sleep; the line `[galaxys-touch] interrupts:`; the cost of a frame against 5.9 to 7.3 ms.

## 2026-12-26 — Phone run 0216: the touch panel works by interrupts; what a frame costs
- **Ran on the phone** (`docs/hw/logs/phone-ios6-0216-touch.log`), booter `076ca9ae…`, 207 s, no panic. First picture at 24.5 s.
- **Touch**: 923 messages in 71 s, also with two fingers; none of the transfers failed, the driver never went back to polling. 8 times the timer was before the interrupt, of 797 calls. The processor was at it for 64 us a message in the interrupts and 60 us in the
  thread, entering and leaving not counted. Before, the wait for the bus alone was about 450 us (computed; no run with `galaxys_touchirq=0` was made). One transfer in three reads nothing: CHG is still low for a moment after the last message.
- **Buttons**: Home, nine times. **Not tried in this run**: power, volume, and everything after a sleep.
- **A frame** (41 gestures of 20 frames and more, weighted by frames): backboardd 5.8 ms, SpringBoard 3.1, others 6.0; 86 % of the frames came within 20 ms. Runs 0207 and 0208: backboardd 5.5 and 4.5 ms, 77 and 71 % within 20 ms. The gestures were not the same
  ones (camera and photos then, much of the home screen now), so this does not show that the GPU driver of 0214 made a frame cheaper for backboardd. The profile has no single place that stands out; the most is QuartzCore's own work.
- **Found on the way**: in the first minute after the start the processor is never idle in a gesture, and services take 7.3 ms a frame (launchd, MobileMail, atc, MobilePhone, syslogd, locationd). After the minute it is idle for 6.3 ms a frame. The two longest
  stops (428 and 362 ms, at 38 s) were of that kind: the interface was ready to run and was not let for 171 and 304 ms, while MobilePhone, apsd and others ran.
- **Next**: power, volume and sleep with the new driver; the services that push in front of the interface in the first minute.

## 2026-12-26 — A program that makes the card from an IPSW and uses all of it; not run on a real card yet
- The owner asked for it: 834 MiB for the data are too few on a card of 32 GB. `tools/cardmaker/` (D-099) has two ways: write a new card from the IPSW, or enlarge the data partition of a card in use without losing anything. Windows and Python are enough.
- **Checked on image files:**
  - The system image that the program decrypts and unpacks itself is byte for byte the one of `extract-rootfs.sh` (`162901b4…`).
  - A new card of 30.9 GB: data partition 29.4 GB, `fsck.hfsplus` finds nothing on both volumes, nor `fsck.vfat` on the first partition.
  - Enlarging, once with the image as built and once with one iOS had run from in QEMU and that was not unmounted: 172 blocks out of the journal, then all 322 files and folders are the same as before with their attributes, 29.1 GB free.
  - **Ran in QEMU**: iOS starts from both, a new and an enlarged image of 32 GB; its own `fsck_hfs` is content, the kernel sets up the journal, SpringBoard draws.
  - The part for Windows (writing without buffering, decryption by `bcrypt.dll`) on a file in the place of the disk: about 25 s for a new card, 1 s for enlarging. A card will take longer.
  - `cardmaker-test`, 58 checks with invented files, one of them a card where enlarging was cut short, also for a journal in both byte orders, around its end and damaged.
- **Found by these tests**: the checksum of the system image leaves out empty stretches; files with attributes need a mark in the catalog; the last block of a volume belongs to its second header.
- **Not tried**: finding, locking and writing a real card. Only the list of cards ran on one, and it shows no other disk.
- **Next**: the owner enlarges their card, with the copy of the data partition switched on.

## 2026-12-26 — What the phone tells iTunes; booter 0217, built, not run on the phone yet
- iTunes calls the phone an iPod touch and has "n/a" for the serial number. Asked over the usbmux of the lab, lockdownd gave chip 0x8900 and no board; the serial number, the model and the region were empty in the device tree.
- **Now** (patch `0035-identity`, D-100) the kernel sets them: a made-up serial number, `MC603`, `LL/A`, chip 0x8930, board 0.
- **Ran in QEMU**: lockdownd now says chip 0x8930, board 0. The serial number, the model and the region it gives only to a paired computer (`GetProhibited`), so these were not seen there; that libMobileGestalt reads them from the object the kernel writes them
  to is read from its code. That iTunes then shows an iPhone 4 is a guess: what it goes by is not known.
- **Booter 0217** `680656baec5fe66d565a14eaeab6446a925d481805a4eeb626c376027d0a166f`, boot arguments as 0216. 29 host tests, 0 failed.
- **Next**: phone run 0217 with iTunes; Settings, General, About shows the serial number and the model as well.

## 2026-12-29 — Phone run 0217: the data partition uses the whole card
- **The owner enlarged their card with `tools/cardmaker`**, the first time it wrote to a real one: the data partition went from 834 MiB to 29.4 GB (27.4 GiB), the copy of the old one was saved first. Windows shows the new size, and so does the kernel.
- **Ran on the phone** (`docs/hw/logs/phone-ios6-0217-card.log`, excerpt), booter `680656ba…`. `fsck_hfs` of iOS is content, the kernel sets up the journal anew as intended and mounts `/private/var` for writing; no error of the file system or the card, no panic, no crash.
  First picture at 24.1 s, as with the small partition (24.5 s in 0216).
- **The serial number** and the model are set by the kernel (`GTI90000A4S`, `MC603LL/A`). What Settings and iTunes show is not in the log.
- **Short run**: the log ends at 80 s, 27 s after the screen was switched off. Home and Power were pressed once each. The cable was not in, so **iTunes was not tried**; nor were volume and a sleep.
- **Next**: iTunes, volume, and touch and buttons after a sleep.

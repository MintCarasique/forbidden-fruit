# Build: environment, kernel, QEMU lab

Checked 2026-12-22 on Windows 11 + WSL2 Ubuntu 24.04 (root, Docker inside WSL).
All scripts run **from WSL** as root; working copies and builds live in `/root/galaxys-work`
(the native WSL FS: case sensitivity and speed; do not build XNU on `/mnt/d`).

From PowerShell/Git Bash call them like this (otherwise Git Bash mangles the paths):

```powershell
wsl -d Ubuntu-24.04 -- bash tools/fetch-sources.sh
```

## 1. External sources
`tools/fetch-sources.sh` clones darwin-on-arm (darwin-sdk, xnu, GenericBooter, DeviceTrees,
dtc-AppleDeviceTree, ramdisk, image3maker), HTC-Leo GenericBooter, u-boot-aries, xpwn, cctools-port
into `/root/galaxys-work/src`. Versions: `tools/docker/versions.txt`. The kernel tree is cloned by hand:
```powershell
git clone -b xnu/hd2-source https://github.com/Garysss123/xnu-hd2 references/xnu-hd2
git -C references/xnu-hd2 checkout 8137aa25
```

## 2. Toolchain (Docker image `galaxys-darwin-toolchain`)
`tools/build-toolchain-image.sh` builds `tools/docker/Dockerfile`: Ubuntu 14.04, clang-3.4,
darwin-sdk (cctools 895/ld64, mig, xcrun, image3maker), arm-none-eabi-gcc 4.8.
Quirks already handled in the Dockerfile:
- clang-3.4 in trusty installs `/usr/bin/clang` itself (symlinks break it);
- cctools ships ltmain.sh from libtool 2.4.6 → autotools are regenerated;
- cctools `as` looks for backends in `/usr/libexec/as/<arch>/as` → symlink;
- `DEVELOPER_DIR=/opt/Developer` is required; the SDK is called `DarwinARM` (not `iphoneos`).
- `cc`/`as` in the image PATH are the **Darwin cross tools**; build host tools with `CC=gcc` and a PATH without the toolchain.

## 3. Kernel
`tools/build-kernel.sh <hd2|doa> <debug|development|release> <machine>`; `FRESH=1` recreates the copy.
- `hd2`: all of `references/xnu-hd2` via `git archive` (no CRLF from the Windows clone) + exec bits
  from the darwin-on-arm/xnu reference + `patches/root/*.patch` (outside `xnu/`) + `patches/xnu/*.patch`.
- Output: `/root/galaxys-work/xnu-hd2/xnu/BUILD/obj/<CONFIG>_ARM_<MACHINE>/mach_kernel` (RELEASE, or DEBUG: D-044), log in
  `/root/galaxys-work/logs/`.

Builds (2026-12-19): `doa armpba8`, `hd2 armpba8`, `hd2 qsd8250_leo` (with diagnostic stubs).
`s5l8930x` from the hd2 tree does not build (nokextd barrier; not needed, our own target is done in M2).

## 4. QEMU lab
`tools/build-lab-booter.sh hd2`: RealView DeviceTree (dtc-AppleDeviceTree), Image3 `krnl/dtre/rdsk`
(darwin-on-arm ramdisk), GenericBooter (RealView) → `lab-hd2/GenericBooter/uImage`.
`tools/run-lab-qemu.sh hd2 120 [boot-args]`: `qemu-system-arm -machine realview-pb-a8 -m 512`,
serial console to `/root/galaxys-work/logs/qemu-hd2-last.log`.

## Patches to xnu-hd2 (why)
The first ones, needed for anything to build and boot. Every later patch says in its own header what it is for; the reasons are
in [DECISIONS.md](DECISIONS.md), the results in [JOURNAL.md](JOURNAL.md).

| Patch | What it fixes |
| --- | --- |
| `root/0001-nokextd-allow-lab-and-galaxys` | no-kextd mode allowed for ARMPBA8 and S5PV210_GALAXYS, not only LEO |
| `0001-iokit-storage-makefile` | the export has no Makefile for `iokit/IOKit/storage` |
| `0002-libkern-hd2-notice-as-comment` | the `# HTC HD2 ...` notice line breaks C/yacc |
| `0003-hd2-fix-cross-directory-includes` | 5 includes by bare name from other directories |
| `0004-hd2-complete-leo-source-lists` | HD2 files missing from `files.arm`; our own `leo_scanout_row.c`; no-op stubs for 5 unpublished diagnostics |
| `0005-decmpfs-builtin-zlib-types-3-4` | HFS+ zlib compression (types 3/4) in the kernel: without it not even `/sbin/launchd` can be read |
| `0006-pmap-ios6-commpage-alias` | read-only commpage at `0xffff1000` for iOS 6 dyld/Libc |
| `0007-trap-print-dyld-halt-message` | lab: dyld message (`r0`), user thread stack via `r7`, kernel prefetch abort dump before KDP |
| `0008-shared-region-lab-trace` | lab: shared cache map/slide results |
| `0009-galaxys-ios6-address-layout` | boot-arg `galaxys_ios6=1`: iOS 6 address layout under the `ios7lab_vmabi=1` ABI |
| `0010-arm-resume-after-kernel-bkpt` | after a `bkpt` in the kernel (`stack_snapshot`) continue with the next instruction, otherwise the system hangs waiting for a debugger; return from a kernel prefetch abort via `return_to_kernel` |
| `0011-pmap-saturate-wired-count` | workaround: pmap `wired_count` is clamped at zero instead of asserting (D-009) |
| `0012-galaxys-register-s5pv210-target` | machine config `S5PV210_GALAXYS`, inherits the ARMPBA8 ABI, excludes RealView (D-010) |
| `0013-galaxys-s5pv210-platform-expert` | Galaxy S platform: UART2, VIC0–3, PWM timers, U-Boot screen (sources in `work/galaxys/`) |
| `0014-galaxys-cp15-isb-barriers` | `isb` after CSSELR/CPACR for a real Cortex-A8 |

## 5. iOS 6.1.3 in QEMU (M3)
Needs the owner's IPSW in `local/ipsw/` and keys in `local/keys/` (The Apple Wiki, codename
BrightonMaps). All Apple content stays in `/root/galaxys-work/apple` (WSL, outside git).
```powershell
wsl -d Ubuntu-24.04 -- bash tools/build-ipsw-image.sh
wsl -d Ubuntu-24.04 -- bash tools/extract-rootfs.sh
wsl -d Ubuntu-24.04 -- bash tools/make-labroot.sh
wsl -d Ubuntu-24.04 -- bash tools/build-kernel.sh hd2 release armpba8
wsl -d Ubuntu-24.04 -- bash tools/build-lab-booter.sh hd2
```
Run (from WSL; copy the SD image before every run, the system writes to `/private/var`):
```
cp /root/galaxys-work/apple/labroot/sd-ios6.img /root/galaxys-work/apple/labroot/sd-run.img
SD=/root/galaxys-work/apple/labroot/sd-run.img bash tools/run-lab-qemu.sh hd2 300 \
  "rd=disk0s1 ios7lab_sdroot=1 ios7lab_vmabi=1 galaxys_ios6=1 debug=0x8 serial=3 -v"
```
- `tools/img3_lzss.py`: kernelcache decompression (xpwn breaks on the LZSS tail);
- `tools/hfs_tree_tar.py` + `hdutil untar`: moves `/private/var` with owners (xpwn `extractall`
  fails on compressed files and loses uid/gid); `tools/docker/xpwn-readlink.patch` adds `hfsplus readlink`.

### QEMU auto-stop
`tools/run-lab-qemu.sh` stops QEMU when `STOP_RE` appears in the log (default:
panic / waiting for the debugger / recursive abort), `STOP_DELAY` seconds later (default 3).
`SECS` is the upper limit. Example: give the system 4 minutes after the first stack snapshot:
`STOP_RE='bkpt handled by KDP|panic\(' STOP_DELAY=240 SECS=1200`.

## Kernel for the Galaxy S (M2)
```
wsl -d Ubuntu-24.04 -- bash tools/build-kernel.sh hd2 release s5pv210_galaxys
```
→ `/root/galaxys-work/xnu-hd2/xnu/BUILD/obj/RELEASE_ARM_S5PV210_GALAXYS/mach_kernel`.

### Changing the kernel patches
`patches/xnu/` holds one patch per subject. They are edited as commits of a git repository (in WSL, on the Linux file system):
```
bash tools/xnu-patches.sh import /root/xnu-patches   # xnu + one commit per patch
git commit --fixup=<commit> && git rebase -i --autosquash base
bash tools/xnu-patches.sh export /root/xnu-patches   # writes patches/xnu
bash tools/xnu-patches.sh check                      # import and export give the same files
```
What each change is for, and the old numbers used in code comments: [patch-notes.md](patch-notes.md).

## U-Boot and the booter for the phone (M0.5, M4)

```powershell
wsl -d Ubuntu-24.04 -- bash tools/build-uboot.sh
wsl -d Ubuntu-24.04 -- bash tools/build-booter.sh
```
- `build-uboot.sh`: the safe U-Boot aries (D-011) → `/root/galaxys-work/uboot/u-boot.bin`.
- `build-booter.sh`: after `build-kernel.sh hd2 release s5pv210_galaxys` (a DEBUG kernel needs `KCONF=DEBUG`); GenericBooter + `booter/` →
  `/root/galaxys-work/booter-galaxys/out/{booter.bin,booter-dry.bin}`. Variables: `RAMDISK=<file>`,
  `BOOTARGS="..."` (default `-v debug=0x8 serial=3 ios7lab_vmabi=1 galaxys_ios6=1 -galaxys-kprintf-fb`).
  The image must be ≤ 56 MiB (checked). Flashing and running: `docs/hw/uboot.md`.

## GPU (D-038, D-039, D-043)

Needs the PowerVR DDK 1.8 in `local/sgx/ddk`. It is not ours and not in git. Without it everything still builds, and iOS
draws with the CPU. With it, `build-kernel.sh` calls `sgx-prep.sh` (kernel part and microkernel) and `build-gleng.sh` (the GL plugin from
`userland/gleng/`) by itself.

## SD image and the booter for iOS

```powershell
wsl -d Ubuntu-24.04 -- bash tools/build-booter-sdcard.sh
wsl -d Ubuntu-24.04 -- bash tools/make-sdcard.sh local/flash/sdcard-ios6/card/galaxys/booter.bin
```
The image is written to the card once ([hw/uboot.md](hw/uboot.md)); after that only `galaxys/booter.bin` on its FAT partition is
replaced. The boot arguments for the GPU go into `GALAXYS_EXTRA_BOOTARGS="galaxys_gl=6160"`.

**Or the card itself, from the IPSW, under Windows** (D-099): `tools/cardmaker/cardmaker.py` needs Python 3.10 or newer and nothing else, no WSL and no Docker. It uses the whole card.
```powershell
python tools\cardmaker\cardmaker.py
```
A window with two choices; the same from the command line with `install` and `enlarge` (`--help`), also on an image file.
- **Enlarge** keeps iOS and the data and gives the data partition the rest of the card.
- **Install** erases the card. It takes the IPSW, the booter and the key of the system image, a file with `ROOTFS_KEY=` or its 72 digits; the key does not come with the program. The files of the first partition (modem, log) can be kept.

## Log of a run on the phone

The kernel writes its log to `galaxys-xnulog.bin` on the FAT partition while it runs (D-030):
```powershell
python tools/galaxys-xnulog.py F:\galaxys-xnulog.bin run.log
```

## Host tests

```powershell
wsl -d Ubuntu-24.04 -- bash tools/tests/run-all.sh
wsl -d Ubuntu-24.04 -- bash tools/tests/run-all.sh sound sd
wsl -d Ubuntu-24.04 -- bash tools/tests/charge-test.sh
```
`run-all.sh` runs all tests at the same time, or the named ones: air, bt, charge, compass, flip, light, mach-vm-wire, motion, panel-clock, sd,
small, sound, touch-panel, usb, usbmux, wifi. Each is also a script of its own, `<name>-test.sh`; what they share is in `lib.sh`.
With `XNU_TREE=<xnu tree>` they take the kernel files from that tree instead of the patches, to test a change before the export.

They take the code out of the patches. Battery, sound and panel run against models of the chips; the touch packets are checked by a
reader that follows them; the card driver runs in QEMU against its
Samsung SD host controller (machine `smdkc210`, needs clang-18, lld-18 and qemu-system-arm). No kernel tree and no phone needed.

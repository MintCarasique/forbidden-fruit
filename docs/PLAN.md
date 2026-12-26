# Plan: porting iOS 6.1.3 → Samsung Galaxy S (GT-I9000)

This document is written as a specification for an executor (a human or an agent) who did not take part
in the discussion. Rationale is in [DECISIONS.md](DECISIONS.md), chronology in [JOURNAL.md](JOURNAL.md),
working rules in [../AGENTS.md](../AGENTS.md). Revision: 2026-12-22.

**How to read it.** The milestones in section 2 are the original specification of 2026-12-19 and mostly done; where the work
went another way, the table at the start of section 2 names the decision that replaced them. Some files named in
the milestones were never needed and do not exist. What is open is in section 5.

Notation:
- **[AGENT]**: the executor at the computer can do it.
- **[HUMAN]**: needs the device owner's hands (flashing, buttons, cable, screen photo, microSD).
  The agent prepares instructions and commands, does not run them itself, and waits for a report.
- **[DECISION]**: a point where the agent stops, writes the options into DECISIONS.md and asks
  the owner.
- "Criterion": what must be shown (log, screenshot, hash) for the milestone to count as closed.
  Static checks do not count as running (the same rule as in xnu-hd2).

---

## 0. Context to know before starting

### 0.1 What is already known about the base tree `references/xnu-hd2`

- Branch `xnu/hd2-source` @ `8137aa25`, next to it the remote branch `origin/xnu/hd2-genericbooter` @ `36b5da2a`
  (files `BOOT-HANDOFF.md`, `AGENTS.md`). Upstream: `HTC-Leo-Revival-Project/xnu`
  (`d5c85d9b`, now 404) ← `darwin-on-arm/xnu` ← `winocm/xnu`.
- **Kernel version: Darwin 13.0.0** (`xnu/config/MasterVersion`). This is the iOS 6 line (iOS 6.x = Darwin 13,
  iOS 7 = Darwin 14). The HD2 author added adapters for the iOS 7 userland on top of it
  (`osfmk/arm/ios7_compat.h`, `#if BOARD_CONFIG_QSD8250_LEO` in `kern_sig.c`, `pthread_synch.c`,
  `commpage.c`, `kern_exec.c`, `mach_msg.c`, `IOService.cpp`, `IOUserClient.cpp` and others).
  For iOS 6 some of these adapters are probably **unnecessary or harmful**; see M2.4.
- `QSD8250_LEO` appears in 54 files in total (most: `osfmk/arm/trap.c` and `pmap.c` with 21 each,
  `IOService.cpp` 14, `sched_prim.c` 13, `mach_msg.c` 11, `IOUserClient.cpp` 11).
- Existing targets in `xnu/makedefs/MakeInc.def:123`: `S5L8920X S5L8922X S5L8930X ARMPBA8 ... QSD8250_LEO`.
  `xnu/machine_configuration` lists debug/development/release for `armpba8`, `s5l8930x` and others.
- **SoC code template: `xnu/pexpert/arm/pe_s5l8930x.c`** (Apple A4): the Samsung UART
  (`ULCON/UCON/UBRDIV/UFCON/UFSTAT/UTXH/URXH`) and 4 PL192 VICs, as on the S5PV210 (D-004).
  There is also `iokit/.../AppleARMPlatform/AppleS5L8930XIO.cpp` (the IOKit platform for the A4).
- **Lab target `ARMPBA8`** (QEMU `realview-pb-a8`): drivers `IOS7LabDisplay.cpp` (PL111),
  `IOS7LabPL181.cpp` (SD), `IOS7LabHIDTouch.cpp`, `IOS7LabPointer.cpp` (PS/2). The HD2 author debugged
  the userland on it before the hardware; we do the same (M3).
- **Kernel entry contract** (`osfmk/arm/locore.s`, `pexpert/pexpert/arm/boot.h`):
  - `r0` = physical address of `boot_args`; MMU off (or in an acceptable state, see `leo_handoff.h`).
  - `boot_args`: `Revision=1, Version=2`, `virtBase`, `physBase`, `memSize` (multiples of 1 MB),
    `topOfKernelData` (16 KB aligned; locore builds the TTB there), `Boot_Video{v_baseAddr, v_display,
    v_rowBytes, v_width, v_height, v_depth}`, `machineType`, `deviceTreeP` (a **virtual** address:
    `PA − physBase + virtBase`), `deviceTreeLength`, `CommandLine[256]`.
  - **One contiguous RAM region** (`physBase`+`memSize`).
  - locore hard-codes an identity map of the UART at `0x7f600000` (not our address!); needs an `#ifdef` for the S5PV210
    (`0xE2900000`, a 1 MB section).
  - The Leo path additionally requires a 128-byte `/chosen/ios7lab-leo-handoff` record
    (`leo_handoff.h`); **we do not copy it for our target**, we write our own simplified check.
  - Before the jump: `DSB; ICIALLU; BPIALL; DSB; ISB`, caches/MMU in a known state.
- Platform dispatcher: `gPESocDispatch.{uart_putc, uart_getc, uart_init, interrupt_init, timebase_init,
  handle_interrupt, get_timebase, timer_value, timer_enabled}`: exactly these functions are implemented by our
  `pe_s5pv210_galaxys.c`.

### 0.2 Build (from the darwin-on-arm wiki, the only documented path)

Source: <https://github.com/darwin-on-arm/wiki/wiki/Building-Darwin>.
- Linux host (Debian/Ubuntu), packages:
  `dpkg-dev devscripts debhelper clang-3.4 llvm-dev uuid-dev libssl-dev libblocksruntime-dev
  libc6-dev-i386 gcc-multilib build-essential flex tcsh bison automake autogen libtool gobjc
  libdb-dev u-boot-tools qemu-system-arm`.
- `git clone https://github.com/darwin-on-arm/darwin-sdk.git && cd darwin-sdk &&
  dpkg-buildpackage -uc -B && sudo dpkg -i ../darwin-sdk_*.deb` (cctools/ld64/MIG for Linux).
- The `arm-none-eabi-` toolchain is for the bootloader (GenericBooter), not for the kernel.
- Kernel: `cd xnu && make TARGET_CONFIGS="debug arm armpba8" NO_DTRACE_SYMS=YES`
  → `BUILD/obj/DEBUG_ARM_ARMPBA8/mach_kernel`.
- Tools: `darwin-on-arm/image3maker`, `darwin-on-arm/dtc-AppleDeviceTree`,
  `darwin-on-arm/DeviceTrees` (`make` → `RealView.devicetree`), `darwin-on-arm/ramdisk`,
  `darwin-on-arm/GenericBooter` (`make menuconfig; make CROSS_COMPILE=arm-none-eabi-`), fallback
  Image3 generator: `planetbeing/xpwn`.
- The owner's host is **Windows 11**. clang-3.4 exists in Ubuntu 14.04 (trusty): we use a Docker image
  `ubuntu:14.04` (or WSL2 + chroot). Recent clang versions do not work without changes (old XNU code).

### 0.3 Bootloader on the phone (U-Boot aries)

Source: <https://github.com/xc-racer99/u-boot-aries> (branch `v2018.09-aries`) and its wiki.
- Build: `export ARCH=arm CROSS_COMPILE=arm-linux-gnueabi-; make s5p_aries_defconfig; make -j8`.
- Install: `heimdall flash --KERNEL u-boot.bin` (replaces the Android kernel; IBL/PBL/SBL stay
  stock). **Never flash SPL with Heimdall/Odin: hard brick.**
- It can boot from OneNAND/MMC/SD, `extlinux/extlinux.conf` on vfat, and has `vidconsole` (that is,
  **U-Boot already initialises FIMD and the s6e63m0 panel**), console `ttySAC2,115200`, DRAM 464 MiB.
  It puts a Linux kernel at `0x32000000`, the FDT at `0x33000000`.
- Menu: Power+Home is the boot menu on the Galaxy S; Power+VolUp is recovery.
- The stock SBL does not disable the caches; U-Boot aries does not have this problem.

### 0.4 Hardware map (from `references/linux-s5pv210/*.dts*`; verify against the S5PV210 TRM)

| Block | Phys. address | Interrupt (VIC/number) | Comment |
| --- | --- | --- | --- |
| DRAM bank0 | `0x30000000` +80 MB | — | outside XNU: framebuffer, bootloader, DT, ramdisk |
| DRAM bank1+2 | `0x40000000` +384 MB | — | **contiguous** `0x40000000–0x57FFFFFF` → `physBase/memSize` |
| MFC carveouts | `0x43000000`, `0x51000000`, 32 MB each | — | only for the Linux MFC; XNU can ignore them |
| OneNAND (controller) | `0xB0600000` | — | 512 MB–1 GB: bootloaders, KERNEL, EFS/IMEI (stl3). Never write |
| CHIPID | `0xE0000000` | — | |
| Clock controller | `0xE0100000` | — | UART/PWM/SDHCI/FIMD/I²C gates |
| PMU syscon | `0xE0108000` | — | poweroff/reset |
| GPIO (pinctrl) | `0xE0200000` | — | GPJ0-5 = touch IRQ, GPH3_4 = microSD CD |
| SPI0/1 | `0xE1300000`/`0xE1400000` | — | the panel is **not** on them but on bit-banged GPIO |
| I²C0 / I²C2 / I²C1 | `0xE1800000` / `0xE1A00000` / `0xFAB00000` | I²C2: VIC1 #19 | MXT224 touch on **I²C2**, address `0x4a` |
| PWM timers | `0xE2500000` | VIC0 #21–25 | kernel timer (TCNT/TCMP); PWM1 is the vibration motor |
| System Timer | `0xE2600000` (per TRM; not in the mainline DTS) | VIC0 #26 (verify) | alternative to PWM |
| Watchdog | `0xE2700000` | | |
| RTC | `0xE2800000` | VIC0 #28/29 | |
| UART0–3 | `0xE2900000` + `0x400·n` | UART2: VIC1 #12 | **console: UART2 `0xE2900800`**, 115200 8N1 |
| SDHCI0 | `0xEB000000` | | built-in moviNAND 8/16 GB (non-removable): do not touch in the first stage |
| SDHCI1 | `0xEB100000` | | Wi-Fi BCM4329 |
| SDHCI2 | `0xEB200000` | VIC1 #28 | **microSD**, 4 bit, CD GPH3_4, power LDO5 |
| USB OTG (DWC2) | `0xEC000000` | VIC1 #24 | gadget; USBMux later |
| DMC0/1 | `0xF0000000`/`0xF1400000` | | memory controllers, do not touch |
| VIC0–3 | `0xF2000000` + `0x100000·n` | — | PL192, global number = 32·vic + n |
| G3D (SGX540) | `0xF3000000` (per the vendor kernel; verify) | VIC2 #?? | GPU, M8 |
| FIMD | `0xF8000000` | VIC2 #0 fifo, #1 vsync, #2 lcd_sys | 24-bit RGB (`lcd_data24`), `invert-vden`, `invert-vclk` |
| G2D | `0xFA000000` | | 2D accelerator, a candidate for compositing |

Peripherals on i2c-gpio (bit-bang): MAX8998 (PMIC), WM8994 (audio), BMA023, MAX17040, FSA9480 (USB switch),
GP2AP002, Cypress touch keys. s6e63m0 panel: SPI-gpio SCK MP04-1, MOSI MP04-3, CS MP01-1, reset MP05-5,
power LDO7 (vdd3) and LDO17 (vci).

---

## 1. Strategy

1. **First reproduce the reference in an emulator.** Build `ARMPBA8` from `xnu-hd2` and boot it in QEMU
   with the darwin-on-arm ramdisk. This checks the toolchain, Image3, DeviceTree and bootloader without hardware.
2. **iOS 6 userland in QEMU first.** The `IOS7Lab*` lab drivers already exist. This separates userland
   problems from hardware problems.
3. **In parallel, hardware from the screen up** (no UART jig, D-007). Our own `S5PV210_GALAXYS` target modelled on `pe_s5l8930x.c`,
   booting through U-Boot aries → our booter → XNU.
4. **Minimum new code for the first display:** inherit the framebuffer U-Boot already set up
   (as the HD2 inherits MDP DMA); our own FIMD/panel driver later.
5. **GPU: a separate investigation before trying SpringBoard** (M8). Without GL the iOS 6 UI may not come up.
6. Every milestone = an observable result + an entry in JOURNAL.md.

Dependency graph:

```
M1 (toolchain, ARMPBA8) ─┬─> M3 (iOS 6 in QEMU) ──────────────┐
                         └─> M2 (S5PV210 target, build) ──┐   │
M0.5 (hardware, U-Boot, debugging) ──> M4 (booter) ───────────┴─> M5 (console/timer/IRQ on the phone)
                                                              └─> M6 (display) ─> M7 (SD + rootfs) ─> M9 (touch, UI)
M8 (GPU investigation): in parallel with M5–M7, decision before M9
```

---

## 2. Milestones

| Milestone | State on 2026-12-22 |
| --- | --- |
| M0, M0.5 preparation, backup, U-Boot, debugging without UART | done (D-006, D-007, D-011) |
| M1 reproducible kernel build, QEMU | done; S5L8930X does not build and is not needed |
| M2 `S5PV210_GALAXYS` target | done (D-010) |
| M3 iOS 6.1.3 userland in QEMU | done, up to the Home screen (D-008, D-017) |
| M4 booter, M5 kernel on the phone | done (D-011, D-012) |
| M6 display | A and B done (D-015); C, our own panel initialisation, not started, the display runs as U-Boot leaves it |
| M7 microSD | done with PIO (D-013, D-014, D-037); DMA not done |
| M8 GPU | done for the system UI: our own SGX540 driver and GL plugin (D-038, D-039, D-041, D-043, D-046) |
| M9 touch, buttons, battery | done (D-025, D-026, D-042); several fingers built, D-051 |
| M9 sound | works on the phone: speaker, headphones, volume, jack told to iOS, ringtones to both outputs (D-047, run 0119) |
| M9 accelerometer | works on the phone (D-071, run 0154) |
| M9 USB | works on the phone (D-083, runs 0168 and 0169): usbmux, lockdownd, iTunes up to the activation, log over the cable |
| M9 Bluetooth | on the phone the chip, BTServer and the switch work, the phone is found by others, headphones pair, connect by themselves and play music (D-084, run 0179); sound of calls missing, pause from the headphones does not hold |
| M9 activation | lockdownd takes its own short circuit to Activated with Legacy-iOS-Kit's patch changed in memory (D-090); ran on the phone (0190) |
| M9 modem | on the phone it runs, iOS takes the PIN and keeps the network, with its strength and name; codes such as `*100#` work (D-088, D-089, run 0194); calls, messages, data missing, not to be tried with a SIM card in roaming |

### M0. Preparation: done (2026-12-19)
- [x] Goal, version, baseline; `references/`; PLAN/DECISIONS/JOURNAL; git at the root.

### M0.5. Hardware, safety and debugging without UART: [HUMAN] supported by [AGENT]
Goal: a phone with U-Boot aries, working debug channels **without a UART jig**, an EFS backup.

The owner has no UART jig (D-007). Debug channels, by priority:
- **Screen.** U-Boot aries switches the panel on itself; the booter and the kernel write into the inherited framebuffer:
  coloured checkpoint bars (like the Leo checkpoints 1..11) and the `initialize_screen` text console.
  The owner photographs the screen.
- **Log in RAM → microSD.** The kernel/booter write a text log into a fixed buffer in bank0
  (`0x34F00000`, 1 MB (D-011), magic + length). After a hang: reset (long Power / pulling the battery
  for 1–2 s) → in U-Boot the "dump log" menu item: `fatwrite mmc <n>:1 0x34F00000 xnulog.bin 0x100000`.
  Whether DRAM survives the reset is to be checked experimentally in M0.5.8 (otherwise, screen only).
- **U-Boot USB mass storage (`ums`)**: read/write the microSD from the PC without removing the card.
- **USB fastboot in U-Boot** (if `CONFIG_USB_FUNCTION_FASTBOOT` can be enabled with the Samsung OTG
  driver): `fastboot boot`/loading files into RAM from the PC.
- Later: CDC-ACM/USBMux in the kernel (M9.5). Optionally the owner may buy a UART jig
  (619 kΩ resistor + 3.3 V USB-UART): it would speed up M4–M5, but the plan does not depend on it.

There is no keyboard input in U-Boot (only a menu driven by the volume/Home/Power buttons), so every action in
U-Boot is a predefined menu item/script in our U-Boot build.

1. [AGENT] `docs/hw/device-check.md`: what the owner should check on the purchased phone
   (model GT-I9000 in "About phone" and under the battery, firmware version, whether it enters Download mode
   with Vol−+Home+Power, whether the screen/touch work, whether there is a microSD slot and a card ≤32 GB).
2. [AGENT] `docs/hw/backup.md`: EFS backup. Needs root on stock Android (CF-Root for the specific
   firmware version) or a custom recovery; `dd if=/dev/block/stl3 of=/sdcard/efs.img` (confirm the partition
   from `/proc/partitions` and `mount`), PIT (`heimdall download-pit --output i9000.pit`).
   Keep it outside git. Be honest: U-Boot is flashed only into KERNEL and does not touch EFS, but a phone without
   an IMEI backup is the owner's risk.
3. [HUMAN] Phone check and backup → hashes in `docs/hw/backup-hashes.txt`.
4. [AGENT] `tools/build-uboot.sh` (Docker): `xc-racer99/u-boot-aries@v2018.09-aries`,
   `s5p_aries_defconfig` + our fragment `tools/uboot/galaxys-xnu.config`: `CMD_GO`, `CMD_MD`, `CMD_FAT`,
   `FAT_WRITE`, `CMD_EXT4`, `CMD_BOOTM`, `CMD_USB_MASS_STORAGE`, fastboot if possible. A menu patch
   (`tools/uboot/patches/`): items "XNU boot", "XNU probe", "dump log", "USB mass storage".
   Record `CONFIG_SYS_TEXT_BASE` and the mmc number of the microSD.
5. [HUMAN] `heimdall flash --KERNEL u-boot.bin` (KERNEL only!), check the menu on the screen.
6. [AGENT+HUMAN] Item "XNU probe": a U-Boot script copies the FIMD and clock registers into RAM and writes them
   to SD: `cp.l 0xf8000000 0x34000000 0x100; fatwrite mmc 0:1 0x34000000 fimd.bin 0x400`,
   the same for `0xe0100000` (clock, 0x1000 bytes) → analysis in `docs/hw/fimd-inherit.md`
   (framebuffer address from VIDW00ADD0B0 `+0xA0`, BPPMODE from WINCON0 `+0x20`, VIDTCON0–2, stride).
7. [AGENT+HUMAN] `tools/hello-fb/` (arm-none-eabi, bare metal): fills the framebuffer with bars,
   writes text with a built-in font, writes a log to `0x34F00000`, does a software reset
   (`SWRESET` 0xE0102000, verify against the TRM). Run: menu item → `fatload mmc <n>:1 0x40008000
   hello.bin; go 0x40008000`.
8. [HUMAN] After hello: "dump log", check on the PC whether the buffer survived (DRAM survival).

Criterion: a photo of the screen with the hello-fb bars; `fimd.bin`, `xnulog.bin` from the SD; the framebuffer address and
format are known. EFS backup: at the owner's decision (recommended before the first flashing).

### M1. Reproducible kernel build (ARMPBA8) and boot in QEMU: [AGENT]
**Status 2026-12-19: done** (except S5L8930X, not needed). How to reproduce: [build.md](build.md);
boot log: `docs/logs/m1-qemu-armpba8.txt` (launchd, fsck, getty), hashes: `docs/logs/m1-kernels.sha256`.
Fact: the Docker image builds inside WSL (no Docker Desktop needed); the original xnu-hd2 export is incomplete,
see the patch table in build.md.

1. `tools/docker/Dockerfile` on `ubuntu:14.04`: packages from 0.2, `darwin-sdk` (.deb), `arm-none-eabi`,
   `qemu-system-arm`, `hfsprogs`, `image3maker`, `dtc-AppleDeviceTree`, `xpwn`. All clones with
   commits pinned in `tools/docker/versions.txt`.
2. `tools/build-kernel.sh <config> <board>`: copies/mounts `references/xnu-hd2/xnu` into a working
   copy **outside** `references/` (e.g. `work/xnu`, in `.gitignore`), runs
   `make TARGET_CONFIGS="debug arm armpba8" NO_DTRACE_SYMS=YES`.
3. Fix the build one error at a time; all changes as patches in `patches/xnu/NNNN-*.patch` (our repository),
   never edit the sources in `references/`. Typical problems: MIG header generation (`osfmk/mach`),
   `makesyscalls.sh`, `mkioconf`, `SDKROOT` paths, `-DKERNEL`, missing exports.
4. Artifact check: `file`/`otool -h` (from darwin-sdk) → `Mach-O ... arm, V7`; size; symbols
   `_start`, `arm_init`.
5. Build `DeviceTrees` (`RealView.devicetree`), the darwin-on-arm ramdisk, GenericBooter for RealView,
   Image3 (`krnl`, `dtre`, `rdsk`).
6. Run: `qemu-system-arm -machine realview-pb-a8 -m 512 -kernel GenericBooter/uImage
   -append "rd=md0 debug=0x16e serial=3 -v symbolicate_panics=1" -serial stdio` (without `-s -S`
   unless gdb is needed).
7. Then repeat for `QSD8250_LEO`: build only (checks that the HD2 code compiles with our
   toolchain), no run needed. And for `S5L8930X`: also build only.

Criterion: `login:` or at least `launchd` in the QEMU serial log (`docs/logs/m1-qemu.txt`); three
`mach_kernel` (ARMPBA8, QSD8250_LEO, S5L8930X) build from scratch with one script.
Time box: 4 weeks. **[DECISION]** if it does not build, options: (a) a macOS VM with Xcode 4.6/5 + the iOS 6
SDK, (b) a modern clang + `cctools-port` (`tpoechtrager/cctools-port`) + a patched `ld64`,
(c) ask the xnu-hd2 author / nfzerox for the recipe (the iPod nano fork builds, so a recipe
exists).

### M2. The `S5PV210_GALAXYS` target in the tree: [AGENT], built (2026-12-19, D-010)
Work in `work/xnu` + patches in `patches/xnu/`. Each sub-item is a separate patch.

1. **Target registration.** `makedefs/MakeInc.def`: add `S5PV210_GALAXYS` to
   `SUPPORTED_ARM_MACHINE_CONFIGS`, `ARCH_FLAGS_ARM_S5PV210_GALAXYS = -arch armv7`;
   `machine_configuration`; `osfmk/arm/PlatformConfigs.h`: `__ARM_PROCESSOR_CLASS_CORTEX_A8__`;
   `pexpert/conf/files.arm`: `pe_s5pv210_galaxys.c`, `galaxys_s5pv210_timer.c`;
   `pe_identify_machine.c`, `pe_init.c`: `BOARD_CONFIG_S5PV210_GALAXYS` branches.
2. **`pexpert/arm/pe_s5pv210_galaxys.c`**, based on `pe_s5l8930x.c`:
   - addresses from table 0.4; UART2; clock gates via `0xE0100000` (CLK_GATE_IP3 for UART/PWM, per the TRM);
   - VIC0–3: init (mask everything, `VICxINTSELECT=0` → IRQ), `handle_interrupt` reads `VICxIRQSTATUS`,
     calls the handler, writes `VICxADDRESS` (EOI);
   - `PE_init_SocSupport_stub()`, modelled on Leo, fills `gPESocDispatch`.
3. **`galaxys_s5pv210_timer.c`**: PWM timer4 (no pin output) as the tick source and
   timebase; frequency from PCLK_PSYS (66 MHz, check `CLK_DIV0` at runtime) with a prescaler;
   `timebase_init`, `get_timebase`, `timer_value`, `timer_enabled`. Match the semantics of
   `leo_qsd8250_timer.c` (decrementer, `rtclock`, `etimer.c`).
4. **Audit of the iOS 7 adapters.** A table `docs/ios7-compat-audit.md`: for each of the 54 files
   with `QSD8250_LEO`, what the block does and whether it is needed for the iOS 6 userland and for the S5PV210 (`yes`/`no`/`verify`).
   Rule: hardware-specific code goes under our own `BOARD_CONFIG_S5PV210_GALAXYS`; the iOS 7 ABI adapters are
   **off** by default (`ios7_compat_vmabi_enabled()` → 0) and enabled only when something actually breaks
   in M3.
5. **locore.** `#ifdef BOARD_CONFIG_S5PV210_GALAXYS`: identity-map the `0xE2900000` (UART) section and
   the framebuffer section in bank0 instead of `0x7f600000`; make sure the pre-MMU code does not touch
   non-existent addresses.
6. **VM parameters.** `osfmk/mach/arm/vm_param.h`, `arm_vm_init.c`: `virtBase 0x80000000`,
   384 MB RAM, I/O windows `0xE0000000–0xFBFFFFFF` via `ml_io_map`.
7. Build `debug arm s5pv210_galaxys` with the same script.

Criterion: the `mach_kernel` for `S5PV210_GALAXYS` builds; `otool -l` shows segments with
`vmaddr` from `0x80001000`; the patches apply to a clean `references/xnu-hd2` with the script
`tools/apply-patches.sh`.

### M3. iOS 6.1.3 userland in QEMU (lab): [AGENT], the IPSW comes from [HUMAN]
**Status 2026-12-19: criterion met.** iOS 6.1.3 launchd starts, 47 processes are launched
(`docs/logs/m3-qemu-ios6.txt`, table: `docs/userland/daemons.md`, decisions: D-008).
How to reproduce: `docs/build.md` §5. Remaining: analysing what happens to the daemons, `backboardd` (the entry into M8).

1. [HUMAN] Put your own `iPhone3,1_6.1.3_10B329_Restore.ipsw` into `local/ipsw/` (outside git).
2. [AGENT] `tools/extract-rootfs.sh`: unpack the IPSW (zip), find the rootfs DMG, decrypt it with the key
   from The Apple Wiki (the 10B329 firmware page for iPhone3,1; store the key in `local/keys.txt`, not in
   git), `dmg extract` (xpwn) → HFS+ image → `local/rootfs/10B329.hfs`. Record the SHA-256.
3. [AGENT] `tools/make-labroot.sh`: a copy of the rootfs, with changes:
   - `/etc/fstab` for our disk; disable daemons that need missing hardware (CommCenter,
     baseband, BT, Wi-Fi, cameras, `lockdownd`, one at a time, logging what and why);
   - verbose boot (`-v`), `launchd` logging to the console;
   - `MobileGestalt`/`IODeviceTree`: model `iPhone3,1`, `N90AP`; check which keys are read
     from the DeviceTree (`/`, `/chosen`, `/product`) and add them to our DeviceTree.
4. [AGENT] Boot in QEMU `realview-pb-a8` with the ARMPBA8 kernel (`IOS7Lab*` drivers, try the boot-arg
   `ios7lab_vmabi` with both values) and the rootfs on PL181 (SD) or a ramdisk.
5. Move in steps: `launchd` starts → `/bin/sh`/`bash` from our own set → `configd`,
   `notifyd` → `backboardd`/`SpringBoard` (expected to fail without GL: this is the entry into M8).
6. Check code signing: the kernel has no AMFI; make sure unsigned/re-patched binaries
   run; if not, look into `cs_enforcement` in `kern_exec.c`.

Criterion: a log in `docs/logs/m3-qemu-ios6.txt` up to `launchd` and at least three iOS 6
daemons; a "daemon → status → reason" table in `docs/userland/daemons.md`.

### M4. Bootloader: U-Boot aries → our booter → XNU: [AGENT], flashing by [HUMAN]
Default decision (D-006): a fork of `darwin-on-arm/GenericBooter` → `galaxys-booter` (in our
repository as a submodule or the `booter/` directory), board `S5PV210_GALAXYS`.

1. Port the GenericBooter board layer: output to the U-Boot framebuffer (8×16 font) + RAM log at `0x34F00000`, UART2 putc (in case of a jig), a delay timer, the memory map, no display
   initialisation (we inherit U-Boot's).
2. Loading: GenericBooter is built as an ELF/uImage with embedded `Mach.img3`, `DeviceTree.img3`,
   `Ramdisk.img3`; U-Boot loads it with `fatload mmc <n> 0x32000000 booter.uimg; bootm 0x32000000`
   (or `go`), later via an `extlinux.conf` entry.
3. The booter lays out the Mach-O: segments at `vmaddr − 0x80000000 + 0x40000000`; DeviceTree and ramdisk
   after the `topOfKernelData` reserve (or in bank0 if the kernel can handle that; check `arm_vm_init.c`);
   fills `boot_args` (see 0.1): `physBase=0x40000000`, `memSize=0x18000000`, `virtBase=0x80000000`,
   `Video` = the U-Boot framebuffer from M0.5-6, `machineType` = our own number (record it in DECISIONS),
   `CommandLine` = `debug=0x16e serial=3 -v rd=md0 symbolicate_panics=1`.
4. Before the jump: disable U-Boot's MMU/D-cache, `DSB; ICIALLU; BPIALL; DSB; ISB`, interrupts
   disabled, SVC mode.
5. **DeviceTree for the Galaxy S** (`devicetree/galaxys.xml` or the `dtc-AppleDeviceTree` format):
   `/` (`compatible = "N90AP", "iPhone3,1", "AppleARM"`, `model = "iPhone3,1"`), `/chosen`, `/memory`,
   `/cpus/cpu0`, `/arm-io` with nodes `uart2`, `vic`, `timer`, `sdhci2`, `fimd`, `i2c2`, `gpio`
   (modelled on `RealView.devicetree` and Leo's `DeviceTree.leo.bin`; reconstruct its structure
   from the code, do not put the binary in the repo).
6. Test without a kernel: the booter prints the parsed segments and `boot_args` to the screen (and the RAM log) and stops.

Criterion: a booter log from the phone with correct `boot_args`; then the first character from `locore`
(a write to UTXH2 before the MMU): `docs/logs/m4-handoff.txt`.

### M5. Kernel on the phone: console, timer, interrupts, memory: [AGENT]+[HUMAN] for runs
1. Early `kprintf` → RAM log + checkpoint bars on the framebuffer before the MMU, text console after; UART2 optional.
2. VIC + PWM timer: a periodic tick, `kprintf` from the IRQ.
3. VM initialisation: 384 MB, `pmap`, `kalloc`: test allocations.
4. Boot up to `bsd_init` → root lookup (ramdisk `rd=md0` with a minimal darwin-on-arm ramdisk).

Criterion: on the phone the kernel reaches `launchd` from the minimal ramdisk (or an understandable panic
after `bsd_init`): `docs/logs/m5-phone-boot.txt`.

### M6. Display: [AGENT]
1. **Stage A (inheritance).** Use the U-Boot framebuffer: `Boot_Video` + `initialize_screen`
   (as on Leo, without the MDP checks). The kernel text console on the screen.
2. **Stage B (IOKit).** A service modelled on `IOS7LeoDisplay.cpp` (and the simpler
   `IOS7LabDisplay.cpp`): an IOMobileFramebuffer-compatible interface, `IOSurface`, swap/vsync on FIMD VIC2 #1.
   Pixel format: whatever FIMD provides (expected XRGB8888 24-bit or RGB565; the iOS 6 userland expects
   BGRA8888: check and reconfigure WINCON0 BPPMODE if needed).
3. **Stage C (our own FIMD + panel driver)**, needed for suspend/resume and independence from U-Boot:
   the s6e63m0 SPI-gpio sequence from `drivers/gpu/drm/panel/panel-samsung-s6e63m0.c` (mainline
   Linux) and the timings from mainline (`s6e63m0` 480×800; check the pixel clock and porches there too).
   Power LDO7/LDO17 via the MAX8998 on i2c-gpio (initially leave it as U-Boot switched it on).
4. UI scale (decided in M9): **the HD2 already solved this for 480×800**: iOS renders 320×533 pt @1x
   (`IOS7LeoRenderMode.h`: `LEO_RENDER_WIDTH=320, LEO_RENDER_HEIGHT=533`), the kernel scales ×1.5
   (`leo_scanout_copy_row`: 320 BGRA → 480 RGB565). The HD2 screen is also 480×800, so we take this mode
   by default. Fallback: 320×480 pt ×1.5 = 480×720 + 40 px margins.

Criterion: stage A: kernel panic/log visible on the screen; stage B: a test client draws through
IOSurface/IOMobileFramebuffer.

### M7. microSD storage and the first userland boot on the phone: [AGENT]
1. SDHCI2 driver (`0xEB200000`, VIC1 #28): standard SDHCI 2.0 (Samsung extensions: registers
   `CONTROL2/3/4`, clock selection). IOKit glue template: `IOS7LeoSDCC2.cpp` / `IOS7LabPL181.cpp`
   (block device + `IOStorage`), controller logic per mainline `drivers/mmc/host/sdhci-s3c.c`.
2. PIO first, then ADMA2.
3. Card layout: p1 vfat (U-Boot/booter, `extlinux`), p2 HFS+ rootfs 10B329 (prepared by
   `tools/make-sdcard.sh` on Linux: `mkfs.hfsplus`, copying with permissions/flags preserved).
4. Boot with `rd=disk0s2` (confirm the name), launchd, daemons as in M3.

Criterion: on the phone iOS 6.1.3 `launchd` starts from microSD, log (screen/RAM log): `docs/logs/m7-userland.txt`.

**Status (2026-12-19): criterion met.** `GalaxySSDHCI` (PIO, D-013), image `tools/make-sdcard.sh`
(D-014: p1 FAT32, p2 rootfs, p3 /var, `rd=disk0s2`); on the phone launchd starts from microSD, log:
`docs/logs/m7-userland.txt`. Not done: ADMA2, IRQ, write integrity check; `syslogd` crashes
(phone only) and `powerd` (as in QEMU). In JOURNAL/D-013/D-014 this work is mistakenly called "M6".

### M8. GPU investigation (in parallel with M5–M7, decision before M9): [AGENT]
1. From your own IPSW (`local/`) extract the iPhone3,1 10B329 kernelcache (decrypt with the key from The Apple
   Wiki, LZSS decompression), isolate the `AppleSGX`/`IMGSGX535` kext and the userland
   `/System/Library/Extensions/IMGSGX535GLDriver.bundle` (from the rootfs).
2. Analyse (Ghidra/IDA): MMIO registers, core revision (`EUR_CR_CORE_REVISION`), microkernel (ukernel)
   loading, the GPU MMU, power/clock requirements, the IOKit interface to the userland.
3. Compare with the SGX540 (the Samsung Galaxy S vendor kernel, `pvrsrvkm` driver, DDK 1.5/1.6:
   find the GT-I9000 Samsung opensource kernel sources, e.g. the CyanogenMod `android_kernel_samsung_aries` line):
   revision number, address `0xF3000000`, G3D clocks, power (MAX8998 LDO/BUCK).
4. Take the nano port's experience into account: Apple GLES 1.1 on top of its own `n31_mbx_hw.c` + `AppleMBXDevice.cpp`,
   a GLES 2.0 shim (`n31_gles2_mbx.c`): the "our own kext under Apple's userland driver" approach.
5. Possible outcomes (to be written up as D-007 **[DECISION]**):
   (a) "feed" Apple's `IMGSGX535GLDriver` with our own SGX540 kext (if the ukernel protocol
   matches and the revisions are close); (b) a software `OpenGLES.framework` (Mesa softpipe/llvmpipe as an
   armv7 Mach-O: very expensive and slow); (c) give up SpringBoard → a test UI on 2D (G2D).
   With effort estimates.

Criterion: `docs/gpu-research.md` with facts (addresses, revisions, protocol), a recommendation and a decision.

### M9. Touch, UI and peripherals: [AGENT]
1. MXT224 touch: I²C2 (`0xE1A00000`, VIC1 #19), address `0x4a`, IRQ GPJ0-5 (falling edge, through
   GPIO-EINT → VIC), reset GPJ1-3. Protocol: mainline `drivers/input/touchscreen/atmel_mxt_ts.c`
   (object table, T9 multitouch). IOKit HID modelled on `IOS7LeoHIDTouch.cpp`
   (+ `IOS7LeoTouchQueueProtocol.h`). Coordinates 480×800 → iOS points, taking the M6.4 scale into account.
2. Buttons: Power, VolUp/Down, Home (gpio-keys in `s5pv210-galaxys.dts`), Cypress touch keys.
3. SpringBoard with the chosen GPU path (M8).
4. Power/battery: MAX8998 + MAX17040 → `IOPMPowerSource`. RTC. BMA023 accelerometer →
   an `AppleM68Accelerometer`-like HID. WM8994 audio later.
5. USB OTG DWC2 → gadget + USBMux (nano experience: `n31_usbmux.c`) for `ssh`/logs over USB.
6. Modem: begun in three steps, see D-088 and D-089. Camera: begun in four steps, see D-093. Wi-Fi: begun, see D-063.

Criterion: SpringBoard (or the chosen UI) is shown and reacts to touch.

---

## 3. Repository layout

See the table in the [README](../README.md#where-to-read). Not in git: `work/` (working copies and builds) and `local/`
(everything that belongs to others, backups, images).

## 4. Risks

| Risk | Likelihood / impact | What we do |
| --- | --- | --- |
| Toolchain/kernel does not build (M1) | solved | Docker trusty + darwin-sdk |
| GPU: the iOS 6 UI does not come up without GL | did not happen: iOS draws with the CPU, only slowly | the GPU draws since D-043, the CPU stays the fallback |
| Brick / loss of EFS-IMEI | low if the rules are followed / critical | M0.5 backup; flash only KERNEL; do not touch SPL; never write OneNAND |
| No UART jig (a fact) | present / slows M4–M5 a lot | screen checkpoints, RAM log → SD, ums/fastboot (D-007); jig optional |
| 512 MB (464 available, 384 for the kernel) | medium / medium | trim daemons; later bank0 as extra memory; LZ4 compression as in the nano port |
| iOS 7 adapters break iOS 6 | medium / medium | M2.4 audit, off by default |
| Cortex-A8: no SDIV/UDIV, VFPv3 | low / medium | iOS 6 armv7 is built for this; our own code with `-mcpu=cortex-a8` |
| MobileGestalt/daemons wait for iPhone hardware | high / medium | N90AP DeviceTree, IOKit service stubs, trimmed daemons |
| Legal | — | Apple files only in `local/`, never published |

## 5. Next tasks

At 2026-12-25: **activation** (D-090) works on the phone (0190), and the modem keeps the network (D-089). The processor runs at 1 GHz on the phone (D-091, run 0191); a longer run is open.

1. **Start time**: 32.1 s to the first picture in run 0210; `cc_fips_test` and the compressed files are dealt with in booter 0212 (D-096), which has to run on the phone. Next is memory as write-back. Before: the first picture comes at 31.0 s in run 0127 (45.3 s in 0125), with the time-outs and the drawing of the log gone (D-054) and the GPU started at 5 s (D-055); the processor has nothing left to do from about 54 s on. Left: `cc_fips_test` and the compressed files. Measured in run 0125 (D-053): 10 s are two time-outs of lockdownd, which waits for the address of the missing Wi-Fi; 5 s of processor time go into drawing the log on the screen; 2 s into `cc_fips_test`; about 2 s into unpacking compressed files. Take them in this order. The first two are dealt with in booter 0126 (D-054), which has to run on the phone.
2. **Still open from phone run 0123** (D-051): how the dark levels of the panel look. Brightness, vibration and multitouch work.
3. **Steady 60 Hz**: backboardd spends 40 % of its time in gestures in the kernel (phone run 0112); lock the frames to the panel.
4. **GPU for applications**, OpenGL ES 2.0 (D-058, D-062): Maps draws with the GPU on the phone (run 0132), about 14 new pictures a second while it is moved; its own processor time is the limit.
5. **Wi-Fi** (BCM4329, D-063), in steps that can each be seen on the phone:
   1. power, identification, start of the firmware, a search for networks, in the log (done: phone run 0136 found four);
   2. join a network whose name and password the owner puts on the card (D-065); WPA is done by the firmware (done: phone run 0144);
   3. a network interface `en0` (D-066); iOS gets its address by DHCP, Safari gets data (done: phone run 0145, Safari opens a page). Maps is no test for it: according to the owner it has not worked on iOS 6 for a long time, on any phone;
   4. interrupts instead of polling (D-068; done: phone run 0147), then the sleep of the radio (D-073; works: phone run 0155; what it saves is not measured) and perhaps DMA;
   5. what `wifid` and Settings ask for (Apple80211), so that networks are chosen in Settings (D-069; phone run 0149: Settings list the networks; joining failed for want of a keychain, since 0150 there is one (D-070). Phone run 0151: the chip joins, iOS did not know in which network it is; booter 0152 tells it, and in phone run 0152 iOS joined by itself after a restart; 0153 reports a wrong password as such, not yet run).
   Then BMA023 accelerometer (D-071; done: phone run 0154); USB gadget.
   Then the sleep of the whole phone (D-086), in steps: iOS alone (works: phone run 0180), the processor without power while the chip keeps its registers (D-087, works: phone run 0183; together with the modem and 1 GHz: D-092, run 0195), the deepest mode only if that is not enough.
6. Known faults: one mediaserverd ends itself early in every boot.

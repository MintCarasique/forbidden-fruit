# Audit of xnu-hd2 platform blocks for the S5PV210_GALAXYS target (M2.4)

Date: 2026-12-19. Base: `references/xnu-hd2` @ 8137aa25. Decision: D-010.

The Galaxy S target follows the **ARMPBA8** path, not Leo: that is the one on which the iOS 6 userland was checked in
QEMU (M3). The build defines `BOARD_CONFIG_ARMPBA8=1` together with `BOARD_CONFIG_S5PV210_GALAXYS`
(`makedefs/MakeInc.def`, old patch 0012).

## `BOARD_CONFIG_ARMPBA8` blocks (~150 places)

| Group | Files | What it is | Galaxy S |
| --- | --- | --- | --- |
| iOS ABI adapters (vmabi, shared region, kernelrpc, mach_msg, semaphores, pthread, signals) | `osfmk/vm/vm_user.c`, `osfmk/ipc/mach_msg.c`, `mach_kernelrpc.c`, `osfmk/kern/sync_sema.c`, `bsd/kern/pthread_*.c`, `kern_sig.c`, `ios7_compat.h`, patches 0006/0009 | without them the iOS 6 userland does not work (M3) | **yes** (inherited); enabled by boot-args `ios7lab_vmabi=1 galaxys_ios6=1` |
| Commpage, 1 GiB VA, `-3` mach_absolute_time, `hw_lock` | `pmap.c`, `commpage.c`, `vm_param.h`, `traps_lo.s`, `hw_lock.s` | kernel ABI for the userland, hardware independent | **yes** |
| Lab tracing (`IOS7LAB ...` in logs) | `kern_exec.c`, `kern_exit.c`, `unix_syscalls.c`, `IOUserClient.cpp`, `model_dep.c`, `trap.c:611` | diagnostics, partly behind boot-args | yes (useful for now; remove in release) |
| QEMU RAM disk (`ios7lab_root_mb`) | `IOKitBSDInit.cpp`, `vfs_subr.c` | boot-arg only | built, unused |
| RealView hardware | `pe_realview.c`, `IOS7Lab{Display,HIDTouch,Pointer,PL181}.cpp`, their registration in `AppleARMPE.cpp` | QEMU PL111, PL181, PS/2, SP804, GIC | **no**: excluded by `!BOARD_CONFIG_S5PV210_GALAXYS` (0012) |

## `BOARD_CONFIG_QSD8250_LEO` blocks (54 files)

Leo-specific hardware (MDP, SDCC, Qualcomm GPT/VIC, touch, HFS logger) and the HD2 boot debugging "frontiers"
(`sched_prim.c`, `thread_act.c`, `IOService.cpp`, `debug.c`, `bsd_init.c`,
`arm_init.c`, `etimer.c`, `IOS7Leo*`): **not** for the Galaxy S, the target does not include them.

Exceptions: ARMv7 architectural requirements missing from the ARMPBA8 path (QEMU forgives them):

| Place | What | Galaxy S |
| --- | --- | --- |
| `osfmk/arm/cpu.c` (CSSELR→CCSIDR) | `isb` between selecting the cache level and reading its geometry | **yes**, patch 0014 |
| `osfmk/arm/armv/vfp.s` (CPACR) | `isb` after enabling cp10/cp11 | **yes**, patch 0014 |
| `vfp.s`: clearing `D32DIS` (CPACR bit 30) | RAZ/WI on Cortex-A8, VFPv3-D32 is present | not needed |
| `osfmk/arm/armv/cache.s:190` | on non-Leo writes ACTLR bit 1 (L2EN on the A8) | **check on hardware** (U-Boot already enabled L2; a write from secure SVC is allowed) |
| `machine_routines.c:313` | binding the processor to IOKit | ARMPBA8 path, checked in QEMU |

## Left to check on the phone (M5)
- ACTLR/L2 (above); caches and MMU in their post-U-Boot state (the booter contract, M4).
- PCLK_PSYS frequency from the registers (`galaxys_s5pv210_timer.c` prints it; there is `galaxys_pclk_hz=`).
- locore does not zero the TTB at `topOfKernelData`: the booter must zero 16 KiB (on Leo the bootloader does it).

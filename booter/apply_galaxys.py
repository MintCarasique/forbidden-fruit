#!/usr/bin/env python3
"""Добавить плату Samsung Galaxy S (S5PV210) в копию darwin-on-arm/GenericBooter.
Запускается tools/build-booter.sh на распакованной копии: apply_galaxys.py <GenericBooter dir>.
Каждая правка проверяет, что исходный текст найден ровно один раз."""
import sys, os
G = sys.argv[1]
def edit(rel, old, new):
    p = os.path.join(G, rel); s = open(p).read()
    assert s.count(old) == 1, (rel, old[:60], s.count(old))
    open(p, 'w').write(s.replace(old, new))

edit('Kconfig', 'config BOARD_IMX53_USBARMORY\n',
     'config BOARD_SAMSUNG_GALAXYS\n\tbool "Samsung Galaxy S GT-I9000 (S5PV210)"\n\tdepends on PROC_CORTEX_A8\n\n'
     'config BOARD_IMX53_USBARMORY\n')

edit('arch/arm/Makefile', 'platname-$(CONFIG_BOARD_IMX53_USBARMORY)\t+= "IMX53-USBarmory"\n',
     'platname-$(CONFIG_BOARD_IMX53_USBARMORY)\t+= "IMX53-USBarmory"\n'
     'platname-$(CONFIG_BOARD_SAMSUNG_GALAXYS)\t+= "Galaxy-S"\n')
edit('arch/arm/Makefile', 'textofs-$(CONFIG_BOARD_IMX53_USBARMORY)\t:= 0x74000040\n',
     'textofs-$(CONFIG_BOARD_IMX53_USBARMORY)\t:= 0x74000040\n'
     '# raw binary started by U-Boot "go 0x30800000" (no uImage header, D-012)\n'
     'textofs-$(CONFIG_BOARD_SAMSUNG_GALAXYS)\t:= 0x30800000\n')
edit('arch/arm/Makefile', 'core-$(CONFIG_BOARD_IMX53_USBARMORY)\t+= arch/arm/plat-imx53usbarmory/\n',
     'core-$(CONFIG_BOARD_IMX53_USBARMORY)\t+= arch/arm/plat-imx53usbarmory/\n'
     'core-$(CONFIG_BOARD_SAMSUNG_GALAXYS)\t+= arch/arm/plat-galaxys/\n'
     'KBUILD_CFLAGS\t+= $(if $(GALAXYS_DRY_RUN),-DGALAXYS_DRY_RUN=1)\n')

# start.S: no ATAGs from "go"; clean+invalidate the whole D-cache and turn MMU/caches off first.
edit('arch/arm/common/start.S', '#ifndef CONFIG_BOARD_HTC_HD2\n    /* Verify that things are defined properly. */',
     '#ifdef CONFIG_BOARD_SAMSUNG_GALAXYS\n    bl      galaxys_caches_off\n#endif\n'
     '#if !defined(CONFIG_BOARD_HTC_HD2) && !defined(CONFIG_BOARD_SAMSUNG_GALAXYS)\n    /* Verify that things are defined properly. */')
edit('arch/arm/common/start.S', 'EnterARM(failure)\n', r'''#ifdef CONFIG_BOARD_SAMSUNG_GALAXYS
/*
 * galaxys_caches_off: U-Boot runs with MMU (identity map) and D-cache on. Clean+invalidate
 * every data/unified cache level by set/way (ARMv7 ARM B4.2.1 reference loop), then turn
 * off MMU, D-cache and branch prediction, invalidate I-cache/BTB/TLB. No stack used.
 */
galaxys_caches_off:
    mrc     p15, 1, r0, c0, c0, 1       /* CLIDR */
    ands    r3, r0, #0x7000000
    mov     r3, r3, lsr #23             /* LoC * 2 */
    beq     5f
    mov     r10, #0
1:  add     r2, r10, r10, lsr #1
    mov     r1, r0, lsr r2
    and     r1, r1, #7
    cmp     r1, #2
    blt     4f                          /* no data cache at this level */
    mcr     p15, 2, r10, c0, c0, 0      /* CSSELR */
    isb
    mrc     p15, 1, r1, c0, c0, 0       /* CCSIDR */
    and     r2, r1, #7
    add     r2, r2, #4                  /* log2(line bytes) */
    ldr     r4, =0x3ff
    ands    r4, r4, r1, lsr #3          /* max way */
    clz     r5, r4
    ldr     r7, =0x7fff
    ands    r7, r7, r1, lsr #13         /* max set */
2:  mov     r9, r4
3:  orr     r11, r10, r9, lsl r5
    orr     r11, r11, r7, lsl r2
    mcr     p15, 0, r11, c7, c14, 2     /* DCCISW */
    subs    r9, r9, #1
    bge     3b
    subs    r7, r7, #1
    bge     2b
4:  add     r10, r10, #2
    cmp     r3, r10
    bgt     1b
5:  mov     r10, #0
    mcr     p15, 2, r10, c0, c0, 0
    dsb
    isb
    mrc     p15, 0, r0, c1, c0, 0       /* SCTLR */
    bic     r0, r0, #0x0005             /* M, C */
    bic     r0, r0, #0x0800             /* Z (branch prediction) */
    mcr     p15, 0, r0, c1, c0, 0
    isb
    mov     r0, #0
    mcr     p15, 0, r0, c7, c5, 0       /* ICIALLU */
    mcr     p15, 0, r0, c7, c5, 6       /* BPIALL */
    mcr     p15, 0, r0, c8, c7, 0       /* TLBIALL */
    dsb
    isb
    bx      lr
.ltorg
#endif

EnterARM(failure)
''')

# main.c: fixed memory layout, heap in bank0, command line; skip the ATAG walk (r2 is argv from "go").
edit('init/main.c', '#if !defined(CONFIG_BOARD_HPTOUCHPAD) || !defined(CONFIG_BOARD_HTC_HD2)\n',
     '#if !defined(CONFIG_BOARD_HPTOUCHPAD) && !defined(CONFIG_BOARD_HTC_HD2) && !defined(CONFIG_BOARD_SAMSUNG_GALAXYS)\n')
edit('init/main.c', '#ifdef CONFIG_BOARD_HPTOUCHPAD\n    /*\n',
     r'''#ifdef CONFIG_BOARD_SAMSUNG_GALAXYS
#include "../arch/arm/plat-galaxys/galaxys.h"
#ifndef GALAXYS_BOOTARGS
#define GALAXYS_BOOTARGS "-v debug=0x8 serial=3 ios7lab_vmabi=1 galaxys_ios6=1 -galaxys-kprintf-fb"
#endif
    gBootArgs.physBase = GALAXYS_XNU_PHYS;
    gBootArgs.memSize = GALAXYS_XNU_SIZE;
    malloc_init((char *) GALAXYS_HEAP_PA, GALAXYS_HEAP_SIZE);
    is_malloc_inited = 1;
    strncpy(gBootArgs.commandLine, GALAXYS_BOOTARGS, BOOT_LINE_LENGTH);
#endif
#ifdef CONFIG_BOARD_HPTOUCHPAD
    /*
''')

# bootx.c: video + machine type, checkpoints, dry-run stop before the jump.
edit('init/bootx.c', '    gBootArgs.virtBase = KERNEL_VMADDR_SLIDE & 0xFFFF0000;\n    return true;\n',
     '    gBootArgs.virtBase = KERNEL_VMADDR_SLIDE & 0xFFFF0000;\n'
     '#ifdef CONFIG_BOARD_SAMSUNG_GALAXYS\n'
     '    galaxys_fill_video(&gBootArgs.Video);\n'
     '    gBootArgs.machineType = GALAXYS_MACHINE_TYPE;\n'
     '#endif\n    return true;\n')
edit('init/bootx.c', '#include "helper.h"\n', '#include "helper.h"\n#ifdef CONFIG_BOARD_SAMSUNG_GALAXYS\n#include "../arch/arm/plat-galaxys/galaxys.h"\n#endif\n')
edit('init/bootx.c', '    /* Map device tree. */\n    assert(prepare_devicetree());\n',
     '#ifdef CONFIG_BOARD_SAMSUNG_GALAXYS\n    galaxys_checkpoint(1, 0x00FF00, "kernel Mach-O mapped");\n#endif\n'
     '    /* Map device tree. */\n    assert(prepare_devicetree());\n')
edit('init/bootx.c', '    /* Jump to the kernel. */\n    start_routine = (kernel_start *) kernel_entrypoint;\n',
     r'''#ifdef CONFIG_BOARD_SAMSUNG_GALAXYS
    galaxys_checkpoint(2, 0xFFFF00, "device tree and boot_args ready");
    printf("boot_args @%08x: Rev %u Ver %u virt %08x phys %08x mem %08x top %08x\n",
           (unsigned) args, args->Revision, args->Version, args->virtBase, args->physBase,
           args->memSize, args->topOfKernelData);
    printf("  video %08x %ux%u rb %u d %u, machine %x, DT %08x+%x\n",
           args->Video.v_baseAddr, args->Video.v_width, args->Video.v_height, args->Video.v_rowBytes,
           args->Video.v_depth, args->machineType, (unsigned) args->deviceTreeP, args->deviceTreeLength);
    printf("  entry %08x, cmdline [%s]\n", kernel_entrypoint, args->commandLine);
#ifdef GALAXYS_DRY_RUN
    galaxys_fb_clear(0x000000);          /* leave the probe report on screen for a photo */
    galaxys_probe_hw();
    galaxys_checkpoint(3, 0xFF00FF, "DRY RUN: stopping before the jump");
    _locore_halt_system();
#endif
    galaxys_checkpoint(3, 0xFFFFFF, "jumping to XNU");
#endif
    /* Jump to the kernel. */
    start_routine = (kernel_start *) kernel_entrypoint;
''')
print('galaxys board applied to', G)

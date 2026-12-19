/*
 * Galaxy S booter: report which hardware the CPU can reach (D-011 follow-up). Output goes to the
 * screen and the RAM log. Nothing is written to hardware except reads.
 */
#include "genboot.h"
#include "galaxys.h"
#include <stdio.h>

extern char galaxys_vectors[];
extern volatile uint32_t galaxys_fault_undef, galaxys_fault_pabt, galaxys_fault_dabt;
uint32_t galaxys_set_vbar(uint32_t vbar);
uint32_t galaxys_safe_read32(uint32_t addr);
uint32_t galaxys_read_scr(void), galaxys_read_nsacr(void), galaxys_read_idpfr1(void);
uint32_t galaxys_read_dfsr(void), galaxys_read_dfar(void), galaxys_read_cpsr(void);

static void rd(const char *name, uint32_t addr)
{
    uint32_t v;
    galaxys_fault_dabt = 0;
    v = galaxys_safe_read32(addr);
    if (galaxys_fault_dabt)
        printf("  %s %08x: ABORT dfsr %08x dfar %08x\n", name, addr,
               galaxys_read_dfsr(), galaxys_read_dfar());
    else
        printf("  %s %08x = %08x\n", name, addr, v);
}

void galaxys_probe_hw(void)
{
    uint32_t old, v;
    int i;

    old = galaxys_set_vbar((uint32_t) galaxys_vectors);
    printf("hw probe: cpsr %08x, U-Boot VBAR %08x, ID_PFR1 %08x\n",
           galaxys_read_cpsr(), old, galaxys_read_idpfr1());

    galaxys_fault_undef = 0;
    v = galaxys_read_scr();
    if (galaxys_fault_undef) printf("  SCR: undefined -> CPU is in the NON-SECURE world\n");
    else printf("  SCR = %08x -> secure world (NS bit %u)\n", v, v & 1);
    galaxys_fault_undef = 0;
    v = galaxys_read_nsacr();
    printf("  NSACR = %08x%s\n", v, galaxys_fault_undef ? " (undefined)" : "");

    for (i = 0; i < 4; i++) {
        char n[16];
        uint32_t b = 0xF2000000U + 0x100000U * i;
        sprintf(n, "VIC%d IRQSTAT", i);  rd(n, b + 0x000);
        sprintf(n, "VIC%d INTEN", i);    rd(n, b + 0x010);
        sprintf(n, "VIC%d PERIPH0", i);  rd(n, b + 0xFE0);
    }
    rd("TZIC0 +0", 0xF2800000U);
    rd("TZIC0 PERIPH0", 0xF2800FE0U);
    rd("TZPC0 DECPROT0", 0xE0600804U);
    rd("GPH2 DAT", 0xE0200C44U);
    rd("GPH3 DAT", 0xE0200C64U);
    rd("PWM TCFG0", 0xE2500000U);
    rd("UART2 ULCON", 0xE2900800U);
    rd("CHIPID", 0xE0000000U);

    galaxys_set_vbar(old);
}

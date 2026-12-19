/*
 * Fault-tolerant hardware probes for the Galaxy S booter. U-Boot data-aborts on reading the
 * PL192 VIC at 0xF2000000 (seen on the phone), so the booter installs its own vectors, reads
 * registers here and records undefined-instruction / data-abort instead of dying.
 * The handlers use only banked lr and r12 (scratch in AAPCS) and resume at the next instruction.
 */
    .arm
    .text
    .align 5
    .globl galaxys_vectors
galaxys_vectors:
    b       .                   /* reset */
    b       gx_undef
    b       .                   /* svc */
    b       gx_pabt
    b       gx_dabt
    b       .
    b       .                   /* irq: disabled */
    b       .                   /* fiq: disabled */

gx_undef:                       /* lr = faulting instruction + 4 (ARM state) */
    ldr     r12, =galaxys_fault_undef
    str     r12, [r12]
    movs    pc, lr
gx_pabt:
    ldr     r12, =galaxys_fault_pabt
    str     r12, [r12]
    b       .                   /* no way to resume a bad branch target */
gx_dabt:                        /* lr = faulting instruction + 8 */
    ldr     r12, =galaxys_fault_dabt
    str     r12, [r12]
    subs    pc, lr, #4
    .ltorg

    .globl galaxys_set_vbar     /* r0 = new VBAR, returns old; also clears SCTLR.V */
galaxys_set_vbar:
    mrc     p15, 0, r1, c12, c0, 0
    mcr     p15, 0, r0, c12, c0, 0
    mrc     p15, 0, r2, c1, c0, 0
    bic     r2, r2, #(1 << 13)
    mcr     p15, 0, r2, c1, c0, 0
    isb
    mov     r0, r1
    bx      lr

    .globl galaxys_safe_read32  /* r0 = address -> r0 = value (unchanged on abort) */
galaxys_safe_read32:
    dsb
    ldr     r0, [r0]
    dsb
    nop
    bx      lr

    .globl galaxys_read_scr     /* undefined in the Non-secure world */
galaxys_read_scr:
    mov     r0, #0
    mrc     p15, 0, r0, c1, c1, 0
    bx      lr

    .globl galaxys_read_nsacr
galaxys_read_nsacr:
    mov     r0, #0
    mrc     p15, 0, r0, c1, c1, 2
    bx      lr

    .globl galaxys_read_idpfr1
galaxys_read_idpfr1:
    mrc     p15, 0, r0, c0, c1, 1
    bx      lr

    .globl galaxys_read_dfsr
galaxys_read_dfsr:
    mrc     p15, 0, r0, c5, c0, 0
    bx      lr

    .globl galaxys_read_dfar
galaxys_read_dfar:
    mrc     p15, 0, r0, c6, c0, 0
    bx      lr

    .globl galaxys_read_cpsr
galaxys_read_cpsr:
    mrs     r0, cpsr
    bx      lr

    .data
    .align 2
    .globl galaxys_fault_undef, galaxys_fault_pabt, galaxys_fault_dabt
galaxys_fault_undef: .word 0
galaxys_fault_pabt:  .word 0
galaxys_fault_dabt:  .word 0

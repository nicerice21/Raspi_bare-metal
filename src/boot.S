/*
 * boot.S - entry point and exception vectors (Raspberry Pi Zero, ARMv6)
 *
 * The GPU loads kernel.img at 0x8000 and jumps here. We run without an MMU,
 * so the exception vector table (which the ARM reads from 0x00000000 for
 * "low" vectors) is copied into RAM at runtime.
 */

    .syntax unified
    .cpu arm1176jzf-s
    .arm

    .section .text.init

/* Stack tops (no MMU: fixed addresses below the 0x400000 heap). */
    .equ UND_STACK_TOP, 0x304000
    .equ ABT_STACK_TOP, 0x308000
    .equ FIQ_STACK_TOP, 0x30C000
    .equ IRQ_STACK_TOP, 0x310000
    .equ SVC_STACK_TOP, 0x320000

    .globl _start
_start:
    /* Enter SVC mode with IRQ and FIQ masked. */
    mrs     r0, cpsr
    bic     r0, r0, #0x1F
    orr     r0, r0, #0x13        /* SVC mode */
    orr     r0, r0, #0xC0        /* mask IRQ (0x80) + FIQ (0x40) */
    msr     cpsr_c, r0

    /*
     * Explicitly disable the MMU and the L1 caches, and select the LOW
     * exception vectors (0x00000000), where our vector table is copied.
     * The GPU firmware may leave caches on and/or SCTLR.V set (high vectors);
     * the latter would route interrupts/faults to the unmapped 0xFFFF0000
     * range and hang silently. Also drop the alignment-fault and branch
     * prediction bits so plain bare-metal C behaves predictably.
     */
    mrc     p15, 0, r0, c1, c0, 0   /* SCTLR */
    bic     r0, r0, #0x0001         /* clear M  (MMU)          */
    bic     r0, r0, #0x0002         /* clear A  (align faults) */
    bic     r0, r0, #0x0004         /* clear C  (data cache)   */
    bic     r0, r0, #0x0008         /* clear W  (write buffer) */
    bic     r0, r0, #0x0800         /* clear Z  (branch pred)  */
    bic     r0, r0, #0x1000         /* clear I  (instr cache)  */
    bic     r0, r0, #0x2000         /* clear V  (LOW vectors)  */
    mcr     p15, 0, r0, c1, c0, 0
    mov     r0, #0
    mcr     p15, 0, r0, c7, c5, 0   /* invalidate I-cache            */
    mcr     p15, 0, r0, c7, c6, 0   /* invalidate D-cache            */
    mcr     p15, 0, r0, c8, c7, 0   /* invalidate TLB                */
    mcr     p15, 0, r0, c7, c10, 4  /* data synchronization barrier  */
    mcr     p15, 0, r0, c7, c5, 4   /* flush prefetch buffer        */

    /* Copy the exception vector table (8 words) to 0x00000000. */
    ldr     r1, =vectors
    ldmia   r1!, {r2-r9}
    mov     r0, #0
    stmia   r0!, {r2-r9}

    /* Zero the .bss section. */
    ldr     r0, =__bss_start
    ldr     r1, =__bss_end
    mov     r2, #0
1:
    cmp     r0, r1
    strlo   r2, [r0], #4
    blo     1b

    /* Set up the stacks for each exception mode. */
    cps     #0x12               /* IRQ mode */
    ldr     sp, =IRQ_STACK_TOP
    cps     #0x11               /* FIQ mode */
    ldr     sp, =FIQ_STACK_TOP
    cps     #0x17               /* ABT mode */
    ldr     sp, =ABT_STACK_TOP
    cps     #0x1B               /* UND mode */
    ldr     sp, =UND_STACK_TOP
    cps     #0x13               /* back to SVC mode */
    ldr     sp, =SVC_STACK_TOP

    bl      kernel_main

halt:
    wfi
    b       halt

/*
 * Exception vector table. Each entry is a single 4-byte branch; the table is
 * copied to 0x00000000 at boot. Branches are relative, so they work from any
 * location.
 */
    .align  5
vectors:
    b       reset_vector
    b       undef_vector
    b       swi_vector
    b       prefetch_vector
    b       data_vector
    b       unused_vector
    b       irq_vector
    b       fiq_vector

reset_vector:
    b       _start

undef_vector:
    b       undef_vector

swi_vector:
    b       swi_vector

prefetch_vector:
    b       prefetch_vector

data_vector:
    b       data_vector

unused_vector:
    b       unused_vector

fiq_vector:
    b       fiq_vector

/*
 * IRQ handler: save the caller context, dispatch in C, then restore and
 * return to the interrupted code (with CPSR restored from SPSR).
 */
irq_vector:
    sub     lr, lr, #4
    push    {r0-r12, lr}
    bl      irq_dispatch
    pop     {r0-r12, lr}
    movs    pc, lr

/* End */

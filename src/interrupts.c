/*
 * interrupts.c - BCM2835 interrupt controller (IRQ lines 0..71)
 *
 *   IRQ 0..31    -> INTC_ENABLE_IRQS_1
 *   IRQ 32..63   -> INTC_ENABLE_IRQS_2
 *   IRQ 64..71   -> INTC_ENABLE_BASIC_IRQS  (basic IRQs: ARM timer,
 *                  mailbox, doorbells, VPU halted, illegal access)
 */
#include "bcm2835.h"
#include "interrupts.h"

#define MAX_IRQ 72

static irq_handler_t s_handlers[MAX_IRQ];
static void *s_params[MAX_IRQ];

void interrupts_init(void)
{
    unsigned int i;
    for (i = 0; i < MAX_IRQ; i++) {
        s_handlers[i] = 0;
        s_params[i] = 0;
    }
}

void irq_register(unsigned int nIRQ, irq_handler_t handler, void *param)
{
    if (nIRQ < MAX_IRQ) {
        s_handlers[nIRQ] = handler;
        s_params[nIRQ] = param;
    }
}

void irq_enable(unsigned int nIRQ)
{
    if (nIRQ < 32) {
        mmio_write(INTC_ENABLE_IRQS_1, 1u << nIRQ);
    } else if (nIRQ < 64) {
        mmio_write(INTC_ENABLE_IRQS_2, 1u << (nIRQ - 32));
    } else {
        mmio_write(INTC_ENABLE_BASIC_IRQS, 1u << (nIRQ - 64));
    }
}

void irq_disable(unsigned int nIRQ)
{
    if (nIRQ < 32) {
        mmio_write(INTC_DISABLE_IRQS_1, 1u << nIRQ);
    } else if (nIRQ < 64) {
        mmio_write(INTC_DISABLE_IRQS_2, 1u << (nIRQ - 32));
    } else {
        mmio_write(INTC_DISABLE_BASIC_IRQS, 1u << (nIRQ - 64));
    }
}

void irq_enable_cpu(void)
{
    asm volatile ("cpsie i" ::: "memory");
}

void irq_disable_cpu(void)
{
    asm volatile ("cpsid i" ::: "memory");
}

static void dispatch_bits(uint32_t bits, unsigned int base)
{
    while (bits) {
        int n = __builtin_ctz(bits);
        bits &= bits - 1;
        unsigned int irq = base + (unsigned int)n;
        if (s_handlers[irq]) {
            s_handlers[irq](s_params[irq]);
        }
    }
}

void irq_dispatch(void)
{
    uint32_t basic = mmio_read(INTC_IRQ_BASIC_PENDING);

    /* GPU IRQs 0..31 are reported through bit 8 of the basic register. */
    if (basic & (1u << 8)) {
        uint32_t pending1 = mmio_read(INTC_IRQ_PENDING_1);
        dispatch_bits(pending1, 0);
    }

    /* GPU IRQs 32..63 through bit 9. */
    if (basic & (1u << 9)) {
        uint32_t pending2 = mmio_read(INTC_IRQ_PENDING_2);
        dispatch_bits(pending2, 32);
    }

    /* Basic IRQs (64..71) are the low 8 bits. */
    uint32_t pending_basic = basic & 0xFFu;
    dispatch_bits(pending_basic, 64);
}

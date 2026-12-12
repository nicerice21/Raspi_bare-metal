/*
 * bcm2835.h - Peripheral register definitions for the BCM2835 SoC
 * (Raspberry Pi Zero / Zero W / Zero WH, ARM1176JZF-S at ARMv6).
 *
 * Note: on BCM2835 the ARM peripheral base is 0x20000000 (not 0x3F000000,
 * which is only used on the BCM2836/2837).
 */
#ifndef BCM2835_H
#define BCM2835_H

#include <stdint.h>

#define PERIPHERAL_BASE         0x20000000u

/* ------------------------------------------------------------------ */
/* MMIO access helpers                                                 */
/* ------------------------------------------------------------------ */

static inline uint32_t mmio_read(uint32_t addr)
{
    return *(volatile uint32_t *)addr;
}

static inline void mmio_write(uint32_t addr, uint32_t value)
{
    *(volatile uint32_t *)addr = value;
}

/* ------------------------------------------------------------------ */
/* GPIO                                                                */
/* ------------------------------------------------------------------ */

#define GPIO_BASE       (PERIPHERAL_BASE + 0x200000u)

#define GPFSEL0         (GPIO_BASE + 0x00u)
#define GPFSEL1         (GPIO_BASE + 0x04u)
#define GPFSEL2         (GPIO_BASE + 0x08u)
#define GPFSEL3         (GPIO_BASE + 0x0Cu)
#define GPFSEL4         (GPIO_BASE + 0x10u)
#define GPFSEL5         (GPIO_BASE + 0x14u)
#define GPSET0          (GPIO_BASE + 0x1Cu)
#define GPSET1          (GPIO_BASE + 0x20u)
#define GPCLR0          (GPIO_BASE + 0x28u)
#define GPCLR1          (GPIO_BASE + 0x2Cu)
#define GPLEV0          (GPIO_BASE + 0x34u)
#define GPPUD           (GPIO_BASE + 0x94u)
#define GPPUDCLK0       (GPIO_BASE + 0x98u)

/* GPIO alternate functions */
#define GPIO_FUNCTION_INPUT   0
#define GPIO_FUNCTION_OUTPUT  1
#define GPIO_FUNCTION_ALT0    4
#define GPIO_FUNCTION_ALT1    5
#define GPIO_FUNCTION_ALT2    6
#define GPIO_FUNCTION_ALT3    7
#define GPIO_FUNCTION_ALT4    3
#define GPIO_FUNCTION_ALT5    2

/* ------------------------------------------------------------------ */
/* UART0 (PL011)                                                       */
/* ------------------------------------------------------------------ */

#define UART0_BASE      (PERIPHERAL_BASE + 0x201000u)

#define UART0_DR        (UART0_BASE + 0x00u)
#define UART0_RSRECR    (UART0_BASE + 0x04u)
#define UART0_FR        (UART0_BASE + 0x18u)
#define UART0_IBRD      (UART0_BASE + 0x24u)
#define UART0_FBRD      (UART0_BASE + 0x28u)
#define UART0_LCRH      (UART0_BASE + 0x2Cu)
#define UART0_CR        (UART0_BASE + 0x30u)
#define UART0_IFLS      (UART0_BASE + 0x34u)
#define UART0_IMSC      (UART0_BASE + 0x38u)
#define UART0_ICR       (UART0_BASE + 0x44u)

#define UART0_FR_TXFF   (1u << 5)
#define UART0_FR_RXFE   (1u << 4)
#define UART0_FR_BUSY   (1u << 3)

/* UART0 (PL011) is clocked at 3 MHz by the firmware on the Pi Zero. */
#define UART0_CLOCK_HZ  3000000u

/* ------------------------------------------------------------------ */
/* System Timer (free-running 1 MHz)                                   */
/* ------------------------------------------------------------------ */

#define SYSTIMER_BASE   (PERIPHERAL_BASE + 0x3000u)

#define SYSTIMER_CS     (SYSTIMER_BASE + 0x00u)
#define SYSTIMER_CLO    (SYSTIMER_BASE + 0x04u)
#define SYSTIMER_CHI    (SYSTIMER_BASE + 0x08u)
#define SYSTIMER_C0     (SYSTIMER_BASE + 0x0Cu)
#define SYSTIMER_C1     (SYSTIMER_BASE + 0x10u)
#define SYSTIMER_C2     (SYSTIMER_BASE + 0x14u)
#define SYSTIMER_C3     (SYSTIMER_BASE + 0x18u)

#define SYSTIMER_MATCH0 (1u << 0)
#define SYSTIMER_MATCH1 (1u << 1)
#define SYSTIMER_MATCH2 (1u << 2)
#define SYSTIMER_MATCH3 (1u << 3)

/* ------------------------------------------------------------------ */
/* Interrupt controller                                                */
/* ------------------------------------------------------------------ */

#define INTC_BASE       (PERIPHERAL_BASE + 0xB200u)

#define INTC_IRQ_BASIC_PENDING  (INTC_BASE + 0x00u)
#define INTC_IRQ_PENDING_1      (INTC_BASE + 0x04u)
#define INTC_IRQ_PENDING_2      (INTC_BASE + 0x08u)
#define INTC_FIQ_CONTROL        (INTC_BASE + 0x0Cu)
#define INTC_ENABLE_IRQS_1      (INTC_BASE + 0x10u)
#define INTC_ENABLE_IRQS_2      (INTC_BASE + 0x14u)
#define INTC_ENABLE_BASIC_IRQS  (INTC_BASE + 0x18u)
#define INTC_DISABLE_IRQS_1     (INTC_BASE + 0x1Cu)
#define INTC_DISABLE_IRQS_2     (INTC_BASE + 0x20u)
#define INTC_DISABLE_BASIC_IRQS (INTC_BASE + 0x24u)

/* Interrupt numbers (BCM2835) */
#define IRQ_TIMER       0
#define IRQ_USB         9       /* in the "enable IRQs 1" register */

/* ------------------------------------------------------------------ */
/* Mailbox (ARM <-> VideoCore)                                         */
/* ------------------------------------------------------------------ */

#define MAILBOX_BASE    (PERIPHERAL_BASE + 0xB880u)

#define MAILBOX_READ    (MAILBOX_BASE + 0x00u)
#define MAILBOX_STATUS  (MAILBOX_BASE + 0x18u)   /* read mailbox status (EMPTY) */
#define MAILBOX_WRITE   (MAILBOX_BASE + 0x20u)
#define MAILBOX_WRITE_STATUS (MAILBOX_BASE + 0x38u) /* write mailbox status (FULL) */

#define MAILBOX_STATUS_EMPTY  0x40000000u
#define MAILBOX_STATUS_FULL   0x80000000u

#define MAILBOX_CHANNEL_PM    0
#define MAILBOX_CHANNEL_FB    1
#define MAILBOX_CHANNEL_PROP  8

/* ------------------------------------------------------------------ */
/* Address translation (ARM physical <-> VideoCore bus)                */
/* ------------------------------------------------------------------ */

#define GPU_CACHED_BASE      0x40000000u
#define GPU_UNCACHED_BASE    0xC0000000u

/* With the GPU L2 cache enabled the cached alias is coherent. */
#define GPU_MEM_BASE         GPU_CACHED_BASE

/* Convert an ARM physical address into a VideoCore bus address. */
#define BUS_ADDRESS(phys)    ((((uint32_t)(phys)) & ~0xC0000000u) | GPU_MEM_BASE)

/* Convert a VideoCore bus address (as returned by the mailbox) to ARM. */
#define ARM_ADDRESS(bus)     (((uint32_t)(bus)) & 0x3FFFFFFFu)

/* ------------------------------------------------------------------ */
/* USB host controller (driven by the USPi library)                    */
/* ------------------------------------------------------------------ */

#define ARM_USB_BASE        (PERIPHERAL_BASE + 0x980000u)

#endif /* BCM2835_H */

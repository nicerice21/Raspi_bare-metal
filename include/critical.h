/*
 * critical.h - interrupt-safe critical section (single core)
 *
 * Unlike a plain cpsid/cpsie pair, this preserves the previous interrupt
 * state. This is essential for code that can run both in thread context and
 * from within an IRQ handler (e.g. the malloc and HZ timer code, which USPi
 * reaches from its USB/DWC interrupt handlers): simply re-enabling interrupts
 * inside an IRQ handler would corrupt the nested-IRQ return path.
 */
#ifndef CRITICAL_H
#define CRITICAL_H

#include <stdint.h>

static inline uint32_t critical_enter(void)
{
    uint32_t cpsr;
    asm volatile ("mrs %0, cpsr" : "=r"(cpsr));
    asm volatile ("cpsid i" ::: "memory");
    return cpsr;
}

static inline void critical_leave(uint32_t cpsr)
{
    asm volatile ("msr cpsr_c, %0" : : "r"(cpsr) : "memory");
}

#endif /* CRITICAL_H */

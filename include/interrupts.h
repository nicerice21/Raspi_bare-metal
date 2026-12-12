/*
 * interrupts.h - BCM2835 interrupt controller
 */
#ifndef INTERRUPTS_H
#define INTERRUPTS_H

typedef void (*irq_handler_t)(void *param);

void interrupts_init(void);
void irq_register(unsigned int nIRQ, irq_handler_t handler, void *param);
void irq_enable(unsigned int nIRQ);
void irq_disable(unsigned int nIRQ);

void irq_enable_cpu(void);
void irq_disable_cpu(void);

/* Called from the assembly IRQ stub (never returns to the stub directly). */
void irq_dispatch(void);

#endif /* INTERRUPTS_H */

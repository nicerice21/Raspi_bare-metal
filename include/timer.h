/*
 * timer.h - System-timer based busy-wait and kernel (HZ) timers
 */
#ifndef TIMER_H
#define TIMER_H

#include <stdint.h>

/* Microseconds since boot (free-running 1 MHz system timer, 32-bit). */
uint32_t systimer_us(void);
void timer_wait_us(uint32_t us);
void timer_wait_ms(uint32_t ms);

/*
 * HZ timers used by USPi (StartKernelTimer/CancelKernelTimer) and the game.
 * The system timer compare channel 0 generates HZ ticks per second.
 */
#define HZ 100

void timer_init(void);

/* Kernel timer callback (matches USPi's TKernelTimerHandler exactly). */
typedef void (*kernel_timer_handler_t)(unsigned int handle, void *param, void *ctx);

unsigned int kernel_timer_start(unsigned int nHzDelay,
                                kernel_timer_handler_t handler,
                                void *param, void *ctx);
void kernel_timer_cancel(unsigned int handle);
void kernel_timer_poll(void);   /* called from the timer IRQ */

/* Millisecond tick counter incremented by the timer IRQ. */
extern volatile uint32_t g_tick_ms;

#endif /* TIMER_H */

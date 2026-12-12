/*
 * timer.c - System timer based delays and HZ kernel timers
 */
#include "bcm2835.h"
#include "critical.h"
#include "interrupts.h"
#include "timer.h"

#define KERNEL_TIMERS 16

volatile uint32_t g_tick_ms = 0;


typedef struct {
    kernel_timer_handler_t handler;
    void *param;
    void *ctx;
    uint32_t elapse_ms;
    int active;
} kernel_timer_t;

static kernel_timer_t s_timers[KERNEL_TIMERS];

uint32_t systimer_us(void)
{
    return mmio_read(SYSTIMER_CLO);
}

void timer_wait_us(uint32_t us)
{
    uint32_t start = systimer_us();
    while ((uint32_t)(systimer_us() - start) < us) {
        /* busy wait */
    }
}

void timer_wait_ms(uint32_t ms)
{
    timer_wait_us(ms * 1000u);
}

static void timer_irq_handler(void *param)
{
    (void)param;

    /* Clear the match interrupt. */
    mmio_write(SYSTIMER_CS, SYSTIMER_MATCH0);

    /* Re-arm the compare channel for the next tick. */
    uint32_t next = mmio_read(SYSTIMER_C0) + (1000000u / HZ);
    mmio_write(SYSTIMER_C0, next);
    if ((int32_t)(next - systimer_us()) < 0) {
        next = systimer_us() + (1000000u / HZ);
        mmio_write(SYSTIMER_C0, next);
    }

    g_tick_ms += (1000u / HZ);
    kernel_timer_poll();
}

void timer_init(void)
{
    unsigned int i;

    g_tick_ms = 0;
    for (i = 0; i < KERNEL_TIMERS; i++) {
        s_timers[i].active = 0;
    }

    mmio_write(SYSTIMER_C0, systimer_us() + (1000000u / HZ));
    mmio_write(SYSTIMER_CS, SYSTIMER_MATCH0);

    irq_register(IRQ_TIMER, timer_irq_handler, 0);
    irq_enable(IRQ_TIMER);
}

unsigned int kernel_timer_start(unsigned int nHzDelay,
                                kernel_timer_handler_t handler,
                                void *param, void *ctx)
{
    unsigned int i;
    uint32_t cpsr = critical_enter();
    for (i = 0; i < KERNEL_TIMERS; i++) {
        if (!s_timers[i].active) {
            s_timers[i].active = 1;
            s_timers[i].handler = handler;
            s_timers[i].param = param;
            s_timers[i].ctx = ctx;
            s_timers[i].elapse_ms = g_tick_ms + nHzDelay * (1000u / HZ);
            critical_leave(cpsr);
            return i + 1;
        }
    }
    critical_leave(cpsr);
    return 0;
}

void kernel_timer_cancel(unsigned int handle)
{
    if (handle >= 1 && handle <= KERNEL_TIMERS) {
        uint32_t cpsr = critical_enter();
        s_timers[handle - 1].active = 0;
        critical_leave(cpsr);
    }
}

void kernel_timer_poll(void)
{
    unsigned int i;
    for (i = 0; i < KERNEL_TIMERS; i++) {
        if (s_timers[i].active) {
            if ((int32_t)(s_timers[i].elapse_ms - g_tick_ms) <= 0) {
                kernel_timer_handler_t handler = s_timers[i].handler;
                void *param = s_timers[i].param;
                void *ctx = s_timers[i].ctx;
                s_timers[i].active = 0;
                if (handler) {
                    handler(i + 1, param, ctx);
                }
            }
        }
    }
}

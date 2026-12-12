/*
 * kernel.c - bare-metal falling-block game on the Raspberry Pi Zero WH
 *
 * Bring-up order: UART -> heap -> framebuffer -> interrupts/timer -> USB
 * keyboard (USPi) -> game loop.
 */
#include <stdbool.h>
#include <stdint.h>

#include "uspi_shim.h"
#include "bcm2835.h"
#include "uart.h"
#include "timer.h"
#include "interrupts.h"
#include "framebuffer.h"
#include "gfx.h"
#include "mailbox.h"
#include "malloc.h"
#include "keyboard.h"
#include "game.h"
#include "libc.h"

/* ------------------------------------------------------------------ */
/* ACT LED heartbeat (active-low, GPIO47 on the Pi Zero / Zero W)      */
/* ------------------------------------------------------------------ */

static void led_init(void)
{
    uint32_t v = mmio_read(GPFSEL4);
    v &= ~(7u << 21);        /* GPIO47 func field */
    v |= (1u << 21);         /* output */
    mmio_write(GPFSEL4, v);
    mmio_write(GPSET1, 1u << 15);   /* off (active-low) */
}

static void led_set(bool on)
{
    if (on) {
        mmio_write(GPCLR1, 1u << 15);   /* drive low -> LED on */
    } else {
        mmio_write(GPSET1, 1u << 15);   /* drive high -> LED off */
    }
}

/* ------------------------------------------------------------------ */
/* Main                                                                */
/* ------------------------------------------------------------------ */

#define REPEAT_START_US  220000u
#define REPEAT_RATE_US    45000u

void kernel_main(void)
{
    uart_init();
    uart_puts("\r\n============================================\r\n");
    uart_puts(" Raspi Zero bare-metal falling-block game\r\n");
    uart_puts("============================================\r\n");

    malloc_init();

    if (framebuffer_init(640, 480, 32) != 0) {
        uart_puts("ERROR: framebuffer init failed\r\n");
        for (;;) {
            /* halt */
        }
    }
    gfx_init();
    uart_puts("Framebuffer: ");
    {
        char buf[64];
        snprintf(buf, sizeof buf, "%u x %u, pitch %u, base 0x%08x\r\n",
                 framebuffer_width(), framebuffer_height(),
                 framebuffer_pitch(), framebuffer_address());
        uart_puts(buf);
    }

    interrupts_init();
    timer_init();

    led_init();

    /* USB keyboard power and enumeration. */
    irq_enable_cpu();

    uart_puts("Initializing USB...\r\n");
    if (!USPiInitialize()) {
        uart_puts("ERROR: USPiInitialize failed\r\n");
    } else if (USPiKeyboardAvailable()) {
        keyboard_init();
        uart_puts("Keyboard ready\r\n");
    } else {
        uart_puts("WARNING: no USB keyboard found\r\n");
    }

    game_init();

    /* Main loop. */
    uint32_t repeat_left = 0;
    uint32_t repeat_right = 0;
    uint32_t repeat_down = 0;
    uint32_t led_last_toggle = systimer_us();
    bool led_on = false;

    for (;;) {
        uint32_t now = systimer_us();

        /* Heartbeat LED (1 Hz). */
        if ((uint32_t)(now - led_last_toggle) >= 500000u) {
            led_last_toggle = now;
            led_on = !led_on;
            led_set(led_on);
        }

        keyboard_poll();

        /* Discrete (edge) inputs. */
        if (keyboard_pressed(KBD_UP) || keyboard_pressed(KBD_X)) {
            game_rotate_cw();
        }
        if (keyboard_pressed(KBD_Z)) {
            game_rotate_ccw();
        }
        if (keyboard_pressed(KBD_SPACE)) {
            game_hard_drop();
        }
        if (keyboard_pressed(KBD_P)) {
            game_toggle_pause();
        }
        if (keyboard_pressed(KBD_R)) {
            game_restart();
        }

        /* Held inputs with auto-repeat. */
        if (keyboard_pressed(KBD_LEFT)) {
            game_move_left();
            repeat_left = now + REPEAT_START_US;
        } else if (keyboard_held(KBD_LEFT)) {
            if ((int32_t)(now - repeat_left) >= 0) {
                game_move_left();
                repeat_left = now + REPEAT_RATE_US;
            }
        } else {
            repeat_left = 0;
        }

        if (keyboard_pressed(KBD_RIGHT)) {
            game_move_right();
            repeat_right = now + REPEAT_START_US;
        } else if (keyboard_held(KBD_RIGHT)) {
            if ((int32_t)(now - repeat_right) >= 0) {
                game_move_right();
                repeat_right = now + REPEAT_RATE_US;
            }
        } else {
            repeat_right = 0;
        }

        if (keyboard_pressed(KBD_DOWN)) {
            game_soft_drop();
            repeat_down = now + REPEAT_START_US;
        } else if (keyboard_held(KBD_DOWN)) {
            if ((int32_t)(now - repeat_down) >= 0) {
                game_soft_drop();
                repeat_down = now + REPEAT_RATE_US;
            }
        } else {
            repeat_down = 0;
        }

        game_poll();
    }
}

/*
 * kernel.c - bare-metal falling-block game on the Raspberry Pi Zero WH
 *
 * Bring-up order: LED -> UART -> heap -> framebuffer -> interrupts/timer ->
 * USB keyboard (USPi) -> game loop.
 *
 * The on-board ACT LED (active-low, GPIO47) is used as an early boot/progress
 * indicator so a bare board can be checked quickly, before HDMI/UART/USB are
 * verified:
 *
 *   on (~0.1 s after reset)   kernel is executing
 *   1 blink                   UART initialized
 *   2 blinks                  framebuffer acquired (HDMI)
 *   3 blinks                  timer + interrupt controller initialized
 *   4 blinks                  USB initialized
 *   5 blinks                  USB initialization failed (game still runs)
 *   fast blink (forever)      fatal error (e.g. framebuffer failed)
 *   solid on                  fully booted, game running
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
/* ACT LED (active-low, GPIO47 on the Pi Zero / Zero W)                */
/* ------------------------------------------------------------------ */

static void led_init(void)
{
    uint32_t v = mmio_read(GPFSEL4);
    v &= ~(7u << 21);        /* GPIO47 function select field */
    v |= (1u << 21);         /* output */
    mmio_write(GPFSEL4, v);
    mmio_write(GPSET1, 1u << 15);   /* off (active-low) */
}

static void led_set(bool on)
{
    if (on) {
        mmio_write(GPCLR1, 1u << 15);   /* drive low  -> LED on */
    } else {
        mmio_write(GPSET1, 1u << 15);   /* drive high -> LED off */
    }
}

static void led_blink(int count)
{
    int i;
    for (i = 0; i < count; i++) {
        led_set(true);
        timer_wait_ms(80);
        led_set(false);
        timer_wait_ms(120);
    }
}

/* Continuous fast blink; never returns. */
static void led_panic(void)
{
    for (;;) {
        led_set(true);
        timer_wait_ms(150);
        led_set(false);
        timer_wait_ms(150);
    }
}

/* ------------------------------------------------------------------ */
/* Main                                                                */
/* ------------------------------------------------------------------ */

#define REPEAT_START_US  220000u
#define REPEAT_RATE_US    45000u

/* USB keyboard support. When no USB device is connected, USPi's very first
 * DWC register read can stall the ARM (the controller is unpowered), so USB
 * init is OFF by default. Set to 1 (and connect a keyboard) to enable it. */
#define ENABLE_USB_KEYBOARD 0

void kernel_main(void)
{
    /* Earliest possible liveness signal: light the LED first thing. */
    led_init();
    led_set(true);
    timer_wait_ms(120);
    led_set(false);

    uart_init();
    uart_puts("\r\n============================================\r\n");
    uart_puts(" Raspi Zero bare-metal falling-block game\r\n");
    uart_puts("============================================\r\n");
    uart_puts(" UART controls: a/d=left/right  s=soft drop\r\n");
    uart_puts("                w/x=rotate cw  z=rotate ccw  space=hard drop\r\n");
    uart_puts("                p=pause  r=restart\r\n");
    led_blink(1);                     /* UART OK */

    malloc_init();

    if (framebuffer_init(640, 480, 32) != 0) {
        uart_puts("ERROR: framebuffer init failed\r\n");
        led_panic();                  /* fatal: fast blink forever */
    }
    gfx_init();
    {
        char buf[80];
        snprintf(buf, sizeof buf,
                 "Framebuffer: %u x %u, pitch %u, depth %u, raw 0x%08x, base 0x%08x\r\n",
                 framebuffer_width(), framebuffer_height(),
                 framebuffer_pitch(), framebuffer_depth(),
                 framebuffer_raw_pointer(), framebuffer_address());
        uart_puts(buf);
    }

    led_blink(2);                     /* framebuffer OK */

    interrupts_init();
    led_blink(3);                     /* ready */

#if ENABLE_USB_KEYBOARD
    timer_init();
    irq_enable_cpu();

    /* Power the USB host controller BEFORE USPi reads its registers: reading
     * an unpowered DWC register hangs the ARM (no timeout possible). */
    uart_puts("powering USB on...\r\n");
    {
        int pon = mailbox_set_power_state(3, 1);
        char buf[40];
        snprintf(buf, sizeof buf, "USB power: %s\r\n", pon ? "on" : "failed");
        uart_puts(buf);
    }

    uart_puts("Initializing USB...\r\n");
    if (!USPiInitialize()) {
        uart_puts("ERROR: USPiInitialize failed\r\n");
        led_blink(5);
    } else if (USPiKeyboardAvailable()) {
        keyboard_init();
        uart_puts("Keyboard ready\r\n");
        led_blink(4);
    } else {
        uart_puts("WARNING: no USB keyboard found\r\n");
        led_blink(4);
    }
#else
    uart_puts("USB keyboard disabled (no USB device, IRQs off)\r\n");
#endif

    game_init();

    uart_puts("game running\r\n");

    /* Fully booted: LED stays on. */
    led_set(true);

    uint32_t repeat_left = 0;
    uint32_t repeat_right = 0;
    uint32_t repeat_down = 0;

    for (;;) {
        uint32_t now = systimer_us();

        keyboard_poll();

        /* UART input (fallback when no USB keyboard). Drain all pending
         * characters and map them to game actions. */
        {
            int c;
            while ((c = uart_getc()) >= 0) {
                uart_putc((char)c);   /* echo so the terminal shows what was typed */
                switch (c) {
                case 'a': case 'A': case 'j': case 'J': case 'h': case 'H':
                    game_move_left();
                    break;
                case 'd': case 'D': case 'l': case 'L':
                    game_move_right();
                    break;
                case 's': case 'S': case 'k': case 'K':
                case '\r': case '\n':
                    game_soft_drop();
                    break;
                case 'w': case 'W': case 'x': case 'X':
                    game_rotate_cw();
                    break;
                case 'z': case 'Z':
                    game_rotate_ccw();
                    break;
                case ' ':
                    game_hard_drop();
                    break;
                case 'p': case 'P':
                    game_toggle_pause();
                    break;
                case 'r': case 'R':
                    game_restart();
                    break;
                default:
                    break;
                }
            }
        }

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

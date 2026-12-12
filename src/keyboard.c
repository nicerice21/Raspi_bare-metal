/*
 * keyboard.c - USB keyboard input via USPi raw-mode reports.
 *
 * The raw handler is invoked (in interrupt context) whenever the keyboard
 * sends a status report; report contents are the set of currently-held keys.
 * We store that as a bitmask and edge-detect presses in keyboard_poll().
 */
#include "uspi_shim.h"
#include "keyboard.h"

static volatile uint32_t s_held[8];   /* set from the USPi IRQ handler */
static uint32_t s_cur[8];             /* last frame (snapshot)        */
static uint32_t s_prev[8];            /* frame before that            */

static void key_status_handler_raw(unsigned char ucModifiers,
                                   const unsigned char RawKeys[6])
{
    unsigned int i;
    (void)ucModifiers;

    for (i = 0; i < 8; i++) {
        s_held[i] = 0;
    }
    for (i = 0; i < 6; i++) {
        if (RawKeys[i] != 0) {
            s_held[RawKeys[i] >> 5] |= 1u << (RawKeys[i] & 31);
        }
    }
}

void keyboard_init(void)
{
    unsigned int i;
    for (i = 0; i < 8; i++) {
        s_held[i] = 0;
        s_cur[i] = 0;
        s_prev[i] = 0;
    }
    USPiKeyboardRegisterKeyStatusHandlerRaw(key_status_handler_raw);
}

void keyboard_poll(void)
{
    unsigned int i;
    for (i = 0; i < 8; i++) {
        s_prev[i] = s_cur[i];
        s_cur[i] = s_held[i];
    }
}

static int key_bit(uint8_t usage)
{
    return (s_cur[usage >> 5] >> (usage & 31)) & 1;
}

static int key_prev_bit(uint8_t usage)
{
    return (s_prev[usage >> 5] >> (usage & 31)) & 1;
}

bool keyboard_held(uint8_t usage)
{
    return key_bit(usage) != 0;
}

bool keyboard_pressed(uint8_t usage)
{
    return key_bit(usage) && !key_prev_bit(usage);
}

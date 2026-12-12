/*
 * keyboard.h - game keyboard input (backed by USPi raw HID reports)
 */
#ifndef KEYBOARD_H
#define KEYBOARD_H

#include <stdint.h>
#include <stdbool.h>

/* HID keyboard usage codes used by the game. */
#define KBD_LEFT   0x50
#define KBD_RIGHT  0x4F
#define KBD_DOWN   0x51
#define KBD_UP     0x52
#define KBD_SPACE  0x2C
#define KBD_Z      0x1D
#define KBD_X      0x1B
#define KBD_P      0x13
#define KBD_R      0x15
#define KBD_ESC    0x29
#define KBD_ENTER  0x28

/* Register the USPi raw keyboard handler. Call after USPiInitialize(). */
void keyboard_init(void);

/* Snapshot the held-key state once per frame (call at the start of each loop). */
void keyboard_poll(void);

/* True while the key is currently held. */
bool keyboard_held(uint8_t usage);

/* True only on the first frame the key went down (edge-detected). */
bool keyboard_pressed(uint8_t usage);

#endif /* KEYBOARD_H */

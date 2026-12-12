/*
 * mailbox.h - ARM <-> VideoCore mailbox communication
 */
#ifndef MAILBOX_H
#define MAILBOX_H

#include <stdint.h>

/* Send a value, block for the reply; returns the reply value (0 on success
 * for the framebuffer channel, or the echoed bus address for property tags). */
uint32_t mailbox_call(uint8_t channel, uint32_t value);

/* Set the power state of a device (device id 3 = USB). Returns 1 on success. */
int mailbox_set_power_state(uint32_t device_id, uint32_t on);

/* Read the board Ethernet MAC address (6 bytes). Returns 1 on success. */
int mailbox_get_mac_address(uint8_t mac[6]);

/* Read a clock rate in Hz (clock id 2 = UART). Returns 0 on failure. */
uint32_t mailbox_get_clock_rate(uint32_t clock_id);

#endif /* MAILBOX_H */

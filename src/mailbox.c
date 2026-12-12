/*
 * mailbox.c - ARM <-> VideoCore mailbox (channels 1 and 8)
 */
#include "bcm2835.h"
#include "mailbox.h"
#include "timer.h"

#define PROPTAG_END             0x00000000u
#define PROPTAG_SET_POWER_STATE 0x00028001u
#define PROPTAG_GET_MAC_ADDRESS 0x00010003u
#define PROPTAG_GET_CLOCK_RATE  0x00030002u

#define CLOCK_ID_UART           2

#define POWER_STATE_ON          (1u << 0)
#define POWER_STATE_WAIT        (1u << 1)
#define POWER_STATE_NO_DEVICE   (1u << 1)

/* How long to wait for a mailbox reply before giving up. */
#define MAILBOX_TIMEOUT_US      1000000u  /* 1 s */

uint32_t mailbox_call(uint8_t channel, uint32_t value)
{
    uint32_t data;
    uint32_t deadline;

    /* Combine buffer address (low 28 bits) and channel (low 4 bits). */
    data = ((value & ~0xFu) | channel);

    /* Wait until the write mailbox is not full, then write. */
    while (mmio_read(MAILBOX_WRITE_STATUS) & MAILBOX_STATUS_FULL) {
        /* spin */
    }
    mmio_write(MAILBOX_WRITE, data);

    /* Wait for a reply on our channel, but never block forever: if the VC
     * does not answer (e.g. a malformed/unsupported request) we time out so
     * that boot (and the game) can continue anyway. */
    deadline = systimer_us() + MAILBOX_TIMEOUT_US;
    for (;;) {
        if (!(mmio_read(MAILBOX_STATUS) & MAILBOX_STATUS_EMPTY)) {
            uint32_t reply = mmio_read(MAILBOX_READ);
            if ((reply & 0xFu) == channel) {
                return reply & ~0xFu;
            }
        }
        if ((int32_t)(systimer_us() - deadline) >= 0) {
            return 0xFFFFFFFFu;   /* timeout */
        }
    }
}

/* A single-tag property buffer, 16-byte aligned as required by the VC. */
#define PROP_BUFFER_WORDS 32

int mailbox_property_tag(uint32_t tag, uint32_t *value, uint32_t value_words,
                         uint32_t request_words)
{
    __attribute__((aligned(16))) uint32_t buffer[PROP_BUFFER_WORDS];
    unsigned int i;

    for (i = 0; i < PROP_BUFFER_WORDS; i++) {
        buffer[i] = 0;
    }

    /* Header: total size (bytes), request code.
     * Layout: [0]=size, [1]=code, then the tag (3 words) + value words, then
     * one end-tag word. Total words = 6 + value_words. */
    buffer[0] = (unsigned int)((6 + value_words) * 4);
    buffer[1] = 0;

    /* Tag: id, value buffer size, request length (bit 31 cleared).
     * NOTE: buffer size and request length are both in BYTES. */
    buffer[2] = tag;
    buffer[3] = value_words * 4;
    buffer[4] = (request_words * 4) & ~0x80000000u;

    /* Copy the request value words at index 5.. */
    for (i = 0; i < request_words && i < value_words; i++) {
        buffer[5 + i] = value[i];
    }

    uint32_t result = mailbox_call(MAILBOX_CHANNEL_PROP, BUS_ADDRESS((uint32_t)(uintptr_t)buffer));

    if (result != BUS_ADDRESS((uint32_t)(uintptr_t)buffer)) {
        return 0;
    }
    if (buffer[1] != 0x80000000u) {   /* not CODE_RESPONSE_SUCCESS */
        return 0;
    }
    if (!(buffer[4] & 0x80000000u)) { /* response flag not set */
        return 0;
    }

    /* Copy the response value words back. */
    for (i = 0; i < value_words; i++) {
        value[i] = buffer[5 + i];
    }
    return 1;
}

int mailbox_set_power_state(uint32_t device_id, uint32_t on)
{
    uint32_t v[2];
    v[0] = device_id & 0xFFFFu;
    v[1] = (on ? POWER_STATE_ON : 0) | POWER_STATE_WAIT;

    if (!mailbox_property_tag(PROPTAG_SET_POWER_STATE, v, 2, 2)) {
        return 0;
    }
    if (v[1] & POWER_STATE_NO_DEVICE) {
        return 0;
    }
    return (v[1] & POWER_STATE_ON) ? 1 : 0;
}

int mailbox_get_mac_address(uint8_t mac[6])
{
    uint32_t v[2];
    v[0] = 0;
    v[1] = 0;

    if (!mailbox_property_tag(PROPTAG_GET_MAC_ADDRESS, v, 2, 0)) {
        return 0;
    }

    /* The MAC is returned as 6 bytes in v[0..1]. */
    mac[0] = (uint8_t)(v[0] & 0xFF);
    mac[1] = (uint8_t)((v[0] >> 8) & 0xFF);
    mac[2] = (uint8_t)((v[0] >> 16) & 0xFF);
    mac[3] = (uint8_t)((v[0] >> 24) & 0xFF);
    mac[4] = (uint8_t)(v[1] & 0xFF);
    mac[5] = (uint8_t)((v[1] >> 8) & 0xFF);
    return 1;
}

uint32_t mailbox_get_clock_rate(uint32_t clock_id)
{
    uint32_t v[2];
    v[0] = clock_id;
    v[1] = 0;

    if (!mailbox_property_tag(PROPTAG_GET_CLOCK_RATE, v, 2, 1)) {
        return 0;
    }
    return v[1];
}

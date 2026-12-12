/*
 * framebuffer.h - HDMI framebuffer via the legacy mailbox (channel 1)
 */
#ifndef FRAMEBUFFER_H
#define FRAMEBUFFER_H

#include <stdint.h>

/* Initialize a framebuffer. Returns 0 on success. */
int  framebuffer_init(uint32_t width, uint32_t height, uint32_t depth);

uint32_t framebuffer_address(void);   /* ARM-accessible pixel buffer */
uint32_t framebuffer_raw_pointer(void); /* bus address as returned by the VC */
uint32_t framebuffer_width(void);
uint32_t framebuffer_height(void);
uint32_t framebuffer_pitch(void);     /* bytes per row */
uint32_t framebuffer_depth(void);     /* bits per pixel */

#endif /* FRAMEBUFFER_H */

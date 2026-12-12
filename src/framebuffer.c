/*
 * framebuffer.c - request an HDMI framebuffer from the VideoCore using the
 * legacy mailbox interface (channel 1).
 */
#include "bcm2835.h"
#include "mailbox.h"
#include "framebuffer.h"

#define FB_INFO_ALIGN __attribute__((aligned(16)))

typedef struct {
    uint32_t width;       /* physical display width */
    uint32_t height;      /* physical display height */
    uint32_t vwidth;      /* virtual (buffer) width */
    uint32_t vheight;     /* virtual (buffer) height */
    uint32_t pitch;       /* bytes per row (set by GPU) */
    uint32_t depth;       /* bits per pixel */
    uint32_t offset_x;
    uint32_t offset_y;
    uint32_t ptr;         /* buffer bus address (set by GPU) */
    uint32_t size;        /* buffer size (set by GPU) */
} fb_info_t;

static FB_INFO_ALIGN fb_info_t s_info;
static uint32_t s_fb_addr;
static int s_initialized;

int framebuffer_init(uint32_t width, uint32_t height, uint32_t depth)
{
    s_info.width = width;
    s_info.height = height;
    s_info.vwidth = width;
    s_info.vheight = height;
    s_info.pitch = 0;
    s_info.depth = depth;
    s_info.offset_x = 0;
    s_info.offset_y = 0;
    s_info.ptr = 0;
    s_info.size = 0;

    uint32_t result = mailbox_call(MAILBOX_CHANNEL_FB,
                                   BUS_ADDRESS((uint32_t)(uintptr_t)&s_info));

    if (result != 0) {
        return -1;
    }
    if (s_info.ptr == 0 || s_info.size == 0) {
        return -2;
    }

    s_fb_addr = ARM_ADDRESS(s_info.ptr);
    s_initialized = 1;
    return 0;
}

uint32_t framebuffer_address(void) { return s_fb_addr; }
uint32_t framebuffer_width(void)   { return s_info.width; }
uint32_t framebuffer_height(void)  { return s_info.height; }
uint32_t framebuffer_pitch(void)   { return s_info.pitch; }
uint32_t framebuffer_depth(void)   { return s_info.depth; }

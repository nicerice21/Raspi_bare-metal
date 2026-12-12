/*
 * malloc.c - tiny heap allocator using fixed-size bucket free-lists.
 *
 * The heap lives in a fixed region (0x400000..0x800000), safely above the
 * kernel image and below the GPU framebuffer.  Allocations larger than the
 * biggest bucket are carved from the top with no reclaim (fine for USPi's
 * typical usage).  All returned pointers are 16-byte aligned.
 */
#include <stdint.h>
#include "critical.h"
#include "malloc.h"

#define BLOCK_ALIGN 16
#define ALIGN_MASK  (BLOCK_ALIGN - 1)

#define HEAP_START 0x400000u
#define HEAP_END   0x800000u

#define BLOCK_MAGIC 0x424C4D43u

typedef struct block_header {
    uint32_t magic;
    uint32_t size;            /* usable size (the bucket size) */
    struct block_header *next;
    uint32_t reserved;
} block_header_t;

typedef struct bucket {
    uint32_t size;
    block_header_t *free_list;
} bucket_t;

static bucket_t s_buckets[] = {
    { 0x40,    0 },
    { 0x400,   0 },
    { 0x1000,  0 },
    { 0x4000,  0 },
    { 0x40000, 0 },
    { 0x80000, 0 },
    { 0,       0 }
};

static uint8_t *s_next_block = (uint8_t *)HEAP_START;

static uint32_t align16(uint32_t x)
{
    return (x + ALIGN_MASK) & ~(uint32_t)ALIGN_MASK;
}

void malloc_init(void)
{
    uint32_t cpsr = critical_enter();
    s_next_block = (uint8_t *)HEAP_START;
    unsigned int i;
    for (i = 0; s_buckets[i].size != 0; i++) {
        s_buckets[i].free_list = 0;
    }
    critical_leave(cpsr);
}

void *malloc(unsigned int size)
{
    bucket_t *b;
    uint32_t alloc;

    if (size == 0) {
        size = 1;
    }

    /* Find a bucket that fits; the last bucket ({0}) means "oversized". */
    for (b = s_buckets; b->size != 0; b++) {
        if (size <= b->size) {
            break;
        }
    }
    alloc = b->size ? b->size : size;

    uint32_t cpsr = critical_enter();

    block_header_t *h = b->free_list;
    if (h != 0) {
        b->free_list = h->next;
    } else {
        h = (block_header_t *)s_next_block;
        s_next_block += align16(sizeof(block_header_t) + alloc);
        if ((uintptr_t)s_next_block > HEAP_END) {
            critical_leave(cpsr);
            return 0;   /* out of memory */
        }
        h->magic = BLOCK_MAGIC;
        h->size = alloc;
    }
    critical_leave(cpsr);

    h->next = 0;
    return (void *)((uint8_t *)h + sizeof(block_header_t));
}

void free(void *p)
{
    if (p == 0) {
        return;
    }

    block_header_t *h = (block_header_t *)((uint8_t *)p - sizeof(block_header_t));
    if (h->magic != BLOCK_MAGIC) {
        return;
    }

    uint32_t cpsr = critical_enter();
    bucket_t *b;
    for (b = s_buckets; b->size != 0; b++) {
        if (b->size == h->size) {
            h->next = b->free_list;
            b->free_list = h;
            break;
        }
    }
    critical_leave(cpsr);
}

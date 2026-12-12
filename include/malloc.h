/*
 * malloc.h - tiny heap allocator (bucket free-lists)
 */
#ifndef MALLOC_H
#define MALLOC_H

void *malloc(unsigned int nSize);
void free(void *pBlock);
void malloc_init(void);

#endif /* MALLOC_H */

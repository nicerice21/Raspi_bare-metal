/*
 * uspi_shim.h - include the USPi public API without pulling in uspi/types.h.
 *
 * <uspi.h> uses 'u8' in its MIDI function declarations but does not include
 * uspi/types.h itself. Including uspi/types.h would drag in its own size_t
 * typedef, which can clash with <stddef.h>. So provide the single missing
 * identifier here before including the USPi header.
 */
#ifndef USPI_SHIM_H
#define USPI_SHIM_H

typedef unsigned char u8;

#include <uspi.h>

#endif /* USPI_SHIM_H */

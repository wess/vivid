#ifndef VIVID_LINUX_LIBRARY_H
#define VIVID_LINUX_LIBRARY_H

#include <stdbool.h>
#include <stddef.h>

/* Used when they are installed, without linking to them. */
typedef struct { const char *name; void *slot; } LinuxSymbol;
bool linux_library(const char *file, const LinuxSymbol *symbols, size_t count);

#endif

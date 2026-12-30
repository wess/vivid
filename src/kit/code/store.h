#ifndef VV_CODE_STORE_H
#define VV_CODE_STORE_H

#include "scan.h"

typedef struct { size_t start; VvScan state; } VvStoredLine;
struct VividCodeLines {
    VividLanguage language;
    char *text;
    size_t bytes;
    VvStoredLine *lines;
    size_t count;
    size_t scanned;
};
enum { VV_STORE_MOST = 64 * 1024 * 1024 };

#endif

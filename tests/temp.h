#ifndef VIVID_TEMP_H
#define VIVID_TEMP_H

/* Include it first, because it asks the system for more names. */
#if !defined(_WIN32)
#ifndef _GNU_SOURCE
#define _GNU_SOURCE 1
#endif
#ifndef _DARWIN_C_SOURCE
#define _DARWIN_C_SOURCE 1
#endif
#endif
#include <stdbool.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#if defined(_WIN32)
#include <windows.h>
#include <direct.h>
#include <io.h>
#undef NEAR
static inline bool temp_folder(char *out, size_t room) {
    static unsigned count;
    char base[200];
    const DWORD n = GetTempPathA(sizeof(base), base);
    return n && n < sizeof(base) && snprintf(out, room, "%svivid%lu.%u", base, GetCurrentProcessId(),
        count++) > 0 && !_mkdir(out);
}
#else
#include <sys/stat.h>
#include <unistd.h>
static inline bool temp_folder(char *out, size_t room) {
    const char *base = getenv("TMPDIR");
    return snprintf(out, room, "%s/vividXXXXXX", base && strlen(base) < 200 ? base : "/tmp") < (int)room &&
        mkdtemp(out);
}
#endif

#endif

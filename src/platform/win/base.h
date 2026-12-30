#ifndef VIVID_WIN_BASE_H
#define VIVID_WIN_BASE_H

#undef _WIN32_WINNT
#define _WIN32_WINNT 0x0a00
#define COBJMACROS
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#include "../../internal.h"

#include <windows.h>

#define RELEASE(type, object) do { if (object) { type##_Release(object); (object) = NULL; } } while (0)

/* The caller frees both kinds of text. */
WCHAR *win_wide(const char *text);
char *win_utf8(const WCHAR *text, int units); /* Below zero reads to the end. */
bool win_append(char **list, size_t *used, const WCHAR *path);
FARPROC win_load(const WCHAR *library, const char *name);
#define WIN_LOAD(type, library, name) ((type)(void (*)(void))win_load((library), (name)))

#endif

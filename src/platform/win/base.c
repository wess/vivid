#if defined(_WIN32)
#include "base.h"

WCHAR *win_wide(const char *text) {
    const int n = text ? MultiByteToWideChar(CP_UTF8, 0, text, -1, NULL, 0) : 0;
    WCHAR *out = n > 0 ? malloc((size_t)n * sizeof(*out)) : NULL;
    if (out && !MultiByteToWideChar(CP_UTF8, 0, text, -1, out, n)) { free(out); return NULL; }
    return out;
}

char *win_utf8(const WCHAR *text, int units) {
    if (!text) return NULL;
    const int n = units ? WideCharToMultiByte(CP_UTF8, 0, text, units, NULL, 0, NULL, NULL) : 0;
    if (units && n <= 0) return NULL;
    char *out = malloc((size_t)n + 1);
    if (!out) return NULL;
    if (n && !WideCharToMultiByte(CP_UTF8, 0, text, units, out, n, NULL, NULL)) { free(out); return NULL; }
    out[n] = 0;
    return out;
}

bool win_append(char **list, size_t *used, const WCHAR *path) {
    char *text = win_utf8(path, -1);
    const size_t n = text ? strlen(text) : 0;
    char *grown = n ? realloc(*list, *used + n + 2) : NULL;
    if (grown) {
        *list = grown;
        if (*used) grown[(*used)++] = '\n';
        memcpy(grown + *used, text, n + 1);
        *used += n;
    }
    free(text);
    return grown != NULL;
}

FARPROC win_load(const WCHAR *library, const char *name) {
    HMODULE module = LoadLibraryExW(library, NULL, LOAD_LIBRARY_SEARCH_SYSTEM32);
    return module ? GetProcAddress(module, name) : NULL;
}
#else
typedef int vivid_base_win_unused;
#endif

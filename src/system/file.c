#include "../internal.h"

#ifdef _WIN32
#include <windows.h>

wchar_t *vv_widen(const char *text) {
    const int n = text ? MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, text, -1, NULL, 0) : 0;
    wchar_t *out = n > 0 ? malloc((size_t)n * sizeof(*out)) : NULL;
    if (out) MultiByteToWideChar(CP_UTF8, 0, text, -1, out, n);
    return out;
}

static FILE *open_file(const char *path) {
    WCHAR *name = vv_widen(path);
    FILE *file = name ? _wfopen(name, L"rb") : NULL;
    free(name);
    return file;
}
#else
#include <sys/stat.h>

static FILE *open_file(const char *path) {
    struct stat info;
    return !stat(path, &info) && S_ISREG(info.st_mode) ? fopen(path, "rb") : NULL;
}
#endif

char *vv_read_file(const char *path, size_t most, size_t *bytes) {
    *bytes = 0;
    FILE *file = path && *path ? open_file(path) : NULL;
    if (!file) return NULL;
    char *data = NULL;
    size_t used = 0, size = 0;
    for (;;) {
        if (used == size) {
            const size_t next = size ? size * 2 : 16384, room = next > most ? most + 1 : next;
            char *grown = used <= most ? realloc(data, room) : NULL;
            if (!grown) { free(data); fclose(file); return NULL; }
            data = grown;
            size = room;
        }
        const size_t n = fread(data + used, 1, size - used, file);
        if (!n) break;
        used += n;
    }
    const bool failed = ferror(file) != 0;
    fclose(file);
    if (failed || used > most) { free(data); return NULL; }
    *bytes = used;
    return data;
}

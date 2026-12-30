#include "../input.h"

static char lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }

const char *const *vv_accept(Vivid *ui, const char *const *accept) {
    enum { MOST = 256 };
    size_t count = 0;
    while (accept && accept[count] && count < MOST) count++;
    if (!count) return NULL;
    const char **all = vv_alloc(&ui->arena, (count + 1) * sizeof(*all));
    if (!all) return NULL;
    size_t kept = 0;
    for (size_t i = 0; i < count; ++i) {
        const char *from = accept[i];
        while (*from == ' ' || *from == '.' || *from == '*') from++;
        size_t bytes = strlen(from);
        while (bytes && from[bytes - 1] == ' ') bytes--;
        char *text = bytes ? vv_string(&ui->arena, from, bytes) : NULL;
        for (char *p = text; p && *p; ++p) *p = lower(*p);
        if (text) all[kept++] = text;
    }
    all[kept] = NULL;
    return kept ? all : NULL;
}

const char *vv_path(const char **paths, size_t *bytes) {
    const char *from = *paths ? *paths : "";
    while (*from == '\n') from++;
    *bytes = strcspn(from, "\n");
    *paths = from + *bytes;
    return *bytes ? from : NULL;
}

static bool passes(const char *path, size_t bytes, const char *const *accept) {
    if (!accept) return true;
    size_t name = bytes;
    while (name && path[name - 1] != '/' && path[name - 1] != '\\') name--;
    for (; *accept; ++accept) {
        const size_t size = strlen(*accept);
        if (bytes - name < size + 2 || path[bytes - size - 1] != '.') continue;
        size_t i = 0;
        while (i < size && lower(path[bytes - size + i]) == (*accept)[i]) i++;
        if (i == size) return true;
    }
    return false;
}

const char *vv_accepted(Vivid *ui, const char *paths, const char *const *accept, bool single) {
    char *out = paths ? vivid_copy(ui, paths, strlen(paths) + 1) : NULL, *to = out;
    size_t bytes;
    if (!out) return NULL;
    for (const char *path; (path = vv_path(&paths, &bytes));) {
        if (!passes(path, bytes, accept)) continue;
        if (to != out) *to++ = '\n';
        memcpy(to, path, bytes);
        to += bytes;
        if (single) break;
    }
    *to = 0;
    return to == out ? NULL : out;
}

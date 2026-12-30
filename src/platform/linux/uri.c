#define _GNU_SOURCE
#if defined(__linux__)
#include "host.h"

#include <unistd.h>

char *linux_clean(const char *text) {
    size_t used = 0;
    char *out = malloc(strlen(text) * 3 + 1);
    if (!out) return NULL;
    while (*text) used += vv_encode(vv_utf8(&text), out + used);
    out[used] = 0;
    char *fit = realloc(out, used + 1);
    return fit ? fit : out;
}

static const char *local(const char *uri, const char *end) {
    char name[256] = "";
    if (end - uri < 8 || strncasecmp(uri, "file://", 7)) return NULL;
    const char *path = memchr(uri + 7, '/', (size_t)(end - uri - 7));
    if (!path) return NULL;
    const size_t n = (size_t)(path - uri - 7);
    gethostname(name, sizeof(name) - 1);
    return !n || (n == 9 && !strncasecmp(uri + 7, "localhost", 9)) ||
           (n == strlen(name) && !strncasecmp(uri + 7, name, n)) ? path : NULL;
}

char *linux_paths(const char *uris) {
    char *out = malloc(strlen(uris) + 1);
    size_t used = 0;
    if (!out) return NULL;
    for (const char *line = uris; *line; line += strspn(line, "\r\n")) {
        const char *end = line + strcspn(line, "\r\n"), *p = local(line, end);
        const size_t before = used;
        if (p && used) out[used++] = '\n';
        const size_t start = used;
        for (; p && p < end; ++p) {
            const int high = *p == '%' && end - p > 2 ? vv_hexdigit(p[1]) : -1,
                low = high >= 0 ? vv_hexdigit(p[2]) : -1;
            const char c = low >= 0 ? (char)(high * 16 + low) : *p;
            if (low >= 0) p += 2;
            if (!c || c == '\n') { used = start; break; }
            out[used++] = c;
        }
        if (used == start) used = before;
        line = end;
    }
    out[used] = 0;
    if (used) return out;
    free(out);
    return NULL;
}

char *linux_uri(const char *path) {
    static const char hex[] = "0123456789ABCDEF";
    char *whole = *path == '/' ? vv_strdup(path) : NULL;
    if (!whole) {
        char *here = getcwd(NULL, 0);
        if (here && asprintf(&whole, "%s/%s", here, path) < 0) whole = NULL;
        free(here);
    }
    char *out = whole ? malloc(strlen(whole) * 3 + 8) : NULL, *to = out;
    if (out) {
        memcpy(to, "file://", 7);
        to += 7;
        for (const unsigned char *p = (const unsigned char *)whole; *p; ++p) {
            const bool plain = (*p >= '0' && *p <= '9') || ((*p | 32) >= 'a' && (*p | 32) <= 'z') ||
                strchr("/-_.~", *p);
            if (plain) { *to++ = (char)*p; continue; }
            *to++ = '%';
            *to++ = hex[*p >> 4];
            *to++ = hex[*p & 15];
        }
        *to = 0;
    }
    free(whole);
    return out;
}
#else
typedef int vivid_uri_linux_unused;
#endif

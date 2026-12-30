#ifndef VIVID_CHECK_H
#define VIVID_CHECK_H

#include <vivid.h>
#if defined(_WIN32)
#include <windows.h>
#undef NEAR
#undef interface
#endif
#include <math.h>
#include <stdlib.h>
#include <string.h>

static unsigned vv_checks, vv_failures;
#define CHECK(condition) \
    do { \
        vv_checks++; \
        if (!(condition)) { vv_failures++; fprintf(stderr, "%s:%d: %s\n", __FILE__, __LINE__, #condition); } \
    } while (0)
#define NEAR(a, b) CHECK(fabs((double)(a) - (double)(b)) < 0.51)
#define REPORT(name) \
    (fprintf(vv_failures ? stderr : stdout, "%s: %u checks, %u failed\n", name, vv_checks, vv_failures), \
     vv_failures ? 1 : 0)

static inline VividRect rect_of(const Vivid *ui, const char *key) {
    VividRect r = {-1, -1, -1, -1};
    vivid_rect(ui, vivid_key(key), &r);
    return r;
}

static inline char *tree_text(Vivid *ui) {
    FILE *file = tmpfile();
    if (!file) return NULL;
    vivid_tree(ui, file);
    const long bytes = ftell(file);
    char *out = bytes >= 0 ? calloc((size_t)bytes + 1, 1) : NULL;
    rewind(file);
    if (out && fread(out, 1, (size_t)bytes, file) != (size_t)bytes) *out = 0;
    fclose(file);
    return out;
}

#endif

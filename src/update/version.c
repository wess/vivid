#include "update.h"

static bool read(const char *s, uint64_t out[3]) {
    if (!s) return false;
    if (*s == 'v' || *s == 'V') s++;
    for (unsigned i = 0; i < 3; ++i) {
        unsigned digits = 0;
        for (out[i] = 0; *s >= '0' && *s <= '9'; ++s, ++digits) {
            if (digits >= 18) return false;
            out[i] = out[i] * 10 + (uint64_t)(*s - '0');
        }
        if (!digits || (i < 2 && *s++ != '.')) return false;
    }
    return !*s || *s == '-' || *s == '+' || *s == '.';
}

bool vivid_newer(const char *latest, const char *current) {
    uint64_t a[3], b[3];
    if (!read(latest, a) || !read(current, b)) return false;
    for (unsigned i = 0; i < 3; ++i) if (a[i] != b[i]) return a[i] > b[i];
    return !strchr(latest, '-') && strchr(current, '-');
}

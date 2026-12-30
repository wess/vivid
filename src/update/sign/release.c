#include "sign.h"
#include "../update.h"

static const char *blank(const char *s) {
    while (*s == ' ' || (*s >= '\t' && *s <= '\r')) s++;
    return s;
}

bool vv_unhex(const char *text, uint8_t *out, size_t bytes) {
    if (!text) return false;
    text = blank(text);
    for (size_t i = 0; i < bytes; ++i) {
        const int high = vv_hexdigit(text[2 * i]), low = high < 0 ? -1 : vv_hexdigit(text[2 * i + 1]);
        if (low < 0) return false;
        out[i] = (uint8_t)(high * 16 + low);
    }
    return !*blank(text + bytes * 2);
}

bool vv_signed(const VividUpdater *u, const char *version, const char digest[65], const char *text) {
    uint8_t signature[64];
    char note[1024];
    const int n = snprintf(note, sizeof(note), "%s\n%s\n%s\n", u->app, version, digest);
    return n > 0 && (size_t)n < sizeof(note) && vv_unhex(text, signature, sizeof(signature)) &&
        vv_verify(signature, note, (size_t)n, u->key);
}

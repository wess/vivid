#include "svg.h"

static int sextet(char c) {
    return c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' &&
        c <= '9' ? c - '0' + 52 : c == '+' || c == '-' ? 62 : c == '/' || c == '_' ? 63 : -1;
}

uint8_t *vv_data_uri(VvSvgDoc *doc, VvSlice t, size_t *bytes) {
    const char *comma = t.n > 5 && !memcmp(t.s, "data:", 5) ? memchr(t.s, ',', t.n) : NULL;
    if (!comma || !vv_spend(doc, (int64_t)t.n * 2)) return NULL;
    static const char mark[] = ";base64";
    const VvSlice kind = vv_trim((VvSlice){t.s, (unsigned)(comma - t.s)});
    const bool base64 = kind.n >= sizeof(mark) - 1 && !memcmp(kind.s + kind.n - (sizeof(mark) - 1),
        mark, sizeof(mark) - 1);
    const char *s = comma + 1, *const end = t.s + t.n;
    uint8_t *out = malloc((size_t)(end - s) + 1);
    size_t n = 0;
    uint32_t bits = 0;
    unsigned held = 0;
    for (; out && s < end; ++s) {
        char c = *s;
        if (c == '%' && end - s > 2 && vv_hexdigit(s[1]) >= 0 && vv_hexdigit(s[2]) >= 0) {
            c = (char)(vv_hexdigit(s[1]) << 4 | vv_hexdigit(s[2]));
            s += 2;
        }
        if (!base64) { out[n++] = (uint8_t)c; continue; }
        const int six = sextet(c);
        if (c == '=') break;
        if (six < 0) continue;
        bits = bits << 6 | (uint32_t)six;
        held += 6;
        if (held >= 8) { held -= 8; out[n++] = (uint8_t)(bits >> held); }
    }
    *bytes = n;
    return out;
}

/* The header's size comes first, because a small file can claim to be huge. */
static bool decode(VvSvgDoc *doc, const uint8_t *data, size_t bytes, VvSvgPicture *p) {
    unsigned w, h;
    if (!vv_sniff(data, bytes, &w, &h) || !w || !h || w > VV_IMAGE_SIDE || h > VV_IMAGE_SIDE) return false;
    size_t size = (size_t)w * h * 4;
    VvDecoded d;
    if (size > *doc->memory || !vv_spend(doc, 100000 + (int64_t)size * 3 + (int64_t)bytes * 6)) return false;
    /* Windows takes milliseconds to give up on a damaged picture. */
    if (!vv_decode(data, bytes, 1, &d)) { vv_spend(doc, 400000); return false; }
    free(d.delays);
    size = (size_t)d.width * d.height * 4;
    if (size > *doc->memory) { free(d.rgba); return false; }
    for (size_t i = 0; i < size; i += 4) {
        const unsigned a = d.rgba[i + 3];
        for (unsigned k = 0; a < 255 && k < 3; ++k)
            d.rgba[i + k] = (uint8_t)((d.rgba[i + k] * a + 127) / 255);
    }
    *doc->memory -= size;
    p->width = d.width;
    p->height = d.height;
    p->pixels = (uint32_t *)(void *)d.rgba;
    return true;
}

const VvSvgPicture *vv_svg_picture(VvSvgDoc *doc, unsigned node, const uint8_t *data, size_t bytes) {
    VvSvgPicture *p = calloc(1, sizeof(*p));
    if (!p) return NULL;
    p->node = node;
    p->next = doc->pictures;
    doc->pictures = p;
    decode(doc, data, bytes, p);
    return p;
}

#include "surface.h"

/* Runs on a background thread, so nothing here may touch a window. */
enum { MOST = 128 * 1024 * 1024 };

VividSize vv_svg_size(const char *svg, size_t bytes) {
    static const char name[] = "viewBox";
    VividSize size = {24, 24};
    const size_t most = bytes < 4096 ? bytes : 4096;
    for (size_t i = 0; i + sizeof(name) + 1 < most; ++i) {
        if (memcmp(svg + i, name, sizeof(name) - 1)) continue;
        char text[128];
        float v[4];
        size_t at = i + sizeof(name) - 1, n = 0;
        while (at < most && (svg[at] == '=' || svg[at] == '"' || svg[at] == '\'' || svg[at] == ' ')) at++;
        while (at < most && n < sizeof(text) - 1 && svg[at] != '"' && svg[at] != '\'') text[n++] = svg[at++];
        text[n] = 0;
        const char *s = text;
        for (n = 0; n < 4 && vv_scan(&s, &v[n]); ++n) {}
        if (n == 4 && v[2] > 0 && v[3] > 0 && v[2] < 1e5f && v[3] < 1e5f) size = (VividSize){v[2], v[3]};
        break;
    }
    return size;
}

static bool vector(const char *data, size_t bytes) {
    size_t i = 0;
    while (i < bytes && (data[i] == ' ' || (data[i] >= 9 && data[i] <= 13) || (unsigned char)data[i] >= 0xbb))
        i++;
    return (bytes - i > 5 && !memcmp(data + i, "<?xml", 5)) ||
        (bytes - i > 4 && !memcmp(data + i, "<svg", 4)) || (bytes - i > 4 && !memcmp(data + i, "<!--", 4));
}

static bool fill(VvLoaded *l, const char *data, size_t bytes, bool still) {
    if (vector(data, bytes)) {
        l->svg = malloc(bytes);
        if (l->svg) memcpy(l->svg, data, bytes);
        l->svg_bytes = bytes;
        l->size = vv_svg_size(data, bytes);
        return l->svg != NULL;
    }
    if (!still && vv_film_open(l, data, bytes)) return true;
    VvDecoded d = {0};
    if (!vv_decode_upright(data, bytes, 1, &d)) return false;
    vv_premultiply(d.rgba, d.rgba, (size_t)d.width * d.height);
    free(d.delays);
    l->pixels = d.rgba;
    l->size = (VividSize){(float)d.width, (float)d.height};
    return true;
}

void vv_picture_free(void *loaded) {
    VvLoaded *l = loaded;
    if (!l) return;
    free(l->pixels);
    free(l->film.rgba);
    free(l->film.delays);
    free(l->svg);
    free(l);
}

void *vv_picture_load(void *source) {
    const VvSource *s = source;
    const char *name = (const char *)(s + 1);
    VvParcel *parcel = s->ticket ? vv_parcel_take(s->ticket) : NULL;
    size_t bytes = parcel ? parcel->bytes : 0;
    char *file = s->ticket ? NULL : s->fetch ? s->fetch(name, &bytes, s->context) :
        vv_read_file(name, MOST, &bytes);
    const char *data = parcel ? (const char *)(parcel + 1) : file;
    VvLoaded *l = data && bytes && bytes <= MOST && vivid_asset_wanted() ? calloc(1, sizeof(*l)) : NULL;
    if (l && !fill(l, data, bytes, s->still)) { vv_picture_free(l); l = NULL; }
    free(file);
    free(parcel);
    return l;
}

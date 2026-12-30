#include "surface.h"

enum { MOST_BYTES = 128 * 1024 * 1024, MOST_FRAMES = 1000 };

static uint32_t big(const uint8_t *p) {
    return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3];
}

static bool animated_png(const uint8_t *p, size_t bytes) {
    for (size_t at = 8; bytes >= 12 && at <= bytes - 12;) {
        const size_t size = big(p + at);
        if (!memcmp(p + at + 4, "acTL", 4)) return true;
        if (!memcmp(p + at + 4, "IDAT", 4) || size > bytes - at - 12) return false;
        at += size + 12;
    }
    return false;
}

static bool moving(const uint8_t *p, size_t bytes, size_t *w, size_t *h) {
    if (bytes >= 13 && !memcmp(p, "GIF8", 4)) {
        *w = p[6] | (size_t)p[7] << 8;
        *h = p[8] | (size_t)p[9] << 8;
        return true;
    }
    if (bytes >= 33 && !memcmp(p, "\x89PNG\r\n\x1a\n", 8)) {
        *w = big(p + 16);
        *h = big(p + 20);
        return animated_png(p, bytes);
    }
    if (bytes >= 30 && !memcmp(p, "RIFF", 4) && !memcmp(p + 8, "WEBPVP8X", 8)) {
        *w = (p[24] | (size_t)p[25] << 8 | (size_t)p[26] << 16) + 1;
        *h = (p[27] | (size_t)p[28] << 8 | (size_t)p[29] << 16) + 1;
        return p[20] & 2;
    }
    return false;
}

static void blend(const uint8_t *from, unsigned w, unsigned h, float x, float y, float k, uint8_t *to) {
    const float sx = vv_clamp((x + 0.5f) / k - 0.5f, 0, (float)w - 1),
        sy = vv_clamp((y + 0.5f) / k - 0.5f, 0, (float)h - 1);
    const unsigned x0 = (unsigned)sx, y0 = (unsigned)sy, x1 = x0 + 1 < w ? x0 + 1 : x0,
        y1 = y0 + 1 < h ? y0 + 1 : y0;
    const float fx = sx - (float)x0, fy = sy - (float)y0;
    const uint8_t *a = from + (y0 * w + x0) * 4, *b = from + (y0 * w + x1) * 4, *c = from + (y1 * w + x0) * 4,
        *d = from + (y1 * w + x1) * 4;
    for (unsigned i = 0; i < 4; ++i)
        to[i] = (uint8_t)((a[i] * (1 - fx) + b[i] * fx) * (1 - fy) +
            (c[i] * (1 - fx) + d[i] * fx) * fy + 0.5f);
}

/* The atlas can't free the space of a changing image, so small frames grow until they own a texture. */
static void enlarge(VvDecoded *d) {
    const unsigned side = d->width > d->height ? d->width : d->height, k = VV_SMALL_IMAGE / side + 1;
    if (k < 2) return;
    const size_t w = (size_t)d->width * k, h = (size_t)d->height * k;
    if (d->frames > MOST_BYTES / (w * h * 4)) d->frames = (unsigned)(MOST_BYTES / (w * h * 4));
    uint8_t *out = malloc(w * h * 4 * d->frames);
    if (!out) return;
    for (unsigned f = 0; f < d->frames; ++f) {
        const uint8_t *from = d->rgba + (size_t)f * d->height * d->width * 4;
        for (size_t y = 0; y < h; ++y)
            for (size_t x = 0; x < w; ++x)
                blend(from, d->width, d->height, (float)x, (float)y, (float)k,
                    out + (((size_t)f * h + y) * w + x) * 4);
    }
    free(d->rgba);
    d->rgba = out;
    d->width = (unsigned)w;
    d->height = (unsigned)h;
}

bool vv_film_open(VvLoaded *l, const void *data, size_t bytes) {
    size_t w = 0, h = 0;
    if (!moving(data, bytes, &w, &h) || !w || !h || w > VV_IMAGE_SIDE || h > VV_IMAGE_SIDE) return false;
    const size_t fits = MOST_BYTES / (w * h * 4), most = fits > MOST_FRAMES ? MOST_FRAMES : fits;
    VvDecoded d = {0};
    if (most < 2 || !vv_decode_upright(data, bytes, (unsigned)most, &d)) return false;
    if (d.frames < 2 || !d.delays) { free(d.rgba); free(d.delays); return false; }
    l->size = (VividSize){(float)d.width, (float)d.height};
    vv_premultiply(d.rgba, d.rgba, (size_t)d.width * d.height * d.frames);
    enlarge(&d);
    l->film = d;
    return true;
}

VividImage vv_film_image(Vivid *ui, const VvDecoded *d, VvReel *r, VividKey key) {
    const double now = vivid_time(ui);
    if (vivid_reduced_motion(ui)) r->at = 0;
    else if (r->seen && r->next > 0) {
        for (unsigned i = 0; now >= r->next && i < d->frames; ++i) {
            r->at = (r->at + 1) % d->frames;
            r->next += d->delays[r->at];
        }
        if (now >= r->next) r->next = now + d->delays[r->at];
    } else r->next = 0;
    r->seen = false;
    const VividKey shown = vivid_subkey(key, "film");
    const VividImage cached = r->uploaded == r->at + 1 ? vivid_image(ui, shown, 0, 0, NULL, 0) :
        (VividImage){0};
    if (cached.index) return cached;
    const size_t bytes = (size_t)d->width * d->height * 4;
    uint8_t *pixels = malloc(bytes);
    if (pixels) memcpy(pixels, d->rgba + bytes * r->at, bytes);
    r->uploaded = r->at + 1;
    return vv_image_adopt(ui, shown, d->width, d->height, pixels);
}

void vv_film_watch(Vivid *ui, VividRect bounds, void *context) {
    const VvShow *s = context;
    const VividRect seen = vv_intersect(bounds, vv_paint_clip(ui));
    if (vivid_reduced_motion(ui) || !(seen.w > 0 && seen.h > 0)) return;
    s->reel->seen = true;
    if (s->reel->next <= 0) s->reel->next = vivid_time(ui) + s->film->delays[s->reel->at];
    vivid_animate_at(ui, s->reel->next);
}

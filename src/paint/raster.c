#include "../internal.h"

typedef struct { float r, g, b, a; } Pixel;
typedef struct { Pixel fill, end; int mode; } Ends;

static Pixel unpack(uint32_t c) {
    const float a = (float)(c >> 24) / 255;
    return (Pixel){(float)(c & 255) / 255 * a, (float)(c >> 8 & 255) / 255 * a,
                   (float)(c >> 16 & 255) / 255 * a, a};
}

static Pixel scale(Pixel c, float k) { return (Pixel){c.r * k, c.g * k, c.b * k, c.a * k}; }
static Pixel mix(Pixel a, Pixel b, float t) {
    return (Pixel){a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t,
        a.a + (b.a - a.a) * t};
}

static float sat(float v) { return vv_clamp(v, 0, 1); }
static float fraction(float v) { return v - floorf(v); }

static float curved(float v) {
    v = sat(v);
    return v <= 0.0031308f ? v * 12.92f : powf(v, 1 / 2.4f) * 1.055f - 0.055f;
}

static Pixel lab(uint32_t c) {
    const float r = vv_linear((float)(c & 255) / 255), g = vv_linear((float)(c >> 8 & 255) / 255);
    const float b = vv_linear((float)(c >> 16 & 255) / 255), a = (float)(c >> 24) / 255;
    const float x = cbrtf(0.4122214708f * r + 0.5363325363f * g + 0.0514459929f * b);
    const float y = cbrtf(0.2119034982f * r + 0.6806995451f * g + 0.1073969566f * b);
    const float z = cbrtf(0.0883024619f * r + 0.2817188376f * g + 0.6299787005f * b);
    return scale((Pixel){0.2104542553f * x + 0.7936177850f * y - 0.0040720468f * z,
                         1.9779984951f * x - 2.4285922050f * y + 0.4505937099f * z,
                         0.0259040371f * x + 0.7827717662f * y - 0.8086757660f * z, 1}, a);
}

static Pixel rgb(Pixel c) {
    const float k = 1 / fmaxf(c.a, 1e-5f), l = c.r * k, a = c.g * k, b = c.b * k;
    const float x = l + 0.3963377774f * a + 0.2158037573f * b, y = l - 0.1055613458f * a - 0.0638541728f * b;
    const float z = l - 0.0894841775f * a - 1.2914855480f * b;
    const float r = x * x * x, g = y * y * y, o = z * z * z;
    return scale((Pixel){curved(4.0767416621f * r - 3.3077115913f * g + 0.2309699292f * o),
                         curved(-1.2684380046f * r + 2.6097574011f * g - 0.3413193965f * o),
                         curved(-0.0041960863f * r - 0.7034186147f * g + 1.7076147010f * o), 1}, c.a);
}

static Ends ends(const VvInstance *in) {
    const int kind = (int)in->params[1], flags = (int)in->params[3];
    const int mode = kind == VV_KIND_BOX || kind == VV_KIND_MASK ? flags % VV_DASHED : 0;
    if (mode == 2) return (Ends){lab(in->fill), lab(in->gradient), mode};
    return (Ends){unpack(in->fill), unpack(in->gradient), mode};
}

static Pixel brushed(const VvInstance *in, const Ends *e, const float brush[4], float x, float y,
                     float u, float v, float aa) {
    Pixel color = e->fill;
    if (e->mode) color = mix(color, e->end, sat((u - 0.5f) * brush[0] + (v - 0.5f) * brush[1] + in->offset));
    if (e->mode == 2) color = rgb(color);
    if (!(brush[2] > 0)) return color;
    const float stripe = fraction((x + y) / brush[3]);
    return scale(color, sat((brush[2] * 0.7f - fabsf(stripe - 0.5f) * brush[3]) / (aa * 1.4f) + 0.5f));
}

static Pixel fetch(const VvTexture *t, unsigned x, unsigned y) {
    const uint8_t *p = t->pixels + ((size_t)y * t->width + x) * t->channels;
    if (t->channels == 1) return (Pixel){0, 0, 0, (float)p[0] / 255};
    return (Pixel){(float)p[0] / 255, (float)p[1] / 255, (float)p[2] / 255, (float)p[3] / 255};
}

static Pixel sample(const VvTexture *t, float x, float y) {
    if (!t || !t->pixels) return (Pixel){0};
    x = vv_clamp(x - 0.5f, 0, (float)t->width - 1);
    y = vv_clamp(y - 0.5f, 0, (float)t->height - 1);
    const unsigned ix = (unsigned)x, iy = (unsigned)y;
    const unsigned nx = ix + 1 < t->width ? ix + 1 : ix, ny = iy + 1 < t->height ? iy + 1 : iy;
    const float fx = x - (float)ix, fy = y - (float)iy;
    if (fx < 1e-4f && fy < 1e-4f) return fetch(t, ix, iy);
    return mix(mix(fetch(t, ix, iy), fetch(t, nx, iy), fx), mix(fetch(t, ix, ny), fetch(t, nx, ny), fx), fy);
}

static float dashes(const VvInstance *in, float px, float py, float qx, float qy, float radius,
                    bool upright, float aa) {
    const float w = in->rect.w, h = in->rect.h, x = px + w / 2, y = py + h / 2;
    float arcs[4], pace[4], bend[4], sides[4], whole = 0, before = 0;
    bool rounded = false;
    for (unsigned i = 0; i < 4; ++i) {
        arcs[i] = vv_clamp(in->corners[i], 0, fminf(w, h) / 2);
        pace[i] = in->borders[i] > 0 ? 1 / fmaxf(in->borders[i] * 6, 6) : 0;
        rounded |= arcs[i] > 0;
    }
    for (unsigned i = 0; i < 4; ++i) {
        const float other = pace[(i + 1) % 4];
        bend[i] = fminf(pace[i], other) > 0 ? fminf(pace[i], other) : fmaxf(pace[i], other);
        sides[i] = ((i & 1 ? h : w) - arcs[i] - arcs[(i + 1) % 4]) * pace[i];
    }
    const bool right = px >= 0, below = py >= 0, turning = fminf(qx, qy) > 0 && radius > 0;
    const unsigned pick = (turning ? right != below : !upright) ? (below ? 2 : 0) : right ? 1 : 3;
    const float along[4] = {x, y, w - x, h - y};
    float speed = pace[pick], t = (along[pick] - arcs[pick]) * speed, fit;
    if (rounded) {
        for (unsigned i = 0; i < 4; ++i) {
            const float part = sides[i] + arcs[(i + 1) % 4] * bend[i] * 1.5707963f;
            if (i < pick) before += part;
            whole += part;
        }
        if (turning) {
            const float angle = atan2f(qy, qx);
            speed = bend[pick];
            t = sides[pick] + (right != below ? 1.5707963f - angle : angle) * radius * speed;
            speed *= radius / hypotf(qx, qy);
        }
        t += before;
        fit = fmaxf(floorf(whole + 0.5f), 1);
    } else {
        whole = sides[pick];
        fit = fmaxf(floorf(whole - 0.1f), 1) + 0.6f;
    }
    fit /= fmaxf(whole, 1e-6f);
    return sat((0.3f - fabsf(fraction(t * fit + 0.2f) - 0.5f)) / fmaxf(speed * fit * aa, 1e-6f) + 0.5f);
}

static Pixel box(const VvInstance *in, float px, float py, float outside, float radius,
                 float aa, Pixel color) {
    const float hw = in->rect.w / 2, hh = in->rect.h / 2;
    const float ix = px < 0 ? in->borders[3] : in->borders[1], iy = py < 0 ? in->borders[0] : in->borders[2];
    if (ix + iy > 0) {
        const float tx = ix > 0 ? ix : aa * -0.5f, ty = iy > 0 ? iy : aa * -0.5f;
        const float cx = radius - tx, cy = radius - ty;
        const float ax = fabsf(px) - hw + tx + cx, ay = fabsf(py) - hh + ty + cy;
        const float ex = ix > 0 ? ax - cx : -1e5f, ey = iy > 0 ? ay - cy : -1e5f;
        float edge = fmaxf(ex, ey);
        if (fminf(cx, cy) > 0 && fminf(ax, ay) > 0) {
            const float ratio = hypotf(ax / cx, ay / cy);
            edge = ratio * (ratio - 1) / hypotf(ax / (cx * cx), ay / (cy * cy));
        }
        float border = sat(0.5f + edge / aa);
        if (in->params[3] > 3.5f)
            border *= dashes(in, px, py, fabsf(px) - hw + radius,
                fabsf(py) - hh + radius, radius, ex > ey, aa);
        const Pixel line = scale(unpack(in->stroke), border);
        const Pixel under = scale(color, 1 - line.a);
        color = (Pixel){line.r + under.r, line.g + under.g, line.b + under.b, line.a + under.a};
    }
    return scale(color, sat(0.5f - outside / aa));
}

static Pixel shade(const VvInstance *in, const Ends *e, const VvTexture *masks, const VvTexture *image,
                   float x, float y, float aa) {
    const float hw = in->rect.w / 2, hh = in->rect.h / 2;
    const float px = x - in->rect.x - hw, py = y - in->rect.y - hh;
    const float u = (x - in->rect.x) / in->rect.w, v = (y - in->rect.y) / in->rect.h;
    const Pixel color = e->fill;
    const int kind = (int)in->params[1];
    if (kind == VV_KIND_MASK)
        return scale(brushed(in, e, in->borders, x, y, u, v, aa),
                     sample(masks, in->uv[0] + u * in->uv[2], in->uv[1] + v * in->uv[3]).a);
    if (kind == VV_KIND_LINE) {
        const float ax = in->borders[2] - in->borders[0], ay = in->borders[3] - in->borders[1];
        const float fx = x - in->borders[0], fy = y - in->borders[1], span = fmaxf(ax * ax + ay * ay, 1e-6f);
        const float t = sat((fx * ax + fy * ay) / span);
        float c = sat(0.5f - (hypotf(fx - ax * t, fy - ay * t) - in->params[3] / 2) / aa) *
            fminf(in->params[3] / aa, 1);
        if (in->uv[0] > 0) {
            const float run = fraction(t * sqrtf(span) / (in->uv[0] * 2));
            c *= sat((0.25f - fabsf(run - 0.25f)) * in->uv[0] * 2 / aa + 0.5f);
        }
        return scale(color, c);
    }
    if (kind == VV_KIND_ARC) {
        const float *b = in->borders, reach = hypotf(px, py);
        float ring = b[2] > 0 ? fabsf(reach - b[3] + b[2] / 2) - b[2] / 2 : reach - b[3];
        if (b[1] < 6.2831f) {
            const float before = px * -cosf(b[0]) - py * sinf(b[0]);
            const float after = py * sinf(b[0] + b[1]) + px * cosf(b[0] + b[1]);
            ring = fmaxf(ring, b[1] > 3.14159f ? fminf(before, after) : fmaxf(before, after));
        }
        return scale(color, sat(0.5f - ring / aa));
    }
    const float *c = in->corners;
    const float radius = vv_clamp(px < 0 ? (py < 0 ? c[0] : c[3]) : (py < 0 ? c[1] : c[2]), 0, fminf(hw, hh));
    const float qx = fabsf(px) - hw + radius, qy = fabsf(py) - hh + radius;
    const float outside = hypotf(fmaxf(qx, 0), fmaxf(qy, 0)) + fminf(fmaxf(qx, qy), 0) - radius;
    if (kind == VV_KIND_IMAGE) {
        Pixel t = sample(image, in->uv[0] + u * in->uv[2], in->uv[1] + v * in->uv[3]);
        const float cover = radius > 0 ? sat(0.5f - outside / aa) : 1;
        if (in->params[3] > 1.5f) return scale(color, t.a * cover);
        if (in->params[3] > 0.5f) t.r = t.g = t.b = t.r * 0.299f + t.g * 0.587f + t.b * 0.114f;
        const float a = (float)(in->fill >> 24) / 255;
        return scale((Pixel){t.r * (float)(in->fill & 255) / 255, t.g * (float)(in->fill >> 8 & 255) / 255,
                             t.b * (float)(in->fill >> 16 & 255) / 255, t.a}, a * cover);
    }
    if (in->params[0] > 0) {
        const float soft = sat(1 - outside / in->params[0]);
        return scale(color, soft * soft);
    }
    return box(in, px, py, outside, radius, aa, brushed(in, e, in->uv, x, y, u, v, aa));
}

static uint8_t byte(float v) { return (uint8_t)(sat(v) * 255 + 0.5f); }

static void draw(const VvInstance *in, const VvTexture *masks, const VvTexture *image, float s,
                 uint8_t *data, unsigned w, unsigned h) {
    const float turn = in->params[2], c = cosf(turn), n = sinf(turn);
    const float grow = in->params[0] + (turn != 0 ? (in->rect.w + in->rect.h) / 2 : 0);
    const VividRect r = in->rect;
    const VividRect seen = vv_intersect(in->clip, (VividRect){r.x - grow, r.y - grow,
        r.w + 2 * grow, r.h + 2 * grow});
    const unsigned left = (unsigned)vv_clamp(floorf(seen.x * s), 0, (float)w);
    const unsigned top = (unsigned)vv_clamp(floorf(seen.y * s), 0, (float)h);
    const unsigned right = (unsigned)vv_clamp(ceilf((seen.x + seen.w) * s), 0, (float)w);
    const unsigned bottom = (unsigned)vv_clamp(ceilf((seen.y + seen.h) * s), 0, (float)h);
    const float mx = r.x + r.w / 2, my = r.y + r.h / 2, blur = in->params[0];
    const float aa = (fabsf(c) + fabsf(n)) / s;
    const Ends e = ends(in);
    for (unsigned y = top; y < bottom; ++y) for (unsigned x = left; x < right; ++x) {
        float px = ((float)x + 0.5f) / s, py = ((float)y + 0.5f) / s;
        if (!vv_inside(in->clip, px, py)) continue;
        if (turn != 0) {
            const float dx = px - mx, dy = py - my;
            px = mx + dx * c + dy * n;
            py = my - dx * n + dy * c;
        }
        if (px < r.x - blur || py < r.y - blur || px >= r.x + r.w + blur || py >= r.y + r.h + blur) continue;
        const Pixel p = shade(in, &e, masks, image, px, py, aa);
        if (p.a <= 0) continue;
        uint8_t *to = data + ((size_t)y * w + x) * 4;
        to[0] = byte(p.r + (float)to[0] / 255 * (1 - p.a));
        to[1] = byte(p.g + (float)to[1] / 255 * (1 - p.a));
        to[2] = byte(p.b + (float)to[2] / 255 * (1 - p.a));
    }
}

void vv_raster(const Vivid *ui, uint8_t *data, unsigned w, unsigned h) {
    const uint8_t clear[4] = {byte(ui->app.clear.r), byte(ui->app.clear.g), byte(ui->app.clear.b), 255};
    for (size_t i = 0; i < (size_t)w * h; ++i) memcpy(data + i * 4, clear, 4);
    const VvTexture *textures = ui->hub->textures;
    for (unsigned b = 0; b < ui->batch_count; ++b) {
        const VvBatch batch = ui->batches[b];
        for (unsigned i = 0; i < batch.count; ++i)
            draw(&ui->instances[batch.first + i], &textures[VV_MASKS],
                batch.texture < ui->hub->texture_count ? &textures[batch.texture ? batch.texture :
                VV_COLORS] : NULL, ui->scale, data, w, h);
    }
}

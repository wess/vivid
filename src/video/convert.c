#include "video.h"

bool vv_frame_valid(VividFrameData *f) {
    if (!f->width || !f->height || f->width > VV_IMAGE_SIDE || f->height > VV_IMAGE_SIDE) return false;
    const size_t half = ((size_t)f->width + 1) / 2;
    const size_t rows[4][3] = {{(size_t)f->width * 4}, {(size_t)f->width * 4},
        {f->width, half, half}, {f->width, half * 2}};
    if ((unsigned)f->format > VV_PIXELS_NV12) return false;
    for (unsigned i = 0; i < 3 && rows[f->format][i]; ++i) {
        if (!f->strides[i]) f->strides[i] = rows[f->format][i];
        if (!f->planes[i] || f->strides[i] < rows[f->format][i] || f->strides[i] > SIZE_MAX / f->height)
            return false;
    }
    return true;
}

static void colors(const VividFrameData *f, uint8_t *out) {
    const unsigned red = f->format == VV_PIXELS_BGRA ? 2 : 0;
    for (unsigned y = 0; y < f->height; ++y) {
        const uint8_t *in = f->planes[0] + y * f->strides[0];
        for (unsigned x = 0; x < f->width; ++x, in += 4, out += 4) {
            const unsigned a = f->opaque ? 255 : in[3];
            out[0] = a == 255 ? in[red] : (uint8_t)((in[red] * a + 127) / 255);
            out[1] = a == 255 ? in[1] : (uint8_t)((in[1] * a + 127) / 255);
            out[2] = a == 255 ? in[2 - red] : (uint8_t)((in[2 - red] * a + 127) / 255);
            out[3] = (uint8_t)a;
        }
    }
}

static uint8_t byte(int v) { v >>= 16; return (uint8_t)(v < 0 ? 0 : v > 255 ? 255 : v); }

typedef struct { int y, rv, gu, gv, bu, black; } Matrix;
static Matrix matrix(bool hd, bool full) {
    static const Matrix all[2][2] = {
        {{76309, 104597, 25675, 53279, 132201, 16}, {65536, 91881, 22553, 46802, 116130, 0}},
        {{76309, 117489, 13975, 34925, 138438, 16}, {65536, 103206, 12276, 30679, 121609, 0}}};
    return all[hd][full];
}

static void planes(const VividFrameData *f, uint8_t *out) {
    const Matrix m = matrix(f->bt709, f->full);
    const bool pairs = f->format == VV_PIXELS_NV12;
    for (unsigned y = 0; y < f->height; ++y) {
        const uint8_t *light = f->planes[0] + y * f->strides[0], *u = f->planes[1] + y / 2 * f->strides[1];
        const uint8_t *v = pairs ? u + 1 : f->planes[2] + y / 2 * f->strides[2];
        const unsigned step = pairs ? 2 : 1;
        for (unsigned x = 0; x < f->width; u += step, v += step) {
            const int cu = *u - 128, cv = *v - 128;
            const int r = m.rv * cv + 32768, g = 32768 - m.gu * cu - m.gv * cv, b = m.bu * cu + 32768;
            for (unsigned i = 0; i < 2 && x < f->width; ++i, ++x, out += 4) {
                const int c = (light[x] - m.black) * m.y;
                out[0] = byte(c + r);
                out[1] = byte(c + g);
                out[2] = byte(c + b);
                out[3] = 255;
            }
        }
    }
}

void vv_frame_convert(const VividFrameData *f, uint8_t *out) {
    if (f->format == VV_PIXELS_RGBA || f->format == VV_PIXELS_BGRA) colors(f, out);
    else planes(f, out);
}

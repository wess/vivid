#include "svg.h"

static const float reach = 0.5522848f;

static void quarter(VividPath *p, float cx, float cy, float ax, float ay, float bx, float by) {
    vivid_path_cubic(p, cx + ax + bx * reach, cy + ay + by * reach, cx + bx + ax * reach,
        cy + by + ay * reach, cx + bx, cy + by);
}

static void ellipse(VividPath *p, float x, float y, float rx, float ry) {
    vivid_path_move(p, x + rx, y);
    quarter(p, x, y, rx, 0, 0, ry);
    quarter(p, x, y, 0, ry, -rx, 0);
    quarter(p, x, y, -rx, 0, 0, -ry);
    quarter(p, x, y, 0, -ry, rx, 0);
    vivid_path_close(p);
}

static void rect(VividPath *p, float x, float y, float w, float h, float rx, float ry) {
    rx = vv_clamp(rx, 0, w / 2);
    ry = vv_clamp(ry, 0, h / 2);
    const bool round = rx > 0 && ry > 0;
    if (!round) rx = ry = 0;
    vivid_path_move(p, x + rx, y);
    vivid_path_line(p, x + w - rx, y);
    if (round) quarter(p, x + w - rx, y + ry, 0, -ry, rx, 0);
    vivid_path_line(p, x + w, y + h - ry);
    if (round) quarter(p, x + w - rx, y + h - ry, rx, 0, 0, ry);
    vivid_path_line(p, x + rx, y + h);
    if (round) quarter(p, x + rx, y + h - ry, 0, ry, -rx, 0);
    if (round) vivid_path_line(p, x, y + ry);
    if (round) quarter(p, x + rx, y + ry, -rx, 0, 0, -ry);
    vivid_path_close(p);
}

static void radii(const VvSvg *c, unsigned node, const VvStyle *s, float otherwise, float *rx, float *ry) {
    *rx = vv_svg_measure(c, node, VV_AT_RX, s, VV_OF_WIDTH, -1);
    *ry = vv_svg_measure(c, node, VV_AT_RY, s, VV_OF_HEIGHT, -1);
    if (*rx < 0) *rx = *ry < 0 ? otherwise : *ry;
    if (*ry < 0) *ry = *rx;
}

static void points(VividPath *p, VvSlice text, bool close) {
    const char *s = text.s, *const end = text.s + text.n;
    float x, y;
    while (vv_scan_to(&s, end, &x) && vv_scan_to(&s, end, &y))
        if (p->verb_count) vivid_path_line(p, x, y); else vivid_path_move(p, x, y);
    if (close) vivid_path_close(p);
}

bool vv_svg_outline(const VvSvg *c, unsigned node, const VvStyle *s, VividPath *p) {
    const VvSvgTag tag = (VvSvgTag)c->doc->nodes[node].tag;
#define GET(name, axis) vv_svg_measure(c, node, name, s, axis, 0)
    float rx, ry;
    vivid_path_clear(p);
    switch (tag) {
        case VV_SVG_PATH: case VV_SVG_POLYGON: case VV_SVG_POLYLINE: {
            const VvSlice text = vv_svg_get(c->doc, node, tag == VV_SVG_PATH ? VV_AT_D : VV_AT_POINTS);
            if (!text.n || !vv_spend(c->doc, (int64_t)text.n * 6)) return false;
            if (tag == VV_SVG_PATH) vv_path_data(p, text.s, text.s + text.n);
            else points(p, text, tag == VV_SVG_POLYGON);
            break;
        }
        case VV_SVG_LINE:
            vivid_path_move(p, GET(VV_AT_X1, VV_OF_WIDTH), GET(VV_AT_Y1, VV_OF_HEIGHT));
            vivid_path_line(p, GET(VV_AT_X2, VV_OF_WIDTH), GET(VV_AT_Y2, VV_OF_HEIGHT));
            break;
        case VV_SVG_CIRCLE: case VV_SVG_ELLIPSE:
            if (tag == VV_SVG_ELLIPSE)
                radii(c, node, s, 0, &rx, &ry); else rx = ry = GET(VV_AT_R, VV_OF_BOTH);
            if (!(rx > 0) || !(ry > 0)) return false;
            ellipse(p, GET(VV_AT_CX, VV_OF_WIDTH), GET(VV_AT_CY, VV_OF_HEIGHT), rx, ry);
            break;
        case VV_SVG_RECT: {
            const float w = GET(VV_AT_WIDTH, VV_OF_WIDTH), h = GET(VV_AT_HEIGHT, VV_OF_HEIGHT);
            if (!(w > 0) || !(h > 0)) return false;
            radii(c, node, s, 0, &rx, &ry);
            rect(p, GET(VV_AT_X, VV_OF_WIDTH), GET(VV_AT_Y, VV_OF_HEIGHT), w, h, rx, ry);
            break;
        }
        default: return false;
    }
#undef GET
    return !p->failed && p->verb_count > 1;
}

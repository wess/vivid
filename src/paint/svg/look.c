#include "svg.h"

unsigned vv_svg_mode(VvSlice t) {
    static const char names[][12] = {"normal", "multiply", "screen", "overlay", "darken", "lighten",
        "color-dodge", "color-burn", "hard-light", "soft-light", "difference", "exclusion", "hue",
        "saturation", "color", "luminosity"};
    for (unsigned i = 0; i < 16; ++i) if (vv_is(t, names[i])) return i;
    return 0;
}

static void order(VvStyle *s, VvSlice t) {
    static const char names[][8] = {"fill", "stroke", "markers"};
    unsigned place[3] = {3, 3, 3}, n = 0;
    s->stroke_first = false;
    s->late = 2;
    for (VvSlice word = vv_word(&t); word.n; word = vv_word(&t)) {
        unsigned i = 0;
        while (i < 3 && !vv_is(word, names[i])) i++;
        if (i == 3 || place[i] < 3) return;
        place[i] = n++;
    }
    for (unsigned i = 0; i < 3; ++i) if (place[i] == 3) place[i] = n++;
    s->stroke_first = place[1] < place[0];
    s->late = (uint8_t)place[2];
}

static bool inherited(VvStyle *s, const VvStyle *p, VvSvgName name) {
    switch (name) {
        case VV_AT_FILTER: s->filter = p->filter; break;
        case VV_AT_FILTER_COLORS: s->srgb = p->srgb; break;
        case VV_AT_FLOOD_COLOR: s->flood = p->flood; s->flooded = p->flooded; break;
        case VV_AT_FLOOD_OPACITY: s->flood_alpha = p->flood_alpha; break;
        case VV_AT_LIGHTING_COLOR: s->light = p->light; break;
        case VV_AT_MARKER_START: s->starts = p->starts; break;
        case VV_AT_MARKER_MID: s->middles = p->middles; break;
        case VV_AT_MARKER_END: s->ends = p->ends; break;
        case VV_AT_MARKER: s->starts = p->starts; s->middles = p->middles; s->ends = p->ends; break;
        case VV_AT_PAINT_ORDER: s->stroke_first = p->stroke_first; s->late = p->late; break;
        case VV_AT_SHAPE_RENDERING: s->crisp = p->crisp; break;
        case VV_AT_BLEND:
            case VV_AT_ISOLATION: case VV_AT_TRANSFORM: case VV_AT_ORIGIN: case VV_AT_BACKGROUND: break;
        default: return false;
    }
    return true;
}

bool vv_svg_look(VvStyle *s, const VvStyle *parent, VvSvgName name, VvSlice t) {
    VividColor color;
    if (vv_is(t, "inherit")) return inherited(s, parent, name);
    switch (name) {
        case VV_AT_BACKGROUND: if (vv_svg_color(t, s, &color) == VV_INK_COLOR) s->back = color; break;
        case VV_AT_BLEND: s->blend = (uint8_t)vv_svg_mode(t); break;
        case VV_AT_FILTER: s->filter = vv_is(t, "none") ? (VvSlice){0} : t; break;
        case VV_AT_FILTER_COLORS: s->srgb = vv_is(t, "sRGB"); break;
        case VV_AT_FLOOD_COLOR: {
            const VvInkKind kind = vv_svg_color(t, s, &color);
            s->flood = kind ? color : vv_svg_initial.flood;
            s->flooded = kind == VV_INK_COLOR;
            break;
        }
        case VV_AT_FLOOD_OPACITY: vv_svg_share(t, &s->flood_alpha); break;
        case VV_AT_ISOLATION: s->isolate = vv_is(t, "isolate"); break;
        case VV_AT_LIGHTING_COLOR: s->light = vv_svg_color(t, s, &color) ? color : vv_svg_initial.light;
        break;
        case VV_AT_MARKER: s->starts = s->middles = s->ends = vv_reference(t); break;
        case VV_AT_MARKER_START: s->starts = vv_reference(t); break;
        case VV_AT_MARKER_MID: s->middles = vv_reference(t); break;
        case VV_AT_MARKER_END: s->ends = vv_reference(t); break;
        case VV_AT_ORIGIN: s->origin = t; break;
        case VV_AT_PAINT_ORDER: order(s, t); break;
        case VV_AT_SHAPE_RENDERING: s->crisp = vv_is(t, "crispEdges") || vv_is(t, "optimizeSpeed"); break;
        case VV_AT_TRANSFORM: s->move = t; break;
        default: return false;
    }
    return true;
}

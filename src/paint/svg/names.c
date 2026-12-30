#include "document.h"

static const struct { char name[20]; uint8_t tag; } tags[] = {
    {"a", VV_SVG_A}, {"circle", VV_SVG_CIRCLE}, {"clipPath", VV_SVG_CLIP}, {"defs", VV_SVG_DEFS},
    {"ellipse", VV_SVG_ELLIPSE}, {"feBlend", VV_FE_BLEND}, {"feColorMatrix", VV_FE_MATRIX},
    {"feComponentTransfer", VV_FE_TRANSFER}, {"feComposite", VV_FE_COMPOSITE}, {"feConvolveMatrix",
    VV_FE_CONVOLVE}, {"feDiffuseLighting", VV_FE_DIFFUSE}, {"feDisplacementMap", VV_FE_DISPLACE},
    {"feDistantLight", VV_FE_DISTANT}, {"feDropShadow", VV_FE_SHADOW}, {"feFlood", VV_FE_FLOOD},
    {"feFuncA", VV_FE_FUNC_A}, {"feFuncB", VV_FE_FUNC_B}, {"feFuncG", VV_FE_FUNC_G},
    {"feFuncR", VV_FE_FUNC_R}, {"feGaussianBlur", VV_FE_BLUR}, {"feImage", VV_FE_IMAGE},
    {"feMerge", VV_FE_MERGE}, {"feMergeNode", VV_FE_MERGE_NODE}, {"feMorphology", VV_FE_MORPHOLOGY},
    {"feOffset", VV_FE_OFFSET}, {"fePointLight", VV_FE_POINT}, {"feSpecularLighting", VV_FE_SPECULAR},
    {"feSpotLight", VV_FE_SPOT}, {"feTile", VV_FE_TILE}, {"feTurbulence", VV_FE_TURBULENCE},
    {"filter", VV_SVG_FILTER}, {"g", VV_SVG_G}, {"image", VV_SVG_IMAGE}, {"line", VV_SVG_LINE},
    {"linearGradient", VV_SVG_LINEAR}, {"marker", VV_SVG_MARKER}, {"mask", VV_SVG_MASK},
    {"path", VV_SVG_PATH}, {"pattern", VV_SVG_PATTERN}, {"polygon", VV_SVG_POLYGON}, {"polyline",
    VV_SVG_POLYLINE}, {"radialGradient", VV_SVG_RADIAL}, {"rect", VV_SVG_RECT}, {"stop", VV_SVG_STOP},
    {"style", VV_SVG_STYLE}, {"svg", VV_SVG_SVG}, {"switch", VV_SVG_SWITCH}, {"symbol", VV_SVG_SYMBOL},
    {"text", VV_SVG_TEXT}, {"textPath", VV_SVG_TEXT_PATH}, {"tref", VV_SVG_TREF},
    {"tspan", VV_SVG_TSPAN}, {"use", VV_SVG_USE},
};

static const struct { char name[28]; uint8_t id; } names[] = {
    {"alignment-baseline", VV_AT_ALIGNMENT}, {"amplitude", VV_AT_AMPLITUDE}, {"azimuth", VV_AT_AZIMUTH},
    {"background-color", VV_AT_BACKGROUND}, {"baseFrequency", VV_AT_FREQUENCY}, {"baseline-shift",
    VV_AT_SHIFT}, {"bias", VV_AT_BIAS}, {"class", VV_AT_CLASS}, {"clip-path", VV_AT_CLIP_PATH}, {"clip-rule",
    VV_AT_CLIP_RULE}, {"clipPathUnits", VV_AT_CLIP_UNITS}, {"color", VV_AT_COLOR},
    {"color-interpolation-filters", VV_AT_FILTER_COLORS}, {"cx", VV_AT_CX}, {"cy", VV_AT_CY}, {"d", VV_AT_D},
    {"diffuseConstant", VV_AT_DIFFUSE}, {"direction", VV_AT_DIRECTION}, {"display", VV_AT_DISPLAY},
    {"divisor", VV_AT_DIVISOR}, {"dominant-baseline", VV_AT_BASELINE}, {"dx", VV_AT_DX}, {"dy", VV_AT_DY},
    {"edgeMode", VV_AT_EDGE_MODE}, {"elevation", VV_AT_ELEVATION}, {"exponent", VV_AT_EXPONENT},
    {"fill", VV_AT_FILL}, {"fill-opacity", VV_AT_FILL_OPACITY}, {"fill-rule", VV_AT_FILL_RULE},
    {"filter", VV_AT_FILTER}, {"filterUnits", VV_AT_FILTER_UNITS}, {"flood-color", VV_AT_FLOOD_COLOR},
    {"flood-opacity", VV_AT_FLOOD_OPACITY}, {"font", VV_AT_FONT}, {"font-family", VV_AT_FAMILY},
    {"font-kerning", VV_AT_FONT_KERNING}, {"font-size", VV_AT_FONT_SIZE}, {"font-style", VV_AT_FONT_STYLE},
    {"font-variant", VV_AT_VARIANT}, {"font-weight", VV_AT_WEIGHT}, {"fr", VV_AT_FR}, {"fx", VV_AT_FX},
    {"fy", VV_AT_FY}, {"gradientTransform", VV_AT_GRADIENT_TRANSFORM}, {"gradientUnits",
    VV_AT_GRADIENT_UNITS}, {"height", VV_AT_HEIGHT}, {"href", VV_AT_HREF}, {"id", VV_AT_ID},
    {"image-rendering", VV_AT_IMAGE_RENDERING}, {"in", VV_AT_IN}, {"in2", VV_AT_IN2}, {"intercept",
    VV_AT_INTERCEPT}, {"isolation", VV_AT_ISOLATION}, {"k1", VV_AT_K1}, {"k2", VV_AT_K2}, {"k3", VV_AT_K3},
    {"k4", VV_AT_K4}, {"kernelMatrix", VV_AT_KERNEL}, {"kerning", VV_AT_KERNING}, {"lengthAdjust",
    VV_AT_LENGTH_ADJUST}, {"letter-spacing", VV_AT_LETTER_SPACING}, {"lighting-color", VV_AT_LIGHTING_COLOR},
    {"limitingConeAngle", VV_AT_CONE}, {"marker", VV_AT_MARKER}, {"marker-end", VV_AT_MARKER_END},
    {"marker-mid", VV_AT_MARKER_MID}, {"marker-start", VV_AT_MARKER_START}, {"markerHeight",
    VV_AT_MARKER_HEIGHT}, {"markerUnits", VV_AT_MARKER_UNITS}, {"markerWidth", VV_AT_MARKER_WIDTH},
    {"mask", VV_AT_MASK}, {"mask-type", VV_AT_MASK_TYPE}, {"maskContentUnits", VV_AT_MASK_CONTENT_UNITS},
    {"maskUnits", VV_AT_MASK_UNITS}, {"mix-blend-mode", VV_AT_BLEND}, {"mode", VV_AT_MODE}, {"numOctaves",
    VV_AT_OCTAVES}, {"offset", VV_AT_OFFSET}, {"opacity", VV_AT_OPACITY}, {"operator", VV_AT_OPERATOR},
    {"order", VV_AT_ORDER}, {"orient", VV_AT_ORIENT}, {"overflow", VV_AT_OVERFLOW}, {"paint-order",
    VV_AT_PAINT_ORDER}, {"patternContentUnits", VV_AT_PATTERN_CONTENT_UNITS}, {"patternTransform",
    VV_AT_PATTERN_TRANSFORM}, {"patternUnits", VV_AT_PATTERN_UNITS}, {"points", VV_AT_POINTS}, {"pointsAtX",
    VV_AT_POINTS_X}, {"pointsAtY", VV_AT_POINTS_Y}, {"pointsAtZ", VV_AT_POINTS_Z}, {"preserveAlpha",
    VV_AT_PRESERVE_ALPHA}, {"preserveAspectRatio", VV_AT_ASPECT}, {"primitiveUnits", VV_AT_PRIMITIVE_UNITS},
    {"r", VV_AT_R}, {"radius", VV_AT_RADIUS}, {"refX", VV_AT_REF_X}, {"refY", VV_AT_REF_Y},
    {"requiredExtensions", VV_AT_EXTENSIONS}, {"requiredFeatures", VV_AT_FEATURES}, {"result", VV_AT_RESULT},
    {"rotate", VV_AT_ROTATE}, {"rx", VV_AT_RX}, {"ry", VV_AT_RY}, {"scale", VV_AT_SCALE},
    {"seed", VV_AT_SEED}, {"shape-rendering", VV_AT_SHAPE_RENDERING}, {"slope", VV_AT_SLOPE},
    {"space", VV_AT_SPACE}, {"specularConstant", VV_AT_SPECULAR}, {"specularExponent",
    VV_AT_SPECULAR_EXPONENT}, {"spreadMethod", VV_AT_SPREAD}, {"startOffset", VV_AT_START_OFFSET},
    {"stdDeviation", VV_AT_DEVIATION}, {"stitchTiles", VV_AT_STITCH}, {"stop-color", VV_AT_STOP_COLOR},
    {"stop-opacity", VV_AT_STOP_OPACITY}, {"stroke", VV_AT_STROKE}, {"stroke-dasharray", VV_AT_DASHES},
    {"stroke-dashoffset", VV_AT_DASH_OFFSET}, {"stroke-linecap", VV_AT_CAP}, {"stroke-linejoin", VV_AT_JOIN},
    {"stroke-miterlimit", VV_AT_MITER}, {"stroke-opacity", VV_AT_STROKE_OPACITY}, {"stroke-width",
    VV_AT_STROKE_WIDTH}, {"style", VV_AT_STYLE}, {"surfaceScale", VV_AT_SURFACE_SCALE}, {"systemLanguage",
    VV_AT_LANGUAGE}, {"tableValues", VV_AT_TABLE}, {"targetX", VV_AT_TARGET_X}, {"targetY", VV_AT_TARGET_Y},
    {"text-anchor", VV_AT_ANCHOR}, {"text-decoration", VV_AT_DECORATION}, {"text-decoration-line",
    VV_AT_DECORATION}, {"textLength", VV_AT_TEXT_LENGTH}, {"transform", VV_AT_TRANSFORM}, {"transform-origin",
    VV_AT_ORIGIN}, {"type", VV_AT_TYPE}, {"values", VV_AT_VALUES}, {"viewBox", VV_AT_VIEW_BOX}, {"visibility",
    VV_AT_VISIBILITY}, {"white-space", VV_AT_WHITE_SPACE}, {"width", VV_AT_WIDTH}, {"word-spacing",
    VV_AT_WORD_SPACING}, {"writing-mode", VV_AT_WRITING}, {"x", VV_AT_X}, {"x1", VV_AT_X1}, {"x2", VV_AT_X2},
    {"xChannelSelector", VV_AT_X_CHANNEL}, {"y", VV_AT_Y}, {"y1", VV_AT_Y1}, {"y2", VV_AT_Y2},
    {"yChannelSelector", VV_AT_Y_CHANNEL}, {"z", VV_AT_Z},
};

static int compare(VvSlice text, const char *name) {
    for (unsigned i = 0; i < text.n; ++i) {
        if (!name[i]) return 1;
        const int d = (unsigned char)text.s[i] - (unsigned char)name[i];
        if (d) return d;
    }
    return name[text.n] ? -1 : 0;
}

#define SEARCH(list, field, missing) do { \
        size_t low = 0, high = sizeof(list) / sizeof(*list); \
        while (low < high) { \
            const size_t at = (low + high) / 2; \
            const int d = compare(name, list[at].name); \
            if (!d) return list[at].field; \
            if (d < 0) high = at; else low = at + 1; \
        } \
        return missing; \
    } while (0)

VvSvgTag vv_svg_tag(VvSlice name) { SEARCH(tags, tag, VV_SVG_OTHER); }
VvSvgName vv_svg_name(VvSlice name) { SEARCH(names, id, VV_AT_NONE); }

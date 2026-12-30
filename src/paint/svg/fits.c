#include "svg.h"

static bool feature(VvSlice t) {
    static const char base[] = "http://www.w3.org/TR/SVG11/feature#";
    static const char *const names[] = {"SVGDOM-static", "SVG-static", "CoreAttribute", "Structure",
        "BasicStructure", "ContainerAttribute", "ConditionalProcessing", "Image", "Style", "Shape", "Text",
        "BasicText", "PaintAttribute", "BasicPaintAttribute", "OpacityAttribute", "GraphicsAttribute",
        "BasicGraphicsAttribute", "Marker", "Gradient", "Pattern", "Clip", "BasicClip", "Mask", "Filter",
        "BasicFilter", "XlinkAttribute"};
    const unsigned n = sizeof(base) - 1;
    if (t.n <= n || memcmp(t.s, base, n)) return false;
    for (unsigned i = 0; i < sizeof(names) / sizeof(*names); ++i)
        if (vv_is((VvSlice){t.s + n, t.n - n}, names[i])) return true;
    return false;
}

bool vv_svg_fits(const VvSvgDoc *doc, unsigned node) {
    if (!doc->nodes[node].tests) return true;
    if (vv_svg_get(doc, node, VV_AT_EXTENSIONS).s) return false;
    VvSlice features = vv_svg_get(doc, node, VV_AT_FEATURES),
        languages = vv_svg_get(doc, node, VV_AT_LANGUAGE);
    for (VvSlice one = vv_word(&features); one.n; one = vv_word(&features))
        if (!vv_spend(doc, 100) || !feature(one)) return false;
    bool fits = !languages.s;
    while (languages.n && !fits) {
        const VvSlice one = vv_word(&languages);
        fits = one.n >= 2 && one.s[0] == 'e' && one.s[1] == 'n' && (one.n == 2 || one.s[2] == '-');
    }
    return fits;
}

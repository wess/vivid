#include "svg.h"

static void background(VvSvg *c, VvMatrix m, VividRect box, VividColor color) {
    VvPoint p[4] = {{.x = box.x, .y = box.y, .move = true}, {.x = box.x + box.w, .y = box.y},
                    {.x = box.x + box.w, .y = box.y + box.h}, {.x = box.x, .y = box.y + box.h}};
    VvOutline o = {p, 4, 4};
    VvSource source;
    vv_outline_transform(&o, m);
    vv_source_solid(&source, color, 1);
    vv_layer_paint(c, &o, false, &source);
    c->colored |= !c->masking;
}

void vv_svg_port(VvSvg *c, unsigned node, const VvStyle *s) {
    const VvSvgDoc *doc = c->doc;
    const bool root = node == 1, moved = !root && doc->nodes[node].tag == VV_SVG_SVG;
    float w = vv_svg_measure(c, node, VV_AT_WIDTH, s, VV_OF_WIDTH, s->across);
    float h = vv_svg_measure(c, node, VV_AT_HEIGHT, s, VV_OF_HEIGHT, s->down);
    VividRect port = {0, 0, w, h}, box = port;
    if (moved) {
        port.x = vv_svg_measure(c, node, VV_AT_X, s, VV_OF_WIDTH, 0);
        port.y = vv_svg_measure(c, node, VV_AT_Y, s, VV_OF_HEIGHT, 0);
    }
    if (c->referred == node && c->wide >= 0) port.w = c->wide;
    if (c->referred == node && c->high >= 0) port.h = c->high;
    if (!(port.w > 0) || !(port.h > 0)) return;
    const bool open = moved && !(c->referred == node && (c->wide >= 0 || c->high >= 0)) &&
                      !(vv_svg_get(doc, node, VV_AT_WIDTH).s && vv_svg_get(doc, node, VV_AT_HEIGHT).s);
    VvStyle in = *s;
    if (vv_svg_box(vv_svg_get(doc, node, VV_AT_VIEW_BOX), &box) || (root && w > 0 && h > 0))
        in.matrix = vv_matrix(s->matrix, vv_svg_fit(box, vv_svg_get(doc, node, VV_AT_ASPECT), port));
    else {
        in.matrix = vv_matrix(s->matrix, (VvMatrix){1, 0, 0, 1, port.x, port.y});
        box = port;
    }
    in.across = box.w;
    in.down = box.h;
    VvLayer *to = c->to, layer;
    if (root && s->back.a > 0 && !c->measure) background(c, in.matrix, box, s->back);
    if (s->overflow || open || c->measure || vv_box_covers(s->matrix, port, to->box)) {
        vv_svg_children(c, node, &in);
        return;
    }
    if (!vv_layer_open(c, vv_bounds_around(vv_map_box(s->matrix, port)), &layer)) return;
    c->to = &layer;
    vv_svg_children(c, node, &in);
    vv_layer_trim(c, &layer, s->matrix, port);
    c->to = to;
    vv_layer_blend(c, &layer, 1);
    vv_layer_close(c, &layer);
}

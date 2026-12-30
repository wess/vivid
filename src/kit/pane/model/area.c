#include "../pane.h"

VividRect vv_cell_area(const VividPanes *p, uint32_t id, VividRect within, float line) {
    const uint32_t up = vv_cell_of(p, id)->up;
    if (!up) return within;
    const VvCell *split = vv_cell_of(p, up);
    VividRect r = vv_cell_area(p, up, within, line);
    float *at = split->vertical ? &r.y : &r.x, *size = split->vertical ? &r.h : &r.w;
    const float room = fmaxf(*size - line, 0), share = room * split->ratio;
    if (split->first == id) *size = share;
    else { *at += *size - (room - share); *size = room - share; }
    return r;
}

VividRect vivid_panes_rect(const VividPanes *p, uint32_t part, VividRect within, float line) {
    const uint32_t id = !p ? 0 : part ? vv_cell_named(p, part) : vv_pane_cell(p, 0);
    const VvCell *c = id ? vv_cell_of(p, id) : NULL;
    if (!c || (p->zoomed && c->name != p->focused)) return (VividRect){0};
    if (p->zoomed) return within;
    line = line > 0 && isfinite(line) ? line : 0;
    VividRect r = vv_cell_area(p, id, within, line);
    if (!c->split) return r;
    float *at = c->vertical ? &r.y : &r.x, *size = c->vertical ? &r.h : &r.w;
    line = fminf(line, *size);
    *at += (*size - line) * c->ratio;
    *size = line;
    return r;
}

#include "../pane.h"

uint32_t vv_cell_add(VividPanes *p) {
    uint32_t id = 0;
    for (size_t i = 0; p->unused && i < p->count && !id; ++i) if (!p->cells[i].name) id = (uint32_t)i + 1;
    if (id) p->unused--;
    else {
        if (p->count >= UINT32_MAX - 1 || !vv_grow((void **)&p->cells, &p->capacity,
                p->count, sizeof(*p->cells))) return 0;
        id = (uint32_t)++p->count;
    }
    if (!++p->names) p->names = 1;
    *vv_cell_of(p, id) = (VvCell){.name = p->names};
    return id;
}

void vv_cell_drop(VividPanes *p, uint32_t id) {
    if (!id) return;
    VvCell *c = vv_cell_of(p, id);
    free(c->items);
    *c = (VvCell){0};
    p->unused++;
}

void vv_cells_free(VividPanes *p) {
    for (size_t i = 0; i < p->count; ++i) free(p->cells[i].items);
    free(p->cells);
}

uint32_t vv_cell_named(const VividPanes *p, VividPane name) {
    for (size_t i = 0; name && i < p->count; ++i) if (p->cells[i].name == name) return (uint32_t)i + 1;
    return 0;
}

unsigned vv_cell_depth(const VividPanes *p, uint32_t id) {
    unsigned depth = 0;
    while ((id = vv_cell_of(p, id)->up)) depth++;
    return depth;
}

void vv_cell_swap(VividPanes *p, uint32_t from, uint32_t to) {
    const uint32_t up = vv_cell_of(p, from)->up;
    vv_cell_of(p, to)->up = up;
    if (!up) { p->root = to; return; }
    VvCell *parent = vv_cell_of(p, up);
    if (parent->first == from) parent->first = to;
    else parent->second = to;
}

void vv_cell_split(VividPanes *p, uint32_t at, uint32_t made, uint32_t split, VividPaneSide side) {
    const bool before = side == VV_PANE_LEFT || side == VV_PANE_UP;
    vv_cell_swap(p, at, split);
    VvCell *s = vv_cell_of(p, split);
    s->split = true;
    s->vertical = side == VV_PANE_UP || side == VV_PANE_DOWN;
    s->ratio = 0.5f;
    s->first = before ? made : at;
    s->second = before ? at : made;
    vv_cell_of(p, at)->up = vv_cell_of(p, made)->up = split;
}

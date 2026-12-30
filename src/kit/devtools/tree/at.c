#include "tree.h"

typedef struct { const Vivid *ui; const VvReader *r; float x, y; } Query;

static bool paints(const VividNode *d) {
    return d->fill.a > 0 || (d->text && *d->text) || d->editor || d->image.generation || d->paint ||
           (d->outline.a > 0 && (d->border > 0 || vv_dev_edged(d->borders)));
}

static VividId search(const Query *q, VividId id) {
    const VvNode *n = &q->ui->nodes[id];
    const VividNode *d = &n->desc;
    if (d->hidden || d->fade >= 1 || (q->r->skip && q->r->skip(q->r->context, q->ui, id))) return 0;
    const bool inside = vv_inside(n->clip, q->x, q->y);
    if (!inside && vv_closed(d)) return 0;
    VividId best = 0;
    for (VividId child = n->first; child; child = q->ui->nodes[child].next) {
        if (q->ui->nodes[child].desc.layer > 0) continue;
        const VividId hit = search(q, child);
        if (hit) best = hit;
    }
    if (best || !inside) return best;
    return d->hit == VV_HIT_NONE && !paints(d) ? 0 : id;
}

VividId vv_dev_tree_at(const Vivid *ui, float x, float y, const VvReader *reader) {
    const Query q = {ui, reader, x, y};
    if (!ui->frame) return 0;
    for (unsigned i = ui->layer_count; i--;) {
        bool hidden = false;
        for (VividId up = ui->nodes[ui->layers[i]].parent; up; up = ui->nodes[up].parent)
            hidden |= ui->nodes[up].desc.hidden || (reader->skip && reader->skip(reader->context, ui, up));
        const VividId hit = hidden ? 0 : search(&q, ui->layers[i]);
        if (hit) return hit;
    }
    VividId best = 0;
    for (VividId child = ui->nodes[0].first; child; child = ui->nodes[child].next) {
        if (ui->nodes[child].desc.layer > 0) continue;
        const VividId hit = search(&q, child);
        if (hit) best = hit;
    }
    return best;
}

#include "web.h"

enum { HOLES = 24 };

static bool shows(const VividNode *d) {
    return d->fill.a > 0 || d->text || d->image.index || d->paint || d->editor ||
        (d->border > 0 && d->outline.a > 0);
}

static unsigned collect(const Vivid *ui, VividId id, VividRect *holes, unsigned count) {
    const VvNode *n = &ui->nodes[id];
    if (n->desc.hidden || n->desc.fade >= 1 || count >= HOLES) return count;
    if (shows(&n->desc)) { holes[count] = n->rect; return count + 1; }
    for (VividId child = n->first; child; child = ui->nodes[child].next)
        if (ui->nodes[child].desc.layer <= 0) count = collect(ui, child, holes, count);
    return count;
}

unsigned vv_web_cut(VividRect visible, const VividRect *holes, unsigned hole_count, VividRect *parts) {
    unsigned count = 0;
    if (visible.w > 0 && visible.h > 0) parts[count++] = visible;
    for (unsigned h = 0; h < hole_count; ++h) {
        const unsigned before = count;
        unsigned kept = 0;
        VividRect next[VV_WEB_PARTS];
        for (unsigned i = 0; i < before; ++i) {
            const VividRect p = parts[i], hole = vv_intersect(p, holes[h]);
            const VividRect around[] = {
                {p.x, p.y, p.w, hole.y - p.y}, {p.x, hole.y + hole.h, p.w, p.y + p.h - hole.y - hole.h},
                {p.x, hole.y, hole.x - p.x, hole.h}, {hole.x + hole.w, hole.y,
                p.x + p.w - hole.x - hole.w, hole.h},
            };
            const bool whole = hole.w <= 0 || hole.h <= 0;
            for (unsigned k = 0; k < (whole ? 1 : 4); ++k) {
                const VividRect r = whole ? p : around[k];
                if (r.w > 0.01f && r.h > 0.01f && kept < VV_WEB_PARTS) next[kept++] = r;
            }
        }
        memcpy(parts, next, kept * sizeof(*parts));
        count = kept;
    }
    return count;
}

static unsigned height(const Vivid *ui, VividId id) {
    for (; id; id = ui->nodes[id].parent)
        if (ui->nodes[id].desc.layer > 0)
            for (unsigned i = 0; i < ui->layer_count; ++i) if (ui->layers[i] == id) return i + 1;
    return 0;
}

static bool find(const Vivid *ui, const VividWeb *web, VvWebPlace *out) {
    const VvPlace *place = web->seen == ui->frame ? vv_place(&ui->places, web->key) : NULL;
    if (!place) return false;
    for (VividId id = place->id; id; id = ui->nodes[id].parent)
        if (ui->nodes[id].desc.hidden || ui->nodes[id].desc.fade >= 1) return false;
    VividRect holes[HOLES];
    unsigned count = 0;
    for (unsigned i = height(ui, place->id); i < ui->layer_count; ++i)
        count = collect(ui, ui->layers[i], holes, count);
    out->rect = place->rect;
    out->visible = vv_intersect(vv_intersect(place->rect, place->clip), (VividRect){0, 0,
        ui->width, ui->height});
    out->radius = web->radius;
    out->count = vv_web_cut(out->visible, holes, count, out->parts);
    return out->count > 0;
}

void vv_webs_settle(Vivid *ui) {
    const VvWebHost *host = ui->hub->host->web;
    for (VividWeb *w = host ? ui->webs : NULL; w; w = w->next) {
        VvWebPlace place = {0};
        const bool visible = find(ui, w, &place);
        if (visible && !w->native && !w->broken && !host->open(ui->hub->host_data, w)) {
            w->broken = true;
            vv_web_news(w, VV_WEB_FAILED, "The web engine didn't start");
        }
        if (w->native) host->place(ui->hub->host_data, ui, w, visible ? &place : NULL);
    }
}

#include "../internal.h"

bool vv_focusable(const VvNode *n) {
    const VividNode *d = &n->desc;
    if (!n->key || d->disabled || d->hidden || d->role == VV_SCROLL || !(n->clip.w > 0) || !(n->clip.h > 0))
        return false;
    return d->action || d->focusable || d->editor;
}

static bool wants(const VvNode *n) {
    const VividNode *d = &n->desc;
    const uint64_t pointer = VV_LISTEN(VV_POINTER_DOWN) | VV_LISTEN(VV_POINTER_UP) |
        VV_LISTEN(VV_POINTER_MOVE) | VV_LISTEN(VV_DRAG) | VV_LISTEN(VV_HOVER) | VV_LISTEN(VV_MENU);
    return vv_focusable(n) || d->handler || (d->listen & pointer) || d->drag || d->accept || d->tooltip ||
           d->cursor || d->area || (n->key && d->role != VV_SCROLL);
}

typedef struct { float x, y, dx, dy; bool wheel; } Query;

static bool scrolls(const VvNode *n, const Query *q) {
    const VividNode *d = &n->desc;
    if (d->role != VV_SCROLL || d->disabled || !n->key || !(d->action || d->keep_scroll)) return false;
    const bool row = !d->scroll_both && n->limit_x > 0 && n->limit_y <= 0 && q->dx == 0;
    const float dx = row ? q->dy : q->dx, dy = row ? 0 : q->dy;
    return (dx < 0 && n->scroll_x > 0) || (dx > 0 && n->scroll_x < n->limit_x) ||
           (dy < 0 && n->scroll_y > 0) || (dy > 0 && n->scroll_y < n->limit_y);
}

typedef struct { VividId id; bool blocked; } Hit;

static Hit search(const Vivid *ui, VividId id, const Query *q) {
    const VvNode *n = &ui->nodes[id];
    const VividNode *d = &n->desc;
    if (d->hidden || d->hit == VV_HIT_NONE || d->fade >= 1) return (Hit){0};
    const bool inside = vv_inside(n->clip, q->x, q->y);
    if (inside || !(vv_closed(d) || id == VV_ROOT)) {
        VividId stack[64];
        unsigned count = 0;
        Hit best = {0};
        for (VividId child = n->first; child; child = ui->nodes[child].next) {
            if (ui->nodes[child].desc.layer > 0) continue;
            if (count < 64) { stack[count++] = child; continue; }
            for (unsigned i = count; i--;) {
                const Hit hit = search(ui, stack[i], q);
                if (hit.id || hit.blocked) { best = hit; break; }
            }
            stack[0] = child;
            count = 1;
        }
        while (count--) {
            const Hit hit = search(ui, stack[count], q);
            if (hit.id || hit.blocked) return hit;
        }
        if (best.id || best.blocked) return best;
    }
    if (!inside) return (Hit){0};
    if (q->wheel ? scrolls(n, q) : wants(n)) return (Hit){id, true};
    const bool blocks = d->hit == VV_HIT_BLOCK || (d->hit == VV_HIT_BLOCK_PRESS && !q->wheel);
    return (Hit){blocks && !q->wheel ? id : 0, blocks};
}

static VividId find(const Vivid *ui, const Query *q) {
    for (unsigned i = ui->layer_count; i--;) {
        const VividId id = ui->layers[i];
        bool hidden = false;
        for (VividId up = ui->nodes[id].parent; up; up = ui->nodes[up].parent)
            hidden |= ui->nodes[up].desc.hidden;
        if (hidden) continue;
        const Hit hit = search(ui, id, q);
        if (hit.id || hit.blocked) return hit.id;
    }
    return search(ui, VV_ROOT, q).id;
}

VividId vv_hit(const Vivid *ui, float x, float y) {
    if (!ui->frame) return 0;
    return find(ui, &(Query){.x = x, .y = y});
}

VividId vv_hit_scroll(const Vivid *ui, float x, float y, float dx, float dy) {
    if (!ui->frame) return 0;
    return find(ui, &(Query){.x = x, .y = y, .dx = dx, .dy = dy, .wheel = true});
}

VividArea vv_area(const Vivid *ui, float x, float y) {
    for (VividId id = vv_hit(ui, x, y); id; id = ui->nodes[id].parent) {
        const VividNode *d = &ui->nodes[id].desc;
        if (d->area) return d->area;
        if (d->action || d->handler || d->editor || d->hit == VV_HIT_BLOCK) break;
    }
    return VV_AREA_NONE;
}

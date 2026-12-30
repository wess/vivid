#include "../internal.h"

float vv_shift(VividAlign align, float extra) {
    return align == VV_CENTER ? extra / 2 : align == VV_ALIGN_END ? extra : 0;
}

static float stretched(float request, float inner, bool stretch) {
    return request > 0 ? request : request < 0 || stretch ? inner : -1;
}

static float gap(float margin) { return margin >= VV_PUSH ? 0 : margin; }

static VividSize place_one(Vivid *ui, const VividNode *d, VividId id, VividRect inner, float room,
                           VividRect clip, bool place) {
    vv_share(ui, id, inner.w, inner.h);
    const VividNode *c = &ui->nodes[id].desc;
    const float mx = gap(c->margin.left) + gap(c->margin.right);
    const float my = gap(c->margin.top) + gap(c->margin.bottom);
    const bool loose = c->absolute;
    float w = -1, h = -1;
    if (inner.w >= 0) w = stretched(vv_width_request(c, inner.w), fmaxf(0, inner.w - mx),
                                    !loose && d->align == VV_STRETCH);
    if (inner.h >= 0) h = stretched(vv_height_request(c, inner.h), fmaxf(0, inner.h - my),
                                    !loose && d->justify == VV_STRETCH);
    if (h < 0 && inner.h == VV_WIDE) h = VV_WIDE;
    VividSize size = vv_size(ui, id, w, h, fmaxf(0, (inner.w >= 0 ? inner.w : room) - mx));
    if (!loose || !c->rigid) {
        if (inner.w >= 0) size.w = fminf(size.w, inner.w);
        if (inner.h >= 0 && !loose) size.h = fminf(size.h, fmaxf(0, inner.h));
        else if (inner.h >= 0 && c->height > 0) size.h = fminf(size.h, inner.h);
    }
    if (place) {
        const float free_w = inner.w - size.w - mx, free_h = inner.h - size.h - my;
        VividAlign align = c->self && c->self != VV_SELF_STRETCH &&
            c->self != VV_SELF_BASELINE ? (VividAlign)(c->self - 1) : d->align;
        float x = loose ? c->x + free_w * c->x_fraction : vv_shift(align, free_w);
        float y = loose ? c->y + free_h * c->y_fraction : vv_shift(d->justify, free_h);
        if (c->margin.left >= VV_PUSH) x = c->margin.right >= VV_PUSH ? free_w / 2 : free_w;
        if (c->margin.top >= VV_PUSH) y = c->margin.bottom >= VV_PUSH ? free_h / 2 : free_h;
        vv_arrange(ui, id, (VividRect){inner.x + x + gap(c->margin.left),
                                       inner.y + y + gap(c->margin.top), size.w, size.h}, clip);
    }
    return (VividSize){size.w + mx, size.h + my};
}

VividSize vv_stack(Vivid *ui, VividId id, VividRect inner, float room, VividRect clip, bool place) {
    const VividNode *d = &ui->nodes[id].desc;
    VividSize size = {0, 0};
    for (VividId i = ui->nodes[id].first; i; i = ui->nodes[i].next) {
        if (ui->nodes[i].desc.absolute || ui->nodes[i].desc.layer > 0) continue;
        const VividSize child = place_one(ui, d, i, inner, room, clip, place);
        size = (VividSize){fmaxf(size.w, child.w), fmaxf(size.h, child.h)};
    }
    return size;
}

static void scroll(Vivid *ui, VividId id, VividRect inner, VividRect *moved) {
    VvNode *n = &ui->nodes[id];
    const VividNode *d = &n->desc;
    const VividSize content = d->flow == VV_GRID ? vv_grid(ui, id, (VividRect){0, 0, inner.w, inner.h},
        inner.w, (VividRect){0}, false) : d->flow == VV_OVERLAY ? vv_stack(ui, id, (VividRect){0, 0, inner.w,
        -1}, inner.w, (VividRect){0}, false) : vv_flex(ui, id, (VividRect){0, 0, inner.w, inner.h}, inner.w,
        (VividRect){0}, false);
    n = &ui->nodes[id];
    d = &n->desc;
    const bool row = d->flow == VV_ROW;
    const bool across = d->scroll_both || (row ? !d->scroll_across : d->scroll_across);
    const bool down = d->scroll_both || (row ? d->scroll_across : !d->scroll_across);
    n->limit_x = across ? fmaxf(0, content.w - inner.w) : 0;
    n->limit_y = down ? fmaxf(0, content.h - inner.h) : 0;
    if (n->limit_x < 0.5f) n->limit_x = 0;
    if (n->limit_y < 0.5f) n->limit_y = 0;
    float x = d->scroll_x, y = d->scroll;
    if (d->keep_scroll) {
        const VvPlace *last = vv_place(&ui->places, n->key);
        x = last ? last->scroll_x : 0;
        y = last ? last->scroll_y : 0;
        for (unsigned i = 0; i < ui->pending_count; ++i)
            if (!ui->pending[i].reveal && ui->pending[i].key == n->key) {
                x = ui->pending[i].point.x;
                y = ui->pending[i].point.y;
            }
    } else if (row && !d->scroll_both) {
        x = d->scroll_x > 0 ? d->scroll_x : d->scroll;
        y = 0;
    }
    n->scroll_x = vv_clamp(x, 0, n->limit_x);
    n->scroll_y = vv_clamp(y, 0, n->limit_y);
    moved->x -= n->scroll_x;
    moved->y -= n->scroll_y;
}

void vv_arrange(Vivid *ui, VividId id, VividRect rect, VividRect inherited) {
    VvNode *n = &ui->nodes[id];
    const VividNode *d = &n->desc;
    if (isfinite(d->shift.x)) rect.x += d->shift.x;
    if (isfinite(d->shift.y)) rect.y += d->shift.y;
    n->rect = rect;
    n->clip = vv_intersect(rect, inherited);
    if (!n->first) return;
    const bool scrolls = d->role == VV_SCROLL;
    const VividRect clip = vv_inner_clip(n, inherited);
    const VividEdges pad = vv_padding(d);
    VividRect inner = {rect.x + pad.left, rect.y + pad.top,
                       fmaxf(0, rect.w - pad.left - pad.right),
                       fmaxf(0, rect.h - pad.top - pad.bottom)};
    const VividRect still = inner;
    if (scrolls) scroll(ui, id, inner, &inner);
    if (d->flow == VV_GRID) vv_grid(ui, id, inner, inner.w, clip, true);
    else if (d->flow == VV_OVERLAY) vv_stack(ui, id, inner, inner.w, clip, true);
    else vv_flex(ui, id, inner, inner.w, clip, true);
    for (VividId i = ui->nodes[id].first; i; i = ui->nodes[i].next)
        if (ui->nodes[i].desc.absolute && ui->nodes[i].desc.layer <= 0)
            place_one(ui, d, i, d->flow == VV_OVERLAY ? still : inner, still.w, clip, true);
}

void vv_layout(Vivid *ui) {
    const VividRect window = {0, 0, ui->width, ui->height};
    vv_arrange(ui, VV_ROOT, window, window);
    vv_layers(ui);
    vv_scroll_apply(ui);
}

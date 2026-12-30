#include "../internal.h"

static VividRect snap(const Vivid *ui, VividRect r, float radius) {
    if (radius * 2 >= fminf(r.w, r.h) && fabsf(r.w - r.h) < 0.01f) return r;
    const float s = ui->scale;
    const float x = roundf(r.x * s) / s, y = roundf(r.y * s) / s;
    return (VividRect){x, y, fmaxf(roundf((r.x + r.w) * s) / s - x, r.w > 0 ? 1 / s : 0),
                       fmaxf(roundf((r.y + r.h) * s) / s - y, r.h > 0 ? 1 / s : 0)};
}

static bool ringed(const Vivid *ui, const VvNode *n) {
    if (!n->key || ui->focus != n->key || n->desc.disabled || n->desc.no_ring) return false;
    return ui->focus_visible || n->desc.role == VV_TEXTBOX;
}

static void cast(Vivid *ui, VividRect r, const float corners[4], VividShadow s, VividRect clip) {
    r = (VividRect){r.x + s.x - s.spread, r.y + s.y - s.spread, r.w + 2 * s.spread, r.h + 2 * s.spread};
    VvInstance in = {.rect = r, .clip = clip, .params = {s.blur, VV_KIND_BOX, 0, 0},
                     .fill = vv_pack(s.color, ui->paint_fade)};
    for (unsigned i = 0; i < 4; ++i) in.corners[i] = corners[i] + (corners[i] > 0 ? s.spread : 0);
    vv_instance(ui, in, 0);
}

static void shadow(Vivid *ui, const VividNode *d, VividRect r, const float corners[4], VividRect clip) {
    const bool moved = d->shadow_x != 0 || d->shadow_y != 0;
    cast(ui, r, corners, (VividShadow){d->shadow_x, moved ? d->shadow_y : d->shadow * 0.35f,
                                       fmaxf(d->shadow, 0.5f), d->spread, d->shade}, clip);
}

static void shadows(Vivid *ui, const VividLook *look, VividRect r, const float corners[4], VividRect clip) {
    for (size_t i = look->shadow_count; i--;) {
        VividShadow s = look->shadows[i];
        if (!(s.color.a > 0) || !isfinite(s.x) || !isfinite(s.y) || !isfinite(s.blur) ||
                !isfinite(s.spread) || !(r.w + 2 * s.spread > 0) || !(r.h + 2 * s.spread > 0)) continue;
        s.blur = fmaxf(s.blur, 0);
        cast(ui, r, corners, s, clip);
    }
}

static void box(Vivid *ui, const VvNode *n, VividRect r, const float corners[4], VividRect clip) {
    const VividNode *d = &n->desc;
    VividColor outline = d->outline;
    VividEdges b = {d->border + d->borders.top, d->border + d->borders.right,
                    d->border + d->borders.bottom, d->border + d->borders.left};
    if (ringed(ui, n)) {
        outline = d->ring.a > 0 ? d->ring : VV_COLOR(0x82d6bb);
        b = (VividEdges){fmaxf(b.top, 1.5f), fmaxf(b.right, 1.5f),
            fmaxf(b.bottom, 1.5f), fmaxf(b.left, 1.5f)};
    }
    const bool edged = outline.a > 0 && (b.top > 0 || b.right > 0 || b.bottom > 0 || b.left > 0);
    if (d->fill.a <= 0 && !(d->use_gradient && d->gradient.a > 0) && !edged) return;
    VvInstance in = {.rect = r, .clip = clip, .fill = vv_pack(d->fill, ui->paint_fade),
                     .gradient = vv_pack(d->gradient, ui->paint_fade),
                     .stroke = vv_pack(outline, ui->paint_fade)};
    memcpy(in.corners, corners, sizeof(in.corners));
    if (edged) memcpy(in.borders, &b, sizeof(in.borders));
    in.params[2] = d->turn * 3.14159265f / 180;
    in.params[3] = d->dashed ? VV_DASHED : 0;
    if (d->use_gradient || d->hatch > 0) {
        VvBrush brush = {.angle = d->gradient_angle, .hatch = d->hatch, .gradient = d->use_gradient};
        if (d->look) {
            brush.start = d->look->gradient_start;
            brush.end = d->look->gradient_end;
            brush.gap = d->look->hatch_gap;
            brush.oklab = d->look->oklab;
        }
        vv_brush(&in, &brush, r);
    }
    vv_instance(ui, in, 0);
}

static void picture(Vivid *ui, const VividNode *d, VividRect r, const float corners[4], VividRect clip) {
    VvPicture *p = vv_picture(ui, d->image);
    if (!p || !vv_picture_place(ui, p)) return;
    p->seen = ui->hub->frame;
    const float w = (float)p->width, h = (float)p->height;
    VividRect to = r, from = {0, 0, w, h};
    if (d->fit != VV_FIT_FILL) {
        const VividRect whole = vivid_fit((VividSize){w, h}, r, d->fit);
        if (whole.w <= 0 || whole.h <= 0) return;
        to = vv_intersect(r, whole);
        const float uw = to.w / whole.w * w, uh = to.h / whole.h * h;
        from = (VividRect){(w - uw) / 2, (h - uh) / 2, uw, uh};
    }
    vv_picture_draw(ui, p, to, clip, &(VividImageStyle){.source = from, .turn = d->turn, .gray = d->gray,
        .tint = d->tint, .corners = {corners[0], corners[1], corners[2], corners[3]},
        .zoom = d->look ? d->look->zoom : (VividPoint){0, 0}, .ink = p->mask ||
        d->tint ? d->ink : (VividColor){1, 1, 1, 1}});
}

static void text(Vivid *ui, VividId id, VividRect clip) {
    VvNode *n = &ui->nodes[id];
    const VividNode *d = &n->desc;
    if (d->ink.a <= 0 && !d->span_count) return;
    VvText *t = vv_node_text(ui, id);
    if (!t) return;
    const VividEdges pad = vv_padding(d);
    const float width = fmaxf(0, n->rect.w - pad.left - pad.right);
    const float height = n->rect.h - pad.top - pad.bottom;
    vv_text_wrap(ui, t, width);
    VividPoint at = {n->rect.x + pad.left, n->rect.y + pad.top};
    if (d->role == VV_BUTTON || d->role == VV_TEXTBOX)
        at.y += fmaxf(0, (height - t->line * (float)t->count) / 2);
    if (d->role == VV_TEXTBOX && ui->focus == n->key && n->key) {
        VividRect caret = vv_text_caret(ui, t, width, d->caret_bytes);
        const float shift = fmaxf(0, caret.x + 1 - width);
        at.x -= shift;
        clip = vv_intersect(clip, (VividRect){n->rect.x + pad.left, n->rect.y, width + 1, n->rect.h});
        vv_text_paint(ui, t, at, width, clip, d->ink, d);
        const VividRect line = {at.x + caret.x, at.y + caret.y + t->line * 0.1f, fmaxf(1, 1 / ui->scale),
                                t->line * 0.8f};
        vv_instance(ui, (VvInstance){.rect = line, .clip = clip, .fill = vv_pack(d->ink, ui->paint_fade)}, 0);
        ui->caret = line;
        ui->caret_live = true;
        return;
    }
    vv_text_paint(ui, t, at, width, clip, d->ink, d);
}

static void paint(Vivid *ui, VividId id, VividRect clip) {
    const VvNode *n = &ui->nodes[id];
    const VividNode *d = &n->desc;
    if (d->hidden || d->fade >= 1) return;
    const float before = ui->paint_fade;
    if (d->fade > 0) ui->paint_fade = 1 - (1 - before) * (1 - d->fade);
    if (n->rect.w > 0 && n->rect.h > 0) {
        const float corners[4] = {d->radius + d->corners.top_left, d->radius + d->corners.top_right,
                                  d->radius + d->corners.bottom_right, d->radius + d->corners.bottom_left};
        const VividRect r = snap(ui, n->rect, corners[0]);
        if (d->look && d->look->shadow_count) shadows(ui, d->look, r, corners, clip);
        if (d->shade.a > 0 && (d->shadow > 0 || d->spread > 0)) shadow(ui, d, r, corners, clip);
        box(ui, n, r, corners, clip);
        if (d->image.index) picture(ui, d, r, corners, clip);
        if (d->paint) {
            const VividRect limit = d->clip || d->clip_x || d->clip_y ? vv_inner_clip(n, clip) : clip;
            ui->paint_depth = 0;
            ui->paint_clip[0] = limit;
            ui->painting = true;
            const void *theme = vv_theme_of(ui, id);
            d->paint(ui, n->rect, d->paint_context);
            ui->theme = theme;
            ui->painting = false;
            n = &ui->nodes[id];
            d = &n->desc;
        }
        if (d->editor) vv_editor_paint(ui, id, vv_intersect(clip, n->clip));
        else if (d->text) text(ui, id, vv_intersect(clip, n->clip));
        if (d->input && !d->editor && n->key && ui->focus == n->key) {
            ui->caret = vv_input_caret(n);
            ui->caret_live = true;
        }
    }
    n = &ui->nodes[id];
    d = &n->desc;
    const VividRect inside = vv_inner_clip(n, clip);
    if (inside.w > 0 && inside.h > 0)
        for (VividId child = n->first; child; child = ui->nodes[child].next)
            if (ui->nodes[child].desc.layer <= 0) paint(ui, child, inside);
    ui->paint_fade = before;
}

static bool concealed(const Vivid *ui, VividId id) {
    for (; id; id = ui->nodes[id].parent) if (ui->nodes[id].desc.hidden) return true;
    return false;
}

static void order(Vivid *ui) {
    for (unsigned i = 1; i < ui->layer_count; ++i) {
        const VividId id = ui->layers[i];
        const int layer = ui->nodes[id].desc.layer;
        unsigned at = i;
        for (; at && ui->nodes[ui->layers[at - 1]].desc.layer > layer; --at)
            ui->layers[at] = ui->layers[at - 1];
        ui->layers[at] = id;
    }
}

void vv_paint(Vivid *ui) {
    const VividRect window = {0, 0, ui->width, ui->height};
    const bool overflow = ui->overflow;
    order(ui);
    for (unsigned pass = 0; pass < 2; ++pass) {
        ui->instance_count = ui->batch_count = 0;
        ui->paint_fade = 0;
        ui->caret_live = false;
        paint(ui, VV_ROOT, window);
        for (unsigned i = 0; i < ui->layer_count; ++i)
            if (!concealed(ui, ui->layers[i])) paint(ui, ui->layers[i], window);
        if (!ui->hub->atlas_full) break;
        if (pass) { ui->hub->atlas_full = false; break; }
        const bool dirty = ui->dirty;
        vv_atlas_reset(ui->hub);
        vv_dirty_all(ui->hub);
        ui->dirty = dirty;
        ui->overflow = overflow;
    }
    if (ui->hub->host->input_moved)
        ui->hub->host->input_moved(ui->hub->host_data, ui, ui->caret_live, ui->caret);
}

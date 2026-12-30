#include "../internal.h"

enum { MARGIN = 8 };

static float align(unsigned at, float start, float size, float own) {
    return at == 0 ? start : at == 1 ? start + (size - own) / 2 : start + size - own;
}

static float inside(float start, float size, float anchor, float extent, float window) {
    const float low = fmaxf(0, fminf(MARGIN, anchor));
    const float high = fminf(window, fmaxf(window - MARGIN, anchor + extent));
    return fmaxf(low, fminf(start, high - size));
}

static VividRect target(const Vivid *ui, const VvNode *n) {
    if (n->desc.anchor_to) {
        const VividId id = vv_lookup(ui, n->desc.anchor_to);
        if (id && ui->nodes[id].key == n->desc.anchor_to) return ui->nodes[id].rect;
        for (VividId i = 1; i <= ui->count; ++i)
            if (ui->nodes[i].key == n->desc.anchor_to) return ui->nodes[i].rect;
    }
    return ui->nodes[n->parent].rect;
}

static VividRect locate(const Vivid *ui, const VividNode *d, VividRect to, VividSize size) {
    const float gap = d->anchor_gap;
    if (d->anchor == VV_CENTERED)
        return (VividRect){(ui->width - size.w) / 2 + d->x, (ui->height - size.h) / 2 + d->y, size.w, size.h};
    if (d->anchor == VV_AT_POINT) {
        VividRect r = {d->x, d->y, size.w, size.h};
        if (r.y + r.h > ui->height - MARGIN && r.y - r.h >= MARGIN) r.y -= r.h;
        return r;
    }
    const unsigned side = (unsigned)d->anchor / 3, at = (unsigned)d->anchor % 3;
    VividRect r = {0, 0, size.w, size.h};
    if (side < 2) {
        const float below = to.y + to.h + gap, above = to.y - gap - r.h;
        const float room_below = ui->height - MARGIN - below, room_above = to.y - gap - MARGIN;
        bool under = side == 0;
        if (under && r.h > room_below && room_above > room_below) under = false;
        else if (!under && r.h > room_above && room_below > room_above) under = true;
        r.x = align(at, to.x, to.w, r.w) + d->x;
        r.y = (under ? below : above) + d->y;
    } else {
        const float right = to.x + to.w + gap, left = to.x - gap - r.w;
        const float room_right = ui->width - MARGIN - right, room_left = to.x - gap - MARGIN;
        bool after = side == 2;
        if (after && r.w > room_right && room_left > room_right) after = false;
        else if (!after && r.w > room_left && room_right > room_left) after = true;
        r.x = (after ? right : left) + d->x;
        r.y = align(at, to.y, to.h, r.h) + d->y;
    }
    return r;
}

/* Arranging a layer can't add layers, so the list is complete. */
void vv_layers(Vivid *ui) {
    const VividRect window = {0, 0, ui->width, ui->height};
    for (unsigned i = 0; i < ui->layer_count; ++i) {
        const VividId id = ui->layers[i];
        vv_share(ui, id, ui->width, ui->height);
        const VividNode *d = &ui->nodes[id].desc;
        const VividRect to = target(ui, &ui->nodes[id]);
        const bool whole = d->width < 0 && d->height < 0;
        const float room = whole ? ui->width : fmaxf(0, ui->width - 2 * MARGIN);
        const float width = vv_width_request(d, ui->width), height = vv_height_request(d, ui->height);
        float w = width > 0 ? width : width < 0 ? room : -1;
        const float h = height > 0 ? height : height < 0 ? ui->height : -1;
        VividSize size = vv_size(ui, id, w, h, room);
        if (d->match_width && size.w < to.w) size = vv_size(ui, id, w = to.w, h, room);
        size.w = fminf(size.w, whole ? ui->width : room);
        size.h = fminf(size.h, whole ? ui->height : fmaxf(0, ui->height - 2 * MARGIN));
        VividRect r = locate(ui, d, to, size);
        if (whole) r = window;
        else {
            r.x = inside(r.x, r.w, to.x, to.w, ui->width);
            r.y = inside(r.y, r.h, to.y, to.h, ui->height);
        }
        vv_arrange(ui, id, r, window);
    }
}

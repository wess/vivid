#include "internal.h"

static float length(float requested, float measured, float available) {
    if (requested > 0) return fminf(requested, available);
    return requested < 0 ? available : fminf(measured, available);
}

static float requested_width(const VividNode *node, float available) {
    return node->width_fraction > 0 ? available * vv_clamp(node->width_fraction, 0, 1) : node->width;
}

static float offset(VividAlign align, float extra) {
    return align == VV_CENTER ? extra * 0.5f : align == VV_ALIGN_END ? extra : 0;
}

static void measure(Vivid *ui, VividId id) {
    VvNode *n = &ui->nodes[id];
    VividNode d = n->desc;
    const unsigned cols = d.columns ? d.columns : 1;
    float w = 0, h = 0, cell_w = 0, line_h = 0;
    unsigned count = 0, rows = 0;
    for (VividId next = n->first; next; next = ui->nodes[next].next) {
        measure(ui, next);
        VvNode *c = &ui->nodes[next];
        if (c->desc.absolute) continue;
        count++;
        if (d.flow == VV_GRID) {
            cell_w = fmaxf(cell_w, c->measured_w);
            line_h = fmaxf(line_h, c->measured_h);
            if (count % cols == 0) { h += line_h; line_h = 0; rows++; }
        } else if (d.flow == VV_ROW) {
            w += c->measured_w;
            h = fmaxf(h, c->measured_h);
        } else if (d.flow == VV_OVERLAY) {
            w = fmaxf(w, c->measured_w);
            h = fmaxf(h, c->measured_h);
        } else {
            w = fmaxf(w, c->measured_w);
            h += c->measured_h;
        }
    }
    if (d.flow == VV_GRID && count) {
        if (count % cols) { h += line_h; rows++; }
        const unsigned used = count < cols ? count : cols;
        w = cell_w * (float)used + d.gap * (float)(used - 1);
        h += d.gap * (float)(rows - 1);
    } else if (count > 1 && d.flow != VV_OVERLAY) {
        if (d.flow == VV_ROW) w += d.gap * (float)(count - 1);
        else h += d.gap * (float)(count - 1);
    }
    if (d.text) {
        const float size = d.font_size > 0 ? d.font_size : 14;
        unsigned lines = 1;
        for (const char *p = d.text; *p; p++) lines += *p == '\n';
        w = fmaxf(w, vv_text_width(ui, d.text, size, d.bold));
        h = fmaxf(h, size * 1.25f * (float)lines);
    }
    n->measured_w = d.width > 0 ? d.width : w + 2 * d.padding;
    n->measured_h = d.height > 0 ? d.height : h + 2 * d.padding;
}

static void arrange(Vivid *ui, VividId id, VividRect rect, VividRect inherited);

static void grid(Vivid *ui, const VvNode *n, VividRect inner, VividRect clip) {
    unsigned columns = n->desc.columns ? n->desc.columns : 1;
    if (columns > ui->count) columns = ui->count;
    if (!columns) return;
    const float gap = n->desc.gap;
    const float width = fmaxf(0, (inner.w - gap * (float)(columns - 1)) / (float)columns);
    VividId first = n->first;
    while (first) {
        VividId end = first;
        unsigned count = 0;
        float height = 0;
        while (end && count < columns) {
            const VvNode *child = &ui->nodes[end];
            if (!child->desc.absolute) {
                height = fmaxf(height, child->measured_h);
                count++;
            }
            end = child->next;
        }
        unsigned col = 0;
        for (VividId i = first; i != end; i = ui->nodes[i].next) {
            const VvNode *child = &ui->nodes[i];
            if (child->desc.absolute) continue;
            float x = inner.x + (width + gap) * (float)col++;
            arrange(ui, i, (VividRect){x, inner.y, width, height}, clip);
        }
        first = end;
        inner.y += height + gap;
    }
}

static void arrange(Vivid *ui, VividId id, VividRect rect, VividRect inherited) {
    VvNode *n = &ui->nodes[id];
    const VividNode d = n->desc;
    n->rect = rect;
    n->clip = vv_intersect(rect, inherited);
    const VividRect clip = d.clip || d.role == VV_SCROLL ? n->clip : inherited;
    const VividRect inner = {rect.x + d.padding, rect.y + d.padding,
                            fmaxf(0, rect.w - 2 * d.padding), fmaxf(0, rect.h - 2 * d.padding)};
    const bool row = d.flow == VV_ROW;
    const float main = row ? inner.w : inner.h;
    const float cross = row ? inner.h : inner.w;
    float fixed = 0, weights = 0;
    unsigned count = 0;
    for (VividId i = n->first; i; i = ui->nodes[i].next) {
        const VvNode *c = &ui->nodes[i];
        if (c->desc.absolute) continue;
        const float request = row ? requested_width(&c->desc, inner.w) : c->desc.height;
        if (request < 0) weights -= request;
        else fixed += request > 0 ? request : row ? c->measured_w : c->measured_h;
        count++;
    }
    if (count) fixed += (float)(count - 1) * d.gap;
    float free_space = fmaxf(0, main - fixed);
    n->scroll_limit = fmaxf(0, fixed - main);
    float scroll = vv_clamp(d.scroll, 0, n->scroll_limit);
    float cursor = (weights ? 0 : offset(d.justify, free_space)) - scroll;
    if (d.flow == VV_GRID) grid(ui, n, (VividRect){inner.x, inner.y - fmaxf(0, d.scroll),
                                                 inner.w, inner.h}, clip);
    for (VividId i = n->first; i; i = ui->nodes[i].next) {
        const VvNode *c = &ui->nodes[i];
        if (c->desc.absolute || d.flow == VV_OVERLAY) {
            const float w = length(requested_width(&c->desc, inner.w), c->measured_w, inner.w);
            const float h = length(c->desc.height, c->measured_h, inner.h);
            const float x = c->desc.absolute ? c->desc.x + (inner.w - w) * c->desc.x_fraction :
                                               offset(d.align, inner.w - w);
            const float y = c->desc.absolute ? c->desc.y : offset(d.justify, inner.h - h);
            arrange(ui, i, (VividRect){inner.x + x, inner.y + y, w, h}, clip);
        } else if (d.flow != VV_GRID) {
            const float request = row ? requested_width(&c->desc, inner.w) : c->desc.height;
            const float cross_request = row ? c->desc.height : requested_width(&c->desc, inner.w);
            const float extent = request < 0 ? free_space * (-request / weights)
                                           : request > 0 ? request : row ? c->measured_w : c->measured_h;
            const float side = d.align == VV_STRETCH && cross_request == 0 ? cross :
                               length(cross_request, row ? c->measured_h : c->measured_w, cross);
            const float shift = offset(d.align, cross - side);
            VividRect child = row ? (VividRect){inner.x + cursor, inner.y + shift, extent, side}
                                  : (VividRect){inner.x + shift, inner.y + cursor, side, extent};
            arrange(ui, i, child, clip);
            cursor += extent + d.gap;
        }
    }
}

void vv_layout(Vivid *ui) {
    VividRect viewport = {0, 0, ui->width, ui->height};
    measure(ui, VV_ROOT);
    arrange(ui, VV_ROOT, viewport, viewport);
}

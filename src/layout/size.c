#include "../internal.h"

float vv_limit(float value, float low, float high) {
    if (high > 0) value = fminf(value, high);
    return fmaxf(value, fmaxf(low, 0));
}

float vv_width_request(const VividNode *d, float inner) {
    return d->width_fraction > 0 && inner >= 0 ? inner * fminf(d->width_fraction, 1) : d->width;
}

float vv_height_request(const VividNode *d, float inner) {
    return d->height_fraction > 0 && inner >= 0 ? inner * fminf(d->height_fraction, 1) : d->height;
}

VividText vv_node_style(const VividNode *d) {
    return (VividText){.text = d->text, .font = d->font, .features = d->features, .size = vv_font_size(d),
        .line_height = d->line_height, .weight = d->weight ? d->weight : d->bold ? 700 : 400,
        .max_lines = d->max_lines, .italic = d->italic, .wrap = d->wrap || d->max_lines > 1,
        .ellipsis = d->ellipsis, .align = d->text_align, .spans = d->spans,
        .span_count = d->span_count};
}

static VividSize pictured(const Vivid *ui, VividId id) {
    const VvNode *n = &ui->nodes[id];
    if (!n->desc.image.index || n->desc.text || n->desc.editor || n->first) return (VividSize){0, 0};
    return vivid_image_size(ui, n->desc.image);
}

float vv_aspect(const Vivid *ui, VividId id) {
    const VividNode *d = &ui->nodes[id].desc;
    if (d->aspect > 0 || !d->image.index) return d->aspect;
    const VividSize size = pictured(ui, id);
    return size.h > 0 ? size.w / size.h : 0;
}

/* The limits also take NaN away. */
static VividSize measured(Vivid *ui, const VividNode *d, float w, float h) {
    const VividSize s = d->measure(ui, (VividSize){fmaxf(w, 0), h >= 0 ? h : -1}, d->paint_context);
    return (VividSize){fminf(fmaxf(s.w, 0), 1e7f), fminf(fmaxf(s.h, 0), 1e7f)};
}

VvText *vv_node_text(Vivid *ui, VividId id) {
    VvNode *n = &ui->nodes[id];
    if (!n->text && n->desc.text) {
        const VividText style = vv_node_style(&n->desc);
        n->text = vv_text(ui, &style);
    }
    return n->text;
}

static VividSize content(Vivid *ui, VividId id, float w, float h, float room) {
    const VvNode *n = &ui->nodes[id];
    VividSize size = {0, 0};
    if (n->desc.editor) {
        size = vv_editor_size(ui, id, w >= 0 ? w : room);
    } else if (n->desc.text) {
        VvText *text = vv_node_text(ui, id);
        if (text) {
            vv_text_wrap(ui, text, w >= 0 ? w : room);
            size = (VividSize){text->width, text->line * (float)text->count};
        }
    } else if (n->desc.measure) {
        size = measured(ui, &n->desc, w >= 0 ? w : room, h);
    } else {
        size = pictured(ui, id);
    }
    if (n->first) {
        const VividRect inner = {0, 0, w, h}, none = {0};
        const VividFlow flow = n->desc.flow;
        const VividSize inside = flow == VV_GRID ? vv_grid(ui, id, inner, room, none, false) :
            flow == VV_OVERLAY ? vv_stack(ui, id, inner, room, none, false) :
                                 vv_flex(ui, id, inner, room, none, false);
        size = (VividSize){fmaxf(size.w, inside.w), fmaxf(size.h, inside.h)};
    }
    return size;
}

static VividSize compute(Vivid *ui, VividId id, float w, float h, float room) {
    const VividNode *d = &ui->nodes[id].desc;
    const VividEdges pad = vv_padding(d);
    const float px = pad.left + pad.right, py = pad.top + pad.bottom;
    if (w < 0 && d->width > 0) w = d->width;
    if (h < 0 && d->height > 0) h = d->height;
    if (w >= 0) w = vv_limit(w, d->min_width, d->max_width);
    if (h >= 0) h = vv_limit(h, d->min_height, d->max_height);
    const float aspect = vv_aspect(ui, id);
    if (aspect > 0 && w >= 0 && h < 0) h = vv_limit(w / aspect, d->min_height, d->max_height);
    if (aspect > 0 && h >= 0 && w < 0) w = vv_limit(h * aspect, d->min_width, d->max_width);
    if (w >= 0 && (h >= 0 || h == VV_WIDE)) return (VividSize){w, fmaxf(h, 0)};
    const float inner_h = h >= 0 ? fmaxf(0, h - py) : h;
    VividSize inside;
    if (w < 0) {
        const float cap = d->max_width > 0 ? fminf(room, d->max_width) : room;
        inside = content(ui, id, -1, inner_h, fmaxf(0, cap - px));
        d = &ui->nodes[id].desc;
        const float natural = inside.w + px;
        w = vv_limit(fminf(natural, fmaxf(cap, 0)), d->min_width, d->max_width);
        if (h == VV_WIDE) return (VividSize){w, 0};
        if (aspect > 0 && h < 0) h = vv_limit(w / aspect, d->min_height, d->max_height);
        if (h < 0 && (fabsf(w - natural) > 0.01f || ui->nodes[id].shared))
            inside = content(ui, id, fmaxf(0, w - px), -1, fmaxf(0, w - px));
    } else {
        inside = content(ui, id, fmaxf(0, w - px), inner_h, fmaxf(0, w - px));
    }
    d = &ui->nodes[id].desc;
    if (h < 0) h = vv_limit(inside.h + py, d->min_height, d->max_height);
    return (VividSize){w, h};
}

VividSize vv_size(Vivid *ui, VividId id, float w, float h, float room) {
    VvNode *n = &ui->nodes[id];
    for (unsigned i = 0; i < n->cached; ++i)
        if (n->cache[i].w == w && n->cache[i].h == h && (w >= 0 || n->cache[i].room == room))
            return n->cache[i].size;
    const VividSize size = compute(ui, id, w, h, room);
    n = &ui->nodes[id];
    const unsigned slots = sizeof(n->cache) / sizeof(*n->cache);
    const unsigned at = n->cached < slots ? n->cached++ : n->slot++ % slots;
    n->cache[at].w = w;
    n->cache[at].h = h;
    n->cache[at].room = room;
    n->cache[at].size = size;
    return size;
}

float vv_narrow(Vivid *ui, VividId id) {
    VvNode *n = &ui->nodes[id];
    if (n->narrow >= 0) return n->narrow;
    const VividNode *d = &n->desc;
    float w = 0;
    if (!d->clip && !d->clip_x && d->role != VV_SCROLL && !d->editor && d->role != VV_TEXTBOX) {
        if (d->text && !d->ellipsis) {
            VvText *text = vv_node_text(ui, id);
            if (text) w = text->style.wrap ? text->narrow : text->natural;
        } else if (d->measure && !d->text) {
            w = measured(ui, d, 0, -1).w;
        }
        const bool across = d->flow == VV_ROW && !d->wrap && !d->wrap_reverse;
        const float gap = d->column_gap > 0 ? d->column_gap : d->gap;
        float sum = 0, widest = 0;
        unsigned count = 0;
        for (VividId i = n->first; i; i = ui->nodes[i].next) {
            const VividNode *c = &ui->nodes[i].desc;
            if (c->absolute || c->layer > 0) continue;
            vv_share(ui, i, -1, -1);
            float part = c->rigid && c->width > 0 ? c->width : vv_narrow(ui, i);
            if (c->margin.left < VV_PUSH) part += c->margin.left;
            if (c->margin.right < VV_PUSH) part += c->margin.right;
            sum += part;
            widest = fmaxf(widest, part);
            count++;
        }
        if (d->flow == VV_GRID && d->columns > 1) {
            const float columns = (float)(d->columns < count ? d->columns : count);
            sum = widest * columns + gap * fmaxf(0, columns - 1);
        } else if (across && count) {
            sum += gap * (float)(count - 1);
        }
        w = fmaxf(w, across || d->flow == VV_GRID ? sum : widest);
        const VividEdges pad = vv_padding(d);
        w += pad.left + pad.right;
    }
    if (d->width > 0) w = d->rigid ? d->width : fminf(w, d->width);
    w = vv_limit(w, d->min_width, d->max_width);
    ui->nodes[id].narrow = w;
    return w;
}

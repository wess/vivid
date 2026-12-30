#include "../internal.h"

typedef struct {
    VividId id;
    float base, main, cross, low, high, grow, shrink;
    float before, after, start, end;
    float baseline;
    bool frozen;
} Item;

typedef struct {
    Vivid *ui;
    const VividNode *d;
    Item *items;
    unsigned count;
    bool row, scrolls, scrolls_across;
    bool wide;
    bool flipped;
    float main, cross, room, gap;
} Flex;

static float solid(float margin) { return margin >= VV_PUSH ? 0 : margin; }

static VividAlign align_of(const Flex *f, const VividNode *c) {
    return c->self ? (c->self == VV_SELF_BASELINE ? VV_BASELINE : (VividAlign)(c->self - 1)) : f->d->align;
}

static bool wrapping(const VividNode *d) { return d->wrap || d->wrap_reverse; }

static float baseline(Vivid *ui, VividId id, VividSize size) {
    const VividNode *d = &ui->nodes[id].desc;
    const VividEdges pad = vv_padding(d);
    if (d->text) {
        const VvText *text = vv_node_text(ui, id);
        if (text) return pad.top + (text->line - text->ascent - text->descent) / 2 + text->ascent;
    }
    const VividId first = ui->nodes[id].first;
    if (!first) return size.h;
    const float inner = fmaxf(0, size.w - pad.left - pad.right);
    vv_share(ui, first, inner, -1);
    return pad.top + baseline(ui, first, vv_size(ui, first, -1, -1, inner));
}

static float child_width(const Flex *f, VividId id, float inner, float room, float margins) {
    const VividNode *c = &f->ui->nodes[id].desc;
    const float request = vv_width_request(c, inner);
    if (request > 0) return vv_limit(request, c->min_width, c->max_width);
    if (inner >= 0 && (request < 0 || (!f->row && align_of(f, c) == VV_STRETCH && !(c->aspect > 0)))) {
        const bool pushed = c->margin.left >= VV_PUSH || c->margin.right >= VV_PUSH;
        if (request < 0 || !pushed)
            return vv_limit(fmaxf(0, inner - margins), c->min_width, c->max_width);
    }
    return vv_size(f->ui, id, -1, VV_WIDE, fmaxf(0, room - margins)).w;
}

static void prepare(Flex *f, Item *item) {
    Vivid *ui = f->ui;
    const VividId id = item->id;
    const VividNode *c = &ui->nodes[id].desc;
    const VividEdges m = c->margin;
    item->before = f->row ? m.left : m.top;
    item->after = f->row ? m.right : m.bottom;
    item->start = f->row ? m.top : m.left;
    item->end = f->row ? m.bottom : m.right;
    const float cross_margins = solid(item->start) + solid(item->end);
    const float main_margins = solid(item->before) + solid(item->after);
    const float inner_w = f->row ? f->main : f->cross, inner_h = f->row ? f->cross : f->main;
    const float basis = vv_share_basis(ui, id, f->row, f->main);
    const float request = basis > 0 ? basis : f->row ? vv_width_request(c, inner_w) :
        vv_height_request(c, inner_h);
    item->low = f->row ? c->min_width : c->min_height;
    item->high = f->row ? c->max_width : c->max_height;
    item->shrink = c->rigid ? 0 : 1;
    item->grow = c->grow;
    if (!f->row) {
        const float room = f->scrolls_across ? 1e7f : f->room;
        item->cross = child_width(f, id, f->scrolls_across ? -1 : inner_w, room, cross_margins);
        if (f->scrolls_across && inner_w >= 0 && vv_width_request(c, inner_w) <= 0)
            item->cross = fmaxf(item->cross, inner_w - cross_margins);
    }
    if (request < 0 && f->main >= 0) {
        item->base = 0;
        item->grow = -request;
        item->shrink = 0;
    } else if (request > 0) {
        item->base = request;
    } else if (f->row) {
        float h = VV_WIDE;
        if (inner_h >= 0 && (c->aspect > 0 || (align_of(f, c) == VV_STRETCH && vv_aspect(ui, id) > 0)))
            h = c->height > 0 ? c->height : inner_h - cross_margins;
        item->base = vv_size(ui, id, -1, h, f->scrolls ? 1e7f : fmaxf(0, f->room - main_margins)).w;
    } else if (!f->wide) {
        item->base = vv_size(ui, id, item->cross, -1, item->cross).h;
    }
    item->main = item->base = vv_limit(item->base, item->low, item->high);
}

static float floor_of(const Flex *f, const Item *item) {
    if (item->shrink <= 0) return item->base;
    const VividNode *c = &f->ui->nodes[item->id].desc;
    float low;
    if (f->row) low = vv_narrow(f->ui, item->id);
    else if (c->clip || c->clip_y || c->role == VV_SCROLL || c->editor) low = 0;
    else {
        /* Without the requested height, because the cache would mix the two up. */
        VvNode *n = &f->ui->nodes[item->id];
        const float height = n->desc.height;
        n->desc.height = 0;
        n->cached = 0;
        low = vv_size(f->ui, item->id, item->cross, -1, item->cross).h;
        n->cached = 0;
        n->desc.height = height;
    }
    return fminf(item->base, fmaxf(low, item->low));
}

static void distribute(Flex *f, Item *items, unsigned count, float available) {
    float used = 0, weights = 0;
    for (unsigned i = 0; i < count; ++i) {
        used += items[i].base + solid(items[i].before) + solid(items[i].after);
        weights += items[i].grow;
    }
    used += f->gap * (float)(count - 1);
    const float space = available - used;
    const bool growing = space > 0;
    if ((growing && weights <= 0) || fabsf(space) < 0.001f || (!growing && f->scrolls)) return;
    for (unsigned i = 0; i < count; ++i) {
        items[i].frozen = growing ? items[i].grow <= 0 : false;
        if (!growing) items[i].low = floor_of(f, &items[i]);
    }
    for (unsigned pass = 0; pass <= count; ++pass) {
        float left = space, total = 0;
        for (unsigned i = 0; i < count; ++i) {
            if (items[i].frozen) left -= items[i].main - items[i].base;
            else total += growing ? items[i].grow : items[i].shrink * items[i].base;
        }
        if (total <= 0) return;
        if (growing && total < 1 && weights < 1) total = 1;
        bool clamped = false;
        for (unsigned i = 0; i < count; ++i) {
            Item *item = &items[i];
            if (item->frozen) continue;
            const float weight = growing ? item->grow : item->shrink * item->base;
            const float want = item->base + left * weight / total;
            item->main = growing ? vv_limit(want, item->low, item->high) : fmaxf(want, item->low);
            if (fabsf(item->main - want) > 0.001f) item->frozen = clamped = true;
        }
        if (!clamped) return;
    }
}

static void cross_sizes(Flex *f, Item *items, unsigned count, float line, bool single) {
    for (unsigned i = 0; i < count; ++i) {
        Item *item = &items[i];
        Vivid *ui = f->ui;
        const VividNode *c = &ui->nodes[item->id].desc;
        const float margins = solid(item->start) + solid(item->end);
        if (f->row) {
            const float request = vv_height_request(c, f->cross);
            const bool stretch = align_of(f, c) == VV_STRETCH && !(c->aspect > 0) &&
                                 item->start < VV_PUSH && item->end < VV_PUSH;
            if (request > 0) {
                item->cross = vv_limit(request, c->min_height, c->max_height);
                if (single && f->cross >= 0 && !c->rigid && !f->scrolls_across)
                    item->cross = fminf(item->cross, fmaxf(f->cross - margins, c->min_height));
            } else if (line >= 0 && (request < 0 || stretch)) {
                item->cross = vv_limit(fmaxf(0, line - margins), c->min_height, c->max_height);
            } else {
                item->cross = vv_size(ui, item->id, item->main, -1, item->main).h;
                if (single && f->cross >= 0 && !f->scrolls_across)
                    item->cross = fminf(item->cross, fmaxf(0, f->cross - margins));
            }
        } else if (f->cross >= 0 && !f->scrolls_across && !c->rigid) {
            item->cross = fminf(item->cross, fmaxf(f->cross - margins, c->min_width));
        }
    }
}

static void spread(VividAlign align, float extra, unsigned count, float *lead, float *between) {
    *lead = vv_shift(align, extra);
    *between = 0;
    if (extra <= 0 || !count) return;
    if (align == VV_BETWEEN && count > 1) *between = extra / (float)(count - 1);
    if (align == VV_AROUND) { *between = extra / (float)count; *lead = *between / 2; }
    if (align == VV_EVENLY) *lead = *between = extra / (float)(count + 1);
}

static VividAlign flip(VividAlign align) {
    return align == VV_CENTER || align == VV_BASELINE ? align :
        align == VV_ALIGN_END ? VV_START : VV_ALIGN_END;
}

static void place_line(Flex *f, Item *items, unsigned count, VividRect inner, float at, float line,
                       VividRect clip) {
    float used = f->gap * (float)(count - 1), pushes = 0, ascent = 0, drop = 0;
    for (unsigned i = 0; i < count; ++i) {
        used += items[i].main + solid(items[i].before) + solid(items[i].after);
        pushes += (items[i].before >= VV_PUSH) + (items[i].after >= VV_PUSH);
        if (f->row && align_of(f, &f->ui->nodes[items[i].id].desc) == VV_BASELINE) {
            items[i].baseline = baseline(f->ui, items[i].id, (VividSize){items[i].main, items[i].cross});
            ascent = fmaxf(ascent, items[i].baseline);
        }
    }
    if (f->flipped && ascent > 0) {
        drop = line;
        for (unsigned i = 0; i < count; ++i)
            if (align_of(f, &f->ui->nodes[items[i].id].desc) == VV_BASELINE)
                drop = fminf(drop, line - ascent + items[i].baseline - items[i].cross -
                                   solid(items[i].start) - solid(items[i].end));
    }
    const float size = f->row ? inner.w : inner.h, extra = fmaxf(0, size - used);
    float lead = 0, between = 0;
    if (pushes <= 0) spread(f->d->justify, extra, count, &lead, &between);
    float cursor = lead;
    for (unsigned n = 0; n < count; ++n) {
        const Item *item = &items[f->d->reverse ? count - 1 - n : n];
        const VividNode *c = &f->ui->nodes[item->id].desc;
        cursor += item->before >= VV_PUSH ? extra / pushes : item->before;
        const float free_cross = line - item->cross - solid(item->start) - solid(item->end);
        const VividAlign align = f->flipped ? flip(align_of(f, c)) : align_of(f, c);
        float offset = solid(item->start);
        if (item->start >= VV_PUSH) offset = item->end >= VV_PUSH ? free_cross / 2 : free_cross;
        else if (item->end < VV_PUSH)
            offset += align == VV_BASELINE ? ascent - item->baseline + drop : vv_shift(align, free_cross);
        const VividRect r = f->row ? (VividRect){inner.x + cursor, inner.y + at + offset, item->main,
            item->cross} : (VividRect){inner.x + at + offset, inner.y + cursor, item->cross, item->main};
        vv_arrange(f->ui, item->id, r, clip);
        cursor += item->main + (item->after >= VV_PUSH ? extra / pushes : item->after) + f->gap + between;
    }
}

static unsigned fitting(const Flex *f, unsigned first, bool wraps, float limit, float *used) {
    unsigned count = 0;
    *used = 0;
    for (; first + count < f->count; ++count) {
        const Item *item = &f->items[first + count];
        const float size = item->base + solid(item->before) + solid(item->after);
        if (wraps && count && *used + f->gap + size > limit + 0.01f) break;
        *used += size + (count ? f->gap : 0);
    }
    return count;
}

VividSize vv_flex(Vivid *ui, VividId id, VividRect inner, float room, VividRect clip, bool place) {
    const VvNode *n = &ui->nodes[id];
    Flex f = {.ui = ui, .d = &n->desc, .row = n->desc.flow == VV_ROW};
    f.main = f.row ? inner.w : inner.h;
    f.cross = f.row ? inner.h : inner.w;
    f.room = inner.w >= 0 ? inner.w : room;
    f.wide = inner.h == VV_WIDE;
    const VividPoint gaps = vv_gaps(ui, id, inner.w, inner.h);
    f.gap = f.row ? gaps.x : gaps.y;
    const float line_gap = f.row ? gaps.y : gaps.x;
    const bool scroll = f.d->role == VV_SCROLL;
    f.scrolls = scroll && !f.d->scroll_across;
    f.scrolls_across = scroll && (f.d->scroll_across || f.d->scroll_both);
    for (VividId i = n->first; i; i = ui->nodes[i].next)
        f.count += !ui->nodes[i].desc.absolute && ui->nodes[i].desc.layer <= 0;
    if (!f.count) return (VividSize){0, 0};
    f.items = vv_alloc(&ui->arena, f.count * sizeof(*f.items));
    if (!f.items) { ui->overflow = true; return (VividSize){0, 0}; }
    memset(f.items, 0, f.count * sizeof(*f.items));
    unsigned at = 0;
    for (VividId i = ui->nodes[id].first; i; i = ui->nodes[i].next) {
        if (ui->nodes[i].desc.absolute || ui->nodes[i].desc.layer > 0) continue;
        f.items[at].id = i;
        vv_share(ui, i, inner.w, inner.h);
        prepare(&f, &f.items[at++]);
    }
    const float limit = f.main >= 0 ? f.main : f.row ? f.room : INFINITY;
    const bool wraps = wrapping(f.d) && isfinite(limit) && !f.scrolls;
    f.flipped = wraps && f.d->wrap_reverse;
    float widest = 0, total = 0, used;
    unsigned lines = 0;
    for (unsigned first = 0; first < f.count; ++lines) first += fitting(&f, first, wraps, limit, &used);
    const bool single = lines == 1;
    float slack = 0, lead = 0, between = 0, whole = f.cross;
    for (unsigned pass = place && !single && f.cross >= 0 ? 0 : 1; pass < 2; ++pass) {
        total = widest = 0;
        for (unsigned first = 0; first < f.count;) {
            const unsigned count = fitting(&f, first, wraps, limit, &used);
            Item *items = f.items + first;
            for (unsigned i = 0; i < count; ++i) items[i].main = items[i].base;
            if (f.main >= 0) distribute(&f, items, count, f.main);
            else if (f.row && used > limit) distribute(&f, items, count, limit);
            float line = single && f.cross >= 0 ? f.cross : -1;
            if (!f.row || !f.wide) cross_sizes(&f, items, count, line, single);
            float main = f.gap * (float)(count - 1), tallest = 0;
            for (unsigned i = 0; i < count; ++i) {
                main += items[i].main + solid(items[i].before) + solid(items[i].after);
                tallest = fmaxf(tallest, items[i].cross + solid(items[i].start) + solid(items[i].end));
            }
            const float content = tallest;
            if (line < 0) {
                line = tallest + (pass && f.d->lines == VV_STRETCH ? slack / (float)lines : 0);
                if (f.row && !f.wide) cross_sizes(&f, items, count, line, single);
            }
            const float from = lead + total;
            if (place && pass)
                place_line(&f, items, count, inner, f.flipped ? whole - from - line : from, line, clip);
            widest = fmaxf(widest, main);
            total += (single ? content : line) + between + (first + count < f.count ? line_gap : 0);
            first += count;
        }
        if (!pass) {
            slack = fmaxf(0, f.cross - total);
            if (f.scrolls_across) whole = fmaxf(whole, total);
            if (f.d->lines != VV_STRETCH) spread(f.d->lines, slack, lines, &lead, &between);
        }
    }
    return f.row ? (VividSize){widest, total} : (VividSize){total, widest};
}

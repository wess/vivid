#include "../data.h"

typedef struct {
    Vivid *ui;
    const VvRoll *p;
    VvRollState *s;
    VividId view;
} Build;

static void drop(void *state) { vv_ruler_free(&((VvRollState *)state)->ruler); }

VvRollState *vv_roll_state(Vivid *ui, VividKey owner) {
    return vivid_state(ui, vivid_subkey(owner, "roll"), sizeof(VvRollState), drop);
}

static VividKey row_key(const VvRoll *p, size_t row) {
    return vivid_indexkey(vivid_subkey(p->view, "row"), p->identify ? p->identify(row, p->data) : row);
}

static bool is(const VvRoll *p, size_t row, VividKey key) { return row < p->count && row_key(p, row) == key; }

static size_t find(const VvRoll *p, size_t row, VividKey key, size_t before) {
    enum { REACH = 100000 };
    if (is(p, row, key)) return row;
    if (is(p, row + (p->count - before), key)) return row + (p->count - before);
    for (size_t reach = 1; reach < p->count && reach < REACH; ++reach) {
        if (is(p, row + reach, key)) return row + reach;
        if (row >= reach && is(p, row - reach, key)) return row - reach;
    }
    return SIZE_MAX;
}

static void follow_rows(VvRollState *s, const VvRoll *p) {
    int64_t shift = 0;
    const size_t before = s->ruler.count;
    if (p->identify && before && p->count) {
        const size_t to = s->begun ? find(p, s->mark, s->mark_key, before) : SIZE_MAX;
        if (to != SIZE_MAX) shift = (int64_t)to - (int64_t)s->mark;
        if (s->held) {
            const size_t hold = find(p, s->hold, s->hold_key, before);
            s->held = hold != SIZE_MAX;
            s->hold = hold;
        }
    }
    vv_ruler_resize(&s->ruler, p->count, p->varied, shift);
    const int64_t at = (int64_t)s->at + shift;
    s->at = at > 0 ? (size_t)at : 0;
    if (s->at >= p->count) s->at = p->count ? p->count - 1 : 0;
    if (s->held && s->hold >= p->count) s->held = false;
}

static double extent(const VvRollState *s) {
    return 2 * s->pad + (s->ruler.count ? vv_ruler_top(&s->ruler, s->ruler.count) - s->gap : 0);
}

static double within(const VvRollState *s, double y) {
    const double most = extent(s) - s->view;
    if (most <= 0) return s->bottom ? most : 0;
    return y < 0 ? 0 : y > most ? most : y;
}

static double seek(const VvRollState *s, double from) {
    size_t row = s->goal.row;
    if (row >= s->ruler.count) row = s->ruler.count - 1;
    const double top = row ? s->pad + vv_ruler_top(&s->ruler, row) : 0;
    const double end = row + 1 < s->ruler.count ? s->pad +
        vv_ruler_top(&s->ruler, row + 1) - s->gap : extent(s);
    switch (s->goal.how) {
        case VV_SHOW_TOP: return top;
        case VV_SHOW_CENTER: return (top + end - s->view) / 2;
        case VV_SHOW_BOTTOM: return end - s->view;
        default: return top < from || end - top > s->view ? top : end > from + s->view ? end - s->view : from;
    }
}

static double offset(const VvRollState *s) {
    if (s->tail) return within(s, INFINITY);
    const double from = within(s, s->pad + vv_ruler_top(&s->ruler, s->at) + s->into);
    return s->goal.live && s->ruler.count ? within(s, seek(s, from)) : from;
}

static void settle(VvRollState *s, double y) {
    double into;
    s->offset = y;
    s->limit = fmax(0, extent(s) - s->view);
    s->at = vv_ruler_find(&s->ruler, y - s->pad, &s->into);
    s->first = s->at;
    s->shown = s->ruler.count ? vv_ruler_find(&s->ruler, y + s->view - s->pad - 0.01, &into) + 1 - s->first :
        0;
}

bool vv_roll_to(Vivid *ui, const VvWire *w, VvRollState *s, double y) {
    const double from = s->offset;
    y = within(s, y);
    s->goal.live = false;
    s->tail = y >= s->limit - 1;
    if (fabs(y - from) < 0.01) return false;
    settle(s, y);
    ui->dirty = true;
    if (!s->tells) return true;
    VvWire wire = *w;
    wire.index = (int64_t)s->first;
    vv_send(ui, &wire, (VividEvent){.kind = VV_WHEEL, .value = (float)y});
    return true;
}

void vv_roll_show(Vivid *ui, VividKey owner, size_t row, VividShow how) {
    VvRollState *s = ui && owner ? vv_roll_state(ui, owner) : NULL;
    if (!s) return;
    s->goal.row = row;
    s->goal.how = how;
    s->goal.live = true;
    s->goal.data = false;
    s->tail = false;
    ui->dirty = true;
}

static float add(Build *b, VividId parent, size_t i, float height) {
    Vivid *ui = b->ui;
    const VvRoll *p = b->p;
    const VividId id = VV_NODE(ui, parent, .id = row_key(p, i), .index = (int64_t)i, .role = p->role,
                               .align = VV_STRETCH, .height = height, .min_height = 1, .rigid = true);
    if (id == VV_NONE) return -1;
    p->row(ui, id, i, p->data);
    if (height > 0) return height;
    const float width = fmaxf(0, b->s->width - 2 * p->pad);
    return vv_size(ui, id, width, -1, width).h;
}

static void hold(Build *b, bool above) {
    const float height = fmaxf(1, vv_ruler_height(&b->s->ruler, b->s->hold) - b->s->gap);
    const VividId box = VV_NODE(b->ui, b->view, .absolute = true, .width = VV_FILL, .align = VV_STRETCH,
        .rigid = true, .y = above ? -height - 8 : b->s->view + 8);
    if (box != VV_NONE) add(b, box, b->s->hold, height);
}

static bool fill(Build *b, double y, double over, VividId *column, size_t *first) {
    Vivid *ui = b->ui;
    VvRollState *s = b->s;
    const VvRoll *p = b->p;
    double into;
    *first = vv_ruler_find(&s->ruler, y - s->pad - over, &into);
    if (s->held && s->hold < *first) hold(b, true);
    *column = VV_NODE(ui, b->view, .absolute = true, .width = VV_FILL, .align = VV_STRETCH, .gap = p->gap,
                      .pad = {0, p->pad, 0, p->pad}, .rigid = true);
    if (*column == VV_NONE) return true;
    const double start = s->pad + vv_ruler_top(&s->ruler, *first);
    double at = start;
    size_t i = *first;
    bool same = true;
    for (; i < p->count && at < y + s->view + over; ++i) {
        const bool learn = !p->varied && p->height <= 0 && i == *first;
        const float fixed = p->varied || learn ? 0 : s->ruler.height - s->gap;
        const float height = add(b, *column, i, fixed);
        if (height < 0) return true;
        if (p->varied) vv_ruler_set(&s->ruler, i, height + s->gap);
        if (learn) {
            same = fabsf(height + s->gap - s->ruler.height) < 0.01f;
            s->ruler.height = height + s->gap;
        }
        at += height + s->gap;
    }
    if (s->held && s->hold >= i) hold(b, false);
    const double now = offset(s);
    return same && (!*first || s->pad + vv_ruler_top(&s->ruler, *first) <= now) &&
           (i == p->count || s->pad + vv_ruler_top(&s->ruler, *first) + at - start >= now + s->view);
}

typedef struct { VividKey key; VvRollState *state; } Known;
static void check(Vivid *ui, VividRect r, void *context) {
    const Known *k = context;
    VvRollState *s = k->state;
    if (vv_resized(ui, k->key, s->real, r)) vivid_animate(ui);
    s->real = (VividSize){r.w, r.h};
}

static void begin(VvRollState *s, const VvRoll *p, float width) {
    s->pad = p->pad;
    s->gap = p->gap;
    s->bottom = p->bottom;
    s->tells = p->tells;
    if (!s->begun) s->tail = !s->goal.live;
    if (!p->follow) s->tail = false;
    if (p->height > 0) s->ruler.height = p->height + p->gap;
    else if (!(s->ruler.height > 0)) s->ruler.height = (p->guess > 0 ? p->guess : 40) + p->gap;
    if (p->varied && s->ruler.known && fabsf(width - s->width) > 0.5f) {
        const size_t count = s->ruler.count;
        s->ruler.height = (float)(s->ruler.sum / (double)s->ruler.known);
        vv_ruler_free(&s->ruler);
        s->ruler.varied = false;
        s->ruler.count = count;
    }
    s->width = width;
    follow_rows(s, p);
}

static float fitted(const VvRollState *s, float most, bool seen) {
    const float want = (float)fmin(fmax(extent(s), 1), most);
    return seen && fabsf(want - s->want) < 0.5f && s->real.h < want ? s->real.h : want;
}

VividId vv_roll(Vivid *ui, VividId parent, VividNode n, VvRoll p) {
    VvRollState *s = vv_roll_state(ui, p.wire.key);
    if (!s) return VV_NONE;
    if (!p.row) p.count = 0;
    VividRect r;
    const bool seen = vivid_rect(ui, p.view, &r), fits = n.height == 0 && n.max_height > 0;
    s->view = seen ? r.h : n.height > 0 ? n.height : ui->height;
    begin(s, &p, seen ? r.w : n.width > 0 ? n.width : ui->width);
    n.id = p.view;
    n.clip = true;
    n.flow = VV_OVERLAY;
    n.paint_context = vivid_copy(ui, &(Known){p.view, s}, sizeof(Known));
    n.paint = n.paint_context ? check : NULL;
    n.handler = vv_roll_event;
    n.context = vivid_copy(ui, &p.wire, sizeof(p.wire));
    const VividId view = vivid_node(ui, parent, n);
    if (view == VV_NONE) return view;
    Build b = {ui, &p, s, view};
    const double over = p.overscan > 0 ? p.overscan : 2 * s->ruler.height;
    const unsigned count = ui->count, layers = ui->layer_count;
    VividId column = VV_NONE;
    size_t first = 0;
    for (unsigned tries = 0; p.count; ++tries) {
        if (fits) s->view = fitted(s, n.max_height, seen);
        if (fill(&b, offset(s), over, &column, &first) || tries == 8) break;
        ui->count = count;
        ui->layer_count = layers;
        ui->nodes[view].first = ui->nodes[view].last = 0;
    }
    if (fits) {
        s->view = fitted(s, n.max_height, seen);
        ui->nodes[view].desc.height = s->want = (float)fmin(fmax(extent(s), 1), n.max_height);
    }
    const double y = p.count ? offset(s) : 0;
    if (column != VV_NONE) ui->nodes[column].desc.y = (float)(s->pad + vv_ruler_top(&s->ruler, first) - y);
    settle(s, y);
    s->begun = true;
    s->goal.live = false;
    s->tail = p.follow && s->offset >= s->limit - 1;
    s->mark = s->at;
    s->mark_key = p.count ? row_key(&p, s->mark) : 0;
    if (!p.no_bar && s->limit > 0.5) vv_roll_bar(ui, view, &p, s);
    return view;
}

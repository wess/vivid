#include "../internal.h"

enum { BASES = 4 };
typedef struct {
    float w, h, narrow;
    uint8_t cached, slot;
    VvSized cache[3];
} Base;
typedef struct {
    VividShare share;
    VividEdges pad, margin;
    float min_width, max_width, min_height, max_height;
    Base bases[BASES];
    unsigned base, count;
} Shared;

static float part(float share) { return isfinite(share) ? vv_clamp(share, -100, 100) : 0; }

static VividEdges parts(VividEdges e, float all) {
    return (VividEdges){part(e.top) + all, part(e.right) + all, part(e.bottom) + all, part(e.left) + all};
}

bool vv_share_keep(Vivid *ui, VividNode *d) {
    if (!d->share) return true;
    Shared *s = vv_alloc(&ui->arena, sizeof(*s));
    if (!s) return false;
    const VividShare *of = d->share;
    *s = (Shared){
        .share = {.pad = parts(of->pad, part(of->padding)), .margin = parts(of->margin, 0),
            .row_gap = part(of->row_gap > 0 ? of->row_gap : of->gap),
            .column_gap = part(of->column_gap > 0 ? of->column_gap : of->gap),
            .min_width = part(of->min_width), .max_width = part(of->max_width),
            .min_height = part(of->min_height), .max_height = part(of->max_height), .basis = part(of->basis)},
            .pad = d->pad, .margin = d->margin, .min_width = d->min_width, .max_width = d->max_width,
            .min_height = d->min_height, .max_height = d->max_height};
    d->share = &s->share;
    return true;
}

static bool definite(const Vivid *ui, VividId id) {
    for (; id != VV_ROOT; id = ui->nodes[id].parent) {
        const VividNode *d = &ui->nodes[id].desc, *p = &ui->nodes[ui->nodes[id].parent].desc;
        if (d->height > 0 || d->aspect > 0) return true;
        const bool asks = d->height < 0 || d->height_fraction > 0;
        if (d->absolute || d->layer > 0) return asks;
        if (asks) continue;
        const bool stretch = d->self ? d->self == VV_SELF_STRETCH : p->align == VV_STRETCH;
        if (p->flow == VV_GRID) return !d->self || stretch;
        if (p->flow == VV_ROW && (!stretch || p->wrap || p->wrap_reverse)) return false;
        if (p->flow == VV_OVERLAY && p->justify != VV_STRETCH) return false;
    }
    return true;
}

static VividEdges plus(VividEdges points, VividEdges share, float whole) {
    const float *a = &points.top, *b = &share.top;
    VividEdges out;
    float *to = &out.top;
    for (unsigned i = 0; i < 4; ++i) to[i] = a[i] >= VV_PUSH ? a[i] : a[i] + b[i] * whole;
    return out;
}

static float most(float points, float share, float whole) {
    if (!(share > 0) || whole < 0) return points;
    const float limit = fmaxf(share * whole, 0.001f);
    return points > 0 ? fminf(points, limit) : limit;
}

static float least(float points, float share, float whole) {
    return share > 0 && whole >= 0 ? fmaxf(points, share * whole) : points;
}

static void change(VvNode *n, Shared *s, float w, float h) {
    if (s->count) {
        Base *old = &s->bases[s->base];
        old->narrow = n->narrow;
        old->cached = n->cached;
        old->slot = n->slot;
        memcpy(old->cache, n->cache, sizeof(old->cache));
    }
    unsigned at = 0;
    while (at < s->count && (s->bases[at].w != w || s->bases[at].h != h)) at++;
    if (at == s->count) {
        at = s->count < BASES ? s->count++ : (s->base + 1) % BASES;
        s->bases[at] = (Base){.w = w, .h = h, .narrow = -1};
    }
    s->base = at;
    const Base *now = &s->bases[at];
    n->narrow = now->narrow;
    n->cached = now->cached;
    n->slot = now->slot;
    memcpy(n->cache, now->cache, sizeof(n->cache));
}

void vv_share_in(Vivid *ui, VividId id, float w, float h) {
    VvNode *n = &ui->nodes[id];
    VividNode *d = &n->desc;
    Shared *s = (Shared *)d->share;
    const VividShare *share = &s->share;
    const bool apart = d->absolute || d->layer > 0 || ui->nodes[n->parent].desc.flow == VV_GRID;
    if (!(share->min_height > 0) && !(share->max_height > 0)) h = -1;
    else if (h >= 0 && !apart && !definite(ui, n->parent)) h = -1;
    if (!(w >= 0)) w = -1;
    if (!(h >= 0)) h = -1;
    if (s->count && s->bases[s->base].w == w && s->bases[s->base].h == h) return;
    change(n, s, w, h);
    d->pad = plus(s->pad, share->pad, fmaxf(w, 0));
    d->margin = plus(s->margin, share->margin, fmaxf(w, 0));
    d->min_width = least(s->min_width, share->min_width, w);
    d->max_width = most(s->max_width, share->max_width, w);
    d->min_height = least(s->min_height, share->min_height, h);
    d->max_height = most(s->max_height, share->max_height, h);
}

float vv_share_basis(const Vivid *ui, VividId id, bool row, float main) {
    const VvNode *n = &ui->nodes[id];
    if (!n->desc.share || !(n->desc.share->basis > 0) || main < 0 || (!row && !definite(ui, n->parent)))
        return 0;
    return fmaxf(n->desc.share->basis * main, 0.001f);
}

VividPoint vv_gaps(const Vivid *ui, VividId id, float w, float h) {
    const VividNode *d = &ui->nodes[id].desc;
    VividPoint gap = {d->column_gap > 0 ? d->column_gap : d->gap, d->row_gap > 0 ? d->row_gap : d->gap};
    if (!d->share) return gap;
    if (d->share->column_gap > 0 && w > 0) gap.x += d->share->column_gap * w;
    if (d->share->row_gap > 0 && h > 0 && (d->flow == VV_GRID || definite(ui, id)))
        gap.y += d->share->row_gap * h;
    return gap;
}

#include "chunk.h"

static VvMatrix turn(float degrees) {
    const float a = degrees * 3.14159265f / 180;
    return (VvMatrix){cosf(a), sinf(a), -sinf(a), cosf(a), 0, 0};
}

static unsigned letter_at(const Chunk *k, uint32_t byte) {
    unsigned low = k->from, high = k->to;
    while (high - low > 1) {
        const unsigned middle = low + (high - low) / 2;
        if (k->w->letters[middle].at <= byte) low = middle; else high = middle;
    }
    return low;
}

static void merge(Chunk *k, unsigned from) {
    Cluster *q = &k->clusters[from];
    for (unsigned i = from; i < k->count; ++i) {
        const Cluster *one = &k->clusters[i];
        k->at[one->letter - k->from] = 0;
        if (i == from) continue;
        q->width += one->width;
        if (one->letter < q->letter) q->letter = one->letter;
    }
    k->count = from + 1;
    k->at[q->letter - k->from] = k->count;
}

static bool gather(Chunk *k, unsigned mark) {
    VvWriting *w = k->w;
    const uint32_t start = w->letters[k->from].at;
    if (!vv_letter_room(w->c, (void **)&k->at, &k->at_capacity, k->to - k->from, sizeof(*k->at)))
        return false;
    memset(k->at, 0, (k->to - k->from) * sizeof(*k->at));
    for (unsigned i = 0; i < k->glyphs.count && vv_spend(w->c->doc, 40); ++i) {
        const VvGlyph *g = &k->glyphs.items[i];
        if (g->cluster < mark) continue;
        const unsigned letter = letter_at(k, g->cluster - mark + start), known = k->at[letter - k->from];
        if (known && known < k->count) merge(k, known - 1);
        if (!known) {
            if (!vv_letter_room(w->c, (void **)&k->clusters, &k->capacity,
                    (size_t)k->count + 1, sizeof(Cluster))) return false;
            k->clusters[k->count++] = (Cluster){.letter = letter, .first = i, .narrow = 1, .m = VV_IDENTITY};
            k->at[letter - k->from] = k->count;
        }
        Cluster *q = &k->clusters[k->count - 1];
        q->count = i + 1 - q->first;
        q->width += g->advance * look_of(w, q->letter)->style.font / VV_LETTER_EM;
        q->advance = q->width;
    }
    return k->count > 0;
}

static bool joined(uint32_t c) {
    return (c >= 0x600 && c < 0x860) || (c >= 0x8a0 && c < 0xa80) || (c >= 0x1680 && c < 0x16a0) ||
        (c >= 0x1800 && c < 0x18b0) || (c >= 0xa840 && c < 0xa880) || (c >= 0xfb50 && c < 0xfe00) ||
        (c >= 0xfe70 && c < 0xff00);
}

static bool separator(uint32_t c) {
    return c == ' ' || c == 0xa0 || c == 0x1361 || c == 0x10100 || c == 0x10101 ||
        c == 0x1039f || c == 0x1091f;
}

static void spacing(Chunk *k) {
    for (unsigned i = 0; i < k->count; ++i) {
        Cluster *q = &k->clusters[i];
        const VvType *y = &look_of(k->w, q->letter)->style.type;
        if (y->letter == 0 && y->word == 0) continue;
        const uint32_t code = code_of(k->w, q->letter);
        if (i + 1 < k->count && !joined(code)) q->advance += y->letter;
        if (separator(code)) q->advance += y->word;
    }
}

static void fit(Chunk *k, unsigned from, unsigned to, const VvLook *l) {
    float width = 0;
    unsigned n = 0;
    Cluster *last = NULL;
    for (unsigned i = from; i < to; ++i) {
        const unsigned at = k->at[i - k->from];
        if (!at) continue;
        Cluster *q = &k->clusters[at - 1];
        if (l->squeeze) width += q->advance; else { width += q->width; q->advance = q->width; }
        if (!last || q > last) last = q;
        n++;
    }
    if (!n || !(width > 0)) return;
    const float by = l->squeeze ? l->length / width : n > 1 ? (l->length - width) / (float)(n - 1) : 0;
    if (l->squeeze && !(by > 0.001f)) return;
    for (unsigned i = from; i < to; ++i) {
        const unsigned at = k->at[i - k->from];
        if (!at) continue;
        Cluster *q = &k->clusters[at - 1];
        if (!l->squeeze) { if (q != last) q->advance += by; continue; }
        q->narrow = by;
        q->advance *= by;
        q->width *= by;
    }
}

static void lengths(Chunk *k) {
    for (unsigned i = k->from, end; i < k->to; i = end) {
        const unsigned fitted = look_of(k->w, i)->fitted;
        for (end = i + 1; end < k->to && look_of(k->w, end)->fitted == fitted; ++end) {}
        if (fitted) fit(k, i, end, &k->w->looks[fitted - 1]);
    }
}

static bool upright(uint32_t c) {
    return (c >= 0x1100 && c < 0x1200) || (c >= 0x2e80 && c < 0xa4d0) || (c >= 0xa960 && c < 0xa980) ||
        (c >= 0xac00 && c < 0xd800) || (c >= 0xe000 && c < 0xfb00) || (c >= 0xfe10 && c < 0xfe20) ||
        (c >= 0xfe30 && c < 0xfe70) || (c >= 0xff00 && c < 0xff61) || (c >= 0xffe0 && c < 0xffe7) ||
        (c >= 0x1f000 && c < 0x1fb00) || (c >= 0x20000 && c < 0x40000);
}

static float lowered(const VvWriting *w, const VvLook *l) {
    const VvType *y = &l->style.type;
    const float shift = (float)l->subs * l->below - (float)l->supers * l->above - l->raise;
    if (w->down) return shift;
    switch ((VvBase)(y->align ? y->align : y->base)) {
        case VV_BASE_TOP: return shift + l->ascent;
        case VV_BASE_MIDDLE: return shift + l->xheight / 2;
        case VV_BASE_CENTRAL: return shift + (l->ascent - l->descent) / 2;
        case VV_BASE_BOTTOM: return shift - l->descent;
        case VV_BASE_HANGING: return shift + l->ascent * 0.8f;
        case VV_BASE_MATH: return shift + l->ascent / 2;
        default: return shift;
    }
}

static float given(float v) { return isnan(v) ? 0 : v; }

static float anchored(const Chunk *k) {
    const VvType *y = &look_of(k->w, k->from)->style.type;
    float all = 0;
    for (unsigned i = 0; i < k->count; ++i) all += k->clusters[i].advance;
    const unsigned anchor = y->rtl ? 2u - y->anchor : y->anchor;
    return anchor == 1 ? -all / 2 : anchor == 2 ? -all : 0;
}

static void straight(Chunk *k, float x, float y) {
    const VvWriting *w = k->w;
    float at = anchored(k), up = 0;
    for (unsigned i = 0; i < k->count; ++i) {
        Cluster *q = &k->clusters[i];
        const VvLetter *l = &w->letters[q->letter];
        const VvLook *look = &w->looks[l->look];
        at += given(w->down ? l->dy : l->dx);
        up += w->down ? -given(l->dx) : given(l->dy);
        const float middle = w->down ? (look->ascent - look->descent) / 2 : 0;
        q->x = at;
        q->y = up + middle + lowered(w, look);
        q->m = move(q->x, q->y);
        q->free = given(l->turn) != 0;
        if (q->free) q->m = vv_matrix(q->m, turn(l->turn));
        if (w->down && upright(code_of(w, q->letter))) {
            q->m = vv_matrix(vv_matrix(vv_matrix(q->m, move(q->width / 2, -middle)), turn(-90)),
                move(-q->width / 2, middle));
        }
        at += q->advance;
    }
    k->m = w->down ? vv_matrix(move(x, y), turn(90)) : move(x, y);
    k->x = w->down ? x - up : x + at;
    k->y = w->down ? y + at : y + up;
}

static void curved(Chunk *k, const VvRoute *route, float start) {
    const VvWriting *w = k->w;
    float at = start + anchored(k), off = 0;
    k->m = VV_IDENTITY;
    for (unsigned i = 0; i < k->count; ++i) {
        Cluster *q = &k->clusters[i];
        const VvLetter *l = &w->letters[q->letter];
        VvMatrix there;
        at += given(l->dx);
        off += given(l->dy);
        q->gone = !vv_letter_along(route, at + q->width / 2, &there);
        q->free = true;
        q->m = vv_matrix(there, move(-q->width / 2, off + lowered(w, &w->looks[l->look])));
        if (given(l->turn) != 0) q->m = vv_matrix(q->m, turn(l->turn));
        if (!q->gone) { k->x = there.e + q->advance; k->y = there.f; }
        at += q->advance;
    }
}

static void chunk(VvWriting *w, unsigned from, unsigned to, float *x, float *y) {
    Chunk k = {.w = w, .from = from, .to = to, .x = *x, .y = *y};
    const VvLetter first = w->letters[from];
    unsigned mark;
    if (vv_letter_shape(w, from, to, &k.glyphs, &mark) && gather(&k, mark)) {
        spacing(&k);
        lengths(&k);
        VvRoute route = {0};
        float start = 0;
        if (!first.route) straight(&k, isnan(first.x) ? *x : first.x, isnan(first.y) ? *y : first.y);
        else if (vv_letter_route(w, first.route, &w->looks[first.look].style, &route, &start))
            curved(&k, &route, start + given(w->down ? first.y : first.x));
        else k.count = 0;
        if (k.count) vv_letter_strips(&k);
        vv_letter_route_free(w->c, &route);
    }
    *x = k.x;
    *y = k.y;
    free(k.glyphs.items);
    vv_letter_free(w->c, k.clusters, k.capacity, sizeof(*k.clusters));
    vv_letter_free(w->c, k.at, k.at_capacity, sizeof(*k.at));
}

void vv_letter_place(VvWriting *w) {
    float x = 0, y = 0;
    w->box = (VividRect){0, 0, -1, -1};
    for (unsigned from = 0, to; from < w->letter_count && *w->c->doc->work > 0; from = to) {
        for (to = from + 1; to < w->letter_count; ++to) {
            const VvLetter *l = &w->letters[to];
            if (!isnan(l->x) || !isnan(l->y) || l->fresh || l->route != l[-1].route) break;
        }
        chunk(w, from, to, &x, &y);
    }
}

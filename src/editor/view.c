#include "view.h"

enum { WHOLE = 256, FEW = 256, SETTLE = 64, SETTLED = 8192, LINES = 1 << 27 };

static void drop(void *state) {
    VvView *v = state;
    free(v->heights);
    free(v->tops);
}

bool vv_view_dressed(const Vivid *ui, const VvView *v) { return v->dress.line && v->dressed == ui->frame; }

bool vv_view_wraps(const Vivid *ui, VividId id) {
    const VividNode *d = &ui->nodes[id].desc;
    return d->editor->options.multiline && d->wrap;
}

float vv_view_height(const Vivid *ui, VividId id) {
    const VividNode *d = &ui->nodes[id].desc;
    return vv_font_size(d) * (d->line_height > 0 ? d->line_height : 1.25f);
}

static bool even(const Vivid *ui, VividId id, const VvView *v) {
    return !vv_view_wraps(ui, id) && (!vv_view_dressed(ui, v) || v->dress.flat);
}

static bool reserve(VvView *v, size_t lines) {
    return vv_reserve((void **)&v->heights, &v->capacity, lines, sizeof(*v->heights), LINES) &&
           vv_reserve((void **)&v->tops, &v->top_capacity, lines + 1, sizeof(*v->tops), LINES + 1);
}

static float guess(const VvView *v, size_t line) {
    const size_t bytes = vivid_editor_line_end(v->editor, line) - vivid_editor_line_start(v->editor, line);
    const float rows = ceilf((float)bytes * v->row * 0.42f / fmaxf(v->width, 1));
    return -v->row * fmaxf(rows, 1);
}

static void reset(VvView *v) {
    v->lines = v->known = v->guess = 0;
    if (!v->editor || !reserve(v, v->editor->lines)) return;
    v->lines = v->editor->lines;
    const bool whole = v->lines <= WHOLE;
    for (unsigned i = 0; i < v->lines; ++i) v->heights[i] = whole ? 0 : guess(v, i);
    v->loose = whole ? 0 : v->lines;
    v->tops[0] = 0;
}

void vv_view_forget(VvView *v, size_t first, size_t last) {
    if (!v->lines || first >= v->lines) return;
    if (last >= v->lines) last = v->lines - 1;
    for (size_t i = first; i <= last; ++i) v->heights[i] = last - first < FEW ? 0 : guess(v, i);
    if (last - first < FEW) v->loose = first < v->loose ? (unsigned)first : v->loose;
    v->known = first < v->known ? (unsigned)first : v->known;
    v->guess = first < v->guess ? (unsigned)first : v->guess;
}

static void follow(VvView *v, const VividEditor *e) {
    const uint64_t behind = e->revision - v->revision;
    bool lost = v->source != e->id || behind > VV_CHANGES || v->revision > e->revision || !v->lines;
    const uint64_t from = v->revision + 1;
    v->editor = e;
    v->source = e->id;
    v->revision = e->revision;
    for (uint64_t r = from; !lost && r <= e->revision; ++r) {
        const VvChange c = e->changes[r % VV_CHANGES];
        const size_t lines = v->lines - c.removed + c.added;
        if (c.revision != r || c.line + c.removed >= v->lines || !reserve(v, lines)) { lost = true; break; }
        memmove(v->heights + c.line + 1 + c.added, v->heights + c.line + 1 + c.removed,
                (v->lines - c.line - c.removed - 1) * sizeof(*v->heights));
        v->lines = (unsigned)lines;
        if (r == e->revision && lines != e->lines) { lost = true; break; }
        for (size_t i = 0; i <= c.added; ++i) v->heights[c.line + i] = c.added < FEW ? 0 : -v->row;
        v->loose = c.line < v->loose ? (unsigned)c.line : v->loose;
        v->known = c.line < v->known ? (unsigned)c.line : v->known;
        v->guess = c.line < v->guess ? (unsigned)c.line : v->guess;
    }
    if (lost) reset(v);
}

VvView *vv_view(Vivid *ui, VividId id) {
    const VvNode *n = &ui->nodes[id];
    VvView *v = vivid_state(ui, vivid_subkey(n->key, "editor"), sizeof(*v), drop);
    const VividEditor *e = n->desc.editor;
    if (!v || (v->source == e->id && v->revision == e->revision)) return v;
    if (v->source != e->id) {
        if (v->turned == ui->frame) v->torn = ui->frame;
        v->turned = ui->frame;
    }
    if (!v->lines && even(ui, id, v)) { v->editor = e; v->source = e->id; v->revision = e->revision; }
    else follow(v, e);
    return v;
}

/* Two nodes with one key take turns here, so for them this would never end. */
void vv_view_again(Vivid *ui, const VvView *v) { if (!v->torn || ui->frame - v->torn > 1) ui->active = true; }

void vv_view_dress(Vivid *ui, VividId id, VvDress dress) {
    if (id == VV_NONE || id > ui->count || !ui->nodes[id].desc.editor) return;
    VvView *v = vv_view(ui, id);
    if (!v) return;
    v->dress = dress;
    v->dressed = ui->frame;
}

void vv_view_measured(Vivid *ui, VvView *v, size_t line, float height) {
    if (line >= v->lines || v->heights[line] == height) return;
    if (v->heights[line] != 0 && fabsf(fabsf(v->heights[line]) - height) > 0.01f) vv_view_again(ui, v);
    v->heights[line] = height;
    if (line < v->known) v->known = (unsigned)line;
}

static void measure(Vivid *ui, VividId id, VvView *v, size_t line, float width) {
    VvShown row;
    const VvArenaMark mark = vv_mark(&ui->arena);
    v->measuring = true;
    if (!vv_view_row(ui, id, line, width, &row)) v->heights[line] = v->row;
    v->measuring = false;
    vv_rewind(&ui->arena, mark);
}

static VvView *heights(Vivid *ui, VividId id, float width) {
    VvView *v = vv_view(ui, id);
    if (!v || even(ui, id, v)) return NULL;
    const float row = vv_view_height(ui, id);
    const uint64_t version = vv_view_dressed(ui, v) ? v->dress.version : 0;
    if (v->width != width || v->row != row || v->version != version || v->lines != v->editor->lines) {
        v->width = width;
        v->row = row;
        v->version = version;
        reset(v);
    }
    const bool active = ui->active;
    for (unsigned i = v->loose; i < v->lines; ++i) if (v->heights[i] == 0) measure(ui, id, v, i, width);
    v->loose = v->lines;
    ui->active = active;
    return v->lines ? v : NULL;
}

static double top_of(VvView *v, size_t line) {
    if (line > v->lines) line = v->lines;
    for (; v->known < line; v->known++)
        v->tops[v->known + 1] = v->tops[v->known] + fabsf(v->heights[v->known]);
    return v->tops[line];
}

float vv_view_top(Vivid *ui, VividId id, size_t line, float width) {
    VvView *v = heights(ui, id, width);
    return v ? (float)top_of(v, line) : (float)((double)line * vv_view_height(ui, id));
}

size_t vv_view_line_at(Vivid *ui, VividId id, float y, float width, float *top) {
    const size_t lines = ui->nodes[id].desc.editor->lines;
    VvView *v = heights(ui, id, width);
    size_t line = 0;
    if (!v) {
        const float row = vv_view_height(ui, id);
        line = y <= 0 ? 0 : (size_t)(y / row);
        if (line >= lines) line = lines - 1;
        *top = (float)((double)line * row);
        return line;
    }
    while (v->known < v->lines && v->tops[v->known] <= y) top_of(v, v->known + 1);
    size_t low = 0, high = v->known < v->lines ? v->known + 1 : v->lines;
    while (high - low > 1) {
        const size_t middle = low + (high - low) / 2;
        if (v->tops[middle] <= y) low = middle;
        else high = middle;
    }
    *top = (float)v->tops[low];
    return low;
}

void vv_view_settle(Vivid *ui, VividId id, float width, size_t first) {
    VvView *v = heights(ui, id, width);
    if (!v || v->lines > SETTLED || v->guess >= v->lines) return;
    const bool active = ui->active;
    unsigned done = 0;
    float moved = 0;
    for (; v->guess < v->lines && done < SETTLE; v->guess++) {
        const float before = v->heights[v->guess];
        if (before >= 0) continue;
        measure(ui, id, v, v->guess, width);
        if (v->guess < first) moved += v->heights[v->guess] + before;
        done++;
    }
    ui->active = active || v->guess < v->lines || moved != 0;
    if (moved == 0) return;
    for (VividId up = ui->nodes[id].parent; up; up = ui->nodes[up].parent) {
        const VvNode *n = &ui->nodes[up];
        if (n->desc.role != VV_SCROLL || !n->desc.keep_scroll) continue;
        vivid_scroll_set(ui, n->key, (VividPoint){n->scroll_x, n->scroll_y + moved});
        return;
    }
}

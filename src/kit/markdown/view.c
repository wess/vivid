#include "view.h"

enum { SECTION = 48, ROWS = 400 };
enum { TARGET = 24 };

static void drop(void *state) { vv_mark_doc_free(&((VvReader *)state)->doc); }

static void missing(Vivid *ui, VividRect bounds, void *context) {
    const VividRect clip = vv_paint_clip(ui);
    (void)context;
    if (bounds.y < clip.y + clip.h && bounds.y + bounds.h > clip.y && bounds.x < clip.x + clip.w &&
            bounds.x + bounds.w > clip.x)
        vivid_animate(ui);
}

bool vv_reader_skip(Vivid *ui, VividId parent, VvReader *r, VividKey key, float rows) {
    const float window = vivid_height(ui);
    VividRect last;
    if (vivid_rect(ui, key, &last)) {
        if (last.y < window * 2 && last.y + last.h > -window) return false;
    } else {
        last.h = rows * r->style.em * 1.6f;
        r->rows += (unsigned)fminf(rows, ROWS);
        if (r->rows <= ROWS) return false;
    }
    VV_NODE(ui, parent, .id = key, .height = last.h, .rigid = true, .paint = missing);
    return true;
}

typedef struct { VvReader *r; uint32_t box; } Task;

static bool toggle(Vivid *ui, const VividEvent *e, void *context) {
    const Task *t = context;
    VvMarkDoc *doc = &t->r->doc;
    if (e->kind != VV_PRESS || t->box >= doc->bytes) return false;
    const char before = doc->source[t->box];
    const bool on = before == ' ';
    doc->source[t->box] = on ? 'x' : ' ';
    vv_send(ui, &t->r->wire, (VividEvent){.kind = VV_CHANGE, .text = doc->source, .value = on});
    doc->source[t->box] = before;
    return true;
}

typedef struct { VvMarkStyle style; bool checked; float right; } Box;
static void paint_box(Vivid *ui, VividRect r, void *context) {
    const Box *b = context;
    const float side = roundf(b->style.em * 1.05f);
    vv_mark_box(ui, (VividRect){r.x + b->right - side, r.y + roundf((r.h - side) / 2), side, side},
        b->checked, &b->style);
}

static void task(Vivid *ui, VividId parent, VvReader *r, const VvBlock *b, float line, float left,
                 float width, float gap) {
    const Box box = {r->style, b->checked, fminf(width, roundf(r->style.em * 1.6f))};
    const Task made = {r, b->box};
    const bool live = r->live && r->whole;
    VV_NODE(ui, parent, .role = VV_CHECKBOX, .id = vivid_indexkey(vivid_subkey(r->wire.key, "task"),
        b->start), .label = vv_reader_plain(ui, &b->prose), .checked = b->checked,
        .disabled = r->wire.disabled, .focusable = live, .width = width + gap, .height = line, .rigid = true,
        .radius = 4, .margin = {0, 0, 0, left}, .cursor = live ? VV_CURSOR_POINTER : VV_CURSOR_AUTO,
        .paint = paint_box, .paint_context = vivid_copy(ui, &box, sizeof(box)),
        .handler = live ? toggle : NULL, .context = vivid_copy(ui, &made, sizeof(made)));
}

typedef struct { VividColor color; float width, top; unsigned count, shared; float at[VV_NEST]; } Bars;

static void paint_bars(Vivid *ui, VividRect r, void *context) {
    const Bars *b = context;
    for (unsigned i = 0; i < b->count; ++i) {
        const float top = i < b->shared ? 0 : b->top;
        vivid_draw_rect(ui, (VividRect){r.x + b->at[i], r.y + top, b->width, r.h - top}, b->color, 0);
    }
}

static void paint_bullet(Vivid *ui, VividRect r, void *context) {
    const VvMarkStyle *s = &((const VvReader *)context)->style;
    vv_mark_bullet(ui, (VividPoint){r.x + r.w / 2, r.y + r.h / 2}, s);
}

static void marker(Vivid *ui, VividId parent, VvReader *r, const VvNest *n, float line,
                   float left, float width) {
    VividNode mark = {.width = width, .height = line, .rigid = true, .margin = {0, 0, 0, left}};
    if (n->mark == '.' || n->mark == ')') {
        mark.role = VV_LABEL;
        mark.text = vivid_format(ui, "%u%c", n->number, n->mark);
        mark.font = r->style.font;
        mark.font_size = r->style.em;
        mark.line_height = line / r->style.em;
        mark.ink = r->style.dimmed;
        mark.text_align = VV_TEXT_END;
    } else {
        mark.paint = paint_bullet;
        mark.paint_context = r;
    }
    vivid_node(ui, parent, mark);
}

static float space(const VvBlock *b, bool first, float em) {
    if (first) return 0;
    const bool boxed = b->kind == VV_BLOCK_CODE || b->kind == VV_BLOCK_TABLE;
    return em * ((b->spaced ? 0.6f : boxed ? 0.4f : 0) + vv_mark_size(b->level).above +
        (b->kind == VV_BLOCK_RULE ? 0.5f : 0));
}

static void block(Vivid *ui, VividId parent, VvReader *r, const VvBlock *b, bool first) {
    const float em = r->style.em, gap = em * 0.4f;
    const VvMarkSize m = vv_mark_size(b->level);
    const float line = fmaxf(roundf(em * m.size * m.line), b->task ? TARGET : 0), top = space(b, first, em);
    Bars bars = {.color = r->style.border, .width = 2, .top = top};
    float widths[VV_NEST], x = 0, left = 0;
    for (unsigned i = 0; i < b->depth; ++i) {
        const char mark = b->nest[i].mark;
        widths[i] = mark == '>' ? bars.width + em * 0.6f :
            fmaxf((mark == '.' || mark == ')' ? vv_mark_number(b->nest[i].number, em) : em * 1.1f) + gap,
            TARGET);
        if (mark == '>') { bars.at[bars.count++] = x; bars.shared += i < b->shared; }
        x += widths[i];
    }
    const VividId row = VV_NODE(ui, parent, .flow = VV_ROW, .align = VV_START, .pad = {top, 0,
        em * (m.below + (b->kind == VV_BLOCK_RULE ? 0.5f : 0)), 0}, .paint = bars.count ? paint_bars : NULL,
        .paint_context = bars.count ? vivid_copy(ui, &bars, sizeof(bars)) : NULL);
    for (unsigned i = 0; i < b->depth; ++i) {
        const VvNest *n = &b->nest[i];
        if (i < b->shared || n->mark == '>') { left += widths[i]; continue; }
        const float width = widths[i] - gap;
        if (b->task && i + 1 == b->depth) {
            task(ui, row, r, b, line, left, width, gap);
            left = 0;
            continue;
        }
        marker(ui, row, r, n, line, left, width);
        left = gap;
    }
    const VividKey key = vivid_indexkey(vivid_subkey(r->wire.key, "text"), b->start);
    if (b->kind == VV_BLOCK_TEXT || b->kind == VV_BLOCK_HEADING) {
        VividNode n = {.role = b->level ? VV_HEADING : VV_LABEL, .font_size = em * m.size,
            .line_height = line / (em * m.size), .grow = 1, .min_width = 1, .weight = b->level ? 700 : 0,
            .ink = b->task && b->checked ? r->style.dimmed : r->style.ink, .margin = {0, 0, 0, left}};
        if (b->prose.bytes) vv_reader_words(ui, row, r, key, &b->prose, n);
        else VV_NODE(ui, row, .height = line);
        return;
    }
    const VividId box = VV_NODE(ui, row, .grow = 1, .min_width = 1,
        .margin = {0, 0, 0, left}, .align = VV_STRETCH);
    if (b->kind == VV_BLOCK_RULE)
        VV_NODE(ui, box, .role = VV_SEPARATOR, .height = 1, .rigid = true, .fill = r->style.border);
    else if (b->kind == VV_BLOCK_TABLE) vv_reader_table(ui, box, r, key, b);
    else vv_reader_code(ui, box, r, key, b);
}

static size_t cut(const char *text, unsigned lines) {
    const char *at = text;
    for (unsigned i = 0; lines && i < lines; ++i) {
        const char *next = strchr(at, '\n');
        if (!next) return strlen(text);
        at = next + 1;
    }
    return lines ? (size_t)(at - text) : strlen(text);
}

VividId vivid_markdownview(Vivid *ui, VividId parent, VividMarkdownView p) {
    if (!p.label) p.label = p.alt;
    const VvWire wire = VV_WIRE(VV_KEYED(ui, parent, p, p.label ? p.label : "Markdown"), p);
    VvReader *r = vivid_state(ui, vivid_subkey(wire.key, "markdown"), sizeof(*r), drop);
    if (!r) return VV_NONE;
    const char *text = p.text ? p.text : "";
    const size_t bytes = cut(text, p.lines);
    vv_mark_doc(&r->doc, text, bytes, p.breaks);
    r->wire = wire;
    r->style = vv_mark_style(ui, vv_letters(vivid_theme(ui), p.size, VV_SM), p.color, p.ink);
    r->image = p.image;
    r->image_context = p.image_context;
    r->live = p.action || p.on;
    r->copies = !p.no_copy;
    r->whole = !text[bytes];
    r->rows = 0;
    VividNode n = {.id = wire.key, .label = p.label, .align = VV_STRETCH, .fade = p.disabled ? 0.5f : 0};
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    const VvMarkDoc *doc = &r->doc;
    if (doc->count <= SECTION * 2) {
        for (unsigned i = 0; i < doc->count; ++i) block(ui, id, r, &doc->blocks[i], !i);
        return id;
    }
    for (unsigned from = 0; from < doc->count; from += SECTION) {
        const unsigned to = from + SECTION < doc->count ? from + SECTION : doc->count;
        const size_t end = to < doc->count ? doc->blocks[to].start : doc->bytes;
        const VividKey key = vivid_indexkey(vivid_subkey(wire.key, "section"), from);
        if (vv_reader_skip(ui, id, r, key, (float)(to - from) + (float)(end - doc->blocks[from].start) / 80))
            continue;
        const VividId section = VV_NODE(ui, id, .id = key, .align = VV_STRETCH);
        for (unsigned i = from; i < to; ++i) block(ui, section, r, &doc->blocks[i], !i);
    }
    return id;
}

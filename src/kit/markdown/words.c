#include "view.h"

typedef struct { VvReader *r; const VvProse *prose; VividKey key; } Words;

static bool open_link(Vivid *ui, const Words *w, unsigned link) {
    if (link >= w->prose->line.link_count) return false;
    VvArena arena = {0};
    char *target = vv_mark_target(&arena, w->prose->text, &w->prose->line.links[link]);
    if (target) vv_send(ui, &w->r->wire, (VividEvent){.kind = VV_URL, .text = target});
    vv_arena_free(&arena);
    return true;
}

static unsigned link_at(Vivid *ui, VividKey key, float x, float y) {
    const VividId id = vv_lookup(ui, key);
    VvNode *n = id ? &ui->nodes[id] : NULL;
    if (!n || !n->text || !n->text->count) return 0;
    const VividPoint at = {x - n->rect.x, y - n->rect.y};
    if (at.y < 0 || at.y > n->text->line * (float)n->text->count) return 0;
    const size_t byte = vv_text_at(ui, n->text, n->rect.w, at);
    for (size_t i = 0; i < n->desc.span_count; ++i) {
        const VividSpan *s = &n->desc.spans[i];
        if (!s->action || byte < s->start || byte > s->end) continue;
        const VividRect from = vv_text_caret(ui, n->text, n->rect.w, s->start),
            to = vv_text_caret(ui, n->text, n->rect.w, s->end);
        if (from.y != to.y || (at.x >= from.x && at.x <= to.x)) return s->action;
    }
    return 0;
}

static bool handle(Vivid *ui, const VividEvent *e, void *context) {
    const Words *w = context;
    VvReader *r = w->r;
    const unsigned count = w->prose->line.link_count;
    switch (e->kind) {
        case VV_PRESS:
            if (e->action) open_link(ui, w, e->action - 1);
            return true;
        case VV_FOCUS:
            r->at = 0;
            return true;
        case VV_POINTER_MOVE: case VV_HOVER: {
            const unsigned over = e->kind == VV_HOVER && e->value <= 0 ? 0 : link_at(ui, w->key, e->x, e->y);
            if (over != (r->hovered == w->key ? r->over : 0)) ui->dirty = true;
            r->hovered = w->key;
            r->over = over;
            return false;
        }
        case VV_KEY_DOWN:
            if (e->modifiers & ~(unsigned)VV_CAPS) return false;
            if (e->keyboard == VV_ENTER || e->keyboard == VV_SPACE) return open_link(ui, w, r->at);
            if (e->keyboard == VV_LEFT && r->at) r->at--;
            else if (e->keyboard == VV_RIGHT && r->at + 1 < count) r->at++;
            else return false;
            return true;
        default: return false;
    }
}

const char *vv_reader_plain(Vivid *ui, const VvProse *p) {
    char *out = p->bytes ? vv_alloc(&ui->arena, p->bytes + 1) : NULL;
    size_t n = 0;
    if (!out) return NULL;
    for (unsigned i = 0; i < p->line.run_count; ++i) {
        const VvRun *run = &p->line.runs[i];
        if (run->flags & VV_IS_BREAK) out[n++] = ' ';
        if (run->flags & (VV_IS_SYNTAX | VV_IS_BREAK)) continue;
        memcpy(out + n, p->text + run->start, run->end - run->start);
        n += run->end - run->start;
    }
    out[n] = 0;
    return out;
}

static bool pictured(const VvReader *r, const VvProse *p) {
    bool some = false;
    for (unsigned i = 0; r->image && i < p->line.link_count; ++i)
        some = some || p->line.links[i].kind == VV_TO_IMAGE;
    return some;
}

static void text(Vivid *ui, VividId parent, VvReader *r, VividKey key, const VvProse *p, unsigned first,
                 unsigned last, VividNode node) {
    const VvInline *in = &p->line;
    char *shown = vv_alloc(&ui->arena, (size_t)in->runs[last - 1].end - in->runs[first].start + 1);
    VividSpan *spans = vv_alloc(&ui->arena, (last - first) * sizeof(*spans));
    if (!shown || !spans) return;
    size_t bytes = 0, count = 0;
    bool links = false;
    const bool focused = in->link_count && vivid_key_focused(ui, key) && vivid_focus_visible(ui);
    for (unsigned i = first; i < last; ++i) {
        const VvRun *run = &in->runs[i];
        const size_t n = run->end - run->start, start = bytes;
        if (run->flags & VV_IS_SYNTAX) continue;
        if (run->flags & VV_IS_BREAK) { shown[bytes++] = '\n'; continue; }
        memcpy(shown + bytes, p->text + run->start, n);
        bytes += n;
        if (!run->flags) continue;
        VividSpan span = vv_mark_span(&r->style, run, start, bytes);
        if (run->flags & VV_IS_LINK) span.action = run->link;
        if (focused && span.action == r->at + 1) {
            span.fill = r->style.link;
            span.ink = vivid_theme(ui)->surface;
        }
        links = links || span.action;
        spans[count++] = span;
    }
    if (!bytes) return;
    shown[bytes] = 0;
    node.role = node.role ? node.role : VV_LABEL;
    node.text = shown;
    node.spans = spans;
    node.span_count = count;
    node.wrap = true;
    node.font = node.font ? node.font : r->style.font;
    if (links) {
        const Words words = {r, p, key};
        node.id = key;
        node.handler = handle;
        node.context = vivid_copy(ui, &words, sizeof(words));
        node.focusable = node.no_ring = true;
        if (r->hovered == key && r->over) {
            node.cursor = VV_CURSOR_POINTER;
            if (r->over <= in->link_count)
                node.tooltip = vv_mark_target(&ui->arena, p->text, &in->links[r->over - 1]);
        }
    }
    vivid_node(ui, parent, node);
}

static void pictures(Vivid *ui, VividId parent, VvReader *r, VividKey key, const VvProse *p, VividNode node) {
    const VvInline *in = &p->line;
    const VividId column = VV_NODE(ui, parent, .grow = node.grow, .gap = r->style.em * 0.6f,
        .align = VV_START, .margin = node.margin, .min_width = 1);
    node.margin = (VividEdges){0};
    node.grow = 0;
    unsigned first = 0, part = 0;
    for (unsigned i = 0; i <= in->run_count; ++i) {
        const unsigned link = i < in->run_count ? in->runs[i].link : 0;
        if (i < in->run_count && (!link || in->links[link - 1].kind != VV_TO_IMAGE)) continue;
        if (i > first) text(ui, column, r, part ? vivid_indexkey(key, part) : key, p, first, i, node);
        if (i == in->run_count) return;
        const VvLink *l = &in->links[link - 1];
        unsigned end = i;
        while (end < in->run_count && in->runs[end].link == link) end++;
        const char *url = vv_mark_target(&ui->arena, p->text, l),
            *words = vv_string(&ui->arena, p->text + l->words, l->words_end - l->words);
        part++;
        if (!url || !words || r->image(ui, column, url, words, r->image_context) == VV_NONE)
            text(ui, column, r, vivid_indexkey(key, part++), p, i, end, node);
        first = end;
        i = end - 1;
    }
}

void vv_reader_words(Vivid *ui, VividId parent, VvReader *r, VividKey key, const VvProse *p, VividNode node) {
    if (!p->line.run_count) return;
    if (pictured(r, p)) pictures(ui, parent, r, key, p, node);
    else text(ui, parent, r, key, p, 0, p->line.run_count, node);
}

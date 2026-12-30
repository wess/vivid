#include "../devtools.h"

enum { WORDS = 120, TEXT = 4 * 1024 * 1024 };

typedef struct { VvTree *t; const Vivid *ui; const VvReader *r; } Read;

static uint32_t keep(VvTree *t, const char *text) {
    size_t n = 0;
    if (!text || !*text) return 0;
    while (n < WORDS && text[n]) n++;
    const bool cut = text[n] != 0;
    while (cut && n && ((unsigned char)text[n] & 0xc0) == 0x80) n--;
    if (t->used + n + 4 > TEXT) return 0;
    if (t->used + n + 4 > t->room) {
        const size_t room = t->room ? t->room * 2 : 4096;
        char *grown = realloc(t->text, room);
        if (!grown) return 0;
        t->text = grown;
        t->room = room;
    }
    char *out = t->text + t->used;
    const uint32_t at = (uint32_t)t->used;
    for (size_t i = 0; i < n; ++i) out[i] = (unsigned char)text[i] < ' ' ? ' ' : text[i];
    if (cut) { memcpy(out + n, "\xe2\x80\xa6", 3); n += 3; }
    out[n] = 0;
    t->used += n + 1;
    return at;
}

static bool glyph(const char *text) {
    const unsigned char *c = (const unsigned char *)text;
    return c && (c[0] == 0xee || (c[0] == 0xef && c[1] < 0xa4));
}

static bool enter(VvTree *t, VvElement *e, uint32_t at) {
    bool twice = false;
    for (;;) {
        uint32_t i = (uint32_t)e->name_id & (t->slot_count - 1);
        while (t->slots[i] && t->items[t->slots[i] - 1].name_id != e->name_id)
            i = (i + 1) & (t->slot_count - 1);
        if (!t->slots[i]) { t->slots[i] = at + 1; return twice; }
        twice = true;
        e->name_id = vv_mix(e->name_id + at + 1);
    }
}

static VividEdges edges(float all, VividEdges each) {
    VividEdges e = {all + each.top, all + each.right, all + each.bottom, all + each.left};
    float *side[] = {&e.top, &e.right, &e.bottom, &e.left};
    for (unsigned i = 0; i < 4; ++i) if (!(fabsf(*side[i]) < VV_PUSH / 2)) *side[i] = 0;
    return e;
}

static const VvMark *dev_mark(const VvPanel *p, VividId id) {
    const VvMark *m = id && id < p->mark_count ? &p->marks[id] : NULL;
    return m && m->frame == p->target->frame ? m : NULL;
}

static const char *named(const Read *r, VividId id, VvElement *e) {
    const VvPanel *p = r->r->panel;
    const VvMark *m = p ? dev_mark(p, id) : NULL;
    if (!m) return vv_dev_node_name(&r->ui->nodes[id].desc);
    e->file = m->file;
    e->line = m->line;
    if (!m->name) return vv_dev_node_name(&r->ui->nodes[id].desc);
    e->marked = true;
    return !strncmp(m->name, "Vivid", 5) ? m->name + 5 : m->name;
}

static void given(const Read *r, VividId id, VvElement *e) {
    const VvPanel *p = r->r->panel;
    const VvMark *m = p ? dev_mark(p, id) : NULL;
    for (uint32_t at = m ? m->notes : 0; at; at = p->notes.items[at - 1].next) {
        const VvNote *note = &p->notes.items[at - 1];
        const char *name = p->notes.text + note->name, *value = p->notes.text + note->value;
        char text[WORDS + 8];
        if (!note->brief) continue;
        snprintf(text, sizeof(text), "%s=%s", name, value);
        const uint32_t kept = keep(r->t, text);
        if (!kept) return;
        if (!e->options) e->options = kept;
        e->option_count++;
    }
}

static bool add(const Read *r, VividId id, uint32_t parent) {
    VvTree *t = r->t;
    const VvNode *n = &r->ui->nodes[id];
    const VividNode *d = &n->desc;
    const uint32_t at = t->count;
    if (!vv_reserve((void **)&t->items, &t->capacity, (size_t)at + 1, sizeof(*t->items), VV_MAX_NODES + 1) ||
            !vv_reserve((void **)&t->ids, &t->id_capacity, (size_t)at + 1, sizeof(*t->ids), VV_MAX_NODES + 1))
        return false;
    VvElement *up = id ? &t->items[parent] : NULL, e;
    memset(&e, 0, sizeof(e));
    e.parent = parent;
    e.key = n->key;
    e.name = id ? named(r, id, &e) : "Window";
    e.name_id = !id ? 1 : n->key ? vv_mix(n->key) : vv_mix(up->name_id + ++up->end);
    e.twice = enter(t, &e, at) && n->key;
    e.key_text = keep(t, d->key);
    e.label = keep(t, id ? d->label : r->ui->app.title);
    /* What a text field holds stays private, even while a password is shown. */
    if (!d->editor && d->role != VV_TEXTBOX && d->role != VV_COMBOBOX && !glyph(d->text))
        e.words = keep(t, d->text);
    given(r, id, &e);
    e.layer = d->layer;
    e.depth = (uint16_t)(id ? up->depth + 1 : 0);
    e.role = (uint8_t)d->role;
    e.disabled = d->disabled;
    e.hidden = d->hidden;
    e.focusable = n->key && (d->action || d->focusable || d->editor) && d->role != VV_SCROLL;
    e.shown = (!id || up->shown) && !d->hidden && d->fade < 1;
    e.seen = e.shown && n->clip.w > 0 && n->clip.h > 0;
    e.rect = id ? n->rect : (VividRect){0, 0, r->ui->width, r->ui->height};
    e.clip = id ? n->clip : e.rect;
    e.margin = edges(0, d->margin);
    e.border = edges(d->border, d->borders);
    e.padding = edges(d->padding, d->pad);
    memcpy(&t->items[at], &e, sizeof(e));
    t->ids[at] = id;
    t->places[id] = at + 1;
    t->count++;
    return true;
}

static bool room(VvTree *t, unsigned nodes) {
    unsigned slots = 64;
    while (slots < (nodes + 1) * 2) slots *= 2;
    if (!vv_reserve((void **)&t->slots, &t->slot_capacity, slots, sizeof(*t->slots), VV_MAX_NODES * 4) ||
            !vv_reserve((void **)&t->places, &t->place_capacity, (size_t)nodes + 1,
            sizeof(*t->places), VV_MAX_NODES + 1)) return false;
    t->slot_count = slots;
    t->place_count = nodes + 1;
    memset(t->slots, 0, slots * sizeof(*t->slots));
    memset(t->places, 0, t->place_count * sizeof(*t->places));
    return true;
}

typedef struct { VividId id; bool left; } Walk;
static bool walk(const Vivid *ui, const VvReader *r, Walk *w) {
    if (w->left && !w->id) return false;
    VividId next = w->left ? ui->nodes[w->id].next : ui->nodes[w->id].first;
    if (w->left) w->id = ui->nodes[w->id].parent;
    while (next && r->skip && r->skip(r->context, ui, next)) next = ui->nodes[next].next;
    w->left = !next;
    if (next) w->id = next;
    return true;
}

void vv_dev_options_read(VvFacts *f, const VvPanel *p, VividId id) {
    const VvMark *m = dev_mark(p, id);
    for (uint32_t at = m ? m->notes : 0; at; at = p->notes.items[at - 1].next) {
        const VvNote *note = &p->notes.items[at - 1];
        vv_dev_fact(f, p->notes.text + note->name, "%s", p->notes.text + note->value);
    }
}

bool vv_dev_tree_read(VvTree *t, const Vivid *ui, const VvReader *reader) {
    const Read r = {t, ui, reader};
    t->count = t->finding_count = t->finding_total = 0;
    t->used = 1;
    if (!t->text) {
        t->text = malloc(4096);
        t->room = t->text ? 4096 : 0;
    }
    if (!t->text || !ui->nodes || !room(t, ui->count) || !add(&r, 0, 0)) { t->used = 0; return false; }
    t->text[0] = 0;
    for (Walk w = {0}; walk(ui, reader, &w);) {
        if (w.left) t->items[t->places[w.id] - 1].end = t->count;
        else if (!add(&r, w.id, t->places[ui->nodes[w.id].parent] - 1)) return false;
    }
    return true;
}

unsigned vv_dev_tree_count(const Vivid *ui, const VvReader *reader) {
    unsigned count = 0;
    for (Walk w = {0}; walk(ui, reader, &w);) count += !w.left;
    return count;
}

void vv_dev_tree_free(VvTree *t) {
    free(t->items);
    free(t->ids);
    free(t->text);
    free(t->slots);
    free(t->places);
    free(t->findings);
    *t = (VvTree){0};
}

bool vv_dev_tree_same(const VvTree *a, const VvTree *b) {
    return a->count == b->count && a->used == b->used && a->finding_total == b->finding_total &&
        a->finding_count == b->finding_count &&
        (!a->count || !memcmp(a->items, b->items, a->count * sizeof(*a->items))) &&
        (!a->used || !memcmp(a->text, b->text, a->used)) &&
        (!a->finding_count || !memcmp(a->findings, b->findings, a->finding_count * sizeof(*a->findings)));
}

uint32_t vv_dev_tree_find(const VvTree *t, uint64_t name_id) {
    if (!t->count || !name_id) return UINT32_MAX;
    uint32_t i = (uint32_t)name_id & (t->slot_count - 1);
    for (; t->slots[i]; i = (i + 1) & (t->slot_count - 1))
        if (t->items[t->slots[i] - 1].name_id == name_id) return t->slots[i] - 1;
    return UINT32_MAX;
}

uint32_t vv_dev_tree_place(const VvTree *t, VividId id) {
    return id < t->place_count && t->places[id] ? t->places[id] - 1 : UINT32_MAX;
}

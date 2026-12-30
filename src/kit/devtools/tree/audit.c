#include "../devtools.h"

#include <stdarg.h>

const char *const vv_dev_rule_names[VV_DEV_RULES] = {
    "Text contrast", "Missing label", "Duplicate key", "Out of keyboard reach",
    "Collapsed box", "Small target",
    "Cut text", "Overflow", "Small text", "Deep tree"
};

enum { TEXT = 10, DEEP = VV_DEPTH / 2 };

static int order(const void *a, const void *b) {
    const VvFinding *x = a, *y = b;
    if (x->severity != y->severity) return x->severity > y->severity ? -1 : 1;
    if (x->rule != y->rule) return x->rule < y->rule ? -1 : 1;
    return x->element < y->element ? -1 : x->element > y->element;
}

static void sink(VvFinding *all, unsigned count, unsigned at) {
    for (unsigned next; (next = 2 * at + 1) < count; at = next) {
        if (next + 1 < count && order(&all[next + 1], &all[next]) > 0) next++;
        if (order(&all[at], &all[next]) >= 0) return;
        const VvFinding moved = all[at];
        all[at] = all[next];
        all[next] = moved;
    }
}

static bool room(VvTree *t) {
    const unsigned limit = t->finding_limit ? t->finding_limit : VV_DEV_FINDINGS;
    return t->finding_total == t->finding_count && t->finding_count < limit &&
        vv_reserve((void **)&t->findings, &t->finding_capacity, (size_t)t->finding_count + 1,
        sizeof(*t->findings), limit);
}

void vv_dev_finding(VvTree *t, VvRule rule, VividDevSeverity severity, uint32_t element,
                    const char *format, ...) {
    VvFinding f;
    memset(&f, 0, sizeof(f));
    f.severity = (uint8_t)severity;
    f.rule = (uint8_t)rule;
    f.element = element;
    const bool more = room(t), first = !more && t->finding_total == t->finding_count;
    t->finding_total++;
    for (unsigned i = first ? t->finding_count / 2 : 0; i-- > 0;) sink(t->findings, t->finding_count, i);
    if (!more && (!t->finding_count || order(&f, &t->findings[0]) >= 0)) return;
    va_list args;
    va_start(args, format);
    vsnprintf(f.message, sizeof(f.message), format, args);
    va_end(args);
    t->findings[more ? t->finding_count++ : 0] = f;
    if (!more) sink(t->findings, t->finding_count, 0);
}

enum { NAMED = 1, TABBED = 2, SCROLLS = 4, HELD = 8, OFF = 16, TOLD = 32 };

static bool tabs(const VvElement *e, const VividNode *d) {
    return e->focusable && !e->disabled && e->shown && d->tab_index >= 0;
}

static uint8_t *survey(const VvTree *t, const Vivid *ui) {
    uint8_t *facts = calloc(t->count, 1);
    if (!facts) return NULL;
    for (uint32_t i = t->count; i-- > 1;) {
        const VvElement *e = &t->items[i];
        const VividNode *d = &ui->nodes[t->ids[i]].desc;
        if (e->parent && t->items[e->parent].label && !t->items[e->parent].focusable) facts[i] |= NAMED;
        if (e->label || e->words || (d->tooltip && *d->tooltip)) facts[i] |= NAMED;
        if (tabs(e, d)) facts[i] |= TABBED;
        facts[e->parent] |= facts[i] & (NAMED | TABBED);
    }
    for (uint32_t i = 1; i < t->count; ++i) {
        const VvElement *e = &t->items[i];
        const VividNode *up = &ui->nodes[t->ids[e->parent]].desc;
        const bool parent = e->parent != 0;
        facts[i] |= facts[e->parent] & (SCROLLS | HELD | OFF);
        if (parent && (up->role == VV_SCROLL || (up->clip && up->handler))) facts[i] |= SCROLLS;
        if (parent && (up->trap || tabs(&t->items[e->parent], up))) facts[i] |= HELD;
        if (e->disabled) facts[i] |= OFF;
    }
    return facts;
}

static VividRect pressed(const VvTree *t, const VvElement *e, const VividNode *d) {
    VividRect r = e->rect;
    for (unsigned i = 0; d->editor && i < 2 && e->parent; ++i) {
        e = &t->items[e->parent];
        if (e->rect.h < 80) r = (VividRect){r.x, r.y, vv_max(r.w, e->rect.w), vv_max(r.h, e->rect.h)};
    }
    return r;
}

static bool target(const VvTree *t, const Vivid *ui, uint32_t i, VividRect *r) {
    const VvElement *e = &t->items[i];
    if (!e->focusable || !e->shown || !(e->rect.w > 0) || !(e->rect.h > 0)) return false;
    *r = pressed(t, e, &ui->nodes[t->ids[i]].desc);
    return true;
}

static VvSpots controls(const VvTree *t, const Vivid *ui) {
    VvSpots s = {0};
    VividRect r;
    bool any = false;
    unsigned count = 0;
    for (uint32_t i = 1; i < t->count; ++i)
        if (target(t, ui, i, &r)) { count++; any |= vv_dev_small_target(r); }
    if (!any) return s;
    s.items = malloc(count * sizeof(*s.items));
    s.layers = calloc(t->count, sizeof(*s.layers));
    if (!s.items || !s.layers) { vv_dev_spots_free(&s); return s; }
    for (uint32_t i = 1; i < t->count; ++i) {
        s.layers[i] = t->items[i].layer > 0 ? t->items[i].layer : s.layers[t->items[i].parent];
        if (target(t, ui, i, &r)) s.items[s.count++] = (VvSpot){r, s.layers[i], 0};
    }
    if (!vv_dev_spots_index(&s)) vv_dev_spots_free(&s);
    return s;
}

static void control(VvTree *t, uint32_t i, const Vivid *ui, const uint8_t *facts, const VvSpots *spots) {
    const VvElement *e = &t->items[i];
    const VividNode *d = &ui->nodes[t->ids[i]].desc;
    char w[VV_DECIMAL], h[VV_DECIMAL];
    if (!(facts[i] & NAMED))
        vv_dev_finding(t, VV_DEV_RULE_LABEL, VV_DEV_SEVERE, i, "Assistive technology has no name for it");
    const VividRect r = pressed(t, e, d);
    const bool empty = !(e->rect.w > 0) || !(e->rect.h > 0);
    if (!empty && d->role != VV_LINK && d->role != VV_SEPARATOR && vv_dev_small_target(r) &&
        vv_dev_spots_crowded(spots, i, r))
        vv_dev_finding(t, VV_DEV_RULE_TARGET, VV_DEV_CAUTION, i,
            "%s \xc3\x97 %s points, below 24 \xc3\x97 24 and close to another",
            vv_dev_short(w, r.w), vv_dev_short(h, r.h));
    if (facts[i] & SCROLLS) return;
    if (empty || !e->seen) {
        vv_dev_finding(t, VV_DEV_RULE_REACH, VV_DEV_SEVERE, i, "It takes focus, but no part of it shows");
        return;
    }
    if (d->tab_index >= 0 || (facts[i] & HELD) || (facts[e->parent] & TABBED) ||
            (facts[t->items[e->parent].parent] & TABBED)) return;
    vv_dev_finding(t, VV_DEV_RULE_REACH, VV_DEV_SEVERE, i,
        "Outside the Tab order, with no control around it");
}

static void words(VvTree *t, uint32_t i, const VvNode *n) {
    const VvElement *e = &t->items[i];
    const VividNode *d = &n->desc;
    char a[VV_DECIMAL], b[VV_DECIMAL];
    const float size = vv_font_size(d);
    if (size < TEXT)
        vv_dev_finding(t, VV_DEV_RULE_SMALL, VV_DEV_CAUTION, i, "%s points, below 10", vv_dev_short(a, size));
    if (!n->text || d->ellipsis) return;
    const float w = vv_max(e->rect.w - e->padding.left - e->padding.right, 0),
        h = vv_max(e->rect.h - e->padding.top - e->padding.bottom, 0);
    const float tall = n->text->line * (float)n->text->count;
    if (!d->wrap && n->text->natural > w + 1)
        vv_dev_finding(t, VV_DEV_RULE_CUT, VV_DEV_CAUTION, i, "Needs %s points across and has %s",
            vv_dev_short(a, n->text->natural), vv_dev_short(b, w));
    else if (n->text->count && tall > h + 1)
        vv_dev_finding(t, VV_DEV_RULE_CUT, VV_DEV_CAUTION, i, "Needs %s points down and has %s",
            vv_dev_short(a, tall), vv_dev_short(b, h));
}

static bool flows(const VvElement *e, const VividNode *d) {
    return e->shown && e->layer <= 0 && !d->absolute && d->shift.x == 0 && d->shift.y == 0;
}

static void place(VvTree *t, uint32_t i, const Vivid *ui, uint8_t *facts) {
    const VvElement *e = &t->items[i], *up = &t->items[e->parent];
    const VividNode *d = &ui->nodes[t->ids[i]].desc, *in = &ui->nodes[t->ids[e->parent]].desc;
    char text[VV_DECIMAL];
    if (!flows(e, d) || !(e->rect.w > 0) || !(e->rect.h > 0) || in->clip || in->clip_x ||
            in->clip_y || in->role == VV_SCROLL) return;
    const bool wide = up->rect.w > 0, high = up->rect.h > 0;
    if (!wide || !high) {
        if ((facts[e->parent] & TOLD) || in->absolute || up->layer > 0) return;
        facts[e->parent] |= TOLD;
        vv_dev_finding(t, VV_DEV_RULE_COLLAPSED, VV_DEV_SEVERE, e->parent, "It has children, but no %s",
            high ? "width" : wide ? "height" : "size");
        return;
    }
    const float x = vv_max(up->rect.x - e->rect.x, e->rect.x + e->rect.w - up->rect.x - up->rect.w);
    const float y = vv_max(up->rect.y - e->rect.y, e->rect.y + e->rect.h - up->rect.y - up->rect.h);
    if (vv_max(x, y) > 1)
        vv_dev_finding(t, VV_DEV_RULE_OVERFLOW, VV_DEV_CAUTION, i, "Runs %s points past its parent",
            vv_dev_short(text, vv_max(x, y)));
}

void vv_dev_tree_audit(VvTree *t, const Vivid *ui) {
    t->finding_count = t->finding_total = 0;
    uint8_t *facts = survey(t, ui);
    if (!facts) return;
    VvSpots spots = controls(t, ui);
    vv_dev_audit_contrast(t, ui);
    for (uint32_t i = 1; i < t->count; ++i) {
        const VvElement *e = &t->items[i];
        const VvNode *n = &ui->nodes[t->ids[i]];
        if (e->twice && e->key_text)
            vv_dev_finding(t, VV_DEV_RULE_KEY, VV_DEV_SEVERE, i,
                "Another element also has the key \xe2\x80\x9c%.60s\xe2\x80\x9d",
                vv_dev_tree_text(t, e->key_text));
        else if (e->twice)
            vv_dev_finding(t, VV_DEV_RULE_KEY, VV_DEV_SEVERE, i, "Another element has the same key");
        if (e->focusable && e->shown && !(facts[i] & OFF)) control(t, i, ui, facts, &spots);
        if (e->seen && e->words) words(t, i, n);
        place(t, i, ui, facts);
        if (e->depth == DEEP && e->parent == i - 1)
            vv_dev_finding(t, VV_DEV_RULE_DEEP, VV_DEV_NOTICE, i,
                "%d levels deep, of at most %d", DEEP, VV_DEPTH);
    }
    if (t->finding_count > 1) qsort(t->findings, t->finding_count, sizeof(*t->findings), order);
    vv_dev_spots_free(&spots);
    free(facts);
}

size_t vivid_dev_audit(Vivid *ui, VividDevFinding *out, size_t capacity) {
    if (!ui || !ui->frame || ui->building) return 0;
    const size_t wanted = !out || !capacity ? 1 : capacity;
    VvTree t = {.finding_limit = wanted < UINT32_MAX ? (unsigned)wanted : UINT32_MAX};
    size_t total = 0;
    const VvReader reader = vv_dev_reader(vv_dev(ui), NULL);
    if (vv_dev_tree_read(&t, ui, &reader)) {
        vv_dev_tree_audit(&t, ui);
        total = t.finding_count < t.finding_total && t.finding_count < wanted ? t.finding_count :
            t.finding_total;
        for (size_t i = 0; i < t.finding_count && i < capacity && out; ++i) {
            const VvFinding *f = &t.findings[i];
            const VvElement *e = &t.items[f->element];
            out[i] = (VividDevFinding){.severity = (VividDevSeverity)f->severity,
                .rule = vv_dev_rule_names[f->rule], .key = e->key, .rect = e->rect};
            snprintf(out[i].element, sizeof(out[i].element), "%s", e->name);
            const uint32_t said = e->label ? e->label : e->words;
            if (said) snprintf(out[i].text, sizeof(out[i].text), "%s", vv_dev_tree_text(&t, said));
            snprintf(out[i].message, sizeof(out[i].message), "%s", f->message);
        }
    }
    vv_dev_tree_free(&t);
    return total;
}

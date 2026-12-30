#include "document.h"

static bool same(VvSlice a, VvSlice b) { return a.n == b.n && (!a.n || !memcmp(a.s, b.s, a.n)); }
static bool blank(char c) { return c == ' ' || (c >= 9 && c <= 13); }

static VvSlice written(const VvSvgDoc *doc, unsigned node, const VvSlice *name) {
    const char *const from = doc->text + doc->nodes[node].at, *const end = doc->text + doc->bytes, *s = from;
    VvSlice found = {0};
    while (s < end && !blank(*s) && *s != '>' && *s != '/') s++;
    if (!name) found = (VvSlice){from, (unsigned)(s - from)};
    while (name && !found.s && s < end && *s != '>') {
        if (blank(*s) || *s == '/') { s++; continue; }
        VvSlice one = {s, 0};
        while (s < end && *s != '=' && *s != '>' && *s != '/' && !blank(*s)) s++;
        one.n = (unsigned)(s - one.s);
        while (s < end && blank(*s)) s++;
        if (s >= end || *s != '=') continue;
        for (++s; s < end && blank(*s);) s++;
        const char *close = s < end ? memchr(s + 1, *s, (size_t)(end - s - 1)) : NULL;
        if (!close) break;
        if (same(one, *name)) found = (VvSlice){s + 1, (unsigned)(close - s) - 1};
        s = close + 1;
    }
    vv_spend(doc, 5 + (int64_t)(s - from) * 2);
    return found;
}

static bool attribute(const VvSvgDoc *doc, unsigned node, const VvSvgPart *p) {
    VvSlice value = written(doc, node, &p->name);
    if (!value.s || !p->how) return value.s;
    if (p->how == '=') return same(value, p->value);
    if (p->how == '|') return value.n >= p->value.n && !memcmp(value.s, p->value.s, p->value.n) &&
                              (value.n == p->value.n || value.s[p->value.n] == '-');
    while (value.n) if (same(vv_word(&value), p->value) && p->value.n) return true;
    return false;
}

static unsigned beside(const VvSvgDoc *doc, unsigned node) {
    do node = doc->nodes[node].before;
    while (node && doc->nodes[node].tag == VV_SVG_LETTERS && vv_spend(doc, 5));
    return node;
}

static bool has(const VvSvgDoc *doc, unsigned node, const VvSvgPart *p) {
    if (p->kind == '*') return true;
    if (p->kind == 't' && !p->tag) return !doc->nodes[node].tag && same(written(doc, node, NULL), p->name);
    if (p->kind == 't') return doc->nodes[node].tag == p->tag;
    if (p->kind == ':') return !beside(doc, node);
    if (p->kind == '[') return attribute(doc, node, p);
    VvSlice value = vv_svg_get(doc, node, p->kind == '#' ? VV_AT_ID : VV_AT_CLASS);
    if (p->kind == '#') return value.n == p->name.n && !memcmp(value.s, p->name.s, value.n);
    vv_spend(doc, value.n * INT64_C(2));
    while (value.n) {
        const VvSlice word = vv_word(&value);
        if (word.n == p->name.n && !memcmp(word.s, p->name.s, word.n)) return true;
    }
    return false;
}

static bool matches(const VvSvgDoc *doc, unsigned node, const VvSvgPart *parts, unsigned count) {
    if (!vv_spend(doc, 20)) return false;
    do if (!has(doc, node, &parts[--count])) return false; while (count && !parts[count].before);
    if (!count) return true;
    const char step = parts[count].before;
    if (step == '+') return (node = beside(doc, node)) && matches(doc, node, parts, count);
    const bool child = step == '>';
    for (unsigned up = doc->nodes[node].parent; up && *doc->work > 0; up = child ? 0 : doc->nodes[up].parent)
        if (matches(doc, up, parts, count)) return true;
    return false;
}

static int by_weight(const void *a, const void *b) {
    const VvSvgRule *x = a, *y = b;
    if (x->weight != y->weight) return x->weight < y->weight ? -1 : 1;
    return x->order < y->order ? -1 : x->order > y->order;
}

static void rules(VvSvgDoc *doc) {
    qsort(doc->rules, doc->rule_count, sizeof(*doc->rules), by_weight);
    for (unsigned i = 1; i < doc->node_count; ++i) {
        VvSvgNode *n = &doc->nodes[i];
        n->rules = doc->match_count;
        for (unsigned r = 0; n->tag && n->tag != VV_SVG_LETTERS && r < doc->rule_count; ++r) {
            if (*doc->work <= 0) return;
            if (!matches(doc, i, doc->parts + doc->rules[r].parts, doc->rules[r].part_count)) continue;
            if (!vv_reserve((void **)&doc->matches, &doc->match_capacity, (size_t)doc->match_count + 1,
                            sizeof(*doc->matches), VV_SVG_MATCHES)) return;
            doc->matches[doc->match_count++] = r;
            n->rule_count++;
        }
    }
}

static uint64_t hash(VvSlice id) { return vv_mix(vv_hash(7, id.s, id.n)); }

static void index_ids(VvSvgDoc *doc) {
    unsigned slots = 16;
    while (slots < doc->id_count * 2) slots *= 2;
    doc->ids = calloc(slots, sizeof(*doc->ids));
    if (!doc->ids) return;
    doc->id_slots = slots;
    for (unsigned i = 1; i < doc->node_count; ++i) {
        const VvSlice id = vv_svg_get(doc, i, VV_AT_ID);
        if (!id.n || vv_svg_find(doc, id)) continue;
        unsigned at = (unsigned)hash(id) & (slots - 1);
        while (doc->ids[at]) at = (at + 1) & (slots - 1);
        doc->ids[at] = i;
    }
}

unsigned vv_svg_find(const VvSvgDoc *doc, VvSlice id) {
    if (!id.n || !doc->id_slots) return 0;
    const unsigned mask = doc->id_slots - 1;
    vv_spend(doc, id.n);
    for (unsigned at = (unsigned)hash(id) & mask; doc->ids[at] && vv_spend(doc, 20); at = (at + 1) & mask) {
        const VvSlice other = vv_svg_get(doc, doc->ids[at], VV_AT_ID);
        if (other.n == id.n && !memcmp(other.s, id.s, id.n)) return doc->ids[at];
    }
    return 0;
}

void vv_svg_match(VvSvgDoc *doc) {
    if (doc->id_count) index_ids(doc);
    if (doc->rule_count) rules(doc);
}

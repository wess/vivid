#include "../internal.h"

static VvScopes split(char *text) {
    VvScopes out = {0};
    for (char *s = text; s && *s && out.count < VV_SCOPES;) {
        char *end = strchr(s, '>');
        if (end) *end = 0;
        while (*s == ' ') s++;
        if (*s) out.names[out.count++] = s;
        s = end ? end + 1 : NULL;
    }
    return out;
}

void vv_scope_keep(Vivid *ui, const VvNode *node) {
    enum { MOST = 1024 * 1024 };
    VvKept *k = &ui->scopes;
    const size_t n = strlen(node->desc.scope) + 1;
    if (n > MOST || !vv_reserve((void **)&k->text, &k->room, k->bytes + n, 1, MOST) ||
            !vv_reserve((void **)&k->items, &k->capacity, (size_t)k->count + 1,
            sizeof(*k->items), VV_MAX_NODES)) {
        ui->overflow = true;
        return;
    }
    memcpy(k->text + k->bytes, node->desc.scope, n);
    k->items[k->count].up = ui->nodes[node->parent].scope;
    k->items[k->count++].text = k->bytes;
    k->bytes += (unsigned)n;
}

unsigned vv_scope_page(const Vivid *ui) {
    VividId id = ui->scoped ? ui->nodes[0].first : 0;
    while (id && !ui->nodes[id].scope) id = ui->nodes[id].first;
    return ui->nodes[id].scope;
}

static VvScopes kept(const Vivid *ui, VividKey focus) {
    const VvKept *k = &ui->scopes;
    const VvPlace *p = vv_place(&ui->places, focus);
    const char *up[VV_SCOPES];
    VvScopes out = {.types = p && p->types};
    for (unsigned i = p ? p->scope : k->page; i && i <= k->count && out.count < VV_SCOPES;
        i = k->items[i - 1].up)
        up[out.count++] = k->text + k->items[i - 1].text;
    for (unsigned i = 0; i < out.count; ++i) out.names[i] = up[out.count - 1 - i];
    return out;
}

static VvScopes place(Vivid *ui, const VividBindingQuery *q) {
    if (q->scopes) return split(vv_string(&ui->arena, q->scopes, strlen(q->scopes)));
    const VividKey focus = q->focus ? q->focus : ui->focus;
    return ui->building ? kept(ui, focus) : vv_scopes(ui, vv_lookup(ui, focus));
}

static bool begins(const VvBinding *b, const VvStroke *strokes, unsigned count) {
    return b->count >= count && !memcmp(b->strokes, strokes, count * sizeof(*strokes));
}

size_t vivid_bindings(Vivid *ui, VividBindingQuery q, VividBinding *out, size_t capacity) {
    if (!ui || (q.waiting && !ui->waiting.count)) return 0;
    const VvHub *hub = ui->hub;
    VvStroke keys[VV_CHORD], after[VV_CHORD];
    const unsigned exact = q.keys ? vv_parse_strokes(q.keys, keys) : 0,
        start = q.after ? vv_parse_strokes(q.after, after) : 0;
    if ((q.keys && !exact) || (q.after && !start)) return 0;
    if (capacity > hub->binding_count) capacity = hub->binding_count;
    int *depths = out && capacity ? vv_alloc(&ui->arena, capacity * sizeof(*depths)) : NULL;
    if (!depths) capacity = 0;
    const VvScopes at = q.active ? place(ui, &q) : (VvScopes){0};
    size_t total = 0, kept = 0;
    for (unsigned i = hub->binding_count; i--;) {
        const VvBinding *b = &hub->bindings[i];
        if ((q.action && b->action != q.action) ||
                (exact && (b->count != exact || !begins(b, keys, exact))) ||
                (start && (b->count <= start || !begins(b, after, start))) ||
                (q.waiting &&
                (b->count <= ui->waiting.count || !vv_starts(b, ui->waiting.keys, ui->waiting.count))))
            continue;
        const int depth = q.active ? vv_binding_depth(b, &at) : 0;
        if (q.active && (depth < 0 || b->action == VV_NO_ACTION || vv_binding_covered(ui, &at, i, true)))
            continue;
        total++;
        if (!capacity || (kept == capacity && depth <= depths[kept - 1])) continue;
        size_t to = kept < capacity ? kept++ : kept - 1;
        for (; to && depths[to - 1] < depth; --to) { depths[to] = depths[to - 1]; out[to] = out[to - 1]; }
        depths[to] = depth;
        out[to] = (VividBinding){.keys = vv_strokes_text(ui, b->strokes, b->count), .action = b->action,
            .argument = b->argument, .position = b->position,
            .scope = b->scope ? vv_string(&ui->arena, b->scope, strlen(b->scope)) : NULL};
    }
    return total;
}

const char *vivid_waiting(Vivid *ui) {
    VvStroke strokes[VV_CHORD];
    if (!ui || !ui->waiting.count) return NULL;
    for (unsigned i = 0; i < ui->waiting.count; ++i)
        strokes[i] = (VvStroke){ui->waiting.keys[i].key, ui->waiting.keys[i].modifiers};
    return vv_strokes_label(ui, strokes, ui->waiting.count);
}

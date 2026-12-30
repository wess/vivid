#include "../internal.h"

VvScopes vv_scopes(const Vivid *ui, VividId id) {
    VvScopes out = {.types = id && (ui->nodes[id].desc.role == VV_TEXTBOX || ui->nodes[id].desc.editor ||
        ui->nodes[id].desc.input)};
    const char *up[VV_SCOPES];
    unsigned n = 0;
    const bool focused = id != 0;
    for (; id && n < VV_SCOPES; id = ui->nodes[id].parent)
        if (ui->nodes[id].desc.scope) up[n++] = ui->nodes[id].desc.scope;
    if (!focused)
        for (id = ui->nodes[0].first; id; id = ui->nodes[id].first)
            if (ui->nodes[id].desc.scope) { up[n++] = ui->nodes[id].desc.scope; break; }
    out.count = n;
    for (unsigned i = 0; i < n; ++i) out.names[i] = up[n - 1 - i];
    return out;
}

static bool letter(VividKeyboardKey key) { return key >= 'a' && key <= 'z'; }

static bool fits(const VvBinding *b, VvStroke s, const VvPress *t) {
    if (b->position && t->position) return s.key == t->position && s.modifiers == t->modifiers;
    if (s.modifiers == t->modifiers && (s.key == t->key || s.key == t->base)) return true;
    return t->typed && s.key == t->typed && !letter(s.key) &&
        s.modifiers == (t->modifiers & ~(unsigned)(VV_SHIFT | VV_ALT));
}

bool vv_starts(const VvBinding *b, const VvPress *keys, unsigned count) {
    if (b->count < count) return false;
    for (unsigned i = 0; i < count; ++i) if (!fits(b, b->strokes[i], &keys[i])) return false;
    return true;
}

bool vv_binding_same(const VvBinding *a, const VvBinding *b) {
    return a->position == b->position && a->count == b->count &&
        !memcmp(a->strokes, b->strokes, a->count * sizeof(*a->strokes));
}

int vv_binding_depth(const VvBinding *b, const VvScopes *at) {
    const bool bare = !(b->strokes[0].modifiers & (VV_CONTROL | VV_ALT | VV_SUPER | VV_FUNCTION)) &&
        vv_types(b->strokes[0].key, 0);
    if (bare && at->types && !b->scope) return -1;
    return vv_scope_depth(b->scope, at->names, at->count);
}

bool vv_binding_covered(const Vivid *ui, const VvScopes *at, unsigned index, bool other) {
    const VvHub *hub = ui->hub;
    const VvBinding *b = &hub->bindings[index];
    const int depth = vv_binding_depth(b, at);
    for (unsigned i = 0; i < hub->binding_count; ++i) {
        const VvBinding *x = &hub->bindings[i];
        if (i == index || (x->action != VV_NO_ACTION && (!other || x->action == b->action)) ||
                !vv_binding_same(x, b)) continue;
        const int near = vv_binding_depth(x, at);
        if (near > depth || (near == depth && i > index)) return true;
    }
    return false;
}

unsigned vv_offers(const Vivid *ui, const VvScopes *at, const VvPress *keys, unsigned count,
                   VvOffer out[VV_OFFERS]) {
    const VvHub *hub = ui->hub;
    int depths[VV_OFFERS];
    unsigned n = 0;
    for (unsigned i = hub->binding_count; i--;) {
        const VvBinding *b = &hub->bindings[i];
        if (b->count != count || !vv_starts(b, keys, count)) continue;
        const int depth = vv_binding_depth(b, at);
        if (depth < 0 || (n == VV_OFFERS && depth <= depths[n - 1])) continue;
        unsigned to = n < VV_OFFERS ? n++ : n - 1;
        for (; to && depths[to - 1] < depth; --to) { depths[to] = depths[to - 1]; out[to] = out[to - 1]; }
        depths[to] = depth;
        out[to] = (VvOffer){b->action, b->argument};
    }
    for (unsigned i = 0; i < n; ++i) if (out[i].action == VV_NO_ACTION) return i;
    return n;
}

bool vv_continues(const Vivid *ui, const VvScopes *at, const VvPress *keys, unsigned count) {
    const VvHub *hub = ui->hub;
    for (unsigned i = hub->binding_count; i--;) {
        const VvBinding *b = &hub->bindings[i];
        if (b->count > count && b->action != VV_NO_ACTION && vv_starts(b, keys, count) &&
                vv_binding_depth(b, at) >= 0 && !vv_binding_covered(ui, at, i, false)) return true;
    }
    return false;
}

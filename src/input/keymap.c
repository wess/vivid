#include "../internal.h"

enum { BINDINGS = 65536 };

static unsigned find(const VvHub *hub, const VvBinding *b, const char *scope) {
    for (unsigned i = 0; i < hub->binding_count; ++i) {
        const VvBinding *x = &hub->bindings[i];
        if (x->action == b->action && vv_binding_same(x, b) &&
                (scope ? x->scope && !strcmp(x->scope, scope) : !x->scope)) return i;
    }
    return hub->binding_count;
}

static bool covered(const VvHub *hub, unsigned at) {
    for (unsigned i = at + 1; i < hub->binding_count; ++i)
        if (vv_binding_same(&hub->bindings[i], &hub->bindings[at])) return true;
    return false;
}

static bool again(Vivid *ui, unsigned at, int64_t argument) {
    VvHub *hub = ui->hub;
    hub->bindings[at].argument = argument;
    if (ui->building || !covered(hub, at)) return true;
    const VvBinding b = hub->bindings[at];
    memmove(hub->bindings + at, hub->bindings + at + 1, (hub->binding_count - at - 1) * sizeof(b));
    hub->bindings[hub->binding_count - 1] = b;
    vv_dirty_all(hub);
    return true;
}

bool vivid_bind_with(Vivid *ui, VividBinding from) {
    if (!ui || !from.keys || !from.action) return false;
    VvHub *hub = ui->hub;
    const char *scope = from.scope && *from.scope ? from.scope : NULL;
    VvBinding b = {.action = from.action, .argument = from.argument, .position = from.position};
    b.count = vv_parse_strokes(from.keys, b.strokes);
    if (!b.count) return false;
    const unsigned old = find(hub, &b, scope);
    if (old < hub->binding_count) return again(ui, old, from.argument);
    if (!vv_reserve((void **)&hub->bindings, &hub->binding_capacity,
                    (size_t)hub->binding_count + 1, sizeof(b), BINDINGS)) return false;
    if (scope) {
        if (!vv_scope_valid(scope)) return false;
        const size_t n = strlen(scope) + 1;
        if (!(b.scope = malloc(n))) return false;
        memcpy(b.scope, scope, n);
    }
    hub->bindings[hub->binding_count++] = b;
    vv_dirty_all(hub);
    return true;
}

bool vivid_bind(Vivid *ui, const char *sequence, unsigned action, const char *scope) {
    return vivid_bind_with(ui, (VividBinding){.keys = sequence, .action = action, .scope = scope});
}

void vivid_unbind(Vivid *ui, unsigned action) {
    if (!ui) return;
    VvHub *hub = ui->hub;
    unsigned kept = 0;
    for (unsigned i = 0; i < hub->binding_count; ++i) {
        if (hub->bindings[i].action == action) free(hub->bindings[i].scope);
        else hub->bindings[kept++] = hub->bindings[i];
    }
    hub->binding_count = kept;
    vv_dirty_all(hub);
}

void vv_bindings_free(VvHub *hub) {
    for (unsigned i = 0; i < hub->binding_count; ++i) free(hub->bindings[i].scope);
    free(hub->bindings);
    hub->bindings = NULL;
    hub->binding_count = hub->binding_capacity = 0;
}

void vivid_unbind_all(Vivid *ui) {
    if (!ui) return;
    vv_bindings_free(ui->hub);
    vv_dirty_all(ui->hub);
}

const VvBinding *vv_binding(const VvHub *hub, unsigned action) {
    for (unsigned i = hub->binding_count; action && i--;)
        if (hub->bindings[i].action == action) return &hub->bindings[i];
    return NULL;
}

bool vivid_invoke_with(Vivid *ui, unsigned action, int64_t argument) {
    if (!ui || !action || action == VV_NO_ACTION) return false;
    const VividEvent e = {.kind = VV_INVOKE, .action = action, .argument = argument};
    if (vv_dispatch(ui, vv_lookup(ui, ui->focus), e)) return true;
    return vv_app_event(ui, e);
}

bool vivid_invoke(Vivid *ui, unsigned action) { return vivid_invoke_with(ui, action, 0); }

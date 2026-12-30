#include "rove.h"

VvRove vv_rove(Vivid *ui, size_t count) {
    if (!count || count > VV_MAX_NODES) return (VvRove){0};
    VividKey *keys = vv_alloc(&ui->arena, count * sizeof(*keys));
    if (!keys) { ui->overflow = true; return (VvRove){0}; }
    memset(keys, 0, count * sizeof(*keys));
    return (VvRove){keys, count};
}

size_t vv_rove_stop(const Vivid *ui, const VvRove *r, size_t usual) {
    for (size_t i = 0; i < r->count; ++i) if (vivid_key_focused(ui, r->keys[i])) return i;
    return usual;
}

bool vv_rove_key(Vivid *ui, const VvRove *r, const VividEvent *e) {
    if (e->kind != VV_KEY_DOWN || (e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER)) || !r->count)
        return false;
    const VividKeyboardKey k = e->keyboard;
    if (k != VV_LEFT && k != VV_RIGHT && k != VV_HOME && k != VV_END) return false;
    size_t at = 0;
    while (at < r->count && !vivid_key_focused(ui, r->keys[at])) at++;
    if (at == r->count) return false;
    const bool back = k == VV_LEFT || k == VV_END;
    if (k == VV_HOME) at = r->count - 1;
    if (k == VV_END) at = 0;
    for (size_t tries = 0; tries < r->count; ++tries) {
        at = back ? (at ? at : r->count) - 1 : (at + 1) % r->count;
        const VividId id = vv_lookup(ui, r->keys[at]);
        if (!id || !vv_focusable(&ui->nodes[id])) continue;
        vv_focus(ui, id, true);
        break;
    }
    return true;
}

#include "../internal.h"

static const double patience = 1;

static bool is_lone(VividKeyboardKey key) { return key >= VV_SHIFT_KEY && key <= VV_FUNCTION_KEY; }

bool vv_refused(const Vivid *ui, unsigned action) {
    for (unsigned i = 0; i < ui->refused.count; ++i) if (ui->refused.actions[i] == action) return true;
    return false;
}

static bool offer(Vivid *ui, const VvPress *keys, unsigned count) {
    enum { MOST = sizeof(ui->refused.actions) / sizeof(*ui->refused.actions) };
    VvOffer offers[VV_OFFERS];
    const VvScopes at = vv_scopes(ui, vv_lookup(ui, ui->focus));
    const unsigned n = vv_offers(ui, &at, keys, count, offers);
    for (unsigned i = 0; i < n; ++i) {
        if (vv_refused(ui, offers[i].action)) continue;
        if (vivid_invoke_with(ui, offers[i].action, offers[i].argument)) {
            vv_watch(ui, VV_KEY_AFTER, &keys[count - 1], offers[i].action);
            return true;
        }
        if (ui->refused.count < MOST) ui->refused.actions[ui->refused.count++] = offers[i].action;
    }
    return false;
}

static void replay(Vivid *ui, const VvPress *key) {
    if (is_lone(key->key)) return;
    if (!vv_key(ui, key) && key->text[0]) vivid_text(ui, key->text);
    vv_watch(ui, VV_KEY_AFTER, key, 0);
}

static void tell(Vivid *ui) {
    if (!ui->waiting.count && !ui->waiting.told) return;
    ui->waiting.told = ui->waiting.count;
    ui->dirty = true;
    vv_app_later(ui, (VividEvent){.kind = VV_WAITING, .text = vivid_waiting(ui), .index = ui->waiting.count});
}

static bool waits(const Vivid *ui, const VvPress *keys, unsigned count) {
    const VvScopes at = vv_scopes(ui, vv_lookup(ui, ui->focus));
    return !(at.types && keys[count - 1].stays) && vv_continues(ui, &at, keys, count);
}

static bool run(Vivid *ui, VvPress *keys, unsigned count, bool finish) {
    while (count) {
        if (!finish && waits(ui, keys, count)) {
            memcpy(ui->waiting.keys, keys, count * sizeof(*keys));
            ui->waiting.count = count;
            ui->waiting.since = vv_clock(ui);
            tell(ui);
            return true;
        }
        tell(ui);
        unsigned used = count;
        while (used && !offer(ui, keys, used)) used--;
        if (used == count) return true;
        if (!used && count == 1 && !finish) return false;
        if (!used) { replay(ui, keys); used = 1; }
        count -= used;
        memmove(keys, keys + used, count * sizeof(*keys));
    }
    return true;
}

static unsigned take(Vivid *ui, VvPress *out) {
    const unsigned count = ui->waiting.count;
    memcpy(out, ui->waiting.keys, count * sizeof(*out));
    ui->waiting.count = 0;
    return count;
}

static void chord_drop(Vivid *ui) {
    if (!ui->waiting.count) return;
    ui->waiting.count = 0;
    tell(ui);
}

void vv_chord_flush(Vivid *ui) {
    VvPress keys[VV_CHORD];
    if (!ui->waiting.count) return;
    if (ui->settling || ui->building) { chord_drop(ui); return; }
    const unsigned count = take(ui, keys);
    ui->refused.count = 0;
    run(ui, keys, count, true);
}

void vv_chord_poll(Vivid *ui, double now) {
    if (ui->waiting.count && now - ui->waiting.since >= patience) vv_chord_flush(ui);
}

bool vv_shortcut(Vivid *ui, const VvPress *key) {
    VvPress keys[VV_CHORD];
    vv_chord_poll(ui, vv_clock(ui));
    ui->refused.count = 0;
    if (!ui->hub->binding_count && !ui->waiting.count) return false;
    const VvPress *last = ui->waiting.count ? &ui->waiting.keys[ui->waiting.count - 1] : NULL;
    if (last && key->repeat && !key->text[0] && last->key == key->key && last->modifiers == key->modifiers)
        return true;
    const unsigned before = take(ui, keys);
    keys[before] = *key;
    return run(ui, keys, before + 1, false);
}

static bool single(unsigned bits) { return bits && !(bits & (bits - 1)); }

static VividKeyboardKey named(unsigned bit) {
    return bit == VV_SHIFT ? VV_SHIFT_KEY : bit == VV_CONTROL ? VV_CONTROL_KEY : bit == VV_ALT ? VV_ALT_KEY :
           bit == VV_SUPER ? VV_SUPER_KEY : VV_FUNCTION_KEY;
}

static bool known(const Vivid *ui, const VvPress *key) {
    const VvScopes at = vv_scopes(ui, vv_lookup(ui, ui->focus));
    VvPress keys[VV_CHORD];
    VvOffer offers[VV_OFFERS];
    const unsigned count = ui->waiting.count;
    memcpy(keys, ui->waiting.keys, count * sizeof(*keys));
    keys[count] = *key;
    return vv_continues(ui, &at, keys, count + 1) || vv_offers(ui, &at, keys, count + 1, offers) ||
           (count && (vv_continues(ui, &at, key, 1) || vv_offers(ui, &at, key, 1, offers)));
}

bool vv_tap(Vivid *ui, VividKeyboardKey key) {
    const VvPress press = {.key = key};
    return ui->frame && ui->hub->binding_count && known(ui, &press) && vv_shortcut(ui, &press);
}

bool vv_lone(Vivid *ui, unsigned modifiers) {
    const unsigned held = modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER | VV_FUNCTION),
        before = ui->lone.held;
    ui->lone.held = held;
    if (held) {
        if (!before) ui->lone.used = false;
        if (!single(held)) ui->lone.used = true;
        return false;
    }
    return before && !ui->lone.used && vv_tap(ui, named(before));
}

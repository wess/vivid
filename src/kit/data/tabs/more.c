#include "tabs.h"
#include "../../overlay/items.h"

static bool pick(Vivid *ui, const VividEvent *e, void *context) {
    const VvTabs *s = context;
    if (e->kind != VV_INVOKE || !e->action || e->action > s->count) return false;
    if ((int64_t)e->action - 1 != s->active) vv_tabs_send(ui, s, VV_CHANGE, e->action - 1, 0);
    vivid_reveal(ui, s->tabs[e->action - 1]);
    return true;
}

static bool toggle(Vivid *ui, const VividEvent *e, void *context) {
    const VividKey *key = context;
    VvMenuState *menu = vv_menu_state(ui, *key);
    if (e->kind != VV_PRESS || !menu) return false;
    if (menu->open) menu->open = false;
    else vv_menu_open(menu);
    ui->dirty = true;
    return true;
}

void vv_tabs_more(Vivid *ui, VividId parent, const VvTabs *s, const VividTab *tabs,
                  VividScale size, float side) {
    const VividKey key = vivid_subkey(s->wire.key, "more");
    VvMenuState *menu = vv_menu_state(ui, key);
    VividMenuItem *items = vv_alloc(&ui->arena, s->count * sizeof(*items));
    if (!menu || !items) return;
    for (size_t i = 0; i < s->count; ++i)
        items[i] = (VividMenuItem){.label = s->items[i].label ? s->items[i].label : "Untitled",
            .action = (unsigned)i + 1, .icon = tabs[i].icon, .disabled = tabs[i].disabled,
            .checked = (int64_t)i == s->active};
    vv_tabs_button(ui, parent, key, "chevron-down", "All tabs", side, (VividNode){.handler = toggle,
        .context = vivid_copy(ui, &key, sizeof(key))});
    vv_menu_panels(ui, parent, menu, (VvMenuPanel){.wire = {.key = key, .on = pick,
        .context = (void *)(uintptr_t)s}, .items = items, .count = s->count, .size = size, .anchor_to = key,
        .anchor = VV_BELOW_END, .gap = 4});
}

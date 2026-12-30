#include "input.h"
#include "../overlay/items.h"

static VividKey own(VividKey key) { return vivid_subkey(key, "edit"); }

bool vv_editmenu_shown(Vivid *ui, VividKey key) {
    const VvMenuState *s = vv_menu_state(ui, own(key));
    return s && s->open;
}

void vv_editmenu_open(Vivid *ui, VividKey key, VividPoint at) {
    VvMenuState *s = vv_menu_state(ui, own(key));
    if (!s) return;
    vv_focus(ui, vv_lookup(ui, key), false);
    vv_menu_open(s);
    s->point = at;
    ui->dirty = true;
}

void vv_editmenu(Vivid *ui, VividId parent, VividKey key, VvEdits can) {
    const VividMenuItem items[] = {
        {"Cut", .system = VV_MENU_CUT, .icon = "scissors", .disabled = !can.cut},
        {"Copy", .system = VV_MENU_COPY, .icon = "copy", .disabled = !can.copy},
        {"Paste", .system = VV_MENU_PASTE, .icon = "clipboard-paste", .disabled = !can.paste},
        {0},
        {"Select all", .system = VV_MENU_SELECT_ALL, .icon = "text-select", .disabled = !can.all},
    };
    vv_menu_panels(ui, parent, vv_menu_state(ui, own(key)), (VvMenuPanel){
        .wire = {.key = own(key)}, .items = items, .count = sizeof(items) / sizeof(*items),
            .anchor = VV_AT_POINT});
}

bool vv_pastes(const VividEvent *e) {
    if (e->kind != VV_KEY_DOWN) return false;
    const unsigned held = e->modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER);
    return (e->keyboard == 'v' && (held & ~(unsigned)VV_SHIFT) == VV_COMMAND) ||
           (e->keyboard == VV_INSERT && held == VV_SHIFT);
}

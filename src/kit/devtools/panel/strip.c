#include "../devtools.h"

typedef struct { uint64_t serial; VividKey key; unsigned count, at; VvRun run; } Strip;

static bool moved(Vivid *ui, const VividEvent *e, void *context) {
    const Strip s = *(const Strip *)context;
    VvPanel *p = vv_dev_panel_find(ui, s.serial);
    unsigned to = (unsigned)e->index;
    if (!p) return false;
    if (e->kind == VV_KEY_DOWN && !(e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER | VV_SHIFT))) {
        switch (e->keyboard) {
            case VV_LEFT: to = to ? to - 1 : s.count - 1; break;
            case VV_RIGHT: to = to + 1 < s.count ? to + 1 : 0; break;
            case VV_HOME: to = 0; break;
            case VV_END: to = s.count - 1; break;
            default: return false;
        }
        vivid_focus_key(ui, vivid_indexkey(s.key, to + 1));
    } else if (e->kind != VV_PRESS) {
        return false;
    }
    s.run(ui, p, to);
    return true;
}

void vv_dev_strip(Vivid *ui, VividId parent, const VvPanel *p, const char *label, const VvChoice *choices,
                  unsigned count, unsigned at, bool tabs, VvRun run) {
    const VvInk *ink = &p->ink;
    const Strip s = {p->serial, vv_dev_key(p, label, 0), count, at, run};
    const Strip *kept = vivid_copy(ui, &s, sizeof(s));
    const VividId row = VV_NODE(ui, parent, .role = VV_TAB_LIST, .label = label, .flow = VV_ROW,
        .align = VV_CENTER, .gap = tabs ? 1 : 3, .rigid = true);
    for (unsigned i = 0; i < count && kept; ++i) {
        const VividKey key = vivid_indexkey(s.key, i + 1);
        const bool on = i == at, over = vivid_key_hovered(ui, key);
        const VividColor text = on ? tabs ? ink->text : ink->on_selected : ink->dim;
        const VividId id = VV_NODE(ui, row, .role = VV_TAB_ITEM, .label = choices[i].label, .id = key,
            .index = i, .checked = on, .flow = VV_ROW, .align = VV_CENTER, .gap = 4, .height = tabs ? 24 : 18,
            .pad = {0, tabs ? 8 : 7, 0, tabs ? 8 : 7}, .radius = tabs ? 4 : 9,
            .fill = on ? tabs ? ink->active : ink->selected : over ? ink->hover : (VividColor){0},
            .focusable = true, .tab_index = on ? 0 : -1, .ring = ink->accent, .rigid = true, .handler = moved,
            .context = (void *)(uintptr_t)kept);
        if (id == VV_NONE) return;
        if (choices[i].icon) vv_icon(ui, id, choices[i].icon, 12, text);
        vivid_node(ui, id, vv_dev_words(p, choices[i].label, text));
    }
}

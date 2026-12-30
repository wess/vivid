#include "../kit.h"
#include <vivid/kit/settings.h>

VividId vivid_settingssection(Vivid *ui, VividId parent, VividSettingsSection p) {
    const VividTheme *t = vivid_theme(ui);
    VividNode n = {.align = VV_STRETCH, .gap = t->spacing[0], .pad = {18, 0, 0, 0}, .label = p.title};
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, p.title);
    VV_PLACE(n, p);
    const VividId box = vivid_node(ui, parent, n);
    if (p.title) {
        VividNode title = vv_line(t, p.title, t->text_size[2], t->text);
        title.role = VV_HEADING;
        title.weight = 600;
        title.wrap = true;
        vivid_node(ui, box, title);
    }
    if (p.note) vivid_label(ui, box, (VividLabel){.text = p.note, .size = VV_SM, .dimmed = true});
    if (!p.no_rule && (p.title || p.note))
        VV_NODE(ui, box, .role = VV_SEPARATOR, .height = 1, .rigid = true, .fill = t->border);
    return box;
}

VividId vivid_settingsrow(Vivid *ui, VividId parent, VividSettingsRow p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "row");
    VividNode n = {.id = key, .flow = VV_ROW, .align = VV_CENTER, .gap = 16, .pad = {12, 0, 12, 0},
        .outline = t->border, .borders = {0, 0, !p.no_divider, 0}};
    VV_PLACE(n, p);
    const VividId row = vivid_node(ui, parent, n);
    const VividId words = VV_NODE(ui, row, .width = VV_FILL, .gap = 2);
    const VividId name = VV_NODE(ui, words, .flow = VV_ROW, .align = VV_CENTER, .gap = 6, .min_height = 24);
    vivid_label(ui, name, (VividLabel){.text = p.label ? p.label : "", .size = VV_SM});
    if (p.modified && (p.action || p.on))
        vivid_actionicon(ui, name, (VividActionIcon){.icon = "rotate-ccw",
            .label = vivid_format(ui, "Reset %s", p.label ? p.label : ""), .id = vivid_subkey(key, "reset"),
            .size = VV_XS, .action = p.action, .index = p.index, .on = p.on, .context = p.context,
            .disabled = p.disabled});
    else if (p.modified)
        VV_NODE(ui, name, .role = VV_IMAGE, .label = "Changed", .width = 5, .height = 5, .radius = 2.5f,
            .rigid = true, .fill = t->primary);
    if (p.note) vivid_label(ui, words, (VividLabel){.text = p.note, .size = VV_XS, .dimmed = true});
    return VV_NODE(ui, row, .label = p.label, .flow = VV_ROW, .align = VV_CENTER, .gap = 8, .rigid = true);
}

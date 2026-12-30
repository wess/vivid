#include "surface.h"

typedef struct { VvWire wire; bool collapsed; } Toggle;

static bool toggle(Vivid *ui, const VividEvent *e, void *context) {
    const Toggle *t = context;
    if (e->kind != VV_PRESS) return false;
    vv_send(ui, &t->wire, (VividEvent){.kind = VV_CHANGE, .value = t->collapsed});
    return true;
}

static void icon_slot(Vivid *ui, VividId row, VividKey key) {
    VV_NODE(ui, row, .id = vivid_subkey(key, "icon"), .flow = VV_ROW, .align = VV_CENTER,
        .rigid = true, .absolute = true);
}

static void heading(Vivid *ui, VividId header, VividPanel p, VividKey key) {
    const VividTheme *t = vivid_theme(ui);
    const VividId left = VV_NODE(ui, header, .flow = VV_ROW, .align = VV_CENTER, .gap = 10, .width = VV_FILL);
    if (p.collapsible) {
        const Toggle made = {VV_WIRE(key, p), p.collapsed};
        vivid_actionicon(ui, left, (VividActionIcon){.icon = p.collapsed ? "chevron-right" : "chevron-down",
            .label = p.collapsed ? "Expand" : "Collapse", .id = vivid_subkey(key, "toggle"), .size = VV_SM,
            .disabled = p.disabled, .on = toggle, .context = vivid_copy(ui, &made, sizeof(made))});
    }
    vv_icon(ui, left, p.icon, 20, t->text);
    icon_slot(ui, left, key);
    const VividId words = VV_NODE(ui, left, .gap = 2, .width = VV_FILL);
    if (p.title) {
        VividNode title = vv_line(t, p.title, t->text_size[2], t->text);
        title.role = VV_HEADING;
        title.weight = 600;
        title.wrap = true;
        vivid_node(ui, words, title);
    }
    if (p.note) vivid_label(ui, words, (VividLabel){.text = p.note, .size = VV_SM, .dimmed = true});
}

VividId vivid_panel(Vivid *ui, VividId parent, VividPanel p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.title ? p.title : "panel");
    const float pad = vv_space(t, p.padding, VV_LG);
    const bool headed = p.title || p.note || p.icon || p.collapsible, open = !(p.collapsible && p.collapsed);
    VividNode n = {.id = key, .label = p.title, .fill = t->surface, .border = !p.no_border,
        .outline = t->border, .radius = vv_corner(t, p.radius ? p.radius : VV_MD), .align = VV_STRETCH};
    vv_raise(t, &n, p.shadow ? p.shadow : VV_SM);
    VV_PLACE(n, p);
    const VividId box = vivid_node(ui, parent, n);
    VividNode top = {.id = vivid_subkey(key, "header"), .flow = VV_ROW, .align = VV_CENTER,
        .outline = t->border, .gap = pad};
    if (headed) top.pad = (VividEdges){pad * 0.75f, pad, pad * 0.75f, pad};
    const VividId header = vivid_node(ui, box, top);
    if (headed) heading(ui, header, p, key);
    else icon_slot(ui, VV_NODE(ui, header, .flow = VV_ROW, .width = VV_FILL), key);
    VV_NODE(ui, header, .id = vivid_subkey(key, "actions"), .flow = VV_ROW, .align = VV_CENTER,
        .rigid = true, .gap = pad);
    float shown = 1;
    const VividId inner = p.collapsible ? vv_opening(ui, box, key, (VvOpening){.open = open, .shown = &shown},
        (VividNode){.align = VV_STRETCH}) : VV_NODE(ui, box, .align = VV_STRETCH, .height = p.height != 0 ||
        p.min_height > 0 ? VV_FILL : 0);
    if (headed && shown > 0) ui->nodes[header].desc.borders.bottom = 1;
    const VividId body = VV_NODE(ui, inner, .id = vivid_subkey(key, "body"), .padding = pad,
        .align = VV_STRETCH, .gap = vv_space(t, p.gap, VV_SM), .height = p.collapsible ||
        !(p.height != 0 || p.min_height > 0) ? 0 : VV_FILL);
    VV_NODE(ui, inner, .id = vivid_subkey(key, "footer"), .flow = VV_ROW, .align = VV_CENTER,
        .rigid = true, .gap = pad);
    return body;
}

static void fill_header(Vivid *ui, VividId id, float pad) {
    ui->nodes[id].desc.pad = (VividEdges){pad * 0.75f, pad, pad * 0.75f, pad};
}

static VividId part(Vivid *ui, VividId parent, VividPanelPart p, const char *name, bool footer) {
    const VividTheme *t = vivid_theme(ui);
    const VividId id = vv_slot(ui, parent, name);
    if (!id) return VV_NONE;
    const VividId owner = ui->nodes[id].parent;
    VividNode *slot = &ui->nodes[id].desc;
    const float pad = slot->gap;
    VV_PLACE(*slot, p);
    slot->gap = p.gap > 0 ? p.gap : 8;
    if (footer) {
        slot->pad = (VividEdges){pad * 0.75f, pad, pad * 0.75f, pad};
        slot->borders.top = 1;
        slot->outline = t->border;
    } else fill_header(ui, owner, pad);
    return id;
}

VividId vivid_panelicon(Vivid *ui, VividId parent, VividPanelPart p) {
    const VividId id = vv_slot(ui, parent, "icon");
    if (!id) return VV_NONE;
    VividNode *slot = &ui->nodes[id].desc;
    slot->absolute = false;
    slot->gap = p.gap > 0 ? p.gap : 8;
    VV_PLACE(*slot, p);
    const VividId header = ui->nodes[ui->nodes[id].parent].parent;
    fill_header(ui, header, ui->nodes[header].desc.gap);
    return id;
}

VividId vivid_panelactions(Vivid *ui, VividId parent, VividPanelPart p) {
    return part(ui, parent, p, "actions", false);
}

VividId vivid_panelfooter(Vivid *ui, VividId parent, VividPanelPart p) {
    return part(ui, parent, p, "footer", true);
}

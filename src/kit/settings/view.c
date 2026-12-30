#include "../choice/choice.h"
#include "../overlay/match.h"
#include "../surface/surface.h"
#include <vivid/kit/settings.h>

bool vivid_settings_match(const char *query, const char *text) {
    return !query || vv_matches(query, &text, 1);
}

static void page(Vivid *ui, VividId list, const VvGroup *g, size_t i) {
    const VividTheme *t = vivid_theme(ui);
    const VividOption *o = &g->options[i];
    const bool here = vv_choice_on(g, i), dim = g->wire.disabled || o->disabled;
    VividNode n = vv_choice_node(g, i, VV_TAB_ITEM);
    const VvSurface s = vv_surface(t, t->primary, VV_FILLED);
    const VividColor ink = here ? s.ink : t->text;
    n.flow = VV_ROW;
    n.align = VV_CENTER;
    n.gap = 8;
    n.height = 30;
    n.rigid = true;
    n.pad = (VividEdges){0, 8, 0, 8};
    n.radius = t->radius[1];
    n.fill = here ? s.fill : !dim && vivid_key_hovered(ui, n.id) ? vivid_alpha(t->text, 0.07f) :
        (VividColor){0};
    n.ring = t->primary;
    n.fade = dim ? 0.5f : 0;
    const VividId id = vivid_node(ui, list, n);
    vv_icon(ui, id, o->icon, 14, here ? s.ink : t->dimmed);
    VividNode label = vv_line(t, o->label, t->text_size[1], ink);
    label.ellipsis = true;
    label.width = VV_FILL;
    vivid_node(ui, id, label);
}

static void sidebar(Vivid *ui, VividId view, VividKey key, const VividSettingsView *p) {
    const VividTheme *t = vivid_theme(ui);
    VvWire wire = VV_WIRE(key, *p);
    wire.index = 0;
    const VvGroup *g = vv_choice_group(ui, (VvGroup){.wire = wire, .options = p->pages,
        .count = p->count, .selected = p->page});
    const VividId bar = VV_NODE(ui, view, .width = p->sidebar > 0 ? p->sidebar : 190, .rigid = true,
        .align = VV_STRETCH, .padding = 8, .gap = 8, .fill = p->plain ? t->body : t->hover,
        .outline = t->border, .borders = {0, 1, 0, 0});
    if (p->search) {
        const VividKey field = vivid_subkey(key, "search");
        vivid_textinput(ui, bar, (VividTextInput){.id = field, .value = p->query,
            .placeholder = "Search settings", .icon = "search", .size = VV_XS, .clearable = true,
            .action = p->search, .index = p->index, .on = p->on, .context = p->context});
        for (VividId id = bar + 1; id <= ui->count; ++id)
            if (ui->nodes[id].key == field) ui->nodes[id].desc.label = "Search settings";
    }
    const VividId list = vivid_scrollarea(ui, bar, (VividScrollArea){.id = vivid_subkey(key, "pages"),
        .height = VV_FILL, .bars = VV_BARS_ACTIVE});
    const VividId tabs = VV_NODE(ui, list, .role = VV_TAB_LIST, .label = p->label ? p->label : "Pages",
        .gap = 2, .align = VV_STRETCH);
    for (size_t i = 0; g && i < g->count; ++i) {
        const char *group = g->options[i].group;
        if (group && *group && (!i || !g->options[i - 1].group || strcmp(group, g->options[i - 1].group)))
            vv_heading(ui, tabs, group);
        page(ui, tabs, g, i);
    }
}

VividId vivid_settingsview(Vivid *ui, VividId parent, VividSettingsView p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "settings");
    VividNode n = {.id = key, .label = p.label, .flow = VV_ROW, .width = VV_FILL, .height = VV_FILL,
        .align = VV_STRETCH, .fill = t->body};
    VV_PLACE(n, p);
    const VividId view = vivid_node(ui, parent, n);
    sidebar(ui, view, key, &p);
    const VividId side = VV_NODE(ui, view, .width = VV_FILL, .align = VV_STRETCH);
    const VividId area = vivid_scrollarea(ui, side, (VividScrollArea){.height = VV_FILL,
        .bars = VV_BARS_ACTIVE,
        .id = vivid_indexkey(vivid_subkey(key, "page"), (uint64_t)(p.page < 0 ? 0 : p.page))});
    VV_NODE(ui, side, .id = vivid_subkey(key, "footer"), .flow = VV_ROW, .align = VV_CENTER, .rigid = true);
    return VV_NODE(ui, area, .align = VV_STRETCH, .rigid = true, .pad = {0, 24, 24, 24});
}

VividId vivid_settingsfooter(Vivid *ui, VividId parent, VividSettingsFooter p) {
    const VividTheme *t = vivid_theme(ui);
    const VividId id = vv_slot(ui, parent, "footer");
    if (!id) return VV_NONE;
    VividNode *slot = &ui->nodes[id].desc;
    slot->pad = (VividEdges){10, 24, 10, 24};
    slot->gap = vv_space(t, p.gap, VV_SM);
    slot->justify = p.justify;
    slot->borders.top = 1;
    slot->outline = t->border;
    VV_PLACE(*slot, p);
    return id;
}

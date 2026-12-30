#include "../choice/choice.h"
#include "../theme/theme.h"
#include <vivid/kit/settings.h>

typedef struct { VvWire wire; VividThemes *themes; bool system; } Picker;

static const char *choice(Vivid *ui, const Picker *p, int64_t i) {
    if (p->system && i-- == 0) return "system";
    const VividTheme *t = i < 0 ? NULL : vivid_themes_at(p->themes, (size_t)i);
    return t ? vivid_format(ui, "theme:%s", t->id) : NULL;
}

static bool pick(Vivid *ui, const VividEvent *e, void *context) {
    const Picker *p = context;
    const char *next = e->kind == VV_CHANGE ? choice(ui, p, e->index) : NULL;
    if (!next || !vivid_themes_choose(ui, p->themes, next)) return true;
    vv_send(ui, &p->wire, (VividEvent){.kind = VV_CHANGE, .text = next, .index = e->index});
    return true;
}

static void swatch(Vivid *ui, VividId box, const VividTheme *of, float height, float radius) {
    const VividId id = VV_NODE(ui, box, .width = VV_FILL, .height = height, .padding = 4, .gap = 3,
        .justify = VV_ALIGN_END, .radius = radius, .border = 1, .outline = of->border,
        .fill = of->body, .rigid = true);
    const bool flat = !memcmp(&of->surface, &of->body, sizeof(of->body));
    VV_NODE(ui, id, .width = VV_FILL, .height = 4, .radius = 2, .fill = flat ? of->border : of->surface);
    VV_NODE(ui, id, .width = height * 0.6f, .height = 4, .radius = 2, .fill = of->primary);
}

static void offer(Vivid *ui, VividId list, const VvGroup *g, size_t i, const Picker *p, bool grid) {
    const VividTheme *t = vivid_theme(ui);
    const bool here = vv_choice_on(g, i), system = p->system && !i;
    const float radius = vv_corner(t, VV_SCALE_AUTO), height = grid ? 54 : 28;
    VividNode n = vv_choice_node(g, i, VV_RADIO);
    const bool hot = vivid_key_hovered(ui, n.id);
    n.radius = radius;
    n.rigid = true;
    n.fade = g->wire.disabled ? 0.5f : 0;
    n.fill = here ? vv_soft(t, t->primary) : hot ? t->hover : grid ? t->surface : (VividColor){0};
    if (grid) {
        n.width = 132;
        n.padding = 8;
        n.gap = 6;
        n.border = 1;
        n.outline = here ? t->primary : t->border;
    } else {
        n.flow = VV_ROW;
        n.align = VV_CENTER;
        n.gap = 10;
        n.height = 40;
        n.pad = (VividEdges){0, 8, 0, 8};
    }
    const VividId id = vivid_node(ui, list, n);
    const VividId picture = VV_NODE(ui, id, .flow = VV_ROW, .gap = 3, .width = grid ? VV_FILL : 46,
        .rigid = !grid, .hit = VV_HIT_NONE);
    if (system) {
        swatch(ui, picture, vivid_themes_find(p->themes, p->themes->light), height, radius);
        swatch(ui, picture, vivid_themes_find(p->themes, p->themes->dark), height, radius);
    } else swatch(ui, picture, vivid_themes_at(p->themes, i - p->system), height, radius);
    VividNode name = vv_line(t, g->options[i].label, grid ? t->text_size[0] : t->text_size[1], t->text);
    name.width = VV_FILL;
    name.ellipsis = true;
    name.weight = grid && here ? 600 : 0;
    vivid_node(ui, id, name);
    if (!grid && here) vv_icon(ui, id, "check", 16, t->primary);
}

VividId vivid_themepicker(Vivid *ui, VividId parent, VividThemePicker p) {
    const size_t themes = p.themes ? vivid_themes_count(p.themes) : 0;
    if (!themes) return VV_NONE;
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "themes");
    Picker made = {VV_WIRE(key, p), p.themes, !p.no_system && vivid_themes_find(p.themes, p.themes->light) &&
                                              vivid_themes_find(p.themes, p.themes->dark)};
    made.wire.index = 0;
    const Picker *kept = vivid_copy(ui, &made, sizeof(made));
    const size_t count = themes + made.system;
    VividOption *options = kept ? vv_alloc(&ui->arena, count * sizeof(*options)) : NULL;
    if (!options) return VV_NONE;
    const char *chosen = vivid_themes_choice(p.themes);
    int64_t selected = made.system && !strcmp(chosen, "system") ? 0 : VV_NO_OPTION;
    for (size_t i = 0; i < count; ++i) {
        const VividTheme *at = made.system && !i ? NULL : vivid_themes_at(p.themes, i - made.system);
        options[i] = (VividOption){.label = at ? *at->name ? at->name : at->id : "System"};
        if (at && !strncmp(chosen, "theme:", 6) && !strcmp(chosen + 6, at->id)) selected = (int64_t)i;
    }
    const VvGroup *g = vv_choice_group(ui, (VvGroup){.wire = {.key = key, .on = pick,
        .context = (void *)(uintptr_t)kept, .disabled = p.disabled}, .options = options, .count = count,
        .selected = selected});
    VividNode n = {.id = key, .label = p.label ? p.label : "Theme", .flow = p.grid ? VV_ROW : VV_COLUMN,
        .wrap = p.grid, .gap = t->spacing[0], .align = p.grid ? VV_START : VV_STRETCH};
    VV_PLACE(n, p);
    const VividId list = vivid_node(ui, parent, n);
    for (size_t i = 0; g && i < g->count; ++i) offer(ui, list, g, i, kept, p.grid);
    return list;
}

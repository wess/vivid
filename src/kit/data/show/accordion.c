#include "../data.h"

typedef struct { VividKey key; bool multiple, disabled; VividScale radius; } Group;
typedef struct { bool ready, given, open; } Section;
typedef struct { VvWire wire; VividKey group; } Press;

static VividKey *only(Vivid *ui, VividKey group) {
    return group ? vivid_state(ui, vivid_subkey(group, "only"), sizeof(VividKey), NULL) : NULL;
}

static Section *section(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "section"), sizeof(Section), NULL);
}

static bool step(Vivid *ui, VividId header, VividKeyboardKey k) {
    const VividId item = ui->nodes[header].parent, group = ui->nodes[item].parent;
    VividId first = 0, before = 0, after = 0, last = 0;
    bool passed = false;
    for (VividId i = ui->nodes[group].first; i; i = ui->nodes[i].next) {
        const VividId at = ui->nodes[i].first;
        if (i == item) { passed = true; continue; }
        if (!at || ui->nodes[at].desc.role != VV_BUTTON || !vv_focusable(&ui->nodes[at])) continue;
        if (!first) first = at;
        if (!passed) before = at;
        else if (!after) after = at;
        last = at;
    }
    const VividId to = k == VV_DOWN ? after : k == VV_UP ? before : k == VV_HOME ? first : last;
    if (to && !(k == VV_HOME && !before) && !(k == VV_END && !after)) vv_focus(ui, to, true);
    return true;
}

static bool press(Vivid *ui, const VividEvent *e, void *context) {
    const Press *p = context;
    const VividKeyboardKey k = e->keyboard;
    if (e->kind == VV_KEY_DOWN && !e->modifiers &&
        (k == VV_UP || k == VV_DOWN || k == VV_HOME || k == VV_END))
        return p->group ? step(ui, vv_lookup(ui, e->key), k) : false;
    Section *s = section(ui, p->wire.key);
    if (e->kind != VV_PRESS || !s) return false;
    s->open = !s->open;
    VividKey *one = only(ui, p->group);
    if (one && s->open) *one = p->wire.key;
    vv_send(ui, &p->wire, (VividEvent){.kind = VV_CHANGE, .value = s->open, .modifiers = e->modifiers});
    return true;
}

VividId vivid_accordion(Vivid *ui, VividId parent, VividAccordion p) {
    const VividKey key = VV_KEYED(ui, parent, p, "accordion");
    VividNode n = {.id = key, .width = VV_FILL, .align = VV_STRETCH,
        .gap = p.gap ? vv_space(vivid_theme(ui), p.gap, VV_XS) : 8};
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    const Group group = {key, p.multiple, p.disabled, p.radius};
    if (id == VV_NONE || (!p.multiple && !only(ui, key))) return id;
    vivid_provide(ui, id, "accordion", vivid_copy(ui, &group, sizeof(group)));
    return id;
}

VividId vivid_accordionitem(Vivid *ui, VividId parent, VividAccordionItem p) {
    const VividTheme *t = vivid_theme(ui);
    const Group *group = vivid_context(ui, parent, "accordion");
    const VividKey key = VV_KEYED(ui, parent, p, p.label);
    VividKey *one = group && !group->multiple ? only(ui, group->key) : NULL;
    Section *s = section(ui, key);
    if (!s) return VV_NONE;
    if (!s->ready || s->given != p.open) {
        s->open = p.open;
        if (one && p.open) *one = key;
    }
    s->ready = true;
    s->given = p.open;
    if (one && *one != key) s->open = false;
    p.disabled |= group && group->disabled;

    const float radius = vv_corner(t, group && group->radius ? group->radius : VV_SCALE_AUTO),
        inner = fmaxf(0, radius - 1);
    VividNode box = {.width = VV_FILL, .align = VV_STRETCH, .fill = t->surface, .border = 1,
        .outline = t->border, .radius = radius, .fade = p.disabled ? 0.45f : 0};
    VV_PLACE(box, p);
    const VividId item = vivid_node(ui, parent, box);
    Press made = {VV_WIRE(key, p), group ? group->key : 0};
    VividNode n = {.flow = VV_ROW, .align = VV_CENTER, .gap = 10, .pad = {12, 14, 12, 14}, .radius = inner,
                   .margin = {1, 1, 1, 1}, .role = VV_BUTTON, .label = p.label, .ring = t->primary};
    if (s->open) n.corners.bottom_left = n.corners.bottom_right = -inner;
    VV_CONTROL(n, key, p);
    n.action = 0;
    n.handler = press;
    n.context = vivid_copy(ui, &made, sizeof(made));
    n.checked = s->open;
    if (!p.disabled && vivid_key_hovered(ui, key)) n.fill = t->hover;
    const VividId header = vivid_node(ui, item, n);
    vv_icon(ui, header, p.icon, 18, t->dimmed);
    const VividId texts = VV_NODE(ui, header, .grow = 1, .gap = 2, .align = VV_STRETCH, .min_width = 0);
    VividNode label = vv_line(t, p.label, t->text_size[2], t->text),
        note = vv_line(t, p.note, t->text_size[0], t->dimmed);
    label.wrap = note.wrap = true;
    label.weight = 500;
    vivid_node(ui, texts, label);
    if (p.note) vivid_node(ui, texts, note);
    vv_icon(ui, header, s->open ? "chevron-down" : "chevron-right", 16, t->dimmed);
    if (!s->open) return VV_NONE;
    return VV_NODE(ui, item, .align = VV_STRETCH, .gap = 8, .pad = {4, 14, 12, 14}, .disabled = p.disabled);
}

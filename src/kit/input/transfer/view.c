#include "transfer.h"

static void drop(void *state) { free(((VvMarks *)state)->checked); }

VvMarks *vv_marks(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "marks"), sizeof(VvMarks), drop);
}

VividKey vv_side_key(const VvSide *s, const char *part) {
    return vivid_indexkey(vivid_subkey(s->of->wire.key, part), (uint64_t)s->side);
}

static VvMarks *marks(Vivid *ui, VividKey key, size_t count) {
    VvMarks *m = vv_marks(ui, key);
    if (!m || m->count == count) return m;
    free(m->checked);
    m->checked = count ? calloc(count, sizeof(*m->checked)) : NULL;
    m->count = m->checked ? count : 0;
    m->lists[0].at = m->lists[1].at = -1;
    return m;
}

static bool share(Vivid *ui, VvSide *s, const VvPicks *all, const VvMarks *m) {
    const VividChoices *chosen = &s->of->chosen;
    const size_t most = s->side ? chosen->count : all->total - chosen->count;
    VvPick *mine = vv_alloc(&ui->arena, (2 * most + 1) * sizeof(*mine));
    if (!mine) return false;
    for (size_t i = 0, j = 0; i < all->total; ++i) {
        const bool right = j < chosen->count && chosen->items[j] == (int64_t)i;
        j += right;
        if (right != (s->side == 1) || s->total == most) continue;
        mine[s->total++] = all->all[i];
        s->checked += i < m->count && m->checked[i];
    }
    s->picks = (VvPicks){.all = mine, .shown = mine, .total = s->total, .count = s->total};
    return true;
}

static bool checked(const void *context, int64_t index) {
    const VvMarks *m = ((const VvSide *)context)->marks;
    return (size_t)index < m->count && m->checked[index];
}

static const char *search(Vivid *ui, VividId parent, const VvSide *s, const char *title, VvMetrics m) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = vv_side_key(s, "search");
    const VividId row = VV_NODE(ui, parent, .flow = VV_ROW, .align = VV_CENTER, .height = m.height - 4,
        .rigid = true, .pad = {0, 4, 0, 10}, .borders = {0, 0, 1, 0}, .outline = t->border);
    vv_icon(ui, row, "search", m.text, vivid_key_focused(ui, key) ? t->primary : t->dimmed);
    const VividEditor *editor = vv_box(ui, row, &(VvWire){.key = key, .disabled = s->of->wire.disabled},
            (VvBox){.entry = {
        .label = vivid_format(ui, "Search %s", title), .placeholder = "Search",
            .text = m.text - 1, .pad = 8}});
    return editor ? vivid_editor_text(editor) : NULL;
}

static void pane(Vivid *ui, VividId parent, VvSide *s, VvMarks *m, const VividTransfer *p,
                 const char *title, float height) {
    const VividTheme *t = vivid_theme(ui);
    const VvMetrics metrics = vv_metrics(p->size);
    const VividKey list = vv_side_key(s, "list");
    const VividId id = VV_NODE(ui, parent, .width = VV_FLEX(1), .height = height,
        .radius = vv_corner(t, VV_SCALE_AUTO), .border = 1, .outline = t->border, .fill = t->surface,
        .clip = true, .align = VV_STRETCH);
    const VividId head = VV_NODE(ui, id, .flow = VV_ROW, .align = VV_CENTER, .gap = 6,
        .height = metrics.height - 4, .rigid = true, .pad = {0, 10, 0, 6},
        .borders = {0, 0, 1, 0}, .outline = t->border);
    vv_tool(ui, head, vv_side_key(s, "all"), (VvTool){.side = 22, .glyph = metrics.text + 1, .tab = true,
        .plain = true, .icon = !s->checked ? "square" : s->checked == s->total ? "square-check" :
        "square-minus", .label = vivid_format(ui, "Check all in %s", title), .disabled = p->disabled ||
        !s->total}, vv_side_all, s);
    VividNode name = vv_line(t, title, metrics.text - 1, t->dimmed);
    name.width = VV_FLEX(1);
    name.ellipsis = true;
    vivid_node(ui, head, name);
    vivid_node(ui, head, vv_line(t, s->checked ? vivid_format(ui, "%zu of %zu", s->checked, s->total) :
                                 vivid_format(ui, "%zu", s->total), t->text_size[0], t->dimmed));
    if (!p->no_search) vv_picks_match(ui, &s->picks, search(ui, id, s, title, metrics), 0);
    VvList *l = &m->lists[s->side];
    if (l->at >= (int64_t)s->picks.count) l->at = (int64_t)s->picks.count - 1;
    const bool focused = vivid_key_focused(ui, list);
    const VividId box = VV_NODE(ui, id, .role = VV_LIST, .label = title, .id = list, .height = VV_FLEX(1),
        .align = VV_STRETCH, .focusable = true, .disabled = p->disabled, .handler = vv_side_keys,
        .context = s, .ring = t->primary, .radius = 4);
    VvList shown = *l;
    if (!focused) shown.at = -1;
    vv_rows(ui, box, &(VvPopup){.key = list, .options = p->options, .picks = &s->picks, .list = &shown,
        .size = p->size, .boxes = true, .disabled = p->disabled,
        .empty = s->total ? "No matches" : "Nothing here", .checked = checked, .pick = vv_side_row,
        .context = s}, height);
    l->scroll = false;
}

VividId vivid_transfer(Vivid *ui, VividId parent, VividTransfer p) {
    const VvWire wire = VV_WIRE(VV_KEYED(ui, parent, p, p.label), p);
    if (!p.options) p.count = 0;
    VvMarks *m = marks(ui, wire.key, p.count);
    VvTransfer *c = vivid_copy(ui, &(VvTransfer){.wire = wire,
        .chosen = vv_set(ui, p.chosen, p.chosen_count, p.count)}, sizeof(*c));
    const VvPicks all = vv_picks(ui, p.options, p.count);
    if (!m || !c || (p.count && !all.total)) return VV_NONE;
    const float height = p.height > 0 ? fmaxf(p.no_search ? 80 : 120, p.height) : 200;
    VividNode box = {.fade = p.disabled ? 0.5f : 0, .disabled = p.disabled};
    VV_PLACE(box, p);
    box.height = 0;
    const VividId inner = vv_field(ui, parent, box, (VvField){.label = p.label});
    const VividId row = VV_NODE(ui, inner, .flow = VV_ROW, .gap = 10, .align = VV_CENTER);
    const char *titles[] = {p.left ? p.left : "Available", p.right ? p.right : "Chosen"};
    for (int side = 0; side < 2; ++side) {
        c->sides[side] = (VvSide){.of = c, .side = side, .marks = m};
        if (!share(ui, &c->sides[side], &all, m)) return inner;
    }
    pane(ui, row, &c->sides[0], m, &p, titles[0], height);
    const VividId middle = VV_NODE(ui, row, .gap = 6, .rigid = true);
    pane(ui, row, &c->sides[1], m, &p, titles[1], height);
    for (int side = 0; side < 2; ++side)
        vv_tool(ui, middle, vv_side_key(&c->sides[side], "move"),
            (VvTool){.icon = side ? "chevron-left" : "chevron-right",
            .label = vivid_format(ui, "Move to %s", titles[!side]), .side = 26, .glyph = 14, .framed = true,
            .tab = true, .disabled = p.disabled || !c->sides[side].checked, .faded = !p.disabled &&
            !c->sides[side].checked}, vv_side_move, &c->sides[side]);
    return inner;
}

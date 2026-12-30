#include "code.h"

enum { PAD_X = 10, PAD_Y = 8, SCAN = 1 << 19 };

static void drop(void *state) {
    VvCode *c = state;
    vv_states_free(&c->states);
    vv_find_free(&c->find);
}

static VvCode *state_of(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "code"), sizeof(VvCode), drop);
}

VividKey vv_code_scroll(VividKey key) { return vivid_subkey(key, "scroll"); }

bool vv_code_focused(Vivid *ui, const VvCode *c) { return vv_box_focused(ui, c->key); }

void vivid_code_find(Vivid *ui, VividKey key, bool replace) {
    VvCode *c = ui && key ? state_of(ui, key) : NULL;
    if (c && c->editor && c->finds) vv_find_open(ui, c, replace && !c->readonly);
}

static bool menu(Vivid *ui, const VvCode *c, const VividEvent *event) {
    const VividId id = vv_lookup(ui, c->key);
    if (!c->menu || !id) return false;
    VividEditor *e = c->editor;
    VividPoint at = {event->x, event->y};
    if (event->button == VV_SECONDARY) {
        const size_t head = vv_view_at(ui, id, event->x, event->y);
        if (head < vv_low(e->selection) || head > vv_high(e->selection)) vivid_editor_select(e, head, head);
    } else {
        const VividRect caret = vv_editor_caret(ui, id);
        at = (VividPoint){caret.x, caret.y + caret.h + 4};
    }
    vv_editmenu_open(ui, c->key, at);
    return true;
}

static bool handle(Vivid *ui, const VividEvent *event, void *context) {
    VvCode *c = context;
    VividEditor *e = c->editor;
    if (c->readonly) e->locked = true;
    switch (event->kind) {
        case VV_KEY_DOWN: {
            VividEvent own = *event;
            own.action = c->wire.action;
            if (c->wire.on && c->wire.on(ui, &own, c->wire.context)) return true;
            vv_states_run(&c->states, e, c->language, SCAN / 4);
            return vv_code_key(ui, c, event);
        }
        case VV_TEXT_INPUT: {
            const uint64_t revision = e->revision;
            vv_states_run(&c->states, e, c->language, SCAN / 4);
            c->leaving = false;
            c->hover = 0;
            if (!vv_code_type(c, event->text)) return false;
            vv_code_touch(ui, c, revision, true);
            return true;
        }
        case VV_MENU: return menu(ui, c, event);
        case VV_CHANGE:
            vv_send_text(ui, &c->wire, *event, e);
            return true;
        case VV_FOCUS:
            if (event->value > 0 || !vv_editmenu_shown(ui, c->key))
                vv_send_text(ui, &c->wire, (VividEvent){.kind = VV_FOCUS, .value = event->value,
                    .data = event->data}, e);
            return false;
        case VV_POINTER_DOWN:
            c->closer_count = 0;
            c->leaving = false;
            c->hover = 0;
            return false;
        case VV_POINTER_MOVE: case VV_WHEEL: case VV_HOVER:
            vv_problem_hover(ui, c, event);
            return false;
        default: return false;
    }
}

static bool below(Vivid *ui, const VividEvent *event, void *context) {
    VvCode *c = context;
    const VividId id = vv_lookup(ui, c->key);
    if (event->kind != VV_POINTER_DOWN || event->button != VV_PRIMARY || !id || event->target == c->key)
        return false;
    vv_focus(ui, id, false);
    vivid_editor_select(c->editor, c->editor->bytes, c->editor->bytes);
    vv_code_touch(ui, c, c->editor->revision, true);
    return true;
}

static void colors(Vivid *ui, VvCode *c, const VividCodeEditor *p) {
    const VividTheme *t = vivid_theme(ui);
    c->active = vv_unset(p->active) ? vivid_alpha(t->hover, 0.55f) : vivid_tone(ui, p->active);
    const VividColor fill = vv_unset(p->background) ? t->surface :
        vv_over(vivid_tone(ui, p->background), t->surface);
    const VividColor grounds[] = {fill, vv_over(c->active, fill)};
    vv_code_colors(ui, p->tokens, grounds, 2, c->colors);
    c->ink = vv_unset(p->ink) ? c->colors[VV_TOKEN_TEXT] : vivid_tone(ui, p->ink);
    c->colors[VV_TOKEN_TEXT] = c->ink;
    if (!p->tokens) c->colors[VV_TOKEN_NAME] = c->colors[VV_TOKEN_PUNCTUATION] = c->ink;
    c->gutter = vv_unset(p->gutter) ? vv_legible(t->dimmed, grounds, 2) : vivid_tone(ui, p->gutter);
    c->gutter_active = vv_unset(p->gutter_active) ? t->text : vivid_tone(ui, p->gutter_active);
    const VividColor yellow = t->palette[VV_HUE_YELLOW][t->dark ? 5 : 4],
        orange = t->palette[VV_HUE_ORANGE][5];
    c->match = vivid_alpha(yellow, t->dark ? 0.28f : 0.4f);
    c->match_now = vivid_alpha(orange, t->dark ? 0.55f : 0.5f);
    c->bracket = t->dimmed;
    const VividColor all[] = {t->danger, t->warning, t->info, t->dimmed};
    memcpy(c->severities, all, sizeof(all));
}

static float digit(Vivid *ui, float size) {
    const VividText text = {.text = "00000000", .size = size, .font = vv_mono(vivid_theme(ui))};
    return vivid_measure(ui, &text, -1).w / 8;
}

static void prepare(Vivid *ui, VvCode *c, const VividCodeEditor *p) {
    c->editor = p->editor;
    c->editor->options.multiline = true;
    c->language = (unsigned)p->language < VV_LANGUAGES ? p->language : VV_LANGUAGE_NONE;
    c->highlight = p->highlight;
    c->highlight_context = p->highlight_context;
    c->size = p->size > 0 && isfinite(p->size) ? vv_clamp(p->size, 6, 96) : 13;
    c->row = roundf(c->size * 1.5f);
    c->cell = digit(ui, c->size);
    c->tab = !p->tab ? 4 : p->tab > 16 ? 16 : p->tab;
    c->hard = p->hard_tabs;
    c->readonly = p->readonly || c->editor->options.readonly || p->disabled;
    c->pairs = !p->no_pairs;
    c->finds = !p->no_find;
    c->menu = !p->no_menu;
    c->marks = p->marks && p->mark_count && p->mark_count < SIZE_MAX / sizeof(*p->marks) ? vivid_copy(ui,
        p->marks, p->mark_count * sizeof(*p->marks)) : NULL;
    c->mark_count = c->marks ? p->mark_count : 0;
    colors(ui, c, p);
    vv_problems(ui, c, p->diagnostics, p->diagnostic_count);
    if (vv_states_run(&c->states, c->editor, c->language, SCAN)) vivid_animate(ui);
    const VividEditor *e = c->editor;
    if (c->pair_source == e->id && c->pair_revision == e->revision && c->pair_at == e->selection.head &&
            c->states.from >= c->states.lines) return;
    c->pair = e->selection.anchor == e->selection.head ? vv_bracket_pair(e, &c->states, e->selection.head) :
        (VvPair){0};
    c->pair_source = e->id;
    c->pair_revision = e->revision;
    c->pair_at = e->selection.head;
}

static VividId text(Vivid *ui, VividId parent, VvCode *c, const VividCodeEditor *p, bool wrap) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey scroll = vv_code_scroll(c->key);
    const VividId box = VV_NODE(ui, parent, .role = VV_SCROLL, .id = scroll, .keep_scroll = true,
        .scroll_both = !wrap, .width = VV_FLEX(1), .self = VV_SELF_STRETCH, .align = VV_STRETCH,
        .handler = below, .context = c);
    const VividId id = vivid_node(ui, box, (VividNode){
        .role = VV_TEXTBOX, .id = c->key, .label = p->label ? p->label : "Code", .editor = c->editor,
        .index = p->index, .placeholder = p->placeholder, .font = vv_mono(t), .font_size = c->size,
        .line_height = c->row / c->size, .ink = c->ink, .selection = vv_unset(p->selection) ? t->selection :
        vivid_tone(ui, p->selection), .pad = {PAD_Y, PAD_X, PAD_Y, PAD_X}, .grow = 1, .wrap = wrap,
        .no_ring = true, .disabled = p->disabled, .autofocus = p->autofocus, .paint = vv_code_under,
        .paint_context = c, .handler = handle, .context = c,
        .cursor = p->disabled ? VV_CURSOR_ARROW : VV_CURSOR_TEXT,
    });
    if (id == VV_NONE) return id;
    vv_view_dress(ui, id, (VvDress){.line = vv_code_look, .context = c, .version = c->tab, .flat = !wrap,
        .readonly = c->readonly, .no_caret = c->readonly, .caret = vv_unset(p->caret) ? t->primary :
        vivid_tone(ui, p->caret), .placeholder = vv_unset(p->placeholder_ink) ? t->dimmed :
        vivid_tone(ui, p->placeholder_ink)});
    return id;
}

VividId vivid_codeeditor(Vivid *ui, VividId parent, VividCodeEditor p) {
    if (!ui || !p.editor) return VV_NONE;
    if (!p.label) p.label = p.alt;
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "Code");
    VvCode *c = state_of(ui, key);
    if (!c) return VV_NONE;
    c->key = key;
    c->wire = VV_WIRE(key, p);
    prepare(ui, c, &p);
    const bool wrap = p.wrap != c->flipped, focused = vv_code_focused(ui, c);
    VividNode n = {.fill = vv_unset(p.background) ? t->surface : vivid_tone(ui, p.background),
        .align = VV_STRETCH, .clip = true, .fade = p.disabled ? 0.6f : 0,
        .min_height = p.rows ? (float)(p.rows < 1000 ? p.rows : 1000) * c->row + PAD_Y * 2 : 0};
    if (!p.bare) {
        n.border = 1;
        n.outline = focused ? t->primary : t->border;
        n.radius = vv_corner(t, VV_SCALE_AUTO);
    }
    VV_PLACE(n, p);
    const VividId frame = vivid_node(ui, parent, n);
    if (frame == VV_NONE) return frame;
    if (c->finds) vv_find_bar(ui, frame, c);
    const VividId body = VV_NODE(ui, frame, .flow = VV_ROW, .grow = 1, .align = VV_STRETCH, .clip = true);
    if (!p.no_numbers) vv_gutter(ui, body, c, vv_gutter_width(c));
    const VividId id = text(ui, body, c, &p, wrap);
    vv_problem_strip(ui, frame, c);
    vv_problem_popup(ui, frame, c);
    const VividEditor *e = c->editor;
    const bool some = e->selection.anchor != e->selection.head;
    if (c->menu && !p.disabled)
        vv_editmenu(ui, frame, key, (VvEdits){some && !c->readonly, some, !c->readonly, e->bytes > 0});
    return id;
}

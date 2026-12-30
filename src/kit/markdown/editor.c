#include "../input/input.h"
#include "writer.h"

enum { PAD_X = 16, PAD_Y = 12, SCAN = 1 << 19 };

static void drop(void *state) { vv_states_free(&((VvWriter *)state)->states); }

static bool menu(Vivid *ui, const VvWriter *w, const VividEvent *event) {
    const VividId id = vv_lookup(ui, w->key);
    if (!w->menu || !id) return false;
    VividEditor *e = w->editor;
    VividPoint at = {event->x, event->y};
    if (event->button == VV_SECONDARY) {
        const size_t head = vv_view_at(ui, id, event->x, event->y);
        if (head < vv_low(e->selection) || head > vv_high(e->selection)) vivid_editor_select(e, head, head);
    } else {
        const VividRect caret = vv_editor_caret(ui, id);
        at = (VividPoint){caret.x, caret.y + caret.h + 4};
    }
    vv_editmenu_open(ui, w->key, at);
    return true;
}

static bool press(Vivid *ui, VvWriter *w, const VividEvent *event) {
    VvAt place;
    w->leaving = w->holding = false;
    if (event->button != VV_PRIMARY || !vv_writer_at(ui, w, event->x, event->y, &place)) return false;
    const uint64_t revision = w->editor->revision;
    if (place.box && !w->readonly && vivid_markdown_task(w->editor, place.line)) {
        ui->dirty = true;
        vv_send_text(ui, &w->wire, (VividEvent){.kind = VV_CHANGE}, w->editor);
        return w->holding = w->editor->revision != revision;
    }
    if (!w->readonly && !(event->modifiers & VV_COMMAND)) return false;
    return w->holding = vv_writer_open(ui, w, &place);
}

static void hover(Vivid *ui, VvWriter *w, const VividEvent *event) {
    VvAt place;
    const bool inside = (event->kind != VV_HOVER || event->value > 0) &&
        vv_writer_at(ui, w, event->x, event->y, &place);
    const bool points = inside &&
        ((place.box && !w->readonly) || (place.link && (w->readonly || event->modifiers & VV_COMMAND)));
    if (points != w->points) ui->dirty = true;
    w->points = points;
}

static bool handle(Vivid *ui, const VividEvent *event, void *context) {
    VvWriter *w = context;
    VividEditor *e = w->editor;
    if (w->readonly) e->locked = true;
    vv_states_run(&w->states, e, VV_LANGUAGE_MARKDOWN, SCAN / 4);
    switch (event->kind) {
        case VV_KEY_DOWN: {
            VividEvent own = *event;
            own.action = w->wire.action;
            if (w->wire.on && w->wire.on(ui, &own, w->wire.context)) return true;
            return vv_writer_key(ui, w, event);
        }
        case VV_POINTER_DOWN: return press(ui, w, event);
        case VV_DRAG: return w->holding;
        case VV_POINTER_UP: {
            const bool held = w->holding;
            w->holding = false;
            return held;
        }
        case VV_POINTER_MOVE: case VV_HOVER: hover(ui, w, event); return false;
        case VV_MENU: return menu(ui, w, event);
        case VV_CHANGE:
            w->leaving = false;
            vv_send_text(ui, &w->wire, *event, e);
            return true;
        case VV_FOCUS:
            if (event->value > 0 || !vv_editmenu_shown(ui, w->key))
                vv_send_text(ui, &w->wire, (VividEvent){.kind = VV_FOCUS, .value = event->value,
                    .data = event->data}, e);
            return false;
        default: return false;
    }
}

static bool below(Vivid *ui, const VividEvent *event, void *context) {
    VvWriter *w = context;
    const VividId id = vv_lookup(ui, w->key);
    if (event->kind != VV_POINTER_DOWN || event->button != VV_PRIMARY || !id || event->target == w->key)
        return false;
    vv_focus(ui, id, false);
    vivid_editor_select(w->editor, w->editor->bytes, w->editor->bytes);
    vv_writer_touch(ui, w, w->editor->revision);
    return true;
}

static VividColor tone(const Vivid *ui, VividColor own, VividColor theme) {
    return vv_unset(own) ? theme : vivid_tone(ui, own);
}

static void prepare(Vivid *ui, VvWriter *w, const VividMarkdownEditor *p) {
    const VividTheme *t = vivid_theme(ui);
    w->editor = p->editor;
    w->editor->options.multiline = true;
    w->style = vv_mark_style(ui, p->size > 0 && isfinite(p->size) ? vv_clamp(p->size, 6, 96) : 15, p->color,
        tone(ui, p->ink, t->text));
    w->style.code = tone(ui, p->code, w->style.code);
    w->quote = vivid_alpha(w->style.accent, 0.55f);
    const VividColor fill = vivid_mix(tone(ui, p->background, t->surface),
        vivid_alpha(w->style.code, 1), w->style.code.a);
    vv_code_colors(ui, p->tokens, &fill, 1, w->colors);
    if (!p->tokens)
        w->colors[VV_TOKEN_TEXT] = w->colors[VV_TOKEN_NAME] = w->colors[VV_TOKEN_PUNCTUATION] = w->style.ink;
    w->tab = !p->tab ? 4 : p->tab > 16 ? 16 : p->tab;
    w->readonly = p->readonly || p->editor->options.readonly || p->disabled;
    w->menu = !p->no_menu;
    if (vv_states_run(&w->states, w->editor, VV_LANGUAGE_MARKDOWN, SCAN)) vivid_animate(ui);
}

static void refresh(Vivid *ui, VvWriter *w, VividId id) {
    const VividEditor *e = w->editor;
    VvView *v = vv_view(ui, id);
    const bool shows = !w->readonly && vv_box_focused(ui, w->key);
    const size_t first = vivid_editor_line_at(e, vv_low(e->selection)),
        last = vivid_editor_line_at(e, vv_high(e->selection));
    if (v && w->states.changed < w->states.changed_end)
        vv_view_forget(v, w->states.changed, w->states.changed_end - 1);
    w->states.changed = w->states.changed_end = 0;
    if (shows == w->shows && first == w->first && last == w->last) return;
    if (v && w->shows) vv_view_forget(v, w->first, w->last);
    if (v && shows) vv_view_forget(v, first, last);
    w->shows = shows;
    w->first = first;
    w->last = last;
}

VividId vivid_markdowneditor(Vivid *ui, VividId parent, VividMarkdownEditor p) {
    if (!ui || !p.editor) return VV_NONE;
    if (!p.label) p.label = p.alt;
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "Markdown"),
        scroll = vivid_subkey(key, "scroll");
    VvWriter *w = vivid_state(ui, vivid_subkey(key, "writer"), sizeof(*w), drop);
    if (!w) return VV_NONE;
    w->key = key;
    w->wire = VV_WIRE(key, p);
    prepare(ui, w, &p);
    const float em = w->style.em, line = roundf(em * 1.6f);
    VividNode n = {.fill = tone(ui, p.background, t->surface), .align = VV_STRETCH, .clip = true,
        .fade = p.disabled ? 0.6f : 0, .min_height = p.rows ? (float)(p.rows < 1000 ? p.rows : 1000) * line +
        PAD_Y * 2 : 0};
    if (!p.bare) {
        n.border = 1;
        n.outline = vv_box_focused(ui, key) ? t->primary : t->border;
        n.radius = vv_corner(t, VV_SCALE_AUTO);
    }
    VV_PLACE(n, p);
    const VividId frame = vivid_node(ui, parent, n);
    if (frame == VV_NONE) return frame;
    const VividId box = VV_NODE(ui, frame, .role = VV_SCROLL, .id = scroll, .keep_scroll = true, .grow = 1,
        .align = VV_STRETCH, .handler = below, .context = w);
    const VividId id = vivid_node(ui, box, (VividNode){
        .role = VV_TEXTBOX, .id = key, .label = p.label ? p.label : "Markdown", .editor = p.editor,
        .index = p.index, .placeholder = p.placeholder, .font = w->style.font, .font_size = em,
        .line_height = line / em, .ink = w->style.ink, .selection = tone(ui, p.selection, t->selection),
        .pad = {PAD_Y, PAD_X, PAD_Y, PAD_X}, .grow = 1, .wrap = true, .no_ring = true, .disabled = p.disabled,
        .autofocus = p.autofocus, .paint = vv_writer_under, .paint_context = w, .handler = handle,
        .context = w, .cursor = p.disabled ? VV_CURSOR_ARROW : w->points ? VV_CURSOR_POINTER : VV_CURSOR_TEXT,
    });
    if (id == VV_NONE) return id;
    vv_view_dress(ui, id, (VvDress){.line = vv_writer_look, .context = w, .version = w->tab,
        .readonly = w->readonly, .no_caret = w->readonly, .caret = tone(ui, p.caret, w->style.accent),
        .placeholder = tone(ui, p.placeholder_ink, t->dimmed)});
    refresh(ui, w, id);
    const VividEditor *e = p.editor;
    const bool some = e->selection.anchor != e->selection.head;
    if (w->menu && !p.disabled)
        vv_editmenu(ui, frame, key, (VvEdits){some && !w->readonly, some, !w->readonly, e->bytes > 0});
    return id;
}

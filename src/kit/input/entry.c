#include "input.h"
#include "../../editor/editor.h"

typedef struct { VividEditor *editor; } Own;
typedef struct { VvWire wire; VvBox box; VividEditor *editor; } Box;

static void drop(void *state) {
    vivid_editor_free(((Own *)state)->editor);
}

static size_t letters(const char *text, size_t bytes) {
    size_t n = 0;
    for (size_t i = 0; i < bytes; ++i) n += ((unsigned char)text[i] & 0xc0) != 0x80;
    return n;
}

size_t vv_cut(const char *text, size_t bytes, size_t most) {
    if (letters(text, bytes) <= most) return bytes;
    size_t kept = 0;
    for (size_t next; kept < bytes; kept = next) {
        next = vv_grapheme_next(text, bytes, kept);
        if (letters(text, next) > most) break;
    }
    return kept;
}

static const char *fit(Vivid *ui, const Box *b, const char *text, bool pasted) {
    const VividEditor *e = b->editor;
    if (b->box.filter) text = b->box.filter(ui, b->editor, text, pasted, b->box.context);
    if (!text || !b->box.characters) return text;
    const VividRange r = e->marking ? e->marked : e->selection;
    const size_t used = letters(e->text, e->bytes) - letters(e->text + vv_low(r), vv_high(r) - vv_low(r));
    const size_t bytes = strlen(text),
        kept = vv_cut(text, bytes, b->box.characters > used ? b->box.characters - used : 0);
    return kept == bytes ? text : vv_string(&ui->arena, text, kept);
}

static bool put(Vivid *ui, const Box *b, const char *text) {
    const VividId id = vv_lookup(ui, b->wire.key);
    return !text || !*text || !id || vv_editor_event(ui, id, &(VividEvent){.kind = VV_TEXT_INPUT,
        .ui = ui, .text = text});
}

static bool paste(Vivid *ui, const Box *b, const char *text) {
    if (!text || !*text || b->editor->options.readonly) return false;
    vivid_editor_commit(b->editor);
    put(ui, b, fit(ui, b, text, true));
    vivid_editor_commit(b->editor);
    return true;
}

static bool menu(Vivid *ui, const Box *b, const VividEvent *e) {
    const VividId id = vv_lookup(ui, b->wire.key);
    if (!id) return false;
    VividPoint at = {e->x, e->y};
    if (e->button == VV_SECONDARY) {
        const VividRange was = b->editor->selection;
        const VividEvent press = {.kind = VV_POINTER_DOWN, .ui = ui, .button = VV_PRIMARY,
            .clicks = 1, .x = e->x, .y = e->y};
        vv_editor_event(ui, id, &press);
        const size_t head = b->editor->selection.head;
        if (vv_low(was) != vv_high(was) && head >= vv_low(was) && head <= vv_high(was))
            vivid_editor_select(b->editor, was.anchor, was.head);
    } else {
        const VividRect caret = vv_editor_caret(ui, id);
        at = (VividPoint){caret.x, caret.y + caret.h + 4};
    }
    vv_editmenu_open(ui, b->wire.key, at);
    return true;
}

void vv_told(Vivid *ui, const VvWire *wire, VividEvent focus, const char *text) {
    vv_send(ui, wire, (VividEvent){.kind = VV_FOCUS, .value = focus.value, .text = text, .data = focus.data});
}

static bool relay(Vivid *ui, const VividEvent *event, void *context) {
    const Box *b = context;
    const VvWire *w = &b->wire;
    const bool rewrites = b->box.filter || b->box.characters;
    VividEvent e = *event;
    e.action = w->action;
    if (b->box.first && b->box.first(ui, &e, b->box.context)) return true;
    if (b->box.first && e.kind == VV_SUBMIT) return false;
    switch (e.kind) {
        case VV_MENU: return menu(ui, b, &e);
        case VV_TEXT_INPUT: {
            if (!rewrites || !e.text || b->editor->options.readonly) return false;
            const char *text = fit(ui, b, e.text, false);
            return text != e.text && put(ui, b, text);
        }
        case VV_POINTER_DOWN:
            return rewrites && e.button == VV_MIDDLE && paste(ui, b, vv_pasted(ui, b->editor, true));
        case VV_FOCUS:
            if (e.value > 0 || !vv_editmenu_shown(ui, w->key))
                vv_send_text(ui, w, (VividEvent){.kind = VV_FOCUS, .value = e.value, .data = e.data},
                    b->editor);
            return false;
        case VV_CHANGE: case VV_SUBMIT: case VV_KEY_DOWN: break;
        default: return false;
    }
    if (w->on && w->on(ui, &e, w->context)) return true;
    if (e.kind == VV_CHANGE || e.kind == VV_SUBMIT) e.text = vivid_editor_text(b->editor);
    if (rewrites && vv_pastes(&e)) return paste(ui, b, vv_pasted(ui, b->editor, false));
    return (e.kind == VV_CHANGE || e.kind == VV_SUBMIT) && w->action && vv_app_event(ui, e);
}

static void show(VividEditor *editor, const char *value) {
    if (editor->marking || !strcmp(value, editor->text)) return;
    const size_t at = editor->selection.head;
    vivid_editor_set(editor, value);
    vivid_editor_select(editor, at < editor->bytes ? at : editor->bytes,
        at < editor->bytes ? at : editor->bytes);
}

VividEditor *vv_box(Vivid *ui, VividId frame, const VvWire *wire, VvBox p) {
    const VividTheme *t = vivid_theme(ui);
    const VvEntry *e = &p.entry;
    VividEditor *editor = e->editor;
    if (!editor) {
        Own *own = vivid_state(ui, vivid_subkey(wire->key, "entry"), sizeof(*own), drop);
        if (own && !own->editor) own->editor = vivid_editor(e->options);
        editor = own ? own->editor : NULL;
        if (!editor) return NULL;
        editor->options.readonly = e->options.readonly;
        editor->options.limit = e->options.limit;
        if (e->value) show(editor, e->value);
    }
    if (e->options.secret) editor->options.secret = true;
    editor->shown = p.reveal;
    const Box made = {*wire, p, editor};
    VividNode n = {
        .role = VV_TEXTBOX, .label = e->label, .id = wire->key, .index = wire->index,
        .disabled = wire->disabled, .handler = relay, .context = vivid_copy(ui, &made, sizeof(made)),
        .editor = editor, .placeholder = e->placeholder, .font = e->mono ? vv_mono(t) : vv_face(t),
        .font_size = e->text, .line_height = 1.3f, .ink = t->text, .selection = t->selection, .no_ring = true,
        .autofocus = e->autofocus, .width = VV_FLEX(1), .height = VV_FILL, .pad = {0, e->pad, 0, e->pad},
        .clip = true, .cursor = wire->disabled ? VV_CURSOR_ARROW : VV_CURSOR_AUTO,
    };
    if (p.area > 0) {
        n.height = 0;
        n.min_height = p.area;
        n.line_height = 1.5f;
        n.wrap = true;
    }
    if (!n.context) return NULL;
    vivid_node(ui, frame, n);
    const VividEditorOptions *o = &editor->options;
    const bool some = vv_low(editor->selection) != vv_high(editor->selection) && !vv_masked(editor);
    if (!wire->disabled)
        vv_editmenu(ui, frame, wire->key, (VvEdits){some && !o->readonly, some,
            !o->readonly, editor->bytes > 0});
    return editor;
}

float vv_box_least(Vivid *ui, VividKey key, float text) {
    const Own *own = vivid_state(ui, vivid_subkey(key, "entry"), sizeof(*own), drop);
    const size_t count = own && own->editor ? letters(own->editor->text, own->editor->bytes) : 0;
    return vv_clamp((float)count * text * 0.6f + 8, 30, 160);
}

VividEditor *vv_entry(Vivid *ui, VividId frame, const VvWire *wire, VvEntry entry) {
    return vv_box(ui, frame, wire, (VvBox){.entry = entry});
}

bool vv_box_focused(Vivid *ui, VividKey key) {
    return vivid_key_focused(ui, key) || vv_editmenu_shown(ui, key);
}

VividKey vv_frame_key(VividKey key) { return vivid_subkey(key, "frame"); }

bool vv_box_press(Vivid *ui, const VividEvent *e, VividKey key) {
    if (e->kind != VV_POINTER_DOWN || e->button != VV_PRIMARY || e->target == key) return false;
    const VividId id = vv_lookup(ui, key);
    if (!id || vivid_key_focused(ui, key)) return false;
    vv_focus(ui, id, false);
    return true;
}

bool vv_box_plain(const Vivid *ui, const VividEvent *e, VividKey key) {
    for (VividId id = vv_lookup(ui, e->target); id; id = ui->nodes[id].parent) {
        if (ui->nodes[id].key == vv_frame_key(key)) return true;
        if (ui->nodes[id].desc.focusable) return false;
    }
    return false;
}

static bool press(Vivid *ui, const VividEvent *e, void *context) {
    return vv_box_press(ui, e, *(const VividKey *)context);
}

VividNode vv_box_frame(Vivid *ui, VividKey key, bool error, bool disabled,
                       VividScale size, VividScale radius) {
    VividNode n = vv_frame(vivid_theme(ui), !disabled && vv_box_focused(ui, key), error, size, radius);
    n.id = vv_frame_key(key);
    n.focusable = true;
    n.tab_index = VV_KEEP_FOCUS;
    n.no_ring = true;
    n.disabled = disabled;
    n.cursor = disabled ? VV_CURSOR_ARROW : VV_CURSOR_TEXT;
    n.handler = press;
    n.context = vivid_copy(ui, &key, sizeof(key));
    return n;
}

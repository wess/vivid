#include "code.h"

#if defined(__APPLE__)
enum { APPLE = 1 };
#else
enum { APPLE = 0 };
#endif

void vv_code_touch(Vivid *ui, VvCode *c, uint64_t revision, bool reveal) {
    const VividId id = vv_lookup(ui, c->key);
    VvView *v = id && ui->nodes[id].desc.editor ? vv_view(ui, id) : NULL;
    if (v) v->holds_goal = false;
    ui->caret_time = vv_clock(ui);
    ui->dirty = true;
    c->hover = 0;
    if (reveal) vivid_reveal(ui, c->key);
    if (c->editor->revision != revision)
        vv_send_text(ui, &c->wire, (VividEvent){.kind = VV_CHANGE}, c->editor);
}

static void home(VividEditor *e, bool extend) {
    const size_t head = e->selection.head, line = vivid_editor_line_at(e, head),
        start = vivid_editor_line_start(e, line);
    const size_t text = start + vv_lines_blank(e->text + start,
        vivid_editor_line_end(e, line) - start, 1, NULL);
    const size_t to = head == text ? start : text;
    vivid_editor_select(e, extend ? e->selection.anchor : to, to);
}

static void lines(VividEditor *e) {
    const size_t first = vivid_editor_line_at(e, vv_low(e->selection)),
        last = vivid_editor_line_at(e, vv_high(e->selection));
    vivid_editor_select(e, vivid_editor_line_start(e, first),
        last + 1 < e->lines ? vivid_editor_line_start(e, last + 1) : e->bytes);
}

static bool tab(VvCode *c, bool back) {
    VividEditor *e = c->editor;
    if (back) { vivid_code_outdent(e, c->tab); return true; }
    if (vivid_editor_line_at(e, e->selection.anchor) != vivid_editor_line_at(e, e->selection.head)) {
        vivid_code_indent(e, c->tab, c->hard);
        return true;
    }
    const size_t low = vv_low(e->selection), start = vivid_editor_line_start(e, vivid_editor_line_at(e, low));
    unsigned column = 0;
    for (size_t at = start; at < low; ++at)
        if (((unsigned char)e->text[at] & 0xc0) != 0x80)
            column += e->text[at] == '\t' ? c->tab - column % c->tab : 1;
    char text[80];
    if (c->hard) { text[0] = '\t'; text[1] = 0; }
    else vv_lines_indent(text, c->tab - column % c->tab, c->tab, false);
    vivid_editor_insert(e, text);
    return true;
}

static bool jump(VvCode *c, bool extend) {
    const VvPair p = vv_bracket_pair(c->editor, &c->states, c->editor->selection.head);
    if (!p.found || !p.matched) return false;
    vivid_editor_select(c->editor, extend ? c->editor->selection.anchor : p.other, p.other);
    return true;
}

static bool escape(Vivid *ui, VvCode *c) {
    VividEditor *e = c->editor;
    if (e->marking) return false;
    if (c->find.open) { vv_find_close(ui, c); return true; }
    c->leaving = true;
    c->closer_count = 0;
    if (e->selection.anchor != e->selection.head) {
        vivid_editor_select(e, e->selection.head, e->selection.head);
        ui->dirty = true;
    }
    return false;
}

static bool command(Vivid *ui, VvCode *c, int key, bool shift, bool alt) {
    VividEditor *e = c->editor;
    const bool edits = !vv_locked(e);
    if (c->finds && key == 'f') { vv_find_open(ui, c, alt && edits); return true; }
    if (c->finds && !APPLE && key == 'h' && edits) { vv_find_open(ui, c, true); return true; }
    if (alt) return false;
    switch (key) {
        case 'g': return c->finds && vv_find_step(c, shift);
        case 'l': lines(e); return true;
        case '\\': return shift && jump(c, false);
        case '/': return edits && (vivid_code_comment(e, c->language) || vv_comment_prefix(c->language));
        case ']': if (edits) vivid_code_indent(e, c->tab, c->hard); return edits;
        case '[': if (edits) vivid_code_outdent(e, c->tab); return edits;
        case 'k': if (edits && shift) vivid_code_delete(e); return edits && shift;
        case 'd': if (edits && shift) vivid_code_duplicate(e, false); return edits && shift;
        case VV_LEFT: if (APPLE) home(e, shift); return APPLE;
        case VV_ENTER: return vv_send_text(ui, &c->wire, (VividEvent){.kind = VV_SUBMIT}, e);
        default: return false;
    }
}

static bool plain(VvCode *c, int key, bool shift) {
    const bool edits = !vv_locked(c->editor);
    switch (key) {
        case VV_ENTER: return vv_code_enter(c);
        case VV_BACKSPACE: return vv_code_backspace(c);
        case VV_TAB: return edits && !c->leaving && tab(c, shift);
        case VV_HOME: if (!APPLE) home(c->editor, shift); return !APPLE;
        case VV_F3: return c->finds && vv_find_step(c, shift);
        case VV_F8: return vv_problem_next(c, shift);
        default: return false;
    }
}

static bool alternate(VvCode *c, int key, bool shift) {
    const bool edits = !vv_locked(c->editor), up = key == VV_UP;
    if (key == 'z' && !shift) { c->flipped = !c->flipped; return true; }
    if (!edits || (key != VV_UP && key != VV_DOWN)) return false;
    if (shift) vivid_code_duplicate(c->editor, up);
    else vivid_code_move(c->editor, up);
    return true;
}

bool vv_code_key(Vivid *ui, VvCode *c, const VividEvent *event) {
    const int key = event->keyboard;
    const unsigned m = event->modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER);
    const bool shift = m & VV_SHIFT;
    const uint64_t revision = c->editor->revision;
    const VividRange before = c->editor->selection;
    if (key == VV_ESCAPE && !(m & ~(unsigned)VV_SHIFT)) return escape(ui, c);
    bool handled = false;
    if ((m & ~(unsigned)(VV_SHIFT | VV_ALT)) == VV_COMMAND) handled = command(ui, c, key, shift, m & VV_ALT);
    else if (m == VV_ALT || m == (VV_ALT | VV_SHIFT)) handled = alternate(c, key, shift);
    else if (!(m & ~(unsigned)VV_SHIFT)) handled = plain(c, key, shift);
    c->leaving = false;
    const bool moved = before.anchor != c->editor->selection.anchor ||
        before.head != c->editor->selection.head;
    if (handled && (moved || c->editor->revision != revision)) vv_code_touch(ui, c, revision, true);
    return handled;
}

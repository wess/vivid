#include "editor.h"

#if defined(__APPLE__)
enum { WORDS = VV_ALT, APPLE = 1 };
#else
enum { WORDS = VV_CONTROL, APPLE = 0 };
#endif

static bool copy(Vivid *ui, VividEditor *e, bool cut) {
    const size_t low = vv_low(e->selection), high = vv_high(e->selection);
    if (low == high || vv_masked(e)) return false;
    char *text = malloc(high - low + 1);
    if (!text) return false;
    memcpy(text, e->text + low, high - low);
    text[high - low] = 0;
    const bool ok = e->options.secret ? vivid_clipboard_set_secret(ui, text) : vivid_clipboard_set(ui, text);
    vv_forget(e, text, high - low);
    if (ok && cut && !vv_locked(e)) vivid_editor_replace(e, low, high, "");
    return ok;
}

static bool paste(Vivid *ui, VividEditor *e) {
    const char *text = vv_locked(e) ? NULL : vv_pasted(ui, e, false);
    if (!text || !*text) return false;
    vv_settle(e);
    return vivid_editor_replace(e, vv_low(e->selection), vv_high(e->selection), text);
}

static bool command(Vivid *ui, VividEditor *e, int key, bool shift) {
    switch (key) {
        case 'a': vv_settle(e); vivid_editor_select(e, 0, e->bytes); return true;
        case 'c': copy(ui, e, false); return true;
        case 'x': copy(ui, e, true); return !vv_locked(e);
        case 'v': paste(ui, e); return !vv_locked(e);
        case 'z': if (shift) vivid_editor_redo(e); else vivid_editor_undo(e); return !vv_locked(e);
        case 'y': if (APPLE) return false; vivid_editor_redo(e); return !vv_locked(e);
        default: return false;
    }
}

static bool emacs(VividEditor *e, int key) {
    switch (key) {
        case 'a': vivid_editor_move(e, VV_LINE, true, false); return true;
        case 'e': vivid_editor_move(e, VV_LINE, false, false); return true;
        case 'f': vivid_editor_move(e, VV_GRAPHEME, false, false); return true;
        case 'b': vivid_editor_move(e, VV_GRAPHEME, true, false); return true;
        case 'd': vivid_editor_delete(e, VV_GRAPHEME, false); return true;
        case 'h': vivid_editor_delete(e, VV_GRAPHEME, true); return true;
        case 'k': if (!vivid_editor_delete(e, VV_LINE, false)) vivid_editor_delete(e, VV_GRAPHEME, false);
        return true;
        default: return false;
    }
}

bool vivid_editor_key(Vivid *ui, VividEditor *e, VividKeyboardKey key, unsigned modifiers) {
    if (!ui || !e) return false;
    const bool shift = modifiers & VV_SHIFT, words = modifiers & WORDS, main = modifiers & VV_COMMAND;
    const bool other = modifiers & (APPLE ? 0u : (unsigned)(VV_ALT | VV_SUPER));
    const bool edits = !vv_locked(e);
    if (other) return false;
    if (key > ' ' && key < 127) {
        if (main && !(modifiers & VV_ALT)) return command(ui, e, key, shift);
        return APPLE && (modifiers & VV_CONTROL) && !main && emacs(e, key);
    }
    const VividUnit unit = APPLE && main ? VV_LINE : words ? VV_WORD : VV_GRAPHEME;
    switch (key) {
        case VV_LEFT: vivid_editor_move(e, unit, true, shift); return true;
        case VV_RIGHT: vivid_editor_move(e, unit, false, shift); return true;
        case VV_HOME: vivid_editor_move(e, main || APPLE ? VV_DOCUMENT : VV_LINE, true, shift); return true;
        case VV_END: vivid_editor_move(e, main || APPLE ? VV_DOCUMENT : VV_LINE, false, shift); return true;
        case VV_UP: case VV_DOWN:
            if (e->options.multiline && !(APPLE && main)) return false;
            vivid_editor_move(e, VV_DOCUMENT, key == VV_UP, shift);
            return true;
        case VV_BACKSPACE: if (edits) vivid_editor_delete(e, unit, true); return edits;
        case VV_DELETE:
            if (!APPLE && shift) { copy(ui, e, true); return edits; }
            if (edits) vivid_editor_delete(e, unit, false);
            return edits;
        case VV_INSERT:
            if (main) { copy(ui, e, false); return true; }
            if (shift) paste(ui, e);
            return shift && edits;
        case VV_ENTER:
            if (!edits || !e->options.multiline || main || words) return false;
            return vivid_editor_insert(e, "\n");
        case VV_TAB: {
            if (!edits || !e->options.tab || shift || main || words) return false;
            char spaces[17] = "                ";
            const unsigned size = e->options.tab < 16 ? e->options.tab : 16;
            const size_t at = vv_low(e->selection), column = at - e->starts[vivid_editor_line_at(e, at)];
            spaces[size - column % size] = 0;
            return vivid_editor_insert(e, spaces);
        }
        default: return false;
    }
}

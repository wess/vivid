#include "view.h"

static bool notify(Vivid *ui, VividId id, VividEventKind kind) {
    const VvNode *n = &ui->nodes[id];
    const VividNode d = n->desc;
    VividEvent e = {.kind = kind, .ui = ui, .key = n->key, .target = n->key, .action = d.action,
                          .index = d.index, .text = d.editor->text};
    if (vv_handle(ui, id, &e)) return true;
    e.text = d.editor->text;
    return (d.action || (d.listen & VV_LISTEN(kind))) && vv_update(ui, e);
}

static void extend(VividEditor *e, const VvView *v, size_t at) {
    if (v->unit == VV_GRAPHEME) { vivid_editor_select(e, v->origin.anchor, at); return; }
    const VividRange here = vivid_editor_around(e, at, v->unit);
    if (vv_low(here) < v->origin.anchor) vivid_editor_select(e, v->origin.head, vv_low(here));
    else
        vivid_editor_select(e, v->origin.anchor, vv_high(here) > v->origin.head ? vv_high(here) :
            v->origin.head);
}

static bool pointer(Vivid *ui, VividId id, const VividEvent *event, VvView *v) {
    VividEditor *e = ui->nodes[id].desc.editor;
    const size_t at = vv_view_at(ui, id, event->x, event->y);
    if (event->kind == VV_POINTER_DOWN && event->button == VV_PRIMARY) {
        vv_settle(e);
        v->unit = event->clicks >= 3 ? VV_LINE : event->clicks == 2 ? VV_WORD : VV_GRAPHEME;
        if (event->modifiers & VV_SHIFT) {
            v->unit = VV_GRAPHEME;
            v->origin = (VividRange){e->selection.anchor, e->selection.anchor};
            vivid_editor_select(e, e->selection.anchor, at);
        } else {
            const VividRange r = v->unit == VV_GRAPHEME ? (VividRange){at,
                at} : vivid_editor_around(e, at, v->unit);
            v->origin = r;
            vivid_editor_select(e, r.anchor, r.head);
        }
        return true;
    }
    if (event->kind == VV_POINTER_DOWN && event->button == VV_MIDDLE) {
        const char *text = vv_locked(e) ? NULL : vv_pasted(ui, e, true);
        return text && *text && vivid_editor_replace(e, at, at, text);
    }
    if (event->kind == VV_DRAG) { extend(e, v, at); vivid_reveal(ui, ui->nodes[id].key); return true; }
    if (event->kind != VV_POINTER_UP || event->button != VV_PRIMARY) return false;
    const size_t low = vv_low(e->selection), high = vv_high(e->selection);
    if (low == high || e->options.secret) return true;
    char *text = vv_string(&ui->arena, e->text + low, high - low);
    if (text) vivid_selection_set(ui, text);
    return true;
}

static bool vertical(Vivid *ui, VividId id, VvView *v, int key, bool shift) {
    VividEditor *e = ui->nodes[id].desc.editor;
    const VividRect c = vv_editor_caret(ui, id), inner = vv_view_inner(ui, id);
    const bool up = key == VV_UP || key == VV_PAGE_UP, page = key == VV_PAGE_UP || key == VV_PAGE_DOWN;
    float y = up ? c.y - 0.5f : c.y + c.h + 0.5f;
    VvShown r;
    if (page) {
        float view = ui->nodes[id].clip.h;
        for (VividId i = id; i; i = ui->nodes[i].parent) if (ui->nodes[i].desc.role == VV_SCROLL) {
            view = ui->nodes[i].rect.h;
            break;
        }
        const float distance = fmaxf(c.h, floorf(view / c.h - 1) * c.h);
        y = c.y + c.h / 2 + (up ? -distance : distance);
    } else if (vv_view_row(ui, id, vivid_editor_line_at(e, e->selection.head), inner.w, &r)) {
        const float top = inner.y + vv_view_top(ui, id, r.line, inner.w);
        if (up && y < top + r.look.above) y = top - 0.5f;
        if (!up && y > top + r.height - r.look.below) y = top + r.height + 0.5f;
    }
    if (!v->holds_goal) { v->goal = c.x - inner.x; v->holds_goal = true; }
    const size_t at = y < inner.y ? 0 : vv_view_at(ui, id, inner.x + v->goal, y);
    vivid_editor_select(e, shift ? e->selection.anchor : at, at);
    return true;
}

static bool keyboard(Vivid *ui, VividId id, const VividEvent *event, VvView *v) {
    VividEditor *e = ui->nodes[id].desc.editor;
    const int key = event->keyboard;
    if (key == VV_TAB && vv_view_dressed(ui, v)) return false;
    const unsigned m = event->modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER);
    const bool moves = key == VV_UP || key == VV_DOWN || key == VV_PAGE_UP || key == VV_PAGE_DOWN;
    if (moves && e->options.multiline && !(m & ~(unsigned)VV_SHIFT))
        return vertical(ui, id, v, key, m & VV_SHIFT);
    v->holds_goal = false;
    return vivid_editor_key(ui, e, (VividKeyboardKey)key, m);
}

static bool handle(Vivid *ui, VividId id, const VividEvent *event, VvView *v) {
    VividEditor *e = ui->nodes[id].desc.editor;
    switch (event->kind) {
        case VV_POINTER_DOWN: case VV_POINTER_UP: case VV_DRAG:
            v->holds_goal = false;
            return pointer(ui, id, event, v);
        case VV_KEY_DOWN:
            if (event->keyboard == VV_ENTER && !e->options.multiline && !e->marking)
                return notify(ui, id, VV_SUBMIT);
            return keyboard(ui, id, event, v);
        case VV_TEXT_INPUT:
            v->holds_goal = false;
            if (!event->text || vv_locked(e)) return false;
            vivid_editor_insert(e, event->text);
            return true;
        case VV_FOCUS:
            if (event->value > 0 && ui->focus_visible && !e->options.multiline)
                vivid_editor_select(e, 0, e->bytes);
            if (event->value <= 0) { vv_settle(e); vivid_editor_commit(e); }
            ui->dirty = true;
            return false;
        default: return false;
    }
}

bool vv_editor_event(Vivid *ui, VividId id, const VividEvent *event) {
    VividEditor *e = ui->nodes[id].desc.editor;
    VvView *v = vv_view(ui, id);
    if (!v) return false;
    const uint64_t revision = e->revision;
    const VividRange before = e->selection;
    const VividKey key = ui->nodes[id].key;
    const bool readonly = vv_view_dressed(ui, v) && v->dress.readonly;
    e->locked = readonly;
    const bool handled = handle(ui, id, event, v);
    if (e->dead) return handled;
    e->locked = readonly && ui->focus == key && !(event->kind == VV_FOCUS && event->value <= 0);
    const bool moved = before.anchor != e->selection.anchor || before.head != e->selection.head;
    if (e->revision != revision || moved) {
        ui->caret_time = vv_clock(ui);
        ui->dirty = true;
        if (event->kind == VV_KEY_DOWN || event->kind == VV_TEXT_INPUT) vivid_reveal(ui, key);
    }
    if (e->revision != revision) notify(ui, id, VV_CHANGE);
    return handled;
}

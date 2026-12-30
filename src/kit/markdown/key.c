#include "writer.h"

#if defined(__APPLE__)
enum { APPLE = 1 };
#else
enum { APPLE = 0 };
#endif

void vv_writer_touch(Vivid *ui, VvWriter *w, uint64_t revision) {
    const VividId id = vv_lookup(ui, w->key);
    VvView *v = id && ui->nodes[id].desc.editor ? vv_view(ui, id) : NULL;
    if (v) v->holds_goal = false;
    ui->caret_time = vv_clock(ui);
    ui->dirty = true;
    vivid_reveal(ui, w->key);
    if (w->editor->revision != revision)
        vv_send_text(ui, &w->wire, (VividEvent){.kind = VV_CHANGE}, w->editor);
}

typedef struct { VvWritten l; size_t line, start, at; bool some; } Spot;
static Spot spot(const VvWriter *w) {
    const VividEditor *e = w->editor;
    const size_t head = e->selection.head, line = vivid_editor_line_at(e, head),
        start = vivid_editor_line_start(e, line);
    return (Spot){vv_writer_line(w, line), line, start, head - start, e->selection.anchor != head};
}

static bool enter(VvWriter *w) {
    VividEditor *e = w->editor;
    const Spot s = spot(w);
    const VvMarkLine *l = &s.l.is;
    const bool item = vv_written_item(l), code = vv_written_code(l) || (item && l->fence);
    if (s.some || e->marking || vv_locked(e)) return false;
    char text[256];
    size_t n = 0;
    if (item || l->quotes) {
        if (!code && s.at < l->content) return false;
        if (!code && l->end <= l->content) {
            const size_t from = s.start + (item ? l->inner : 0);
            return vv_lines_splice(e, from, s.start + s.l.bytes, "", 0, (VividRange){from, from});
        }
    }
    const uint32_t blank = l->kind == VV_LINE_BLANK ? l->inner : l->start;
    const size_t before = blank < s.at ? blank : s.at;
    if (before > sizeof(text) - 32) return false;
    text[n++] = '\n';
    memcpy(text + n, s.l.text, before);
    n += before;
    if (item && l->fence)
        for (uint32_t i = l->indent; i < l->columns && i < l->indent + 16; ++i) text[n++] = ' ';
    else if (l->kind == VV_LINE_ORDERED)
        n += (size_t)snprintf(text + n, 24, "%u%c ", l->number < 999999999 ? l->number + 1 : l->number,
            l->mark);
    else if (l->kind == VV_LINE_BULLET)
        n += (size_t)snprintf(text + n, 24, "%c %s", l->mark, l->task ? "[ ] " : "");
    if (n == 1) return false;
    text[n] = 0;
    const size_t head = e->selection.head;
    return vv_lines_splice(e, head, head, text, n, (VividRange){head + n, head + n});
}

static bool backspace(VvWriter *w) {
    VividEditor *e = w->editor;
    const Spot s = spot(w);
    const VvMarkLine *l = &s.l.is;
    const bool item = vv_written_item(l);
    if (s.some || e->marking || vv_locked(e) || s.at != l->content || !l->content ||
            !(item || (l->quotes && l->kind == VV_LINE_TEXT))) return false;
    const size_t from = s.start + (item ? l->inner : 0);
    return vv_lines_splice(e, from, s.start + l->content, "", 0, (VividRange){from, from});
}

typedef struct { unsigned columns; const char *spaces; } Shift;
static VvLineEdit deeper(const char *line, size_t bytes, const void *context) {
    const Shift *s = context;
    VvMarkScan scan = {.before = 1};
    const VvMarkLine l = vv_mark_line(line, bytes, &scan);
    return (VvLineEdit){l.inner, 0, l.kind == VV_LINE_BLANK ? 0 : s->columns, s->spaces};
}

static VvLineEdit shallower(const char *line, size_t bytes, const void *context) {
    const Shift *s = context;
    VvMarkScan scan = {.before = 1};
    const VvMarkLine l = vv_mark_line(line, bytes, &scan);
    uint32_t end = l.inner;
    vv_mark_blank(line, bytes, &end, 0, s->columns);
    return (VvLineEdit){l.inner, end - l.inner, 0, NULL};
}

static bool tab(VvWriter *w, bool back) {
    VividEditor *e = w->editor;
    const Spot s = spot(w);
    const VvLines lines = vv_lines_of(e);
    char spaces[80];
    vv_lines_indent(spaces, w->tab, w->tab, false);
    const Shift shift = {w->tab, spaces};
    if (back) { vv_lines_edit(e, shallower, &shift); return true; }
    if (lines.last > lines.first || vv_written_item(&s.l.is)) {
        vv_lines_edit(e, deeper, &shift);
        return true;
    }
    unsigned column = 0;
    for (size_t i = s.start; i < vv_low(e->selection); ++i)
        column += ((unsigned char)e->text[i] & 0xc0) != 0x80;
    vv_lines_indent(spaces, w->tab - column % w->tab, w->tab, false);
    vivid_editor_insert(e, spaces);
    return true;
}

static bool across(VvWriter *w, bool left, bool extend) {
    VividEditor *e = w->editor;
    const Spot s = spot(w);
    size_t to = SIZE_MAX;
    if (s.some && !extend) return false;
    if (left && vv_written_item(&s.l.is) && s.at == s.l.is.content) to = s.line ? s.start - 1 : s.at;
    if (!left && s.at == s.l.bytes && s.line + 1 < e->lines) {
        const VvWritten next = vv_writer_line(w, s.line + 1);
        if (vv_written_item(&next.is)) to = s.start + s.at + 1 + next.is.content;
    }
    if (to == SIZE_MAX) return false;
    vivid_editor_select(e, extend ? e->selection.anchor : to, to);
    return true;
}

static bool home(VvWriter *w, bool extend) {
    VividEditor *e = w->editor;
    const Spot s = spot(w);
    const size_t to = s.start + s.l.is.content;
    if (!vv_written_item(&s.l.is)) return false;
    vivid_editor_select(e, extend ? e->selection.anchor : to, to);
    return true;
}

static bool command(Vivid *ui, VvWriter *w, int key, bool shift) {
    VividEditor *e = w->editor;
    if (key == VV_LEFT && APPLE) return home(w, shift);
    if (key == VV_ENTER)
        return (!vv_locked(e) && vivid_markdown_task(e, vivid_editor_line_at(e, e->selection.head))) ||
            vv_send_text(ui, &w->wire, (VividEvent){.kind = VV_SUBMIT}, e);
    if (shift || vv_locked(e)) return false;
    if (key == 'b') { vivid_markdown_mark(e, "**"); return true; }
    if (key == 'i') { vivid_markdown_mark(e, "*"); return true; }
    if (key == 'e') { vivid_markdown_mark(e, "`"); return true; }
    if (key == 'k') { vivid_markdown_link(e); return true; }
    return false;
}

static bool plain(VvWriter *w, int key, bool shift) {
    switch (key) {
        case VV_ENTER: return !shift && enter(w);
        case VV_BACKSPACE: return !shift && backspace(w);
        case VV_TAB: return !vv_locked(w->editor) && !w->leaving && tab(w, shift);
        case VV_LEFT: case VV_RIGHT: return across(w, key == VV_LEFT, shift);
        case VV_HOME: return !APPLE && home(w, shift);
        default: return false;
    }
}

bool vv_writer_key(Vivid *ui, VvWriter *w, const VividEvent *event) {
    VividEditor *e = w->editor;
    const int key = event->keyboard;
    const unsigned m = event->modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER);
    const uint64_t revision = e->revision;
    const VividRange before = e->selection;
    if (key == VV_ESCAPE && !e->marking) {
        w->leaving = true;
        if (before.anchor != before.head) {
            vivid_editor_select(e, before.head, before.head);
            ui->dirty = true;
        }
        return false;
    }
    bool handled = false;
    if ((m & ~(unsigned)VV_SHIFT) == VV_COMMAND) handled = command(ui, w, key, m & VV_SHIFT);
    else if (!(m & ~(unsigned)VV_SHIFT)) handled = plain(w, key, m & VV_SHIFT);
    w->leaving = false;
    if (handled && (before.anchor != e->selection.anchor || before.head != e->selection.head ||
            e->revision != revision))
        vv_writer_touch(ui, w, revision);
    return handled;
}

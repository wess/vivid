#include "../internal.h"

static VividId focused(const Vivid *ui) {
    const VividId id = ui->building ? 0 : vv_lookup(ui, ui->focus);
    return id && !ui->nodes[id].desc.disabled ? id : 0;
}

static const VividInput *input_of(const Vivid *ui, VividId id) {
    return id && !ui->nodes[id].desc.editor ? ui->nodes[id].desc.input : NULL;
}

bool vv_input_keep(Vivid *ui, VividNode *d) {
    if (!d->input) return true;
    VividInput *copy = vivid_copy(ui, d->input, sizeof(*copy));
    if (!copy) return false;
    if (!copy->text) copy->bytes = 0;
    else if (!copy->bytes) copy->bytes = strlen(copy->text);
    char *text = vv_string(&ui->arena, copy->text ? copy->text : "", copy->bytes);
    if (!text) return false;
    copy->text = text;
    copy->start = copy->start < copy->bytes ? copy->start : copy->bytes;
    copy->end = copy->end < copy->bytes ? copy->end : copy->bytes;
    copy->mark_end = copy->mark_end < copy->bytes ? copy->mark_end : copy->bytes;
    copy->mark_start = copy->mark_start < copy->mark_end ? copy->mark_start : copy->mark_end;
    d->input = copy;
    return true;
}

VividRect vv_input_caret(const VvNode *n) {
    const VividRect r = n->rect, c = n->desc.input->caret;
    return (VividRect){r.x + c.x, r.y + c.y, fmaxf(c.w, 1), c.h > 0 ? c.h : r.h};
}

static void forget(Vivid *ui) {
    free(ui->marked.text);
    memset(&ui->marked, 0, sizeof(ui->marked));
}

bool vv_text_target(Vivid *ui, VvTextTarget *out) {
    const VividId id = focused(ui);
    const VividEditor *e = id ? vv_editor_focused(ui) : NULL;
    const VividInput *in = input_of(ui, id);
    *out = (VvTextTarget){0};
    if (e) {
        *out = (VvTextTarget){.text = vivid_editor_text(e), .bytes = vivid_editor_length(e),
            .selection = vivid_editor_selection(e), .marked = vivid_editor_marked(e),
            .secret = vv_editor_secret(e)};
        out->marking = out->marked.anchor != out->marked.head;
        return true;
    }
    if (!in) return false;
    *out = (VvTextTarget){.text = in->text, .bytes = in->bytes, .selection = {in->start, in->end},
        .marked = {in->mark_start, in->mark_end}, .secret = in->secret, .marking = ui->marked.text != NULL};
    return true;
}

void vv_text_fresh(Vivid *ui) {
    if (!ui->outdated || vv_busy(ui) || !input_of(ui, focused(ui))) return;
    vivid_frame(ui, ui->width, ui->height, ui->scale, ui->time);
    ui->dirty = true;
}

bool vv_text_spot(Vivid *ui, VividRect *caret) {
    const VividId id = focused(ui);
    if (id && vv_editor_focused(ui)) *caret = vv_editor_caret(ui, id);
    else if (input_of(ui, id)) *caret = vv_input_caret(&ui->nodes[id]);
    else return false;
    return true;
}

char *vv_marked(Vivid *ui) {
    VvTextTarget f;
    if (!vv_text_target(ui, &f) || !f.marking) return NULL;
    if (ui->marked.text) return vv_string(&ui->arena, ui->marked.text, strlen(ui->marked.text));
    const size_t low = f.marked.anchor < f.marked.head ? f.marked.anchor : f.marked.head;
    return vv_string(&ui->arena, f.text + low, f.marked.anchor + f.marked.head - 2 * low);
}

static size_t character(const char *text, size_t bytes, size_t at) {
    if (at >= bytes) return bytes;
    while (at && ((unsigned char)text[at] & 0xc0) == 0x80) at--;
    return at;
}

static bool compose(Vivid *ui, VividId id, const char *text, size_t start, size_t end) {
    enum { MOST = 65536 };
    const size_t bytes = strlen(text);
    const VividKey key = ui->nodes[id].key;
    if (ui->nodes[id].desc.input->secret || bytes > MOST) return false;
    if (!bytes && !ui->marked.text) return true;
    char *copy = bytes ? malloc(bytes + 1) : NULL;
    if (bytes && !copy) return false;
    if (copy) memcpy(copy, text, bytes + 1);
    forget(ui);
    ui->marked.text = copy;
    ui->marked.key = copy ? key : 0;
    start = character(text, bytes, start);
    end = character(text, bytes, end);
    const VividEvent e = {.kind = VV_COMPOSE, .text = text, .start = start < end ? start : end,
        .end = start < end ? end : start};
    if (vv_dispatch(ui, id, e)) return true;
    forget(ui);
    return false;
}

bool vivid_compose(Vivid *ui, const char *utf8, size_t start, size_t end) {
    if (!ui || !ui->frame || vv_busy(ui)) return false;
    vv_chord_flush(ui);
    const char *text = utf8 ? utf8 : "";
    const VividId id = focused(ui);
    VividEditor *editor = vv_editor_focused(ui);
    if (!editor) return input_of(ui, id) && compose(ui, id, text, start, end);
    if (!vivid_editor_mark(editor, text, start, end)) return false;
    vivid_reveal(ui, ui->focus);
    ui->dirty = true;
    return true;
}

void vv_compose_finish(Vivid *ui) {
    const VividId id = ui->marked.text ? vv_lookup(ui, ui->marked.key) : 0;
    char *text = ui->marked.text;
    ui->marked.text = NULL;
    ui->marked.key = 0;
    ui->outdated = true;
    if (id && !ui->settling && !ui->building)
        vv_dispatch(ui, id, (VividEvent){.kind = VV_TEXT_INPUT, .text = text});
    free(text);
}

static bool insert(Vivid *ui, const char *utf8, VividEvent e) {
    if (!ui || !ui->frame || !utf8 || !*utf8) return false;
    vv_chord_flush(ui);
    const VividId id = vv_lookup(ui, ui->focus);
    if (!id) return false;
    const VividNode *d = &ui->nodes[id].desc;
    if (d->role != VV_TEXTBOX && !d->input && !d->handler && !d->editor &&
        !(d->listen & (VV_LISTEN(VV_KEY_DOWN) | VV_LISTEN(VV_TEXT_INPUT)))) return false;
    ui->tip.shown = false;
    forget(ui);
    ui->outdated = true;
    e.kind = VV_TEXT_INPUT;
    e.text = utf8;
    return vv_dispatch(ui, id, e);
}

bool vivid_text(Vivid *ui, const char *utf8) { return insert(ui, utf8, (VividEvent){0}); }

static bool cut(Vivid *ui, size_t start, size_t end) {
    VividEditor *e = vv_editor_focused(ui);
    if (start == end) return false;
    ui->outdated = true;
    if (!e)
        return vv_dispatch(ui, vv_lookup(ui, ui->focus), (VividEvent){.kind = VV_TEXT_INPUT, .text = "",
            .replace = true, .start = start, .end = end});
    vivid_editor_select(e, start, end);
    return vv_key(ui, &(VvPress){.key = VV_BACKSPACE});
}

static bool settled(Vivid *ui, VvTextTarget *t) {
    const VividKey focus = ui->focus;
    vv_chord_flush(ui);
    if (ui->focus != focus) return false;
    vv_text_fresh(ui);
    return vv_text_target(ui, t);
}

/* What an input method says about places in the text can't be trusted. */
bool vv_text_replace(Vivid *ui, const char *utf8, size_t start, size_t end) {
    VvTextTarget t;
    if (!ui || !utf8 || !vv_text_target(ui, &t)) return vivid_text(ui, utf8);
    if (!settled(ui, &t)) return false;
    start = character(t.text, t.bytes, start);
    end = character(t.text, t.bytes, end);
    if (start > end) start = end;
    if (!*utf8) return cut(ui, start, end);
    VividEditor *e = vv_editor_focused(ui);
    if (e) vivid_editor_select(e, start, end);
    return insert(ui, utf8, e ? (VividEvent){0} : (VividEvent){.replace = true, .start = start, .end = end});
}

bool vv_text_erase(Vivid *ui, size_t before, size_t after) {
    VvTextTarget t;
    if (!ui || !ui->frame || (!before && !after) || !settled(ui, &t)) return false;
    const size_t at = t.selection.head, left = before < at ? at - before : 0,
        right = after < t.bytes - at ? at + after : t.bytes;
    return cut(ui, character(t.text, t.bytes, left), character(t.text, t.bytes, right));
}

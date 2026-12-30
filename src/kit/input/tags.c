#include "input.h"

typedef struct {
    VvWire wire;
    VividEditor *editor;
    const char **tags;
    size_t count, most, length;
    const char *separators;
    bool duplicates;
} Tags;

static int64_t *current(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "chip"), sizeof(int64_t), NULL);
}

static void tell(Vivid *ui, const Tags *t, size_t at, const char *tag, bool added) {
    VvWire wire = t->wire;
    wire.index = (int64_t)at;
    vv_send(ui, &wire, (VividEvent){.kind = VV_CHANGE, .text = tag, .value = added});
    ui->dirty = true;
}

static void lose(Vivid *ui, Tags *t, int64_t at) {
    if (at < 0 || (size_t)at >= t->count) return;
    const char *tag = t->tags[at];
    memmove(t->tags + at, t->tags + at + 1, (--t->count - (size_t)at) * sizeof(*t->tags));
    tell(ui, t, (size_t)at, tag, false);
}

static bool space(char c) { return c == ' ' || (c >= '\t' && c <= '\r'); }

static bool add(Vivid *ui, Tags *t, const char *text, size_t bytes) {
    while (bytes && space(*text)) text++, bytes--;
    while (bytes && space(text[bytes - 1])) bytes--;
    if (t->length) bytes = vv_cut(text, bytes, t->length);
    if (!bytes) return true;
    for (size_t i = 0; !t->duplicates && i < t->count; ++i)
        if (strlen(t->tags[i]) == bytes && !memcmp(t->tags[i], text, bytes)) return true;
    if (t->most && t->count >= t->most) return false;
    const char **tags = vv_alloc(&ui->arena, (t->count + 1) * sizeof(*tags)),
        *tag = vv_string(&ui->arena, text, bytes);
    if (!tags || !tag) return false;
    if (t->count) memcpy(tags, t->tags, t->count * sizeof(*tags));
    tags[t->count] = tag;
    t->tags = tags;
    tell(ui, t, t->count++, tag, true);
    return true;
}

static size_t separator(const Tags *t, const char *text) {
    if (*text == '\n' || *text == '\r') return 1;
    const char *next = text;
    const uint32_t c = vv_utf8(&next);
    for (const char *s = t->separators; *s;) if (vv_utf8(&s) == c) return (size_t)(next - text);
    return 0;
}

static bool divided(const Tags *t, const char *text) {
    for (; *text; vv_utf8(&text)) if (separator(t, text)) return true;
    return false;
}

static const char *take(Vivid *ui, Tags *t, const char *text, bool all) {
    const char *from = text;
    while (true) {
        const size_t gap = *text ? separator(t, text) : 0;
        if (*text && !gap) { vv_utf8(&text); continue; }
        if (!*text && !all) return from;
        if (!add(ui, t, from, (size_t)(text - from))) return from;
        if (!*text) return text;
        from = text += gap;
    }
}

static bool commit(Vivid *ui, Tags *t) {
    const char *text = vivid_copy(ui, vivid_editor_text(t->editor), vivid_editor_length(t->editor) + 1);
    if (!text || !*text) return false;
    const char *rest = take(ui, t, text, true);
    if (strcmp(rest, text)) vivid_editor_set(t->editor, rest);
    ui->dirty = true;
    return true;
}

static const char *filter(Vivid *ui, VividEditor *editor, const char *text, bool pasted, void *context) {
    Tags *t = context;
    if (!divided(t, text)) return text;
    const VividRange r = vivid_editor_selection(editor);
    const size_t low = r.anchor < r.head ? r.anchor : r.head, high = r.anchor < r.head ? r.head : r.anchor;
    const char *was = vivid_editor_text(editor);
    const char *whole = vivid_format(ui, "%.*s%s%s", (int)low, was, text, was + high);
    if (whole) vivid_editor_set(editor, take(ui, t, whole, pasted));
    ui->dirty = true;
    return NULL;
}

static bool first(Vivid *ui, const VividEvent *e, void *context) {
    Tags *t = context;
    int64_t *at = current(ui, t->wire.key), drop = -1;
    if (!at) return false;
    if (vv_chip_key(t->editor, e, (int64_t)t->count, at, &drop)) {
        lose(ui, t, drop);
        return ui->dirty = true;
    }
    if (e->kind == VV_SUBMIT)
        return commit(ui, t) || vv_send(ui, &t->wire, (VividEvent){.kind = VV_SUBMIT, .text = ""});
    if (e->kind == VV_FOCUS && e->value <= 0 && !vv_editmenu_shown(ui, t->wire.key)) {
        *at = -1;
        commit(ui, t);
    }
    return e->kind == VV_CHANGE;
}

static bool cross(Vivid *ui, const VividEvent *e, void *context) {
    if (e->kind != VV_PRESS) return false;
    lose(ui, context, e->index);
    return true;
}

VividId vivid_tagsinput(Vivid *ui, VividId parent, VividTagsInput p) {
    const VvMetrics m = vv_metrics(p.size);
    const VvWire wire = VV_WIRE(VV_KEYED(ui, parent, p, p.label ? p.label : p.placeholder), p);
    int64_t *at = current(ui, wire.key);
    if (!p.tags || p.count > SIZE_MAX / 2 / sizeof(char *)) p.count = 0;
    const char **tags = vv_alloc(&ui->arena, (p.count + 1) * sizeof(*tags));
    Tags *c = vivid_copy(ui, &(Tags){.wire = wire, .count = p.count, .most = p.most, .length = p.max_length,
                                     .duplicates = p.duplicates}, sizeof(*c));
    if (!at || !tags || !c) return VV_NONE;
    if (*at >= (int64_t)p.count || !vv_box_focused(ui, wire.key)) *at = -1;
    for (size_t i = 0; i < p.count; ++i) {
        const char *tag = p.tags[i] ? p.tags[i] : "";
        if (!(tags[i] = vivid_copy(ui, tag, strlen(tag) + 1))) return VV_NONE;
    }
    c->tags = tags;
    c->separators = vivid_format(ui, "%s", p.separators ? p.separators : ",");
    if (!c->separators) c->separators = "";
    VividNode box = {.fade = p.disabled ? 0.4f : 0, .disabled = p.disabled};
    VV_PLACE_INPUT(box, p);
    const VividId inner = vv_field(ui, parent, box, VV_FIELD_OF(p));
    VividNode f = vv_box_frame(ui, wire.key, p.error, p.disabled, p.size, p.radius);
    f.min_height = f.height;
    f.radius = fminf(f.radius, m.height / 2);
    f.height = 0;
    f.wrap = true;
    f.gap = 6;
    f.pad = (VividEdges){5, 6, 5, p.count ? 6 : m.pad - 6};
    const VividId frame = vivid_node(ui, inner, f);
    for (size_t i = 0; i < p.count; ++i)
        vv_chip(ui, frame, vivid_indexkey(vivid_subkey(wire.key, "tag"), i), (VvChip){.label = tags[i],
            .current = *at == (int64_t)i, .fixed = p.disabled, .field = m.height}, cross, c, (int64_t)i);
    const VividId slot = VV_NODE(ui, frame, .flow = VV_ROW, .width = VV_FLEX(1),
                                 .min_width = vv_box_least(ui, wire.key, m.text), .height = m.height - 14);
    c->editor = vv_box(ui, slot, &wire, (VvBox){.characters = p.max_length, .filter = filter, .first = first,
            .context = c, .entry = {
        .label = VV_NAME(p), .placeholder = p.count ? NULL : p.placeholder, .text = m.text,
            .autofocus = p.autofocus}});
    return inner;
}

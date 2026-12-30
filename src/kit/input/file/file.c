#include "../input.h"

typedef struct { VvWire wire; const char *const *accept; bool multiple, folders, any; } File;

static bool clear(Vivid *ui, const VividEvent *e, void *context) {
    const File *f = context;
    if (e->kind != VV_PRESS) return false;
    vv_send(ui, &f->wire, (VividEvent){.kind = VV_FILES, .text = ""});
    return true;
}

static bool browse(Vivid *ui, const VividEvent *e, void *context) {
    const File *f = context;
    switch (e->kind) {
        case VV_PRESS:
            vivid_pick(ui, (VividPicker){.types = f->accept, .folders = f->folders, .multiple = f->multiple,
                .target = f->wire.key}, f->wire.action);
            return true;
        case VV_KEY_DOWN:
            return f->any && (e->keyboard == VV_BACKSPACE || e->keyboard == VV_DELETE) &&
                   clear(ui, &(VividEvent){.kind = VV_PRESS}, context);
        case VV_FILES: {
            const char *files = vv_accepted(ui, e->text, f->accept, !f->multiple);
            if (files) vv_send(ui, &f->wire, (VividEvent){.kind = VV_FILES, .text = files});
            return true;
        }
        default: return false;
    }
}

static const char *name(Vivid *ui, const char *path, size_t bytes) {
    size_t end = bytes, start;
    while (end > 1 && (path[end - 1] == '/' || path[end - 1] == '\\')) end--;
    for (start = end; start && path[start - 1] != '/' && path[start - 1] != '\\';) start--;
    return vv_string(&ui->arena, start < end ? path + start : path, start < end ? end - start : bytes);
}

VividId vivid_fileinput(Vivid *ui, VividId parent, VividFileInput p) {
    const VividTheme *t = vivid_theme(ui);
    const VvMetrics m = vv_metrics(p.size);
    const VvWire wire = VV_WIRE(VV_KEYED(ui, parent, p, p.label ? p.label : p.placeholder), p);
    const char *rest = p.files, *shown = NULL, *path = NULL;
    size_t count = 0, bytes;
    for (const char *file; (file = vv_path(&rest, &bytes)); ++count)
        if (!count) { shown = name(ui, file, bytes); path = vv_string(&ui->arena, file, bytes); }
    if (count > 1) shown = vivid_format(ui, "%zu %s", count, p.folders ? "folders" : "files");
    const char *placeholder = p.placeholder ? p.placeholder : p.folders ? p.multiple ? "Choose folders" :
        "Choose a folder" : p.multiple ? "Choose files" : "Choose a file";
    File *f = vivid_copy(ui, &(File){wire, p.folders ? NULL : vv_accept(ui, p.accept), p.multiple, p.folders,
        count > 0}, sizeof(*f));
    if (!f) return VV_NONE;
    VividNode box = {.fade = p.disabled ? 0.4f : 0, .disabled = p.disabled};
    VV_PLACE_INPUT(box, p);
    const VividId inner = vv_field(ui, parent, box, VV_FIELD_OF(p));
    const bool over = ui->drag.live && ui->drag.over == wire.key;
    VividNode n = vv_frame(t, over || vivid_key_focused(ui, wire.key), p.error, p.size, p.radius);
    n.role = VV_BUTTON;
    n.label = VV_NAME(p) ? vivid_format(ui, "%s, %s", VV_NAME(p), count ? shown : placeholder) :
        count ? shown : placeholder;
    n.id = wire.key;
    n.gap = 8;
    n.pad = (VividEdges){0, 5, 0, m.pad - 6};
    n.focusable = n.no_ring = true;
    n.disabled = p.disabled;
    n.handler = browse;
    n.context = f;
    n.accept = p.folders ? NULL : "files";
    n.tooltip = count == 1 ? path : NULL;
    if (vivid_key_hovered(ui, wire.key) && !p.disabled) n.fill = t->hover;
    const VividId frame = vivid_node(ui, inner, n);
    vv_icon(ui, frame, p.icon ? p.icon : "paperclip", m.text + 2, t->dimmed);
    VividNode label = vv_line(t, count ? shown : placeholder, m.text, count ? t->text : t->dimmed);
    label.width = VV_FLEX(1);
    label.ellipsis = true;
    vivid_node(ui, frame, label);
    if (count)
        vv_tool(ui, frame, vivid_subkey(wire.key, "clear"), (VvTool){.icon = "x", .label = "Clear",
            .side = m.height - 14, .glyph = m.text, .disabled = p.disabled}, clear, f);
    return inner;
}

#include "../input.h"

typedef struct { VvWire wire; const char *const *accept; bool single, click; } Zone;

static bool *refused(Vivid *ui, VividKey key) {
    return vivid_state(ui, vivid_subkey(key, "refused"), sizeof(bool), NULL);
}

static bool event(Vivid *ui, const VividEvent *e, void *context) {
    const Zone *z = context;
    bool *no = refused(ui, z->wire.key);
    if (!no) return false;
    switch (e->kind) {
        case VV_PRESS:
            if (!z->click) return false;
            *no = false;
            vivid_pick(ui, (VividPicker){.types = z->accept, .multiple = !z->single, .target = z->wire.key},
                z->wire.action);
            return true;
        case VV_DRAG_OVER: *no = false; return true;
        case VV_FILES: {
            const char *files = vv_accepted(ui, e->text, z->accept, z->single);
            *no = !files;
            if (files) vv_send(ui, &z->wire, (VividEvent){.kind = VV_FILES, .text = files});
            return true;
        }
        default: return false;
    }
}

static void words(Vivid *ui, VividId parent, const char *text, float size, VividColor ink) {
    VividNode n = vv_line(vivid_theme(ui), text, size, ink);
    n.wrap = true;
    n.text_align = VV_TEXT_CENTER;
    vivid_node(ui, parent, n);
}

VividId vivid_dropzone(Vivid *ui, VividId parent, VividDropzone p) {
    const VividTheme *t = vivid_theme(ui);
    const VvWire wire = VV_WIRE(VV_KEYED(ui, parent, p, p.label), p);
    const Zone made = {wire, vv_accept(ui, p.accept), p.single, !p.no_click};
    const bool *no = refused(ui, wire.key);
    const bool over = ui->drag.live && ui->drag.over == wire.key, click = !p.no_click && !p.disabled;
    const char *label = p.label ? p.label : p.single ? "Drop a file here" : "Drop files here";
    if (!no) return VV_NONE;
    const bool near = click && vivid_key_hovered(ui, wire.key);
    VividNode n = {
        .role = p.no_click ? VV_GROUP : VV_BUTTON, .label = label, .id = wire.key, .align = VV_CENTER,
        .justify = VV_CENTER, .gap = 6, .padding = 16, .min_height = 140,
        .radius = vv_corner(t, VV_SCALE_AUTO), .border = 1, .dashed = true,
        .outline = over ? t->primary : near ? t->dimmed : t->border, .ring = t->primary,
        .fill = over ? vivid_mix(t->surface, t->primary, 0.08f) : near ? t->hover : t->surface,
        .focusable = !p.no_click, .handler = event, .context = vivid_copy(ui, &made, sizeof(made)),
        .accept = "files", .disabled = p.disabled, .fade = p.disabled ? 0.4f : 0,
        .cursor = click ? VV_CURSOR_POINTER : VV_CURSOR_AUTO,
    };
    if (p.height != 0) n.min_height = 0;
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    vv_icon(ui, id, p.icon ? p.icon : "cloud-upload", 26, over ? t->primary : t->dimmed);
    words(ui, id, label, t->text_size[1], t->text);
    const char *hint = *no && !p.hint ? "That kind of file can't be used here" : p.hint;
    if (hint) words(ui, id, hint, t->text_size[0], *no ? vv_ink(t, VV_DANGER) : t->dimmed);
    return id;
}

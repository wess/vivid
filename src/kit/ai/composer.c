#include "ai.h"
#include <vivid/kit/button.h>

typedef struct { VvWire wire; bool busy; } Prompt;

static bool blank(const char *text) {
    for (; *text; ++text) if (*text != ' ' && *text != '\n' && *text != '\t' && *text != '\r') return false;
    return true;
}

static bool submit(Vivid *ui, const Prompt *made) {
    const Prompt p = *made;
    const VividId id = vv_lookup(ui, p.wire.key);
    VividEditor *editor = id ? ui->nodes[id].desc.editor : NULL;
    if (!editor || p.busy || p.wire.disabled || blank(vivid_editor_text(editor))) return true;
    const size_t bytes = vivid_editor_length(editor);
    char *text = malloc(bytes + 1);
    if (!text) return true;
    memcpy(text, vivid_editor_text(editor), bytes);
    text[bytes] = 0;
    vivid_editor_replace(editor, 0, bytes, "");
    vv_send(ui, &p.wire, (VividEvent){.kind = VV_SUBMIT, .text = text});
    vv_send(ui, &p.wire, (VividEvent){.kind = VV_CHANGE, .text = ""});
    free(text);
    ui->dirty = true;
    return true;
}

static bool typed(Vivid *ui, const VividEvent *e, void *context) {
    const Prompt *p = context;
    if (e->kind == VV_SUBMIT) return submit(ui, p);
    return p->wire.on && p->wire.on(ui, e, p->wire.context);
}

static bool pressed(Vivid *ui, const VividEvent *e, void *context) {
    const Prompt *p = context;
    if (e->kind != VV_PRESS) return false;
    const VividKey key = p->wire.key;
    submit(ui, p);
    vivid_focus_key(ui, key);
    return true;
}

static bool stop(Vivid *ui, const VividEvent *e, void *context) {
    const Prompt *p = context;
    if (e->kind != VV_PRESS) return false;
    const VividKey key = p->wire.key;
    if (e->clicks < 2) vv_send(ui, &p->wire, (VividEvent){.kind = VV_DISMISS});
    vivid_focus_key(ui, key);
    return true;
}

static bool attach(Vivid *ui, const VividEvent *e, void *context) {
    const Prompt *p = context;
    if (e->kind == VV_PRESS) vv_send(ui, &p->wire, (VividEvent){.kind = VV_PRESS});
    return e->kind == VV_PRESS;
}

static bool escape(Vivid *ui, const VividEvent *e, void *context) {
    const Prompt *p = context;
    if (!p->busy || e->kind != VV_KEY_DOWN || e->keyboard != VV_ESCAPE || e->modifiers) return false;
    return vv_send(ui, &p->wire, (VividEvent){.kind = VV_DISMISS}) || true;
}

static VvNode *textbox(Vivid *ui, VividId from, VividKey key) {
    for (VividId id = from; id && id <= ui->count; ++id) if (ui->nodes[id].key == key) return &ui->nodes[id];
    return NULL;
}

VividId vivid_composer(Vivid *ui, VividId parent, VividComposer p) {
    const VividScale size = p.size ? p.size : VV_SM;
    const float side = ceilf(vv_metrics(size).text * 1.5f) + 16;
    const VvWire wire = VV_WIRE(VV_KEYED(ui, parent, p, "Composer"), p);
    Prompt *made = vivid_copy(ui, &(Prompt){wire, p.busy}, sizeof(*made));
    if (!made) return VV_NONE;
    VividNode n = {.width = VV_FILL, .gap = 4, .align = VV_STRETCH, .handler = escape, .context = made};
    VV_PLACE(n, p);
    if (!n.label) n.label = "Message";
    const VividId box = vivid_node(ui, parent, n);
    const VividId row = VV_NODE(ui, box, .flow = VV_ROW, .align = VV_ALIGN_END, .gap = 8);
    const VividId area = vivid_textarea(ui, row, (VividTextArea){.id = wire.key, .grow = 1, .width = 1,
        .min_width = 1, .alt = n.label, .value = p.value, .editor = p.editor,
        .placeholder = p.placeholder ? p.placeholder : "Send a message\u2026", .size = size, .rows = 1,
        .autosize = true, .max_rows = p.max_rows ? p.max_rows : 12, .limit = p.limit, .submit = true,
        .autofocus = p.autofocus, .action = p.action, .index = p.index, .on = typed, .context = made,
        .disabled = p.disabled});
    VvNode *own = textbox(ui, area, wire.key);
    const bool ready = own && own->desc.editor && !blank(vivid_editor_text(own->desc.editor));
    if (own) own->desc.label = ui->nodes[box].desc.label;
    if (p.attachments)
        vivid_actionicon(ui, row, (VividActionIcon){.icon = "paperclip", .label = "Attach",
            .id = vivid_subkey(wire.key, "attach"), .size = size, .width = side, .height = side, .on = attach,
            .context = made, .disabled = p.disabled});
    if (p.busy)
        vivid_actionicon(ui, row, (VividActionIcon){.icon = "square", .label = "Stop",
            .id = vivid_subkey(wire.key, "stop"), .size = size, .width = side, .height = side,
            .variant = VV_FILLED, .color = VV_DANGER, .on = stop, .context = made, .disabled = p.disabled});
    else
        vivid_actionicon(ui, row, (VividActionIcon){.icon = "arrow-up", .label = "Send",
            .id = vivid_subkey(wire.key, "send"), .size = size, .width = side, .height = side,
            .variant = VV_FILLED, .color = VV_ACCENT, .on = pressed, .context = made,
            .disabled = p.disabled || !ready});
    if (p.hint) vivid_label(ui, box, (VividLabel){.text = p.hint, .size = VV_XS, .dimmed = true});
    return box;
}

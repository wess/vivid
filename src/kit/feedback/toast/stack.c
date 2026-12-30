#include "store.h"

static VividKey card_key(uint64_t id) { return vivid_indexkey(vivid_key("vivid toasts"), id); }

static bool close(Vivid *ui, const VividEvent *e, void *context) {
    return e->kind == VV_DISMISS && vv_toast_shut(ui, *(const uint64_t *)context);
}

static bool keys(Vivid *ui, const VividEvent *e, void *context) {
    return e->kind == VV_KEY_DOWN && e->keyboard == VV_ESCAPE &&
        vv_toast_shut(ui, *(const uint64_t *)context);
}

typedef struct { uint64_t id; VividEvent event; } Button;

static bool press(Vivid *ui, const VividEvent *e, void *context) {
    const Button *b = context;
    if (e->kind != VV_PRESS || !vv_toast_shut(ui, b->id)) return e->kind == VV_PRESS;
    VividEvent event = b->event;
    vv_cause(ui, &event);
    if (event.action) vv_app_event(ui, event);
    return true;
}

static void card(Vivid *ui, VividId stack, const VvToast *entry, float width, bool below) {
    const VividTheme *t = vivid_theme(ui);
    const VividToast *p = &entry->toast;
    const VividKey key = card_key(entry->id);
    const VividColor accent = vv_solid(t, p->color);
    const float in = vivid_enter(ui, vivid_subkey(key, "enter"), 0.18f, VV_EASE_OUT_CUBIC);
    uint64_t *id = vivid_copy(ui, &entry->id, sizeof(entry->id));
    if (!id) return;
    VividNode n = vv_note_card(t);
    n.id = key;
    n.label = p->title ? p->title : p->message;
    n.width = width;
    n.rigid = true;
    n.hit = VV_HIT_BLOCK;
    n.handler = keys;
    n.context = id;
    n.fade = 1 - in;
    n.shift.y = (1 - in) * (below ? 12 : -12);
    const VividId row = vivid_node(ui, stack, n);
    const VvWire wire = {.key = key, .on = close, .context = id};
    vv_note_bar(ui, row, accent);
    const VividId words = vv_note(ui, row, (VvNote){.title = p->title, .message = p->message, .icon = p->icon,
        .accent = accent, .ink = t->text, .text = t->dimmed, .dimmed = t->dimmed, .shut = &wire});
    if (!p->button) return;
    const Button made = {entry->id, {.kind = VV_PRESS, .ui = ui, .key = key,
        .action = p->action, .index = p->index}};
    vivid_pushbutton(ui, words, (VividPushButton){.label = p->button, .id = vivid_subkey(key, "button"),
        .size = VV_XS, .variant = VV_LIGHT, .color = p->color, .self = VV_SELF_START, .margin = {6, 0, 0, 0},
        .on = press, .context = vivid_copy(ui, &made, sizeof(made))});
}

VividId vivid_toaststack(Vivid *ui, VividId parent, VividToastStack p) {
    VvToasts *all = vv_toasts(ui);
    if (!all) return VV_NONE;
    vv_toasts_sweep(all);
    const unsigned limit = p.limit ? p.limit : 5;
    const bool below = p.place >= VV_TOAST_BOTTOMRIGHT;
    const VividAlign sides[] = {VV_ALIGN_END, VV_CENTER, VV_START};
    const double passed = ui->time - all->time;
    bool paused = false;
    unsigned shown = 0;
    for (const VvToast *t = all->first; t && shown < limit; t = t->next, ++shown)
        paused |= vivid_key_hovered(ui, card_key(t->id)) ||
            (ui->focus_visible && vivid_focus_within(ui, card_key(t->id)));
    shown = 0;
    for (VvToast *t = all->first; t && shown < limit; t = t->next) {
        const float seconds = t->toast.seconds != 0 ? t->toast.seconds : p.seconds != 0 ? p.seconds : 4;
        if (!t->started) { t->started = true; t->left = seconds; }
        else if (!all->paused) t->left -= (float)passed;
        if (seconds > 0 && t->left <= 0) { t->closed = true; continue; }
        if (seconds > 0 && !paused) vivid_animate_at(ui, ui->time + (double)t->left);
        shown++;
    }
    vv_toasts_sweep(all);
    all->time = ui->time;
    all->paused = paused;
    if (!all->first) return VV_NONE;
    const VividId layer = VV_NODE(ui, parent, .layer = vv_above(ui, parent, VV_LAYER_NOTICE),
        .width = VV_FILL, .height = VV_FILL, .padding = 16, .gap = 10, .align = sides[(unsigned)p.place % 3],
        .justify = below ? VV_ALIGN_END : VV_START, .reverse = below);
    const float width = fmaxf(0, fminf(p.width > 0 ? p.width : 320, ui->width - 32));
    shown = 0;
    for (const VvToast *t = all->first; t && shown < limit; t = t->next, ++shown)
        card(ui, layer, t, width, below);
    return VV_NONE;
}

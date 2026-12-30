#include "../devtools.h"

static bool reach(VvPanel *p, VividId id) {
    if (id < p->mark_count) return true;
    const unsigned count = p->mark_count ? p->mark_count * 2 : 512, need = id >= count ? id + 1 : count;
    VvMark *grown = realloc(p->marks, need * sizeof(*grown));
    if (!grown) return false;
    memset(grown + p->mark_count, 0, (need - p->mark_count) * sizeof(*grown));
    p->marks = grown;
    p->mark_count = need;
    return true;
}

void vv_dev_here(VvProbe *probe, Vivid *ui, const char *name, const char *file, int line) {
    const VvDev *dev = (const VvDev *)(void *)probe;
    const unsigned id = ui->count + 1;
    if (id > VV_MAX_NODES) return;
    for (VvPanel *p = dev->panels; p; p = p->next) {
        if (p->target != ui || !reach(p, id)) continue;
        for (unsigned i = id; i <= p->mark_last && i < p->mark_count; ++i) p->marks[i].frame = 0;
        p->mark_last = id;
        p->marks[id] = (VvMark){ui->frame, name, file, line, 0};
    }
}

static VvMark *marked(VvPanel *p, const Vivid *ui, VividId id) {
    if (!reach(p, id)) return NULL;
    if (p->noted != ui->frame) {
        p->notes.count = 0;
        p->notes.used = 0;
        p->noted = ui->frame;
    }
    if (p->marks[id].frame != ui->frame) p->marks[id] = (VvMark){.frame = ui->frame};
    if (id > p->mark_last) p->mark_last = id;
    return &p->marks[id];
}

static bool brief(VvOptionKind kind) {
    return kind == VV_OPTION_FLAG || kind == VV_OPTION_WORD || kind == VV_OPTION_COLOR;
}

void vv_dev_given(VvProbe *probe, Vivid *ui, const char *type, const void *options) {
    const VvDev *dev = (const VvDev *)(void *)probe;
    const VvOptions *known = NULL;
    const VividId id = ui->count + 1;
    if (id > VV_MAX_NODES) return;
    for (VvPanel *p = dev->panels; p; p = p->next) {
        if (p->target != ui || (!known && !(known = vv_dev_options_find(type)))) continue;
        VvMark *mark = marked(p, ui, id);
        for (size_t i = 0; mark && i < known->count; ++i) {
            char text[VV_OPTION_ROOM];
            if (vv_dev_option_read(&known->items[i], options, text))
                vv_dev_note(&p->notes, &mark->notes, known->items[i].name, text, brief(known->items[i].kind));
        }
    }
}

bool vivid_dev_watching(const Vivid *ui) {
    const VvDev *dev = vv_dev(ui);
    for (const VvPanel *p = dev ? dev->panels : NULL; p; p = p->next) if (p->target == ui) return true;
    return false;
}

void vivid_dev_attribute(Vivid *ui, VividId node, const char *name, const char *value) {
    const VvDev *dev = vv_dev(ui);
    if (!dev || !ui->building || !node || node > ui->count || !name || !*name || !value) return;
    for (VvPanel *p = dev->panels; p; p = p->next) {
        VvMark *mark = p->target == ui ? marked(p, ui, node) : NULL;
        if (mark) vv_dev_note(&p->notes, &mark->notes, name, value, true);
    }
}

typedef struct { VvDev *dev; Vivid *window; uint64_t serial; } Watch;

static void gone(void *state) {
    const Watch *w = state;
    VvPanel *p = w->dev ? w->dev->panels : NULL;
    while (p && p->serial != w->serial) p = p->next;
    if (!p || p->target != w->window || p->ui == p->target) return;
    p->lost = p->target;
    p->target = NULL;
    p->picking = false;
    p->ui->dirty = true;
    vivid_wake(p->ui);
}

void vv_dev_view(VvProbe *probe, Vivid *ui) {
    VvDev *dev = (VvDev *)(void *)probe;
    vv_dev_pace(dev, ui);
    for (VvPanel *p = dev->panels; p; p = p->next) {
        if (p->target != ui || (p->ui == ui && p->built != ui->frame)) continue;
        if (p->ui != ui) {
            Watch *w = vivid_state(ui, vivid_subkey(p->veil, "watch"), sizeof(*w), gone);
            if (w) *w = (Watch){dev, ui, p->serial};
        }
        vv_dev_panel_veil(ui, p);
    }
}

static bool moved(const VvPanel *p) {
    if (!p->lit.element) return false;
    const uint32_t at = vv_dev_tree_find(&p->tree, p->lit.element);
    return at == UINT32_MAX || memcmp(&p->tree.items[at].rect, &p->lit.rect, sizeof(VividRect)) != 0;
}

void vv_dev_frame(VvProbe *probe, Vivid *ui) {
    VvDev *dev = (VvDev *)(void *)probe;
    bool inspected = false, echo = false;
    for (const VvPanel *p = dev->panels; p; p = p->next) {
        inspected |= p->target == ui;
        echo |= p->target == ui && p->ui == ui && p->echo == ui->frame;
    }
    if (!inspected) return;
    const bool record = dev->recording && !echo;
    bool pushed = false;
    for (VvPanel *p = dev->panels; p; p = p->next) {
        if (p->target != ui) continue;
        const bool changed = vv_dev_panel_read(p);
        if (record && !pushed) { vv_dev_frame_push(dev, ui, p->elements); pushed = true; }
        const bool late = moved(p);
        if (changed || pushed) vv_dev_panel_redraw(p);
        if (late) ui->dirty = true;
    }
}

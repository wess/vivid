#include "transfer.h"

static bool here(const VvSide *s, int64_t index) {
    return vv_set_has(&s->of->chosen, index) == (s->side == 1);
}

static void mark(VvMarks *m, const VvPick *pick, bool on) {
    if (!pick->disabled && pick->index >= 0 && (size_t)pick->index < m->count) m->checked[pick->index] = on;
}

static bool marked(const VvMarks *m, const VvPick *pick) {
    return pick->index >= 0 && (size_t)pick->index < m->count && m->checked[pick->index];
}

static bool move(Vivid *ui, VvSide *s, VvMarks *m, int64_t at) {
    VvTransfer *t = s->of;
    const size_t most = s->total;
    int64_t *moved = vv_alloc(&ui->arena, (most + 1) * sizeof(*moved));
    size_t n = 0;
    if (!moved) return false;
    for (size_t i = 0; i < m->count && n < most; ++i)
        if (m->checked[i] && here(s, (int64_t)i)) { moved[n++] = (int64_t)i; m->checked[i] = false; }
    if (!n && at >= 0 && (size_t)at < s->picks.count && !s->picks.shown[at].disabled &&
        here(s, s->picks.shown[at].index))
        moved[n++] = s->picks.shown[at].index;
    if (!n) return true;
    const bool right = s->side == 0;
    int64_t *all = vv_alloc(&ui->arena, (t->chosen.count + n) * sizeof(*all));
    size_t count = 0, i = 0;
    if (!all) return false;
    for (size_t j = 0; j < t->chosen.count; ++j) {
        const int64_t item = t->chosen.items[j];
        while (right && i < n && moved[i] < item) all[count++] = moved[i++];
        while (!right && i < n && moved[i] < item) i++;
        if (right || i == n || moved[i] != item) all[count++] = item;
    }
    while (right && i < n) all[count++] = moved[i++];
    t->chosen = (VividChoices){all, count};
    VividChoices data = t->chosen;
    vv_send(ui, &t->wire, (VividEvent){.kind = VV_CHANGE, .value = right, .data = &data});
    return ui->dirty = true;
}

static bool every(Vivid *ui, const VvSide *s, VvMarks *m) {
    bool full = true;
    for (size_t i = 0; i < s->picks.count; ++i)
        full &= s->picks.shown[i].disabled || marked(m, &s->picks.shown[i]);
    for (size_t i = 0; i < s->picks.count; ++i) mark(m, &s->picks.shown[i], !full);
    return ui->dirty = true;
}

bool vv_side_keys(Vivid *ui, const VividEvent *e, void *context) {
    VvSide *s = context;
    VvMarks *m = vv_marks(ui, s->of->wire.key);
    if (!m) return false;
    VvList *l = &m->lists[s->side];
    if (e->kind == VV_FOCUS) {
        if (e->value > 0 && l->at < 0) l->at = vv_picks_first(&s->picks);
        ui->dirty = true;
        return false;
    }
    if (vv_list_key(ui, l, e, s->picks.shown, s->picks.count, vv_pick_row) ||
            vv_popup_key(ui, l, e, &s->picks)) return true;
    if (e->kind != VV_KEY_DOWN) return false;
    const unsigned held = e->modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER);
    if (e->keyboard == 'a' && held == VV_COMMAND) return every(ui, s, m);
    if (held) return false;
    if (e->keyboard == VV_ENTER) return move(ui, s, m, l->at);
    if (e->keyboard != VV_SPACE) return false;
    if (l->at >= 0 && (size_t)l->at < s->picks.count)
        mark(m, &s->picks.shown[l->at], !marked(m, &s->picks.shown[l->at]));
    return ui->dirty = true;
}

bool vv_side_row(Vivid *ui, const VividEvent *e, void *context) {
    VvSide *s = context;
    VvMarks *m = vv_marks(ui, s->of->wire.key);
    if (!m || e->kind != VV_PRESS || e->index < 0 || (size_t)e->index >= s->picks.count) return false;
    VvList *l = &m->lists[s->side];
    const bool on = !marked(m, &s->picks.shown[e->index]);
    int64_t from = e->index, to = e->index;
    if ((e->modifiers & VV_SHIFT) && l->at >= 0 && (size_t)l->at < s->picks.count) {
        if (l->at < from) from = l->at; else to = l->at;
    }
    for (int64_t i = from; i <= to; ++i) mark(m, &s->picks.shown[i], on);
    l->at = e->index;
    vv_focus(ui, vv_lookup(ui, vv_side_key(s, "list")), false);
    return ui->dirty = true;
}

bool vv_side_all(Vivid *ui, const VividEvent *e, void *context) {
    const VvSide *s = context;
    VvMarks *m = vv_marks(ui, s->of->wire.key);
    return m && e->kind == VV_PRESS && every(ui, s, m);
}

bool vv_side_move(Vivid *ui, const VividEvent *e, void *context) {
    VvSide *s = context;
    VvMarks *m = vv_marks(ui, s->of->wire.key);
    return m && e->kind == VV_PRESS && move(ui, s, m, -1);
}

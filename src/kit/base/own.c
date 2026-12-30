#include "../kit.h"

void *vv_own_state(Vivid *ui, VividKey key, const char *name, size_t bytes) {
    typedef struct { uint64_t frame; unsigned turn; } Turns;
    const VividKey shared = vivid_subkey(key, name);
    Turns *t = vivid_state(ui, shared, sizeof(*t), NULL);
    if (!t) return NULL;
    *t = (Turns){ui->frame, t->frame == ui->frame ? t->turn + 1 : 0};
    return vivid_state(ui, vivid_indexkey(shared, t->turn), bytes, NULL);
}

static bool differ(VividSize a, VividSize b) { return fabsf(a.w - b.w) > 0.5f || fabsf(a.h - b.h) > 0.5f; }

bool vv_resized(Vivid *ui, VividKey key, VividSize used, VividRect bounds) {
    VividSize *last = vv_own_state(ui, key, "sized", sizeof(*last));
    if (!last) return false;
    const VividSize now = {bounds.w, bounds.h};
    const bool changed = differ(*last, now);
    *last = now;
    return changed && differ(used, now);
}

#include "store.h"

static void discard(VvToast *t) {
    free(t->words);
    free(t);
}

static void drop(void *data) {
    VvToasts *all = data;
    while (all->first) {
        VvToast *next = all->first->next;
        discard(all->first);
        all->first = next;
    }
}

VvToasts *vv_toasts(Vivid *ui) { return vivid_state(ui, vivid_key("vivid toasts"), sizeof(VvToasts), drop); }

void vv_toasts_sweep(VvToasts *all) {
    for (VvToast **at = &all->first; *at;) {
        VvToast *t = *at;
        if (!t->closed) { at = &t->next; continue; }
        *at = t->next;
        discard(t);
    }
}

static VvToasts *outside(Vivid *ui) { return ui && !ui->building ? vv_toasts(ui) : NULL; }

static bool keep(VvToast *t) {
    const char **parts[] = {&t->toast.message, &t->toast.title, &t->toast.icon, &t->toast.button};
    size_t bytes = 0;
    for (size_t i = 0; i < 4; ++i) {
        const size_t length = *parts[i] ? strlen(*parts[i]) + 1 : 0;
        if (length > SIZE_MAX - bytes) return false;
        bytes += length;
    }
    if (bytes && !(t->words = malloc(bytes))) return false;
    for (size_t i = 0, at = 0; i < 4; ++i) {
        if (!*parts[i]) continue;
        const size_t length = strlen(*parts[i]) + 1;
        memcpy(t->words + at, *parts[i], length);
        *parts[i] = t->words + at;
        at += length;
    }
    return true;
}

uint64_t vivid_toast(Vivid *ui, VividToast toast) {
    VvToasts *all = outside(ui);
    VvToast *made = all ? calloc(1, sizeof(*made)) : NULL;
    if (!made) return 0;
    made->toast = toast;
    if (!keep(made)) { free(made); return 0; }
    VvToast **at = &all->first;
    while (*at && !(toast.replace && (*at)->id == toast.replace && !(*at)->closed)) at = &(*at)->next;
    /* A handler may still be reading the toast that this one replaces. */
    if (*at) (*at)->closed = true;
    made->id = *at ? toast.replace : ++all->last;
    made->next = *at;
    *at = made;
    ui->dirty = true;
    return made->id;
}

bool vv_toast_shut(Vivid *ui, uint64_t id) {
    const VvToasts *all = outside(ui);
    for (VvToast *t = all ? all->first : NULL; t; t = t->next) {
        if (t->closed || t->id != id) continue;
        t->closed = true;
        ui->dirty = true;
        return true;
    }
    return false;
}

bool vivid_toast_close(Vivid *ui, uint64_t toast) { return vv_toast_shut(ui, toast); }

void vivid_toast_clear(Vivid *ui) {
    const VvToasts *all = outside(ui);
    if (!all) return;
    for (VvToast *t = all->first; t; t = t->next) t->closed = true;
    ui->dirty = true;
}

size_t vivid_toast_count(Vivid *ui) {
    const VvToasts *all = ui ? vv_toasts(ui) : NULL;
    size_t count = 0;
    for (const VvToast *t = all ? all->first : NULL; t; t = t->next) count += !t->closed;
    return count;
}

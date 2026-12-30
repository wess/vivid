#include "../kit.h"
#include <vivid/kit/overlay.h>

typedef struct Entry {
    struct Entry *next;
    VividDialog dialog;
    char *texts;
    uint64_t id;
    bool closed;
} Entry;
typedef struct { Entry *first; uint64_t last; } Host;

static void discard(Entry *e) {
    if (e->dialog.drop) e->dialog.drop(e->dialog.context);
    free(e->texts);
    free(e);
}

static void drop(void *data) {
    Host *h = data;
    while (h->first) {
        Entry *next = h->first->next;
        discard(h->first);
        h->first = next;
    }
}

static Host *host(Vivid *ui) { return vivid_state(ui, vivid_key("vivid dialogs"), sizeof(Host), drop); }

static bool own(Entry *e) {
    const char **const texts[] = {&e->dialog.title, &e->dialog.message,
        &e->dialog.confirm, &e->dialog.cancel};
    enum { TEXTS = sizeof(texts) / sizeof(*texts) };
    size_t bytes[TEXTS], used = 0;
    for (unsigned i = 0; i < TEXTS; ++i) used += bytes[i] = *texts[i] ? strlen(*texts[i]) + 1 : 0;
    if (!used) return true;
    char *at = e->texts = malloc(used);
    for (unsigned i = 0; at && i < TEXTS; ++i) {
        if (!bytes[i]) continue;
        memcpy(at, *texts[i], bytes[i]);
        *texts[i] = at;
        at += bytes[i];
    }
    return e->texts != NULL;
}

uint64_t vivid_dialog(Vivid *ui, VividDialog d) {
    Host *h = ui && !ui->building ? host(ui) : NULL;
    Entry *e = h ? calloc(1, sizeof(*e)) : NULL;
    if (!e) return 0;
    e->dialog = d;
    if (!own(e)) { free(e); return 0; }
    e->id = ++h->last;
    Entry **end = &h->first;
    while (*end) end = &(*end)->next;
    *end = e;
    ui->dirty = true;
    return e->id;
}

/* A closed dialog stays in the list until the next frame, because its own handler may be running. */
bool vivid_dialog_close(Vivid *ui, uint64_t id) {
    const Host *h = ui && !ui->building ? host(ui) : NULL;
    Entry *found = NULL;
    for (Entry *e = h ? h->first : NULL; e; e = e->next) if (!e->closed && (!id || e->id == id)) found = e;
    if (!found) return false;
    found->closed = true;
    ui->dirty = true;
    return true;
}

size_t vivid_dialog_count(Vivid *ui) {
    const Host *h = ui ? host(ui) : NULL;
    size_t count = 0;
    for (const Entry *e = h ? h->first : NULL; e; e = e->next) count += !e->closed;
    return count;
}

static bool shut(Vivid *ui, const VividEvent *e, void *context) {
    const uint64_t id = *(const uint64_t *)context;
    const Host *h = host(ui);
    const Entry *entry = h ? h->first : NULL;
    while (entry && entry->id != id) entry = entry->next;
    if ((e->kind != VV_DISMISS && e->kind != VV_SUBMIT) || !entry || entry->closed) return false;
    VividEvent done = {.kind = e->kind, .key = e->key, .action = entry->dialog.action,
        .index = entry->dialog.index};
    vv_cause(ui, &done);
    vivid_dialog_close(ui, id);
    if (done.action) vv_app_event(ui, done);
    return true;
}

static VividId show(Vivid *ui, VividId parent, const Entry *e) {
    const VividDialog *d = &e->dialog;
    const VividKey key = vivid_indexkey(vivid_key("vivid dialogs"), e->id);
    uint64_t *id = vivid_copy(ui, &e->id, sizeof(e->id));
    if (!id) return VV_NONE;
    if (d->kind == VV_DIALOG_DRAWER)
        return vivid_drawer(ui, parent, (VividDrawer){.title = d->title, .id = key, .open = !e->closed,
            .sticky = d->sticky, .no_close = d->no_close, .side = d->side, .size = d->size,
            .padding = d->padding, .width = d->width, .height = d->height, .on = shut, .context = id});
    if (e->closed) return VV_NONE;
    if (d->kind == VV_DIALOG_CONFIRM)
        return vivid_confirmmodal(ui, parent, (VividConfirmModal){.title = d->title, .message = d->message,
            .confirm = d->confirm, .cancel = d->cancel, .danger = d->danger, .id = key, .open = true,
            .size = d->size, .padding = d->padding, .radius = d->radius, .width = d->width,
            .height = d->height, .on = shut, .context = id});
    return vivid_modal(ui, parent, (VividModal){.title = d->title, .id = key, .open = true,
        .sticky = d->sticky, .no_close = d->no_close, .size = d->size, .padding = d->padding,
        .radius = d->radius, .width = d->width, .height = d->height, .on = shut, .context = id});
}

VividId vivid_overlayhost(Vivid *ui, VividId parent, VividOverlayHost p) {
    Host *h = host(ui);
    VividNode n = {.id = p.id ? p.id : vivid_key(p.key), .absolute = true};
    const VividId id = h ? vivid_node(ui, parent, n) : VV_NONE;
    for (Entry **at = h ? &h->first : NULL; at && *at;) {
        Entry *e = *at;
        const VividId body = show(ui, id, e);
        if (e->closed && body == VV_NONE) { *at = e->next; discard(e); continue; }
        if (e->dialog.body && body != VV_NONE) e->dialog.body(ui, body, e->dialog.context);
        at = &e->next;
    }
    return id;
}

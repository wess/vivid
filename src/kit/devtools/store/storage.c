#include "store.h"

enum { COLUMNS = 8, ID = 256, VALUE = 16 * 1024 };

typedef struct { const VividDevStorage *storage; size_t count; } Input;

static size_t length(const char *text) { return text ? strlen(text) : 0; }

static size_t columns_of(const VividDevStorage *s) {
    return !s->columns ? 0 : s->column_count < COLUMNS ? s->column_count : COLUMNS;
}

static VividDevEntry pack(VvPack *p, const VividDevEntry *from, size_t columns) {
    VividDevEntry e = {vv_dev_pack_text(p, from->key ? from->key : "", 1024),
        vv_dev_pack_text(p, from->value ? from->value : "", VALUE), NULL};
    if (!from->extra || !columns) return e;
    const char **extra = vv_dev_pack_room(p, columns * sizeof(*extra));
    for (size_t c = 0; c < columns; ++c) {
        const char *text = vv_dev_pack_text(p, from->extra[c] ? from->extra[c] : "", 256);
        if (extra) extra[c] = text;
    }
    e.extra = (const char *const *)extra;
    return e;
}

static void fill(VvPack *p, const void *input, double time) {
    const Input *in = input;
    VividDevStorage s = *in->storage;
    const VividDevEntry *from = s.entries;
    size_t size = 0;
    (void)time;
    VvStorageRecord *out = vv_dev_pack_room(p, sizeof(*out));
    s.id = vv_dev_pack_text(p, s.id, ID);
    s.name = vv_dev_pack_text(p, s.name ? s.name : in->storage->id, ID);
    if ((unsigned)s.kind >= VV_DEV_STORES) s.kind = VV_DEV_LOCAL;
    s.column_count = columns_of(&s);
    const char **columns = vv_dev_pack_room(p, s.column_count * sizeof(*columns));
    for (size_t c = 0; c < s.column_count; ++c) {
        const char *name = vv_dev_pack_text(p, s.columns[c] ? s.columns[c] : "", 64);
        if (columns) columns[c] = name;
    }
    VividDevEntry *entries = vv_dev_pack_room(p, in->count * sizeof(*entries));
    for (size_t i = 0; i < in->count; ++i) {
        const VividDevEntry e = pack(p, &from[i], s.column_count);
        if (!entries) continue;
        entries[i] = e;
        size += length(from[i].key) + length(from[i].value);
    }
    if (!out) return;
    s.columns = (const char *const *)columns;
    s.entries = entries;
    s.count = in->count;
    *out = (VvStorageRecord){.storage = s, .total = in->storage->count, .size = size};
}

static unsigned find(const VvDev *dev, const char *id) {
    unsigned i = 0;
    while (i < dev->domain_count && strcmp(dev->domains[i]->storage.id, id)) i++;
    return i;
}

static size_t fitting(const VividDevStorage *storage, size_t room) {
    VvPack head = {0}, rest = {0};
    fill(&head, &(Input){storage, 0}, 0);
    const size_t columns = columns_of(storage), all = storage->entries ? storage->count : 0;
    size_t count = 0;
    while (count < all) {
        pack(&rest, &storage->entries[count], columns);
        if (head.used + (count + 1) * sizeof(VividDevEntry) + rest.used > room) break;
        count++;
    }
    return count;
}

static VvStorageRecord *fit(const VividDevStorage *storage, size_t room) {
    const Input in = {storage, fitting(storage, room)};
    VvStorageRecord *record = (VvStorageRecord *)(void *)vv_dev_pack_record(fill, &in, 0);
    if (!record || record->head.bytes <= room) return record;
    free(record);
    return NULL;
}

typedef struct { char text[ID + 4]; } Id;
static const char *cut(Id *out, const char *id) {
    return vv_dev_pack_text(&(VvPack){.base = out->text}, id, ID);
}

void vivid_dev_storage(Vivid *ui, VividDevStorage storage) {
    VvDev *dev = vv_dev(ui);
    Id id;
    if (!dev || !storage.id || !*storage.id) return;
    storage.id = cut(&id, storage.id);
    vv_dev_lock(dev);
    const unsigned at = find(dev, storage.id);
    const size_t old = at < dev->domain_count ? dev->domains[at]->head.bytes : 0;
    VvStorageRecord *record = at < VV_DEV_DOMAINS ? fit(&storage,
        dev->domain_room - (dev->domain_bytes - old)) : NULL;
    if (record) {
        if (old) free(dev->domains[at]);
        else dev->domain_count++;
        dev->domains[at] = record;
        dev->domain_bytes += record->head.bytes - old;
        record->head.id = ++dev->next;
        vv_dev_tell(dev);
    }
    vv_dev_unlock(dev);
}

void vivid_dev_storage_remove(Vivid *ui, const char *id) {
    VvDev *dev = vv_dev(ui);
    Id own;
    if (!dev || !id) return;
    vv_dev_lock(dev);
    const unsigned at = find(dev, cut(&own, id));
    if (at < dev->domain_count) {
        dev->domain_bytes -= dev->domains[at]->head.bytes;
        free(dev->domains[at]);
        memmove(dev->domains + at, dev->domains + at + 1, (--dev->domain_count - at) * sizeof(*dev->domains));
        vv_dev_tell(dev);
    }
    vv_dev_unlock(dev);
}

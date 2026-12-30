#include "../devtools.h"

static const char *const kinds[VV_DEV_STORES] = {"Local storage", "Session storage", "Cookies",
    "Databases", "Caches"};
static const char *const icons[VV_DEV_STORES] = {"hard-drive", "clock", "cookie", "database", "package"};

static uint64_t number(const VvStorageRecord *r) { return vivid_key(r->storage.id); }

static void choose(Vivid *ui, VvPanel *p, uint64_t id) {
    (void)ui;
    p->chosen[VV_DEV_STORAGE] = id;
    p->pills[VV_DEV_STORAGE] = 0;
}

static void entry(Vivid *ui, VvPanel *p, uint64_t id) { (void)ui; p->pills[VV_DEV_STORAGE] = (unsigned)id; }

typedef struct { const VvPanel *p; const VvStorageRecord *items[VV_DEV_DOMAINS]; uint64_t ids[VV_DEV_DOMAINS];
    unsigned count; } Domains;

static void domain(Vivid *ui, VividId parent, size_t i, void *data) {
    const Domains *d = data;
    const VvInk *ink = &d->p->ink;
    const VividDevStorage *s = &d->items[i]->storage;
    const bool on = d->ids[i] == d->p->chosen[VV_DEV_STORAGE];
    const VividColor text = on ? ink->on_selected : ink->text, dim = on ? ink->on_selected : ink->dim;
    VV_NODE(ui, parent, .width = 8, .rigid = true);
    vv_icon(ui, parent, icons[s->kind], 12, dim);
    vv_dev_cell(ui, parent, d->p, s->name, VV_FLEX(1), text, false);
    vv_dev_cell(ui, parent, d->p, vv_dev_count(ui, d->items[i]->total, "", ""), 0, dim, true);
}

typedef struct { const VvPanel *p; const VvStorageRecord *r; const uint32_t *rows; uint64_t *ids; } Entries;

static void row(Vivid *ui, VividId parent, size_t i, void *data) {
    const Entries *e = data;
    const VvInk *ink = &e->p->ink;
    const VividDevStorage *s = &e->r->storage;
    const VividDevEntry *item = &s->entries[e->rows[i]];
    const bool on = e->ids[i] == e->p->pills[VV_DEV_STORAGE];
    vv_dev_cell(ui, parent, e->p, item->key, 180, on ? ink->on_selected : ink->property, false);
    vv_dev_cell(ui, parent, e->p, item->value, VV_FLEX(1), on ? ink->on_selected : ink->text, false);
    for (size_t c = 0; c < s->column_count; ++c)
        vv_dev_cell(ui, parent, e->p, item->extra ? item->extra[c] : "", 120,
            on ? ink->on_selected : ink->dim, false);
}

static bool matches(const VividDevEntry *e, const char *filter) {
    return vv_dev_has(e->key, filter) || vv_dev_has(e->value, filter);
}

static void table(Vivid *ui, VividId parent, VvPanel *p, const VvStorageRecord *r) {
    const VividDevStorage *s = &r->storage;
    VvColumn columns[16] = {{"Key", 180, false}, {"Value", VV_FLEX(1), false}};
    unsigned count = 2;
    for (size_t c = 0; c < s->column_count && count < 16; ++c)
        columns[count++] = (VvColumn){s->columns[c], 120, false};
    uint32_t *rows = vv_alloc(&ui->arena, (s->count + 1) * sizeof(*rows));
    uint64_t *ids = vv_alloc(&ui->arena, (s->count + 1) * sizeof(*ids));
    size_t shown = 0;
    for (size_t i = 0; rows && ids && i < s->count; ++i) {
        if (!matches(&s->entries[i], p->filters[VV_DEV_STORAGE])) continue;
        rows[shown] = (uint32_t)i;
        ids[shown++] = i + 1;
    }
    if (shown) {
        vv_dev_head(ui, parent, p, columns, count);
        Entries e = {p, r, rows, ids};
        vv_dev_rows(ui, parent, (VvRows){.panel = p, .part = "entries", .label = s->name, .row = row,
            .data = &e, .ids = ids, .count = shown, .current = p->pills[VV_DEV_STORAGE], .role = VV_TABLE,
            .choose = entry, .striped = true});
        if (p->pills[VV_DEV_STORAGE] && p->pills[VV_DEV_STORAGE] <= s->count) {
            const VividDevEntry *e_at = &s->entries[p->pills[VV_DEV_STORAGE] - 1];
            const VividId below = VV_NODE(ui, parent, .height = 110, .align = VV_STRETCH, .rigid = true,
                .outline = p->ink.line, .borders = {1, 0, 0, 0}, .pad = {1, 0, 0, 0});
            vv_dev_section(ui, below, p, e_at->key);
            VividNode n = vv_dev_code(p, e_at->value, p->ink.text);
            n.wrap = n.rigid = true;
            n.padding = 8;
            vivid_node(ui, vv_dev_scroll(ui, below, p, "value", "Value"), n);
        }
    } else {
        vv_dev_empty(ui, parent, p, s->count ? "No entry matches" : "This domain is empty");
    }
    const VividId bar = vivid_node(ui, parent, vv_dev_bar(p, 23, true));
    const char *entries = r->total > s->count ? vivid_format(ui, "%s of %s",
        vv_dev_count(ui, s->count, "", ""), vv_dev_count(ui, r->total, "entry", "entries")) : vv_dev_count(ui,
        r->total, "entry", "entries");
    vivid_node(ui, bar, vv_dev_words(p, entries, p->ink.dim));
    vivid_node(ui, bar, vv_dev_words(p, vv_dev_bytes(ui, r->size), p->ink.dim));
}

void vv_dev_tab_storage(Vivid *ui, VividId parent, VvPanel *p) {
    VvDev *dev = p->dev;
    vv_dev_lock(dev);
    Domains d = {.p = p};
    const VvStorageRecord *chosen = NULL;
    for (unsigned kind = 0; kind < VV_DEV_STORES; ++kind)
        for (unsigned i = 0; i < dev->domain_count; ++i) {
            if ((unsigned)dev->domains[i]->storage.kind != kind) continue;
            d.items[d.count] = dev->domains[i];
            d.ids[d.count] = number(dev->domains[i]);
            if (d.ids[d.count++] == p->chosen[VV_DEV_STORAGE]) chosen = dev->domains[i];
        }
    if (!chosen && d.count) { chosen = d.items[0]; choose(ui, p, d.ids[0]); }
    if (chosen) {
        const VividId split = VV_NODE(ui, parent, .flow = VV_ROW, .width = VV_FILL,
            .height = VV_FLEX(1), .align = VV_STRETCH);
        const VividId side = VV_NODE(ui, split, .width = vv_dev_panel_width(p) < 480 ? 150 : 210,
            .rigid = true, .align = VV_STRETCH, .fill = p->ink.chrome, .outline = p->ink.line, .borders = {0,
            1, 0, 0}, .pad = {0, 1, 0, 0}, .clip = true);
        vv_dev_section(ui, side, p, "Domains");
        vv_dev_rows(ui, side, (VvRows){.panel = p, .part = "domains", .label = "Domains", .row = domain,
            .data = &d, .ids = vivid_copy(ui, d.ids, d.count * sizeof(*d.ids)), .count = d.count,
            .current = p->chosen[VV_DEV_STORAGE], .choose = choose});
        const VividId main = VV_NODE(ui, split, .width = VV_FLEX(1), .align = VV_STRETCH, .clip = true);
        const VividId bar = vivid_node(ui, main, vv_dev_bar(p, 28, false));
        VividNode title = vv_dev_words(p, kinds[chosen->storage.kind], p->ink.dim);
        title.width = VV_FLEX(1);
        title.ellipsis = true;
        vivid_node(ui, bar, title);
        vv_dev_filter(ui, bar, p, VV_DEV_STORAGE, "Filter entries");
        table(ui, main, p, chosen);
    } else {
        vv_dev_empty(ui, parent, p,
            "No storage was reported. An application adds a domain with vivid_dev_storage.");
    }
    vv_dev_unlock(dev);
}

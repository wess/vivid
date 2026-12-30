#include "../devtools.h"

typedef struct { const char *file; int line; } Entry;
typedef struct { Entry *items; size_t count, capacity; } Files;

static void add(Vivid *ui, Files *f, const char *file, int line) {
    enum { MOST = 20000 };
    if (!file || !*file) return;
    if (f->count && !strcmp(f->items[f->count - 1].file, file)) {
        if (line < f->items[f->count - 1].line) f->items[f->count - 1].line = line;
        return;
    }
    if (f->count == f->capacity) {
        const size_t room = f->capacity ? f->capacity * 2 : 64;
        Entry *grown = room <= MOST ? vv_alloc(&ui->arena, room * sizeof(*grown)) : NULL;
        if (!grown) return;
        if (f->count) memcpy(grown, f->items, f->count * sizeof(*grown));
        f->items = grown;
        f->capacity = room;
    }
    f->items[f->count++] = (Entry){file, line};
}

static size_t folder(const char *file) {
    size_t n = 0;
    for (size_t i = 0; file[i]; ++i) if (file[i] == '/' || file[i] == '\\') n = i + 1;
    return n;
}

static int order(const void *a, const void *b) {
    const Entry *x = a, *y = b;
    const size_t m = folder(x->file), n = folder(y->file);
    const int by = strncmp(x->file, y->file, m > n ? m : n);
    if (m != n && by) return by;
    if (m == n && by) return by;
    const int name = strcmp(x->file, y->file);
    return name ? name : x->line - y->line;
}

/* The records keep their strings only while the caller holds the lock. */
static Files collect(Vivid *ui, const VvPanel *p) {
    Files f = {0};
    const VvDev *dev = p->dev;
    for (unsigned i = 0; i < p->tree.count; ++i) add(ui, &f, p->tree.items[i].file, p->tree.items[i].line);
    for (unsigned i = 0; i < dev->logs.count; ++i) {
        const VividDevSource s = ((const VvLogRecord *)(void *)vv_dev_ring_at(&dev->logs, i))->log.source;
        add(ui, &f, s.file, s.line);
    }
    for (unsigned i = 0; i < dev->requests.count; ++i) {
        const VividDevSource s = ((const VvRequestRecord *)(void *)vv_dev_ring_at(&dev->requests,
            i))->request.source;
        add(ui, &f, s.file, s.line);
    }
    for (unsigned i = 0; i < dev->events.count; ++i) {
        const VividDevSource s = ((const VvEventRecord *)(void *)vv_dev_ring_at(&dev->events,
            i))->event.source;
        add(ui, &f, s.file, s.line);
    }
    if (p->source.file) add(ui, &f, p->source.file, p->source.line);
    if (f.count) qsort(f.items, f.count, sizeof(*f.items), order);
    size_t kept = 0;
    for (size_t i = 0; i < f.count; ++i)
        if (!kept || strcmp(f.items[kept - 1].file, f.items[i].file)) f.items[kept++] = f.items[i];
    f.count = kept;
    return f;
}

typedef struct { const VvPanel *p; const Entry *items; const uint32_t *rows; const uint64_t *ids; } Rows;

static void file(Vivid *ui, VividId parent, size_t i, void *data) {
    const Rows *r = data;
    const VvInk *ink = &r->p->ink;
    const Entry *e = &r->items[r->rows[i]];
    const size_t n = folder(e->file);
    if (!r->ids[i]) {
        const char *name = n ? vivid_format(ui, "%.*s", (int)(n - 1 ? n - 1 : 1), e->file) : "This folder";
        VividNode title = vv_dev_words(r->p, vv_dev_elide(ui, name, 34), ink->dim);
        title.pad.left = 8;
        title.weight = 600;
        vivid_node(ui, parent, title);
        return;
    }
    const bool on = r->ids[i] == r->p->chosen[VV_DEV_SOURCES];
    VV_NODE(ui, parent, .width = 16, .rigid = true);
    vv_icon(ui, parent, "file-code", 12, on ? ink->on_selected : ink->dim);
    vv_dev_cell(ui, parent, r->p, e->file + n, VV_FLEX(1), on ? ink->on_selected : ink->text, false);
}

static void show(Vivid *ui, VvPanel *p, uint64_t id) {
    char *path = NULL;
    int line = 1;
    vv_dev_lock(p->dev);
    const Files f = collect(ui, p);
    for (size_t i = 0; i < f.count && !path; ++i) {
        if (vivid_key(f.items[i].file) != id) continue;
        path = vivid_copy(ui, f.items[i].file, strlen(f.items[i].file) + 1);
        line = f.items[i].line;
    }
    vv_dev_unlock(p->dev);
    if (path) vv_dev_panel_source(p, (VividDevSource){path, line});
}

static void code(Vivid *ui, VividId parent, size_t i, void *data) {
    const VvPanel *p = data;
    const VividId line = VV_NODE(ui, parent, .flow = VV_ROW, .align = VV_CENTER,
        .width = VV_FILL, .height = VV_FILL);
    const bool here = (int)i + 1 == p->source.line;
    if (here)
        VV_NODE(ui, line, .absolute = true, .width = VV_FILL, .height = VV_FILL,
            .fill = vivid_alpha(p->ink.warning, 0.2f));
    VividNode number = vv_dev_code(p, vivid_format(ui, "%zu", i + 1), here ? p->ink.text : p->ink.dim);
    number.width = 48;
    number.rigid = true;
    number.text_align = VV_TEXT_END;
    number.pad.right = 10;
    vivid_node(ui, line, number);
    VividNode text = vv_dev_code(p, p->file.text + p->file.lines[i], p->ink.text);
    text.width = VV_FLEX(1);
    text.clip = true;
    vivid_node(ui, line, text);
}

static void lines(Vivid *ui, VividId parent, VvPanel *p) {
    if (!p->file.path) { vv_dev_empty(ui, parent, p, "Select a file to read it"); return; }
    const VividId bar = vivid_node(ui, parent, vv_dev_bar(p, 24, false));
    VividNode path = vv_dev_code(p,
        vv_dev_elide(ui, p->file.path, (size_t)vv_max(vv_dev_panel_width(p) - 330, 160) / 7), p->ink.text);
    path.width = VV_FLEX(1);
    path.ellipsis = true;
    vivid_node(ui, bar, path);
    if (p->source.line > 0)
        vivid_node(ui, bar, vv_dev_words(p, vivid_format(ui, "Line %d", p->source.line), p->ink.dim));
    if (p->file.error) { vv_dev_empty(ui, parent, p, p->file.error); return; }
    const VividKey key = vv_dev_key(p, "code", vivid_key(p->file.path));
    if (p->file.show && p->source.line > 0)
        vivid_virtuallist_show(ui, key, (size_t)p->source.line - 1, VV_SHOW_CENTER);
    p->file.show = false;
    vivid_virtuallist(ui, parent, (VividVirtualList){.id = key, .label = "Source", .height = VV_FLEX(1),
        .count = p->file.count, .row = code, .data = p, .row_height = 17});
}

void vv_dev_tab_sources(Vivid *ui, VividId parent, VvPanel *p) {
    vv_dev_lock(p->dev);
    const Files f = collect(ui, p);
    uint32_t *rows = vv_alloc(&ui->arena, (f.count * 2 + 1) * sizeof(*rows));
    uint64_t *ids = vv_alloc(&ui->arena, (f.count * 2 + 1) * sizeof(*ids));
    size_t count = 0;
    for (size_t i = 0; rows && ids && i < f.count; ++i) {
        const size_t n = folder(f.items[i].file);
        if (!vv_dev_has(f.items[i].file, p->filters[VV_DEV_SOURCES])) continue;
        const char *last = count ? f.items[rows[count - 1]].file : NULL;
        if (!last || folder(last) != n || strncmp(last, f.items[i].file, n)) {
            rows[count] = (uint32_t)i;
            ids[count++] = 0;
        }
        rows[count] = (uint32_t)i;
        ids[count++] = vivid_key(f.items[i].file);
    }
    p->chosen[VV_DEV_SOURCES] = p->file.path ? vivid_key(p->file.path) : 0;
    const VividId split = VV_NODE(ui, parent, .flow = VV_ROW, .width = VV_FILL,
        .height = VV_FLEX(1), .align = VV_STRETCH);
    const VividId side = VV_NODE(ui, split, .width = vv_dev_panel_width(p) < 560 ? 170 : 240, .rigid = true,
        .align = VV_STRETCH, .fill = p->ink.chrome, .outline = p->ink.line, .borders = {0, 1, 0, 0},
        .pad = {0, 1, 0, 0}, .clip = true);
    vv_dev_filter(ui, vivid_node(ui, side, vv_dev_bar(p, 28, false)), p, VV_DEV_SOURCES, "Filter files");
    Rows r = {p, f.items, rows, ids};
    if (count)
        vv_dev_rows(ui, side, (VvRows){.panel = p, .part = "files", .label = "Files", .row = file, .data = &r,
            .ids = ids, .count = count, .current = p->chosen[VV_DEV_SOURCES], .choose = show});
    else vv_dev_empty(ui, side, p, f.count ? "No file matches" : "No sources recorded");
    vv_dev_unlock(p->dev);
    lines(ui, VV_NODE(ui, split, .width = VV_FLEX(1), .align = VV_STRETCH, .clip = true), p);
}

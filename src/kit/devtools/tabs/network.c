#include "../devtools.h"

static const char *const kinds[VV_DEV_KINDS] = {"Other", "Document", "Stylesheet", "Image", "Font", "Script",
    "Fetch", "Socket", "Media"};

typedef struct { const VvPanel *p; const uint64_t *ids; double from, to; unsigned shown; } Rows;
enum { WITH_DOMAIN = 1, WITH_TYPE = 2, WITH_METHOD = 4, WITH_WATERFALL = 8 };

static const VividDevRequest *at(const VvDev *dev, unsigned i) {
    return &((const VvRequestRecord *)(void *)vv_dev_ring_at(&dev->requests, i))->request;
}

static const VividDevRequest *find(const VvDev *dev, uint64_t id) {
    const VvRequestRecord *r = (const VvRequestRecord *)(void *)vv_dev_ring_find(&dev->requests, id, NULL);
    return r ? &r->request : NULL;
}

static double end(const VividDevRequest *r, double now) {
    return r->state == VV_DEV_PENDING && r->duration <= 0 ? fmax(now, r->started) : r->started + r->duration;
}

static const char *status(Vivid *ui, const VividDevRequest *r) {
    if (r->state == VV_DEV_FAILED && !r->status) return "Failed";
    if (r->state == VV_DEV_CANCELED) return "Canceled";
    return r->status ? vivid_format(ui, "%d", r->status) : "\xe2\x80\x94";
}

static VividColor tint(const VvInk *ink, const VividDevRequest *r) {
    if (vv_dev_request_failed(r)) return ink->danger;
    if (r->state == VV_DEV_CANCELED || r->status >= 300) return ink->warning;
    return r->state == VV_DEV_PENDING || !r->status ? ink->dim : ink->success;
}

static void row(Vivid *ui, VividId parent, size_t i, void *data) {
    const Rows *rows = data;
    const VvPanel *p = rows->p;
    const VvInk *ink = &p->ink;
    const VividDevRequest *r = find(p->dev, rows->ids[i]);
    if (!r) return;
    const bool on = rows->ids[i] == p->chosen[VV_DEV_REQUESTS];
    const VividColor text = on ? ink->on_selected : ink->text, dim = on ? ink->on_selected : ink->dim;
    vv_dev_cell(ui, parent, p, vv_dev_request_name(ui, r->url), VV_FLEX(1),
        on || !vv_dev_request_failed(r) ? text : ink->danger, false);
    if (rows->shown & WITH_DOMAIN)
        vv_dev_cell(ui, parent, p, vv_dev_request_domain(ui, r->url), 112, dim, false);
    if (rows->shown & WITH_TYPE) vv_dev_cell(ui, parent, p, kinds[r->kind], 74, dim, false);
    if (rows->shown & WITH_METHOD) vv_dev_cell(ui, parent, p, r->method, 62, dim, false);
    vv_dev_cell(ui, parent, p, status(ui, r), 62, on ? text : tint(ink, r), false);
    vv_dev_cell(ui, parent, p, r->cached ? "Cached" : vv_dev_bytes(ui, r->transferred), 72, dim, true);
    vv_dev_cell(ui, parent, p, r->duration > 0 ? vv_dev_seconds(ui, r->duration) : "\xe2\x80\x94", 66, dim,
        true);
    if (rows->shown & WITH_WATERFALL) {
        const VividId cell = VV_NODE(ui, parent, .width = 132, .height = VV_FILL, .pad = {4, 6, 4, 6},
            .rigid = true, .align = VV_STRETCH);
        vv_dev_waterfall(ui, cell, p, r, rows->from, rows->to, on);
    }
}

static void kind(Vivid *ui, VvPanel *p, uint64_t at_kind) {
    (void)ui;
    p->pills[VV_DEV_REQUESTS] = (unsigned)at_kind;
}

static void choose(Vivid *ui, VvPanel *p, uint64_t id) { (void)ui; p->chosen[VV_DEV_REQUESTS] = id; }

static bool matches(const VividDevRequest *r, unsigned pill, const char *filter) {
    char code[16];
    if (pill && (unsigned)r->kind != pill % VV_DEV_KINDS) return false;
    snprintf(code, sizeof(code), "%d", r->status);
    return vv_dev_has(r->url, filter) || vv_dev_has(r->method, filter) || vv_dev_has(code, filter) ||
        vv_dev_has(kinds[r->kind], filter);
}

static void head(Vivid *ui, VividId parent, const VvPanel *p, unsigned shown) {
    static const struct { VvColumn column; unsigned part; } all[] = {
        {{"Name", VV_FLEX(1), false}, 0}, {{"Domain", 112, false}, WITH_DOMAIN}, {{"Type", 74, false},
            WITH_TYPE}, {{"Method", 62, false}, WITH_METHOD}, {{"Status", 62, false}, 0},
            {{"Transfer", 72, true}, 0}, {{"Time", 66, true}, 0},
            {{"Waterfall", 132, false}, WITH_WATERFALL}};
    VvColumn columns[8];
    unsigned count = 0;
    for (unsigned i = 0; i < 8; ++i)
        if (!all[i].part || (shown & all[i].part)) columns[count++] = all[i].column;
    vv_dev_head(ui, parent, p, columns, count);
}

static void summary(Vivid *ui, VividId parent, const VvPanel *p, const uint64_t *ids, size_t count) {
    uint64_t transferred = 0, size = 0;
    double slowest = 0;
    for (size_t i = 0; i < count; ++i) {
        const VividDevRequest *r = find(p->dev, ids[i]);
        if (!r) continue;
        transferred += r->transferred;
        size += r->size;
        if (r->duration > slowest) slowest = r->duration;
    }
    const VividId bar = vivid_node(ui, parent, vv_dev_bar(p, 23, true));
    const char *const parts[] = {vv_dev_count(ui, count, "request", "requests"),
        vivid_format(ui, "%s transferred", vv_dev_bytes(ui, transferred)),
        vivid_format(ui, "%s of resources", vv_dev_bytes(ui, size)),
        vivid_format(ui, "Slowest %s", vv_dev_seconds(ui, slowest))};
    for (unsigned i = 0; i < 4; ++i)
        if (i != 2 || vv_dev_panel_width(p) >= 430)
            vivid_node(ui, bar, vv_dev_words(p, parts[i], p->ink.dim));
}

static void table(Vivid *ui, VividId parent, VvPanel *p, float width) {
    VvDev *dev = p->dev;
    const unsigned pill = p->pills[VV_DEV_REQUESTS];
    uint64_t *ids = vv_alloc(&ui->arena, (dev->requests.count + 1) * sizeof(*ids));
    size_t count = 0;
    Rows r = {.p = p, .ids = ids, .shown = (width >= 380 ? WITH_METHOD : 0) | (width >= 520 ? WITH_TYPE : 0) |
        (width >= 640 ? WITH_DOMAIN : 0) | (width >= 760 ? WITH_WATERFALL : 0)};
    const double now = vv_dev_now(dev);
    for (unsigned i = 0; ids && i < dev->requests.count; ++i) {
        const VividDevRequest *q = at(dev, i);
        if (!matches(q, pill, p->filters[VV_DEV_REQUESTS])) continue;
        if (!count || q->started < r.from) r.from = q->started;
        if (!count || end(q, now) > r.to) r.to = end(q, now);
        ids[count++] = vv_dev_ring_at(&dev->requests, i)->id;
    }
    if (!count) {
        vv_dev_empty(ui, parent, p, dev->requests.count ? "No request matches" :
            "No network activity recorded");
        return;
    }
    head(ui, parent, p, r.shown);
    vv_dev_rows(ui, parent, (VvRows){.panel = p, .part = "requests", .label = "Requests", .row = row,
        .data = &r, .ids = ids, .count = count, .current = p->chosen[VV_DEV_REQUESTS], .role = VV_TABLE,
        .choose = choose, .striped = true});
    summary(ui, parent, p, ids, count);
}

void vv_dev_tab_network(Vivid *ui, VividId parent, VvPanel *p) {
    VvChoice pills[VV_DEV_KINDS + 1] = {{"All", NULL}};
    for (unsigned i = 1; i <= VV_DEV_KINDS; ++i) pills[i].label = kinds[i % VV_DEV_KINDS];
    const VividId bar = vivid_node(ui, parent, vv_dev_bar(p, 28, false));
    vv_dev_strip(ui, vv_dev_across(ui, bar, p, "kinds"), p, "Kind of request", pills, VV_DEV_KINDS + 1,
        p->pills[VV_DEV_REQUESTS], false, kind);
    vv_dev_filter(ui, bar, p, VV_DEV_REQUESTS, "Filter requests");
    vv_dev_lock(p->dev);
    const VividDevRequest *chosen = find(p->dev, p->chosen[VV_DEV_REQUESTS]);
    const float width = vv_dev_panel_width(p);
    const bool beside = width >= 700;
    const VividId split = VV_NODE(ui, parent, .flow = beside ? VV_ROW : VV_COLUMN, .width = VV_FILL,
        .height = VV_FLEX(1), .align = VV_STRETCH);
    const VividId left = VV_NODE(ui, split, .width = beside ? VV_FLEX(1) : VV_FILL,
        .height = beside ? 0 : VV_FLEX(1), .align = VV_STRETCH, .clip = true);
    table(ui, left, p, chosen && beside ? width - VV_DEV_SIDE : width);
    if (chosen) {
        const VividId side = VV_NODE(ui, split, .width = beside ? VV_DEV_SIDE : VV_FILL,
            .height = beside ? 0 : VV_FLEX(1), .align = VV_STRETCH, .rigid = beside, .outline = p->ink.line,
            .borders = {!beside, 0, 0, beside}, .pad = {!beside, 0, 0, beside}, .clip = true);
        vv_dev_request(ui, side, p, chosen);
    }
    vv_dev_unlock(p->dev);
}

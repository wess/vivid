#include "../devtools.h"

typedef struct { const VvPanel *p; const uint64_t *ids; bool wide; } Rows;

static void record(Vivid *ui, VvPanel *p, uint64_t on) { (void)ui; vv_dev_panel_record(p, on != 0); }
static void pill(Vivid *ui, VvPanel *p, uint64_t at) { (void)ui; p->pills[VV_DEV_TIMELINES] = (unsigned)at; }
static void choose(Vivid *ui, VvPanel *p, uint64_t id) { (void)ui; p->chosen[VV_DEV_TIMELINES] = id; }

static const VividDevEvent *find(const VvDev *dev, uint64_t id) {
    const VvEventRecord *r = (const VvEventRecord *)(void *)vv_dev_ring_find(&dev->events, id, NULL);
    return r ? &r->event : NULL;
}

static void open(Vivid *ui, VvPanel *p, uint64_t id) {
    char *path = NULL;
    int line = 0;
    choose(ui, p, id);
    vv_dev_lock(p->dev);
    const VividDevEvent *e = find(p->dev, id);
    if (e && e->source.file) {
        path = vivid_copy(ui, e->source.file, strlen(e->source.file) + 1);
        line = e->source.line;
    }
    vv_dev_unlock(p->dev);
    if (path) vv_dev_panel_source(p, (VividDevSource){path, line});
}

static void row(Vivid *ui, VividId parent, size_t i, void *data) {
    const Rows *r = data;
    const VvPanel *p = r->p;
    const VvInk *ink = &p->ink;
    const VividDevEvent *e = find(p->dev, r->ids[i]);
    if (!e) return;
    const bool on = r->ids[i] == p->chosen[VV_DEV_TIMELINES], slow = e->duration > 1.0 / 60 &&
        e->band != VV_DEV_NETWORK;
    const VividColor dim = on ? ink->on_selected : ink->dim;
    VV_NODE(ui, parent, .width = 8, .height = 8, .radius = 2, .margin = {0, 0, 0, 10}, .rigid = true,
        .fill = vv_dev_band(ink, e->band));
    vv_dev_cell(ui, parent, p, e->name, VV_FLEX(1), on ? ink->on_selected : ink->text, false);
    if (r->wide) vv_dev_cell(ui, parent, p, vv_dev_band_names[e->band], 120, dim, false);
    vv_dev_cell(ui, parent, p, vv_dev_clock(ui, e->start), 80, dim, true);
    vv_dev_cell(ui, parent, p, e->duration > 0 ? vv_dev_seconds(ui, e->duration) : "\xe2\x80\x94", 80,
        on ? ink->on_selected : slow ? ink->warning : ink->dim, true);
}

void vv_dev_tab_timelines(Vivid *ui, VividId parent, VvPanel *p) {
    VvDev *dev = p->dev;
    VvChoice pills[VV_DEV_BANDS + 1] = {{"All", NULL}};
    for (unsigned i = 0; i < VV_DEV_BANDS; ++i) pills[i + 1].label = vv_dev_band_names[i];
    const unsigned at = p->pills[VV_DEV_TIMELINES];
    const VividId bar = vivid_node(ui, parent, vv_dev_bar(p, 28, false));
    const VividKey key = vv_dev_key(p, "record", 0);
    VividNode n = vv_dev_control(ui, p, key, record, !dev->recording);
    n.role = VV_TOGGLE;
    n.checked = dev->recording;
    n.label = dev->recording ? "Stop recording" : "Start recording";
    n.gap = 5;
    n.height = 22;
    n.pad = (VividEdges){0, 7, 0, 5};
    n.radius = 4;
    n.fill = vivid_key_hovered(ui, key) ? p->ink.hover : (VividColor){0};
    const VividId button = vivid_node(ui, bar, n);
    vv_icon(ui, button, dev->recording ? "square" : "circle-dot", 12, p->ink.danger);
    vivid_node(ui, button, vv_dev_words(p, n.label, p->ink.text));
    vv_dev_strip(ui, vv_dev_across(ui, bar, p, "bands"), p, "Events to show", pills,
        VV_DEV_BANDS + 1, at, false, pill);
    if (vv_dev_panel_width(p) >= 640) vv_dev_filter(ui, bar, p, VV_DEV_TIMELINES, "Filter events");
    const double rate = dev->recording ? vv_dev_rate(dev) : 0;
    if (rate > 0)
        vivid_node(ui, bar, vv_dev_words(p, vivid_format(ui, "%s fps", vv_dev_number(ui, rate, 0)),
            rate >= 55 ? p->ink.success : p->ink.warning));
    if (!at || at == VV_DEV_FRAME + 1) vv_dev_graph(ui, parent, p);
    vv_dev_lock(dev);
    vv_dev_bands(ui, parent, p, at ? at - 1 : VV_DEV_BANDS);
    uint64_t *ids = vv_alloc(&ui->arena, (dev->events.count + 1) * sizeof(*ids));
    size_t count = 0;
    for (unsigned i = dev->events.count; ids && i--;) {
        const VvEventRecord *r = (const VvEventRecord *)(void *)vv_dev_ring_at(&dev->events, i);
        if ((!at || (unsigned)r->event.band == at - 1) &&
                vv_dev_has(r->event.name, p->filters[VV_DEV_TIMELINES]))
            ids[count++] = r->head.id;
    }
    const bool wide = vv_dev_panel_width(p) >= 480;
    const VvColumn columns[] = {{"Event", VV_FLEX(1), false}, {"Type", 120, false}, {"Start", 80, true},
        {"Duration", 80, true}};
    const VvColumn narrow[] = {columns[0], columns[2], columns[3]};
    Rows r = {p, ids, wide};
    if (count) {
        vv_dev_head(ui, parent, p, wide ? columns : narrow, wide ? 4 : 3);
        vv_dev_rows(ui, parent, (VvRows){.panel = p, .part = "events", .label = "Events", .row = row,
            .data = &r, .ids = ids, .count = count, .current = p->chosen[VV_DEV_TIMELINES], .role = VV_TABLE,
            .choose = choose, .open = open, .striped = true, .newest = true});
    } else {
        vv_dev_empty(ui, parent, p, dev->events.count ? "No event matches" : "No events recorded");
    }
    vv_dev_unlock(dev);
}

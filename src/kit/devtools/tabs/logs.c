#include "../devtools.h"

typedef struct { const VvPanel *p; const uint64_t *ids; } Rows;
enum { ALL, ERRORS, WARNINGS, LOGS };

static void pill(Vivid *ui, VvPanel *p, uint64_t at) { (void)ui; p->pills[VV_DEV_LOGS] = (unsigned)at; }
static void times(Vivid *ui, VvPanel *p, uint64_t on) { (void)ui; p->times = on != 0; }
static void choose(Vivid *ui, VvPanel *p, uint64_t id) { (void)ui; p->chosen[VV_DEV_LOGS] = id; }
static void toggle(Vivid *ui, VvPanel *p, uint64_t id) {
    choose(ui, p, id);
    vivid_keys_set(&p->unfolded, id, !vivid_keys_has(&p->unfolded, id));
}

static void clear(Vivid *ui, VvPanel *p, uint64_t value) {
    (void)ui; (void)value;
    vivid_keys_free(&p->unfolded);
    vv_dev_lock(p->dev);
    vv_dev_ring_clear(&p->dev->logs);
    vv_dev_unlock(p->dev);
}

static const VvLogRecord *find(const VvDev *dev, uint64_t id) {
    return (const VvLogRecord *)(void *)vv_dev_ring_find(&dev->logs, id, NULL);
}

static bool matches(const VividDevLog *log, unsigned filter, const char *text) {
    if (filter == ERRORS && log->level != VV_DEV_ERROR) return false;
    if (filter == WARNINGS && log->level != VV_DEV_WARNING && log->level != VV_DEV_ERROR) return false;
    if (filter == LOGS && (log->level == VV_DEV_WARNING || log->level == VV_DEV_ERROR)) return false;
    if (vv_dev_has(log->message, text) || vv_dev_has(log->source.file, text)) return true;
    for (size_t i = 0; i < log->detail_count; ++i)
        if (vv_dev_has(log->details[i].name, text) || vv_dev_has(log->details[i].value, text)) return true;
    return false;
}

static VividColor tint(const VvInk *ink, VividDevLevel level) {
    const VividColor colors[VV_DEV_LEVELS] = {ink->text, ink->dim, ink->info, ink->warning, ink->danger};
    return colors[level];
}

static void row(Vivid *ui, VividId parent, size_t i, void *data) {
    static const char *const icons[VV_DEV_LEVELS] = {"chevron-right", "bug", "info",
        "triangle-alert", "circle-x"};
    static const char *const names[VV_DEV_LEVELS] = {"Log", "Debug", "Info", "Warning", "Error"};
    const Rows *rows = data;
    const VvPanel *p = rows->p;
    const VvInk *ink = &p->ink;
    const uint64_t id = rows->ids[i];
    const VvLogRecord *r = find(p->dev, id);
    if (!r) return;
    const VividDevLog *log = &r->log;
    const bool loud = log->level >= VV_DEV_WARNING, open = vivid_keys_has(&p->unfolded, id);
    const VividId box = VV_NODE(ui, parent, .align = VV_STRETCH,
        .fill = loud ? vivid_alpha(tint(ink, log->level), 0.1f) : (VividColor){0}, .outline = ink->line,
        .borders = {0, 0, 1, 0});
    if (p->chosen[VV_DEV_LOGS] == id)
        VV_NODE(ui, box, .absolute = true, .width = 2, .height = VV_FILL, .fill = ink->accent);
    const VividId line = VV_NODE(ui, box, .flow = VV_ROW, .gap = 6, .pad = {4, 8, 4, 8}, .align = VV_START);
    const VividId mark = VV_NODE(ui, line, .role = VV_IMAGE, .label = names[log->level],
        .pad = {1, 0, 0, 0}, .rigid = true);
    vv_icon(ui, mark, icons[log->level], 12, log->level == VV_DEV_LOG ? ink->dim : tint(ink, log->level));
    if (p->times) {
        VividNode when = vv_dev_code(p, vv_dev_clock(ui, r->time), ink->dim);
        when.rigid = true;
        vivid_node(ui, line, when);
    }
    if (log->detail_count) {
        VividNode n = vv_dev_control(ui, p, vivid_indexkey(vv_dev_key(p, "logdetails", 0), id), toggle, id);
        n.label = open ? "Hide details" : "Show details";
        n.tab_index = VV_KEEP_FOCUS;
        n.no_ring = true;
        n.pad = (VividEdges){1, 1, 1, 1};
        vv_icon(ui, vivid_node(ui, line, n), open ? "chevron-down" : "chevron-right", 12, ink->dim);
    }
    VividNode text = vv_dev_code(p, log->message, loud ? tint(ink, log->level) : ink->text);
    text.width = VV_FLEX(1);
    text.wrap = true;
    vivid_node(ui, line, text);
    if (r->count > 1) {
        const VividColor fill = loud ? tint(ink, log->level) : ink->dim;
        const VividId badge = VV_NODE(ui, line, .pad = {0, 6, 0, 6}, .radius = 8,
            .fill = fill, .rigid = true);
        vivid_node(ui, badge, vv_dev_words(p, vv_dev_count(ui, r->count, "", ""), vv_readable(fill)));
    }
    const VividId link = vv_dev_link(ui, line, p, vivid_indexkey(vv_dev_key(p, "logsource", 0), id),
        log->source, ink->dim);
    if (link != VV_NONE) ui->nodes[link].desc.rigid = true;
    for (size_t d = 0; open && d < log->detail_count; ++d) {
        const VividId pair = VV_NODE(ui, box, .flow = VV_ROW, .gap = 6, .pad = {0, 8, 4, 44});
        VividNode name = vv_dev_code(p, vivid_format(ui, "%s:", log->details[d].name), ink->property);
        VividNode value = vv_dev_code(p, log->details[d].value, ink->text);
        name.rigid = true;
        value.width = VV_FLEX(1);
        value.wrap = true;
        vivid_node(ui, pair, name);
        vivid_node(ui, pair, value);
    }
}

void vv_dev_tab_logs(Vivid *ui, VividId parent, VvPanel *p) {
    static const VvChoice pills[] = {{"All", NULL}, {"Errors", NULL}, {"Warnings", NULL}, {"Logs", NULL}};
    VvDev *dev = p->dev;
    const VividId bar = vivid_node(ui, parent, vv_dev_bar(p, 28, false));
    vv_dev_strip(ui, bar, p, "Logs to show", pills, 4, p->pills[VV_DEV_LOGS], false, pill);
    vv_dev_filter(ui, bar, p, VV_DEV_LOGS, "Filter logs");
    VV_NODE(ui, bar, .width = VV_FLEX(0.001f));
    vv_dev_tool(ui, bar, p, "clock", "Show times", p->times, times, !p->times);
    vv_dev_tool(ui, bar, p, "trash-2", "Clear logs", false, clear, 0);
    vv_dev_lock(dev);
    uint64_t *ids = vv_alloc(&ui->arena, (dev->logs.count + 1) * sizeof(*ids));
    size_t count = 0;
    for (unsigned i = 0; ids && i < dev->logs.count; ++i) {
        const VvLogRecord *r = (const VvLogRecord *)(void *)vv_dev_ring_at(&dev->logs, i);
        if (matches(&r->log, p->pills[VV_DEV_LOGS], p->filters[VV_DEV_LOGS])) ids[count++] = r->head.id;
    }
    Rows r = {p, ids};
    if (count)
        vv_dev_rows(ui, parent, (VvRows){.panel = p, .part = "logs", .label = "Logs", .row = row, .data = &r,
            .ids = ids, .count = count, .current = p->chosen[VV_DEV_LOGS], .choose = choose, .open = toggle,
            .varied = true, .follow = true, .plain = true});
    else vv_dev_empty(ui, parent, p, dev->logs.count ? "No message matches" : "No messages");
    vv_dev_unlock(dev);
}

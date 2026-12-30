#include "../devtools.h"

static const struct { VvChoice choice; void (*view)(Vivid *, VividId, VvPanel *); } tabs[VV_DEV_TABS] = {
    {{"Elements", "code"}, vv_dev_tab_elements}, {{"Network", "network"}, vv_dev_tab_network},
    {{"Sources", "file-code"}, vv_dev_tab_sources}, {{"Timelines", "activity"}, vv_dev_tab_timelines},
    {{"Storage", "database"}, vv_dev_tab_storage}, {{"Layers", "layers"}, vv_dev_tab_layers},
    {{"Logs", "scroll-text"}, vv_dev_tab_logs}, {{"Audit", "shield-check"}, vv_dev_tab_audit},
};

static void dock(Vivid *ui, VvPanel *p, uint64_t to) {
    (void)ui;
    vv_dev_panel_send(p, (VividDevChange){.what = VV_DEV_DOCKED, .dock = (VividDevDock)to});
}

static void pick(Vivid *ui, VvPanel *p, uint64_t on) { (void)ui; vv_dev_panel_pick(p, on != 0); }
static void drawer(Vivid *ui, VvPanel *p, uint64_t on) { (void)ui; p->drawer = on != 0; }
static void clear(Vivid *ui, VvPanel *p, uint64_t value) {
    (void)value;
    vivid_keys_free(&p->unfolded);
    vivid_dev_clear(ui);
}

static void shut(Vivid *ui, VvPanel *p, uint64_t value) {
    (void)value;
    vv_send(ui, &p->wire, (VividEvent){.kind = VV_DISMISS});
}

static void open(Vivid *ui, VvPanel *p, uint64_t tab) { (void)ui; vv_dev_panel_tab(p, (VividDevTab)tab); }
static void issues(Vivid *ui, VvPanel *p, uint64_t pill) {
    p->pills[VV_DEV_LOGS] = (unsigned)pill;
    open(ui, p, VV_DEV_LOGS);
}

static void activity(Vivid *ui, VividId parent, const VvPanel *p, float width) {
    const VvInk *ink = &p->ink;
    unsigned warnings = 0, errors = 0;
    uint64_t bytes = 0;
    VvDev *dev = p->dev;
    vv_dev_lock(dev);
    for (unsigned i = 0; i < dev->logs.count; ++i) {
        const VvLogRecord *r = (const VvLogRecord *)(void *)vv_dev_ring_at(&dev->logs, i);
        warnings += r->log.level == VV_DEV_WARNING ? r->count : 0;
        errors += r->log.level == VV_DEV_ERROR ? r->count : 0;
    }
    const unsigned requests = dev->requests.count;
    for (unsigned i = 0; i < requests; ++i)
        bytes += ((const VvRequestRecord *)(void *)vv_dev_ring_at(&dev->requests, i))->request.transferred;
    vv_dev_unlock(dev);
    const VividId box = VV_NODE(ui, parent, .flow = VV_ROW, .width = VV_FLEX(1), .align = VV_CENTER,
        .justify = VV_CENTER, .gap = 10, .height = 21, .radius = 4, .fill = ink->content, .border = 1,
        .outline = ink->line, .margin = {0, 6, 0, 6}, .clip = true);
    const struct { const char *icon, *text; float least; VividColor icon_ink, ink; const char *name;
        uint64_t pill; } parts[] = {
        {"boxes", vv_dev_count(ui, p->elements, width < 430 ? "" : "element", width < 430 ? "" : "elements"),
        0, ink->dim, ink->dim, NULL, 0}, {"arrow-up-down",
        vivid_format(ui, "%s, %s", vv_dev_count(ui, requests, "request", "requests"),
        vv_dev_bytes(ui, bytes)), 500, ink->dim, ink->dim, NULL, 0}, {"triangle-alert",
        vv_dev_count(ui, warnings, "", ""), 0, ink->warning, warnings ? ink->text : ink->dim, "Show warnings",
        2}, {"circle-x", vv_dev_count(ui, errors, "", ""), 0, ink->danger,
        errors ? ink->text : ink->dim, "Show errors", 1},
    };
    for (unsigned i = 0; i < 4; ++i) {
        if (width < parts[i].least) continue;
        VividNode n = {.flow = VV_ROW, .align = VV_CENTER, .rigid = true};
        if (parts[i].name) {
            n = vv_dev_control(ui, p, vv_dev_key(p, parts[i].name, 0), issues, parts[i].pill);
            n.label = n.tooltip = parts[i].name;
            n.height = VV_FILL;
            n.pad = (VividEdges){0, 3, 0, 3};
        }
        n.gap = 4;
        const VividId part = vivid_node(ui, box, n);
        vv_icon(ui, part, parts[i].icon, 12, parts[i].icon_ink);
        vivid_node(ui, part, vv_dev_words(p, parts[i].text, parts[i].ink));
    }
}

static void toolbar(Vivid *ui, VividId parent, const VvPanel *p, const VividDevTools *o, float width) {
    VividNode n = vv_dev_bar(p, VV_DEV_BAR, false);
    n.gap = 2;
    const VividId bar = vivid_node(ui, parent, n);
    if (!o->fixed) {
        vv_dev_tool(ui, bar, p, "panel-right", "Dock to right", o->dock == VV_DEV_RIGHT, dock, VV_DEV_RIGHT);
        vv_dev_tool(ui, bar, p, "panel-bottom", "Dock to bottom",
            o->dock == VV_DEV_BOTTOM, dock, VV_DEV_BOTTOM);
        vv_dev_tool(ui, bar, p, "app-window", "Open in a window",
            o->dock == VV_DEV_WINDOW, dock, VV_DEV_WINDOW);
        VV_NODE(ui, bar, .role = VV_SEPARATOR, .width = 1, .height = 14, .margin = {0, 4, 0, 4},
            .fill = p->ink.line, .rigid = true);
    }
    vv_dev_tool(ui, bar, p, "crosshair", "Select an element", p->picking, pick, !p->picking);
    if (p->tab != VV_DEV_LOGS)
        vv_dev_tool(ui, bar, p, "scroll-text", "Show logs below", p->drawer, drawer, !p->drawer);
    activity(ui, bar, p, width);
    vv_dev_tool(ui, bar, p, "ban", "Clear all records", false, clear, 0);
    if (!o->fixed) vv_dev_tool(ui, bar, p, "x", "Close", false, shut, 0);
}

static void tabbar(Vivid *ui, VividId parent, const VvPanel *p, float width) {
    VvChoice choices[VV_DEV_TABS];
    for (unsigned i = 0; i < VV_DEV_TABS; ++i) {
        choices[i] = tabs[i].choice;
        if (width < 700) choices[i].icon = NULL;
    }
    const VividId bar = vivid_node(ui, parent, vv_dev_bar(p, VV_DEV_BAR, false));
    const VividId row = vv_dev_across(ui, bar, p, "tabs");
    vv_dev_strip(ui, row, p, "Developer tools", choices, VV_DEV_TABS, p->tab, true, open);
}

static void status(Vivid *ui, VividId parent, const VvPanel *p) {
    const VividId bar = vivid_node(ui, parent, vv_dev_bar(p, 22, true));
    const double rate = p->dev->recording && p->tab != VV_DEV_TIMELINES ? vv_dev_rate(p->dev) : 0;
    const char *left = !p->target ? "The inspected window is closed" :
        p->picking ? "Press an element to select it, or Escape to stop" : p->target->app.title &&
        *p->target->app.title ? p->target->app.title : "Window";
    VividNode n = vv_dev_words(p, left, p->ink.dim);
    n.width = VV_FLEX(1);
    n.ellipsis = true;
    vivid_node(ui, bar, n);
    if (p->dev->recording) vivid_node(ui, bar, vv_dev_words(p, "Recording", p->ink.danger));
    if (rate > 0)
        vivid_node(ui, bar, vv_dev_words(p, vivid_format(ui, "%s fps", vv_dev_number(ui, rate, 0)),
            p->ink.dim));
    vivid_node(ui, bar, vv_dev_words(p, tabs[p->tab].choice.label, p->ink.dim));
}

static bool keyed(Vivid *ui, const VividEvent *e, void *context) {
    VvPanel *p = vv_dev_panel_find(ui, *(const uint64_t *)context);
    if (!p || e->kind != VV_KEY_DOWN || e->keyboard != VV_ESCAPE || !p->picking) return false;
    vv_dev_panel_pick(p, false);
    return true;
}

float vv_dev_panel_width(const VvPanel *p) {
    VividRect r;
    return vivid_rect(p->ui, p->key, &r) ? r.w : p->ui->width;
}

static void begin(VvPanel *p, const VividDevTools *o) {
    if (p->begun) return;
    p->begun = true;
    p->tab = (unsigned)o->tab < VV_DEV_TABS ? o->tab : VV_DEV_ELEMENTS;
    p->sidebar = (unsigned)o->sidebar < VV_DEV_SIDEBARS ? o->sidebar : VV_DEV_STYLES;
    p->drawer = o->drawer;
    if (p->target != p->ui) { vv_dev_panel_read(p); vv_dev_panel_redraw_target(p); }
}

VividId vivid_devtools(Vivid *ui, VividId parent, VividDevTools o) {
    const VividKey key = VV_KEYED(ui, parent, o, "devtools");
    VvPanel *p = vv_dev_panel_open(ui, key);
    if (!p) return VV_NONE;
    Vivid *target = o.window ? o.window : ui;
    if (target != p->target) {
        if (p->marks) memset(p->marks, 0, p->mark_count * sizeof(*p->marks));
        p->noted = 0;
    }
    p->target = target;
    if (p->target != p->lost) p->lost = NULL;
    if (p->lost || !vv_dev_panel_alive(p)) { p->target = NULL; p->picking = false; }
    p->wire = VV_WIRE(key, o);
    p->built = ui->frame;
    vv_dev_ink(&p->ink, ui);
    vv_dev_lock(p->dev);
    p->dev->told = false;
    vv_dev_unlock(p->dev);
    begin(p, &o);
    const float width = vv_dev_panel_width(p);
    VividNode box = {.id = key, .label = "Developer tools", .width = VV_FILL, .height = VV_FILL,
        .align = VV_STRETCH, .fill = p->ink.content, .clip = true, .handler = keyed,
        .context = vivid_copy(ui, &p->serial, sizeof(p->serial))};
    VV_PLACE(box, o);
    const VividId outer = vivid_node(ui, parent, box);
    if (outer == VV_NONE || !box.context) return outer;
    toolbar(ui, outer, p, &o, width);
    tabbar(ui, outer, p, width);
    const VividId body = VV_NODE(ui, outer, .width = VV_FILL, .height = VV_FLEX(1),
        .align = VV_STRETCH, .clip = true);
    tabs[p->tab].view(ui, body, p);
    if (p->drawer && p->tab != VV_DEV_LOGS) {
        const VividId below = VV_NODE(ui, outer, .width = VV_FILL, .height = 200, .align = VV_STRETCH,
            .clip = true, .rigid = true, .outline = p->ink.line, .borders = {1, 0, 0,
            0}, .pad = {1, 0, 0, 0});
        vv_dev_tab_logs(ui, below, p);
    }
    status(ui, outer, p);
    return outer;
}

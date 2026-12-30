#ifndef VV_KIT_DEVTOOLS_H
#define VV_KIT_DEVTOOLS_H

#include "options/options.h"
#include "store/store.h"
#include "tree/tree.h"
#include <vivid/kit/data.h>
#include <vivid/kit/input.h>
#include <vivid/kit/surface.h>

enum { VV_DEV_ROW = 21, VV_DEV_BAR = 29, VV_DEV_SIDE = 292 };
static const float vv_dev_small = 11;
typedef struct {
    const VividTheme *theme;
    VividColor chrome, active, content, stripe, hover, selected, on_selected, text, dim, line, accent;
    VividColor tag, attribute, value, property;
    VividColor margin, border, padding, inner;
    VividColor success, warning, danger, info;
} VvInk;
void vv_dev_ink(VvInk *ink, const Vivid *ui);

typedef struct { uint64_t frame; const char *name, *file; int line; uint32_t notes; } VvMark;

/* Handlers find it by its number, because nodes in another window can outlive it. */
struct VvPanel {
    VvPanel *next;
    VvDev *dev;
    Vivid *ui, *target;
    const Vivid *lost; /* A window that closed. Another one can get the same address. */
    VividKey key, veil;
    uint64_t serial;
    uint64_t built;
    VividSender *sender;
    VvWire wire;
    VvInk ink;
    VvMark *marks;
    unsigned mark_count, mark_last;
    VvNotes notes;
    uint64_t noted;
    VvTree tree, spare;
    uint64_t version;
    unsigned elements;
    uint64_t echo;
    uint64_t selected, over;
    bool aimed;
    struct { uint64_t element; VividRect rect; } lit;
    VvDetail detail;
    bool begun, docked, drawer, picking, reveal, components, floating, times;
    VividDevTab tab;
    VividDevSidebar sidebar;
    VividKeys folded, unfolded;
    char filters[VV_DEV_TABS][96];
    uint64_t chosen[VV_DEV_TABS];
    unsigned pills[VV_DEV_TABS], details;
    uint32_t *order;
    unsigned order_count, order_capacity;
    uint64_t ordered;
    VividDevSource source;
    struct { char *path, *text; uint32_t *lines; unsigned count; const char *error; bool show; } file;
};

void vv_dev_here(VvProbe *probe, Vivid *ui, const char *name, const char *file, int line);
void vv_dev_given(VvProbe *probe, Vivid *ui, const char *type, const void *options);
void vv_dev_view(VvProbe *probe, Vivid *ui);
void vv_dev_frame(VvProbe *probe, Vivid *ui);

VvPanel *vv_dev_panel_open(Vivid *ui, VividKey key);
VvPanel *vv_dev_panel_find(Vivid *ui, uint64_t serial);
bool vv_dev_panel_alive(const VvPanel *panel);
VvReader vv_dev_reader(const VvDev *dev, const VvPanel *panel);
void vv_dev_options_read(VvFacts *facts, const VvPanel *panel, VividId id);
bool vv_dev_panel_read(VvPanel *panel);
void vv_dev_panel_redraw(VvPanel *panel);
void vv_dev_point(Vivid *ui, VvPanel *panel, uint64_t id);
void vv_dev_panel_redraw_target(VvPanel *panel);
void vv_dev_panel_select(VvPanel *panel, uint64_t element, bool reveal);
void vv_dev_panel_tab(VvPanel *panel, VividDevTab tab);
void vv_dev_panel_pick(VvPanel *panel, bool on);
void vv_dev_panel_source(VvPanel *panel, VividDevSource source);
float vv_dev_panel_width(const VvPanel *panel);
void vv_dev_panel_send(VvPanel *panel, VividDevChange change);
void vv_dev_panel_record(VvPanel *panel, bool on);
void vv_dev_panel_veil(Vivid *ui, VvPanel *panel);
void vv_dev_windows_free(VvDev *dev);

typedef void (*VvRun)(Vivid *ui, VvPanel *panel, uint64_t value);
VividKey vv_dev_key(const VvPanel *panel, const char *part, uint64_t i);
VividNode vv_dev_control(Vivid *ui, const VvPanel *panel, VividKey key, VvRun run, uint64_t value);
VividId vv_dev_tool(Vivid *ui, VividId parent, const VvPanel *panel, const char *icon, const char *label,
                    bool on, VvRun run, uint64_t value);
typedef struct { const char *label, *icon; } VvChoice;
void vv_dev_strip(Vivid *ui, VividId parent, const VvPanel *panel, const char *label, const VvChoice *choices,
                  unsigned count, unsigned at, bool tabs, VvRun run);
VividNode vv_dev_bar(const VvPanel *panel, float height, bool below);
void vv_dev_filter(Vivid *ui, VividId parent, VvPanel *panel, VividDevTab tab, const char *label);
VividNode vv_dev_words(const VvPanel *panel, const char *text, VividColor ink);
VividNode vv_dev_code(const VvPanel *panel, const char *text, VividColor ink);
VividId vv_dev_cell(Vivid *ui, VividId parent, const VvPanel *panel, const char *text, float width,
                    VividColor ink, bool end);
typedef struct { const char *label; float width; bool end; } VvColumn;
void vv_dev_head(Vivid *ui, VividId parent, const VvPanel *panel, const VvColumn *columns, unsigned count);
void vv_dev_section(Vivid *ui, VividId parent, const VvPanel *panel, const char *title);
void vv_dev_pair(Vivid *ui, VividId parent, const VvPanel *panel, const char *name, const char *value);
void vv_dev_empty(Vivid *ui, VividId parent, const VvPanel *panel, const char *text);
VividId vv_dev_link(Vivid *ui, VividId parent, const VvPanel *panel, VividKey key,
                    VividDevSource source, VividColor ink);
VividId vv_dev_across(Vivid *ui, VividId parent, const VvPanel *panel, const char *part);
VividId vv_dev_scroll(Vivid *ui, VividId parent, const VvPanel *panel, const char *part, const char *label);

typedef struct {
    const VvPanel *panel;
    const char *part, *label;
    VividRowBuild row;
    void *data;
    const uint64_t *ids;
    size_t count;
    uint64_t current;
    VividRole role;
    VvRun choose;
    VvRun open;
    VvRun point;
    bool (*key)(Vivid *ui, VvPanel *panel, const VividEvent *event);
    bool plain, varied, follow, striped;
    bool newest;
} VvRows;
VividId vv_dev_rows(Vivid *ui, VividId parent, VvRows rows);
void vv_dev_rows_show(Vivid *ui, const VvPanel *panel, const char *part, size_t row, VividShow how);

void vv_dev_tab_elements(Vivid *ui, VividId parent, VvPanel *panel);
void vv_dev_tab_network(Vivid *ui, VividId parent, VvPanel *panel);
void vv_dev_tab_sources(Vivid *ui, VividId parent, VvPanel *panel);
void vv_dev_tab_timelines(Vivid *ui, VividId parent, VvPanel *panel);
void vv_dev_tab_storage(Vivid *ui, VividId parent, VvPanel *panel);
void vv_dev_tab_layers(Vivid *ui, VividId parent, VvPanel *panel);
void vv_dev_tab_logs(Vivid *ui, VividId parent, VvPanel *panel);
void vv_dev_tab_audit(Vivid *ui, VividId parent, VvPanel *panel);
void vv_dev_styles(Vivid *ui, VividId parent, VvPanel *panel);
void vv_dev_box(Vivid *ui, VividId parent, const VvPanel *panel, const VvElement *element);
void vv_dev_request(Vivid *ui, VividId parent, VvPanel *panel, const VividDevRequest *request);
void vv_dev_waterfall(Vivid *ui, VividId parent, const VvPanel *panel, const VividDevRequest *request,
                      double from, double to, bool lit);
VividColor vv_dev_phase(const VvInk *ink, unsigned phase);
extern const char *const vv_dev_phases[VV_DEV_PHASES];
void vv_dev_bands(Vivid *ui, VividId parent, VvPanel *panel, unsigned band);
void vv_dev_graph(Vivid *ui, VividId parent, const VvPanel *panel);
VividColor vv_dev_band(const VvInk *ink, unsigned band);
extern const char *const vv_dev_band_names[VV_DEV_BANDS];
void vv_dev_file_free(VvPanel *panel);
bool vv_dev_file_load(VvPanel *panel);

#endif

#ifndef VV_KIT_INPUT_PARTS_H
#define VV_KIT_INPUT_PARTS_H

#include "../kit.h"

typedef const char *(*VvFilter)(Vivid *ui, VividEditor *editor, const char *text, bool pasted, void *context);
typedef struct {
    VvEntry entry;
    size_t characters;
    VvFilter filter;
    VividHandler first;
    void *context;
    bool reveal;
    float area;
} VvBox;
VividEditor *vv_box(Vivid *ui, VividId frame, const VvWire *wire, VvBox box);
float vv_box_least(Vivid *ui, VividKey key, float text);
size_t vv_cut(const char *text, size_t bytes, size_t characters);
bool vv_box_focused(Vivid *ui, VividKey key);
VividNode vv_box_frame(Vivid *ui, VividKey key, bool error, bool disabled,
                       VividScale size, VividScale radius);
VividKey vv_frame_key(VividKey key);
bool vv_box_press(Vivid *ui, const VividEvent *event, VividKey key);
bool vv_box_plain(const Vivid *ui, const VividEvent *event, VividKey key);

void vv_told(Vivid *ui, const VvWire *wire, VividEvent focus, const char *text);

typedef struct { bool cut, copy, paste, all; } VvEdits;
void vv_editmenu(Vivid *ui, VividId parent, VividKey key, VvEdits can);
void vv_editmenu_open(Vivid *ui, VividKey key, VividPoint at);
bool vv_editmenu_shown(Vivid *ui, VividKey key);
bool vv_pastes(const VividEvent *event);

typedef struct {
    const char *icon, *label;
    float side, height, glyph;
    bool disabled, faded, tab, framed;
    bool plain;
    int64_t index;
    VividEdges margin;
} VvTool;
VividId vv_tool(Vivid *ui, VividId parent, VividKey key, VvTool tool, VividHandler handler, void *context);

typedef struct { const char *label; bool current, fixed; float field; } VvChip;
VividId vv_chip(Vivid *ui, VividId parent, VividKey key, VvChip chip, VividHandler handler,
                void *context, int64_t index);
bool vv_chip_key(const VividEditor *editor, const VividEvent *event, int64_t count,
                 int64_t *at, int64_t *drop);

typedef struct { const char *label; int64_t index; bool disabled; } VvPick;
typedef struct { VvPick *all, *shown; size_t total, count; } VvPicks;
VvPicks vv_picks(Vivid *ui, const VividOption *options, size_t count);
void vv_picks_match(Vivid *ui, VvPicks *picks, const char *query, size_t most);
int64_t vv_picks_first(const VvPicks *picks);
int64_t vv_picks_find(const VvPicks *picks, int64_t index);
bool vv_same_words(const char *a, const char *b);

VividChoices vv_set(Vivid *ui, const int64_t *items, size_t count, size_t limit);
bool vv_set_has(const VividChoices *set, int64_t item);
VividChoices vv_set_put(Vivid *ui, VividChoices set, int64_t item, bool in);

typedef struct { size_t first, last; float above, below; } VvSpan;
typedef float (*VvHeight)(const void *context, size_t row);
VvSpan vv_span(Vivid *ui, VividKey scroll, size_t count, float gap, float room, int64_t reveal,
               VvHeight height, const void *context);

typedef struct {
    VividKey key, anchor;
    const VividOption *options;
    const VvPicks *picks;
    VvList *list;
    VividScale size;
    bool trap;
    bool boxes;
    bool disabled;
    const char *empty;
    bool (*checked)(const void *context, int64_t index);
    VividHandler panel, pick;
    void *context;
} VvPopup;
void vv_popup(Vivid *ui, VividId parent, VvPopup popup);
void vv_rows(Vivid *ui, VividId parent, const VvPopup *popup, float room);
bool vv_popup_key(Vivid *ui, VvList *list, const VividEvent *event, const VvPicks *picks);
bool vv_pick_row(const void *rows, size_t i, const char **label);

const char *const *vv_accept(Vivid *ui, const char *const *accept);
const char *vv_accepted(Vivid *ui, const char *paths, const char *const *accept, bool single);
const char *vv_path(const char **paths, size_t *bytes);

void vv_hex(char out[10], VividColor color, bool alpha);

#endif

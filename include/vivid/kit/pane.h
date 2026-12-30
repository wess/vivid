#ifndef VIVID_KIT_PANE_H
#define VIVID_KIT_PANE_H

#include <vivid/kit/data.h>

/* Takes a block of two SplitPane. Sends VV_CHANGE with the first part's share in value, which is
   zero or one when a part is closed. */
typedef enum { VV_SPLIT_NONE, VV_SPLIT_FIRST, VV_SPLIT_SECOND, VV_SPLIT_BOTH } VividSplitPart;
typedef struct {
    VV_BOX; /* Fills its parent by default. */
    VV_SEND;
    const char *label; /* Names the handle. "Resize" by default. */
    float ratio;             /* The first part's share, a half by default. The user changes it from
                                here on, and a new value moves the handle again. */
    bool vertical;
    float min_first, min_second; /* 40 points by default, and none below zero. The first one wins. */
    float handle;            /* 6 points by default. */
    VividSplitPart collapse; /* The parts that close when they are dragged small. */
    VividSplitPart closed;   /* The part that starts closed. A new value opens or closes it. */
} VividSplitPanel;
VividId vivid_splitpanel(Vivid *ui, VividId parent, VividSplitPanel p);
#define SplitPanel(...) VV_MAKE(vivid_splitpanel, VividSplitPanel, __VA_ARGS__)
typedef struct { VV_BOX; } VividSplitPane;
VividId vivid_splitpane(Vivid *ui, VividId parent, VividSplitPane p);
#define SplitPane(...) VV_MAKE(vivid_splitpane, VividSplitPane, __VA_ARGS__)

/* The application owns the layout, and names each tab's content with a number of its own, called an
   item. An item is in one place only. False means that nothing changed. */
typedef struct VividPanes VividPanes;
typedef uint32_t VividPane; /* Zero is no pane. In functions that take one, it is the focused pane. */
typedef enum { VV_PANE_CENTER, VV_PANE_LEFT, VV_PANE_RIGHT, VV_PANE_UP, VV_PANE_DOWN } VividPaneSide;

/* One pane with these items. NULL when items repeat, or without memory. */
VividPanes *vivid_panes(const uint64_t *items, size_t count);
void vivid_panes_free(VividPanes *panes);

/* Adds an item as the last tab of a pane, and shows it. An item that is open is only shown. */
bool vivid_panes_open(VividPanes *panes, uint64_t item, VividPane pane);
/* Puts an item, new or open, in a new pane beside another one. Returns the new pane, or zero.
   Splits go 32 deep. */
VividPane vivid_panes_split(VividPanes *panes, VividPane pane, VividPaneSide side, uint64_t item);
/* Moves an item to a tab position in a pane, or into a new pane at a side of it. A pane that
   loses its last item goes away. */
bool vivid_panes_move(VividPanes *panes, uint64_t item, VividPane pane, VividPaneSide side, size_t index);
/* Moves another whole layout beside a pane. Its panes get new numbers, and the other layout is left
   with one empty pane. False when both have the same item, or splits would go too deep. */
bool vivid_panes_join(VividPanes *panes, VividPane pane, VividPaneSide side, VividPanes *other);
/* Takes an item out of the layout. The last pane stays, without items. */
bool vivid_panes_close(VividPanes *panes, uint64_t item);
/* Shows an item and focuses its pane. */
bool vivid_panes_activate(VividPanes *panes, uint64_t item);

bool vivid_panes_focus(VividPanes *panes, VividPane pane);
bool vivid_panes_focus_side(VividPanes *panes, VividPaneSide side); /* The nearest pane on that side. */
bool vivid_panes_focus_next(VividPanes *panes, int by); /* In reading order, around the ends. */
bool vivid_panes_tab_next(VividPanes *panes, int by);   /* The same for tabs of the focused pane. */

/* Moves the divider next to the focused pane by a share of the split, such as 0.05. */
bool vivid_panes_resize(VividPanes *panes, VividPaneSide side, float by);
void vivid_panes_equalize(VividPanes *panes);
/* A divider keeps its number until its split goes away. Loading a layout gives out new ones. */
typedef struct {
    uint32_t id;
    bool vertical; /* The parts are above each other, and the line between them lies flat. */
    float ratio;
} VividPaneDivider;
/* Fills in up to capacity dividers, outer ones before those inside, and returns how many there are. */
size_t vivid_panes_dividers(const VividPanes *panes, VividPaneDivider *dividers, size_t capacity);
/* The nearest divider around a pane that moves to that side, or zero. */
uint32_t vivid_panes_divider(const VividPanes *panes, VividPane pane, VividPaneSide side);
float vivid_panes_ratio(const VividPanes *panes, uint32_t divider); /* Zero when there is none. */
/* Goes from 0.1 to 0.9. */
bool vivid_panes_ratio_set(VividPanes *panes, uint32_t divider, float ratio);
/* Where a pane or a divider lies in a rectangle. Line is the width of the dividers, which is 6 in a
   PaneGroup. Empty for parts that are not on show. */
VividRect vivid_panes_rect(const VividPanes *panes, uint32_t part, VividRect within, float line);
void vivid_panes_zoom(VividPanes *panes, bool on); /* Shows only the focused pane. */
bool vivid_panes_zoomed(const VividPanes *panes);

/* Questions. Panes and items come in reading order. */
size_t vivid_panes_count(const VividPanes *panes);
VividPane vivid_panes_at(const VividPanes *panes, size_t index);
VividPane vivid_panes_focused(const VividPanes *panes);
VividPane vivid_panes_find(const VividPanes *panes, uint64_t item);
/* The items of a pane. The array is valid until the next change. */
size_t vivid_panes_items(const VividPanes *panes, VividPane pane, const uint64_t **items);
/* The item that a pane shows. Returns false when it has none. */
bool vivid_panes_active(const VividPanes *panes, VividPane pane, uint64_t *item);

/* Writes the layout as text, such as h0.35(p0@1,2|v0.5(p0@3|p1@4,5)). Returns the bytes that the
   whole text needs without its final zero, as snprintf does. */
size_t vivid_panes_save(const VividPanes *panes, char *out, size_t room);
/* Replaces the layout. On failure it stays as it was, and error receives a message. */
bool vivid_panes_load(VividPanes *panes, const char *text, size_t bytes, char *error, size_t room);

/* Index is the item, or the pane for VV_PRESS to add one and for VV_FOCUS. VV_DISMISS asks to close
   an item: call vivid_panes_close to agree. Save the layout on VV_DRAG. See docs/components.md. */
typedef struct {
    VV_BOX; /* Fills its parent by default. */
    VV_SEND;
    VividPanes *panes; /* Has to outlive the frame. */
    void (*content)(Vivid *ui, VividId parent, uint64_t item, void *data);
    void (*tab)(Vivid *ui, uint64_t item, VividTab *tab, void *data);
    void (*empty)(Vivid *ui, VividId parent, void *data); /* Shown when there is no item. */
    void *data;
    float tab_height; /* 28 by default. */
    bool tear_off;    /* A tab can leave the group. Without it, the tab goes back. */
    bool no_close, no_add, no_move;
    bool titlebar; /* The tab bars at the top move the window. */
    float leading, trailing; /* Room for window buttons at the ends of the top row. */
} VividPaneGroup;
VividId vivid_panegroup(Vivid *ui, VividId parent, VividPaneGroup p);
#define PaneGroup(...) VV_MAKE(vivid_panegroup, VividPaneGroup, __VA_ARGS__)

#endif

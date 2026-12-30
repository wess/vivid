#ifndef VIVID_NODE_H
#define VIVID_NODE_H

#include <vivid/draw.h>
#include <vivid/event.h>
#include <vivid/text.h>

typedef enum { VV_COLUMN, VV_ROW, VV_GRID, VV_OVERLAY } VividFlow;
typedef enum {
    VV_START, VV_CENTER, VV_ALIGN_END, VV_STRETCH, VV_BETWEEN, VV_AROUND, VV_EVENLY, VV_BASELINE
} VividAlign;
/* Overrides the parent's cross alignment for one child. */
typedef enum {
    VV_SELF_AUTO, VV_SELF_START, VV_SELF_CENTER, VV_SELF_END, VV_SELF_STRETCH, VV_SELF_BASELINE
} VividSelf;
typedef enum {
    VV_GROUP, VV_LABEL, VV_BUTTON, VV_TOGGLE, VV_SLIDER, VV_TEXTBOX, VV_SCROLL, VV_IMAGE,
    VV_CHECKBOX, VV_RADIO, VV_LINK, VV_TAB_ITEM, VV_TAB_LIST, VV_MENU_LIST, VV_MENU_ITEM,
    VV_LIST, VV_LIST_ITEM, VV_TABLE, VV_TABLE_ROW, VV_TABLE_CELL, VV_TREE, VV_TREE_ITEM,
    VV_DIALOG, VV_ALERT, VV_PROGRESS, VV_HEADING, VV_SEPARATOR, VV_TOOLTIP, VV_COMBOBOX,
    VV_CANVAS, VV_ROLES
} VividRole;
typedef enum {
    VV_CURSOR_AUTO, VV_CURSOR_ARROW, VV_CURSOR_TEXT, VV_CURSOR_CROSSHAIR, VV_CURSOR_GRABBING,
    VV_CURSOR_GRAB, VV_CURSOR_POINTER, VV_CURSOR_WEST, VV_CURSOR_EAST, VV_CURSOR_EASTWEST,
    VV_CURSOR_NORTH, VV_CURSOR_SOUTH, VV_CURSOR_NORTHSOUTH, VV_CURSOR_NESW, VV_CURSOR_NWSE,
    VV_CURSOR_COLUMN, VV_CURSOR_ROW, VV_CURSOR_VERTICAL_TEXT, VV_CURSOR_FORBIDDEN, VV_CURSOR_ALIAS,
    VV_CURSOR_COPY, VV_CURSOR_MENU, VV_CURSOR_NONE
} VividCursor;
/* Where a layer sits against its anchor. It flips to the other side when it doesn't fit. */
typedef enum {
    VV_BELOW_START, VV_BELOW, VV_BELOW_END, VV_ABOVE_START, VV_ABOVE, VV_ABOVE_END,
    VV_AFTER_START, VV_AFTER, VV_AFTER_END, VV_BEFORE_START, VV_BEFORE, VV_BEFORE_END,
    VV_CENTERED, /* In the window. */
    VV_AT_POINT  /* At x and y in the window, such as a pointer position. */
} VividAnchor;
typedef enum {
    VV_HIT_AUTO,
    VV_HIT_BLOCK,       /* Nothing behind this node receives the pointer. */
    VV_HIT_BLOCK_PRESS, /* As above, but the wheel passes through. */
    VV_HIT_NONE         /* The pointer ignores this node and its children. */
} VividHit;
typedef enum { VV_FIT_FILL, VV_FIT_CONTAIN, VV_FIT_COVER, VV_FIT_DOWN, VV_FIT_NONE } VividFit;
typedef enum { VV_AREA_NONE, VV_AREA_DRAG, VV_AREA_CLOSE, VV_AREA_MINIMIZE, VV_AREA_ZOOM } VividArea;

/* A tab_index for controls that leave focus where it is, such as the items of an open menu. */
enum { VV_KEEP_FOCUS = -2 };

typedef struct VividEditor VividEditor;

/* Parts of the parent, by the rules for percentages in CSS: padding and margin count from the width
   on all four sides. In a grid the cell takes the place of the parent. */
typedef struct {
    float padding; /* These add to what the node has in points. */
    VividEdges pad, margin;
    float gap, row_gap, column_gap; /* Of the node's own size inside its padding. */
    float min_width, max_width, min_height, max_height; /* Limits in points hold as well. */
    float basis; /* In a row or column, the size along it before the node grows or shrinks. */
} VividShare;

typedef struct {
    float x, y, blur, spread; /* Without a blur the edge is sharp. */
    VividColor color;
} VividShadow;

/* For a node that takes text itself. Offsets are in bytes of text, which can be only the paragraph
   around the caret. Text arrives as VV_TEXT_INPUT, and unfinished text as VV_COMPOSE. */
typedef struct {
    const char *text;
    size_t bytes;            /* Zero counts the bytes of text. */
    size_t start, end;       /* The selection, or the caret when both are the same. */
    size_t mark_start, mark_end; /* The unfinished text, where the node shows it inside text. */
    VividRect caret;         /* From the top left of the node. Lists of candidates open below it. */
    bool secret;             /* Input methods don't see it. */
} VividInput;

typedef struct {
    const VividShadow *shadows; /* As in CSS, the first one is on top. They add to the node's own. */
    size_t shadow_count;
    /* From zero to one. The gradient covers the node when both are zero. */
    float gradient_start, gradient_end;
    bool oklab;       /* Blends the gradient in Oklab, where the middle stays as bright as the ends. */
    float hatch_gap;  /* Between the stripes. */
    VividPoint zoom;  /* Resizes the image around the middle of the node, and mirrors it below zero.
                         Zero is one. */
} VividLook;

typedef struct {
    float width, height, padding, gap;
    float radius, border, shadow, scroll;
    float font_size, value;
    VividColor fill, gradient, ink, outline, shade;
    VividFlow flow;
    VividAlign align, justify;
    VividRole role;
    unsigned columns;
    unsigned action, caret_bytes;
    bool bold, clip, disabled, checked, absolute, use_gradient;
    bool clip_x, clip_y; /* Clip one axis. A scroll node then shows what is outside on the other. */
    float x, y, width_fraction, x_fraction;
    const char *text, *label, *key;
    VividImage image;

    /* Size. Limits of zero are unset. */
    float min_width, max_width, min_height, max_height;
    float height_fraction, y_fraction, aspect;
    float grow;       /* Share of free space on top of the intrinsic size. */
    bool rigid;       /* Never shrink below the requested size. */
    bool wrap;        /* Wraps text, or the children of a row or column. */
    bool reverse;     /* Lays children out from last to first. */
    bool wrap_reverse; /* Wraps with the first line at the end. Start and end change places in it. */
    VividSelf self;
    VividAlign lines; /* Free space between wrapped lines. */
    const VividShare *share; /* Sizes in parts of the parent, on top of those in points. */
    /* Per side. These add to padding, border and radius. */
    VividEdges pad, margin, borders;
    VividCorners corners;
    float row_gap, column_gap; /* Replace gap on one axis. */
    VividPoint shift; /* Moves the node and its children without moving its siblings. */

    /* Grid. Tracks holds one length per column. Column and row count from one. */
    const float *tracks;
    unsigned rows; /* At least this many rows, which share a fixed height. */
    unsigned column, row, column_span, row_span;

    const char *font, *features; /* See vivid/text.h. */
    unsigned weight, max_lines;
    float line_height;
    bool italic, underline, strike, ellipsis;
    VividTextAlign text_align;
    const VividSpan *spans;
    size_t span_count;

    /* Paint. Fade runs from zero, opaque, to one, invisible. */
    float fade, gradient_angle, hatch, turn;
    float shadow_x, shadow_y, spread;
    bool dashed, hidden, gray;
    bool tint; /* Paint the image as a mask in the ink color. */
    VividFit fit;
    const VividLook *look;
    VividPaint paint; /* Draws on top of the fill. See vivid/draw.h. */
    VividMeasure measure; /* The size of what it paints, for a node without text or an editor. */
    void *paint_context; /* For both. */

    VividKey id; /* Takes the place of key for generated nodes. */
    VividHandler handler;
    void *context; /* Must outlive the frame. See vivid_state and vivid_copy. */
    uint64_t listen;
    /* VV_LISTEN mask of events to see before the nodes inside this one do. They have capture set,
       and true stops them. */
    uint64_t capture;
    VividHit hit;
    VividCursor cursor;
    const char *tooltip;
    bool focusable;   /* Takes focus without an action. */
    bool trap;        /* Keeps Tab inside this node. */
    bool autofocus;
    int tab_index; /* Lower values first. A negative value leaves the Tab order. */
    /* Its tab_index places everything inside it as one unit. A negative one takes them all out of
       the Tab order. */
    bool tab_group;
    const char *scope; /* Names this subtree for shortcuts. */
    VividColor ring;
    bool no_ring;
    const char *drag;   /* Starts a drag of this kind. */
    const char *accept; /* Receives drops of this kind. "files" accepts files. */
    void *drag_data;
    VividCursor drag_cursor; /* While its drag runs. Vivid chooses when it is zero. */
    int64_t index; /* Copied to events. */
    VividArea area;

    /* Scrolling. Vivid holds the offsets of a scroll node with keep_scroll set. */
    bool keep_scroll, scroll_both, scroll_across;
    float scroll_x;

    /* Layers draw after the page, outside their parents' clips. */
    int layer;
    VividAnchor anchor;
    VividKey anchor_to; /* A node's key. Zero selects the parent. */
    float anchor_gap;
    bool match_width; /* At least as wide as the anchor. */

    VividEditor *editor; /* Text comes from the editor, which also takes the input. */
    const VividInput *input;
    const char *placeholder;
    VividColor selection; /* Behind an editor's selected text. */
    float progress; /* Value from zero to one for VV_PROGRESS. */
} VividNode;

#define VV_NODE(ui, parent, ...) vivid_node((ui), (parent), (VividNode){__VA_ARGS__})
#define VV_TEXT(ui, parent, value, ...) \
    VV_NODE((ui), (parent), .role = VV_LABEL, .text = (value), __VA_ARGS__)

/* Copies the descriptor and all that it points to into frame storage, except for contexts. */
VividId vivid_node(Vivid *ui, VividId parent, VividNode node);
/* Tells open developer tools which line and component add the next node. Builds with NDEBUG don't
   call it. */
void vivid_here(Vivid *ui, const char *name, const char *file, int line);
/* Frame storage. It stays valid until the next frame is built. */
void *vivid_copy(Vivid *ui, const void *data, size_t bytes);
char *vivid_format(Vivid *ui, const char *format, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 2, 3)))
#endif
    ;
/* Zeroed storage that lasts while each frame asks for it. Drop runs before it is freed. */
void *vivid_state(Vivid *ui, VividKey key, size_t bytes, void (*drop)(void *state));

/* Use zero dimensions and NULL pixels to look up a cached image. */
VividImage vivid_image(Vivid *ui, VividKey key, unsigned width, unsigned height,
                       const uint8_t *rgba, size_t stride);
/* Replaces the pixels of an image, such as a video frame. The size may change. */
VividImage vivid_image_update(Vivid *ui, VividKey key, unsigned width, unsigned height,
                              const uint8_t *rgba, size_t stride);
bool vivid_image_drop(Vivid *ui, VividKey key);
VividSize vivid_image_size(const Vivid *ui, VividImage image);

/* Input state from the last frame. A node is hovered while the pointer is inside it. */
bool vivid_focused(const Vivid *ui, const char *key);
bool vivid_hovered(const Vivid *ui, const char *key);
bool vivid_pressed(const Vivid *ui, const char *key);
bool vivid_key_focused(const Vivid *ui, VividKey key);
bool vivid_key_hovered(const Vivid *ui, VividKey key);
bool vivid_key_pressed(const Vivid *ui, VividKey key);
bool vivid_focus_within(const Vivid *ui, VividKey key);
/* True when the focus ring should show, after keyboard use. */
bool vivid_focus_visible(const Vivid *ui);

/* Where something of this size lands in the middle of a box. Empty when either has no size. */
VividRect vivid_fit(VividSize size, VividRect box, VividFit fit);

/* Geometry from the last frame. Returns false when the node was not in it. */
bool vivid_rect(const Vivid *ui, VividKey key, VividRect *rect);
float vivid_width(const Vivid *ui);
float vivid_height(const Vivid *ui);
float vivid_scale(const Vivid *ui);

/* Offsets of a scroll node that has keep_scroll set. */
VividPoint vivid_scroll_offset(const Vivid *ui, VividKey key);
VividPoint vivid_scroll_limit(const Vivid *ui, VividKey key);
void vivid_scroll_set(Vivid *ui, VividKey key, VividPoint offset);
/* Scrolls every parent of a node until the node is visible. */
bool vivid_reveal(Vivid *ui, VividKey key);

/* The drag in progress, or NULL. */
const char *vivid_dragging(const Vivid *ui, VividKey *source, void **data, VividPoint *at);
void vivid_drag_cancel(Vivid *ui);
/* The cursor for the rest of the drag in progress. VV_CURSOR_AUTO lets Vivid choose again. */
bool vivid_drag_cursor(Vivid *ui, VividCursor cursor);

/* Sends an event to update, as a component does. */
bool vivid_emit(Vivid *ui, VividEvent event);

#endif

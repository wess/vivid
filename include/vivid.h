#ifndef VIVID_H
#define VIVID_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>

typedef struct Vivid Vivid;
typedef uint32_t VividId;
typedef uint64_t VividKey;
typedef struct { float x, y, w, h; } VividRect;
typedef struct { float r, g, b, a; } VividColor;

/* Lengths: zero for intrinsic size, points above zero, flex weights below zero. */
#define VV_AUTO 0.0f
#define VV_FILL (-1.0f)
#define VV_FLEX(weight) (-(float)(weight))
#define VV_ROOT ((VividId)0)
#define VV_COLOR(rgb) vivid_color(UINT32_C(rgb), 1.0f)
#define VV_RGBA(rgb, alpha) vivid_color(UINT32_C(rgb), (alpha))

typedef enum { VV_COLUMN, VV_ROW, VV_GRID, VV_OVERLAY } VividFlow;
typedef enum { VV_START, VV_CENTER, VV_ALIGN_END, VV_STRETCH } VividAlign;
typedef enum {
    VV_GROUP, VV_LABEL, VV_BUTTON, VV_TOGGLE, VV_SLIDER, VV_TEXTBOX, VV_SCROLL, VV_IMAGE
} VividRole;
typedef enum {
    VV_PRESS, VV_CHANGE, VV_WHEEL, VV_TEXT_INPUT, VV_KEY_DOWN
} VividEventKind;
typedef enum {
    VV_TAB = 1, VV_ENTER, VV_SPACE, VV_ESCAPE, VV_BACKSPACE, VV_DELETE, VV_LEFT,
    VV_RIGHT, VV_UP, VV_DOWN, VV_HOME, VV_END
} VividKeyboardKey;
typedef enum { VV_SHIFT = 1, VV_CONTROL = 2, VV_ALT = 4, VV_SUPER = 8 } VividModifier;

typedef struct {
    uint32_t index;
    uint64_t generation;
} VividImage;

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
    float x, y, width_fraction, x_fraction;
    const char *text, *label, *key;
    VividImage image;
} VividNode;

typedef struct {
    VividEventKind kind;
    const char *text;
    VividKey key;
    unsigned action, modifiers;
    VividKeyboardKey keyboard;
    float value, x, y; /* VV_WHEEL supplies the new scroll offset in value. */
} VividEvent;

typedef void (*VividView)(Vivid *ui, const void *state);
typedef bool (*VividUpdate)(void *state, VividEvent event);

typedef struct {
    const char *title;
    unsigned width, height;
    VividColor clear;
    unsigned nodes, instances; /* Zero selects the defaults, 2048 and 8192. */
    VividView view;
    VividUpdate update;
} VividApp;

typedef struct {
    unsigned nodes, instances, glyphs, atlas_bytes;
    size_t cpu_bytes; /* Engine allocations, excluding native services and snapshots. */
    bool overflow;
} VividStats;

/* Copies the descriptor strings into frame storage. */
#define VV_NODE(ui, parent, ...) vivid_node((ui), (parent), (VividNode){__VA_ARGS__})
#define VV_TEXT(ui, parent, value, ...) \
    VV_NODE((ui), (parent), .role = VV_LABEL, .text = (value), __VA_ARGS__)

VividColor vivid_color(uint32_t rgb, float alpha);
VividKey vivid_key(const char *name);
VividId vivid_node(Vivid *ui, VividId parent, VividNode node);
/* Use zero dimensions and NULL pixels to look up a cached image. */
VividImage vivid_image(Vivid *ui, VividKey key, unsigned width, unsigned height,
                       const uint8_t *rgba, size_t stride);
bool vivid_focused(const Vivid *ui, const char *key);
bool vivid_hovered(const Vivid *ui, const char *key);
float vivid_width(const Vivid *ui);
float vivid_height(const Vivid *ui);
/* Critically damped spring with a nonzero key and response in seconds. */
float vivid_spring(Vivid *ui, VividKey key, float target, float response);

Vivid *vivid_create(const VividApp *app, void *state);
void vivid_destroy(Vivid *ui);
bool vivid_frame(Vivid *ui, float width, float height, float scale, double time);
bool vivid_pointer(Vivid *ui, float x, float y, int button); /* -1 motion, 1 down, 0 up */
bool vivid_wheel(Vivid *ui, float x, float y, float delta);
bool vivid_keyboard(Vivid *ui, VividKeyboardKey key, unsigned modifiers);
bool vivid_text(Vivid *ui, const char *utf8);
bool vivid_activate(Vivid *ui, const char *key);
bool vivid_focus(Vivid *ui, const char *key);
bool vivid_changed(const Vivid *ui);
VividStats vivid_stats(const Vivid *ui);
bool vivid_tree(const Vivid *ui, FILE *file);
bool vivid_png(const Vivid *ui, const char *path);
const char *vivid_backend(void);
/* Runs the native window loop or the headless command line. */
int vivid_run(const VividApp *app, void *state, int argc, char **argv);

#endif

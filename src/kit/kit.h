#ifndef VV_KIT_H
#define VV_KIT_H

#include "../internal.h"
#include <vivid/kit/button.h>
#include <vivid/kit/input.h>
#include <vivid/kit/text.h>
#include <vivid/system.h>

extern const uint32_t vv_palette[VV_HUES][10];
typedef struct VvThemes {
    VividTheme sides[2];
    VividScheme scheme;
} VvThemes;

typedef VividVariantColors VvSurface;
VvSurface vv_surface(const VividTheme *theme, VividColor color, VividVariant variant);
VividColor vv_solid(const VividTheme *theme, VividColor color);
VividColor vv_over(VividColor top, VividColor below);
VividColor vv_soft(const VividTheme *theme, VividColor color);
VividColor vv_readable(VividColor fill);
VividColor vv_legible(VividColor ink, const VividColor *grounds, unsigned count);
VividColor vv_ink(const VividTheme *theme, VividColor color);

static inline VvSurface vv_filled(const VividTheme *theme, VividColor color) {
    return vv_surface(theme, color, VV_FILLED);
}

VvSurface vv_legible_surface(const VividTheme *theme, VvSurface surface);
static inline bool vv_unset(VividColor c) { return c.a == 0 && c.r == 0 && c.g == 0 && c.b == 0; }
static inline VividColor vv_or(VividColor c, VividColor other) { return vv_unset(c) ? other : c; }

float vv_space(const VividTheme *theme, VividScale step, VividScale fallback);
float vv_corner(const VividTheme *theme, VividScale step);
float vv_letters(const VividTheme *theme, VividScale step, VividScale fallback);
static inline unsigned vv_step(VividScale step, VividScale fallback) {
    if (step < VV_XS || step > VV_XL) step = fallback;
    return (unsigned)step - VV_XS;
}

float vv_square(VividScale step, VividScale fallback);
static inline const char *vv_face(const VividTheme *t) { return *t->font ? t->font : NULL; }
static inline const char *vv_mono(const VividTheme *t) { return *t->mono ? t->mono : VV_MONO; }

VividKey vv_kit_key(const Vivid *ui, VividId parent, const char *key, VividKey id, const char *label);
#define VV_KEYED(ui, parent, p, label) vv_kit_key((ui), (parent), (p).key, (p).id, (label))
/* Not shared by components with the same key, or two of them would never let the window rest. */
void *vv_own_state(Vivid *ui, VividKey key, const char *name, size_t bytes);
bool vv_resized(Vivid *ui, VividKey key, VividSize used, VividRect bounds);

#define VV_PLACE(node, p) do { \
    if ((p).width != 0) (node).width = (p).width; \
    if ((p).height != 0) (node).height = (p).height; \
    if ((p).min_width > 0) (node).min_width = (p).min_width; \
    if ((p).max_width > 0) (node).max_width = (p).max_width; \
    if ((p).min_height > 0) (node).min_height = (p).min_height; \
    if ((p).max_height > 0) (node).max_height = (p).max_height; \
    if ((p).grow > 0) (node).grow = (p).grow; \
    if ((p).rigid) (node).rigid = true; \
    if ((p).self) (node).self = (p).self; \
    if ((p).tab_index) { (node).tab_index = (p).tab_index; (node).tab_group = true; } \
    if ((p).tooltip) (node).tooltip = (p).tooltip; \
    if ((p).alt && !(node).label) (node).label = (p).alt; \
    (node).margin = (p).margin; \
} while (0)

/* Alt names one without a visible label. */
#define VV_NAME(p) ((p).label ? (p).label : (p).alt)
#define VV_PLACE_INPUT(node, p) do { VV_PLACE(node, p); (node).label = NULL; } while (0)

typedef struct {
    VividKey key;
    unsigned action;
    int64_t index;
    VividHandler on;
    void *context;
    bool disabled;
} VvWire;
#define VV_WIRE(k, p) ((VvWire){(k), (p).action, (p).index, (p).on, (p).context, (p).disabled})
bool vv_send(Vivid *ui, const VvWire *wire, VividEvent event);
void vv_cause(const Vivid *ui, VividEvent *event);
void vv_send_after(Vivid *ui, const VvWire *wire, VividEvent event);
bool vv_send_text(Vivid *ui, const VvWire *wire, VividEvent event, const VividEditor *editor);

VividNode vv_line(const VividTheme *theme, const char *text, float size, VividColor ink);
VividNode vv_panel(Vivid *ui, VividId parent, VividKey key);
#define VV_CONTROL(node, k, p) do { \
    (node).id = (k); \
    (node).action = (p).action; \
    (node).index = (p).index; \
    (node).handler = (p).on; \
    (node).context = (p).context; \
    (node).disabled = (p).disabled; \
    (node).focusable = true; \
} while (0)

VividId vv_icon(Vivid *ui, VividId parent, const char *name, float size, VividColor ink);
bool vv_icon_drawn(const char *name);
VividId vv_spinner(Vivid *ui, VividId parent, VividKey key, float size, VividColor ink);

void vv_button_ink(Vivid *ui, VividId button, VividColor ink);
bool vv_button_inside(const Vivid *ui, VividId parent, VividColor *ink);

typedef struct { float height, pad, text; } VvMetrics;
VvMetrics vv_metrics(VividScale step);

typedef struct { const char *label, *note, *error; bool required; } VvField;
#define VV_FIELD_OF(p) ((VvField){(p).label, (p).note, (p).error, (p).required})
VividId vv_field(Vivid *ui, VividId parent, VividNode box, VvField field);
VividNode vv_frame(const VividTheme *theme, bool focused, bool error, VividScale size, VividScale radius);
/* Without an editor of its own, the component keeps one under its key. */
typedef struct {
    const char *label, *value, *placeholder;
    VividEditor *editor;
    VividEditorOptions options;
    float text, pad;
    bool autofocus, mono;
} VvEntry;
VividEditor *vv_entry(Vivid *ui, VividId frame, const VvWire *wire, VvEntry entry);

/* Copies for handlers, which run after the view returned. */
const char *vv_copy_text(Vivid *ui, const char *text);
const VividOption *vv_options(Vivid *ui, const VividOption *options, size_t *count);
const VividMenuItem *vv_items(Vivid *ui, const VividMenuItem *items, size_t *count, unsigned depth);

typedef struct {
    bool open, scroll;
    int64_t at;
    char typed[32];
    double typed_at;
} VvList;
typedef bool (*VvRow)(const void *rows, size_t i, const char **label);
bool vv_list_key(Vivid *ui, VvList *list, const VividEvent *event, const void *rows, size_t count, VvRow row);
typedef struct {
    const char *label, *detail, *icon, *trailing;
    bool disabled, danger, checked, current;
    VividScale size;
} VvItem;
VividId vv_item(Vivid *ui, VividId parent, VividKey key, VvItem item, VividHandler handler,
                void *context, int64_t index);
void vv_heading(Vivid *ui, VividId parent, const char *text);
void vv_rule(Vivid *ui, VividId parent);

int vv_above(const Vivid *ui, VividId from, int base);
enum { VV_LAYER_POPUP = 100, VV_LAYER_MODAL = 1000, VV_LAYER_NOTICE = 5000 };

#endif

#include "../kit.h"

/* Handlers run after the view returns, when arrays on its stack are gone. */
const char *vv_copy_text(Vivid *ui, const char *s) { return s ? vivid_copy(ui, s, strlen(s) + 1) : NULL; }

const VividOption *vv_options(Vivid *ui, const VividOption *options, size_t *count) {
    if (!options || !*count || *count > SIZE_MAX / sizeof(*options)) { *count = 0; return NULL; }
    VividOption *copy = vivid_copy(ui, options, *count * sizeof(*options));
    if (!copy) { *count = 0; return NULL; }
    for (size_t i = 0; i < *count; ++i) {
        copy[i].label = vv_copy_text(ui, copy[i].label);
        copy[i].detail = vv_copy_text(ui, copy[i].detail);
        copy[i].icon = vv_copy_text(ui, copy[i].icon);
        copy[i].group = vv_copy_text(ui, copy[i].group);
    }
    return copy;
}

const VividMenuItem *vv_items(Vivid *ui, const VividMenuItem *items, size_t *count, unsigned depth) {
    if (!items || !*count || !depth || *count > SIZE_MAX / sizeof(*items)) { *count = 0; return NULL; }
    VividMenuItem *copy = vivid_copy(ui, items, *count * sizeof(*items));
    if (!copy) { *count = 0; return NULL; }
    for (size_t i = 0; i < *count; ++i) {
        copy[i].label = vv_copy_text(ui, copy[i].label);
        copy[i].shortcut = vv_copy_text(ui, copy[i].shortcut);
        copy[i].icon = vv_copy_text(ui, copy[i].icon);
        copy[i].items = vv_items(ui, copy[i].items, &copy[i].count, depth - 1);
    }
    return copy;
}

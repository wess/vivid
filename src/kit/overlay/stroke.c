#include "items.h"

const char *vv_strokes(Vivid *ui, const char *text) {
    const char *shown = vivid_keys(ui, text);
    return shown ? shown : text;
}

#include "schema.h"

#include <vivid.h>

#include <string.h>

#define COUNT(items) (sizeof(items) / sizeof(*(items)))

#define MEMBERS(X) \
    X(width, LENGTH) X(height, LENGTH) X(padding, PLAIN) X(gap, PLAIN) \
    X(radius, PLAIN) X(border, PLAIN) X(shadow, PLAIN) X(scroll, PLAIN) \
    X(font_size, PLAIN) X(value, PLAIN) \
    X(fill, PLAIN) X(gradient, PLAIN) X(ink, PLAIN) X(outline, PLAIN) X(shade, PLAIN) \
    X(flow, FLOW) X(align, ALIGN) X(justify, ALIGN) X(role, PLAIN) \
    X(columns, PLAIN) X(action, PLAIN) X(caret_bytes, PLAIN) \
    X(bold, FLAG) X(clip, FLAG) X(clip_x, FLAG) X(clip_y, FLAG) X(disabled, FLAG) X(checked, FLAG) X(absolute, FLAG) \
    X(use_gradient, FLAG) \
    X(x, PLAIN) X(y, PLAIN) X(width_fraction, PLAIN) X(x_fraction, PLAIN) \
    X(text, PLAIN) X(label, PLAIN) X(key, PLAIN) X(image, PLAIN) \
    X(min_width, PLAIN) X(max_width, PLAIN) X(min_height, PLAIN) X(max_height, PLAIN) \
    X(height_fraction, PLAIN) X(y_fraction, PLAIN) X(aspect, PLAIN) X(grow, PLAIN) \
    X(rigid, FLAG) X(wrap, FLAG) X(reverse, FLAG) X(wrap_reverse, FLAG) X(self, SELF) X(lines, ALIGN) \
    X(pad, PLAIN) X(margin, PLAIN) X(borders, PLAIN) X(corners, PLAIN) \
    X(row_gap, PLAIN) X(column_gap, PLAIN) X(share, PLAIN) X(shift, PLAIN) X(tracks, PLAIN) X(rows, PLAIN) X(column, PLAIN) \
    X(row, PLAIN) X(column_span, PLAIN) X(row_span, PLAIN) \
    X(font, PLAIN) X(features, PLAIN) X(weight, PLAIN) X(max_lines, PLAIN) X(line_height, PLAIN) \
    X(italic, FLAG) X(underline, FLAG) X(strike, FLAG) X(ellipsis, FLAG) \
    X(text_align, TEXT_ALIGN) X(spans, PLAIN) X(span_count, PLAIN) \
    X(fade, PLAIN) X(gradient_angle, PLAIN) X(hatch, PLAIN) X(turn, PLAIN) \
    X(shadow_x, PLAIN) X(shadow_y, PLAIN) X(spread, PLAIN) \
    X(dashed, FLAG) X(hidden, FLAG) X(gray, FLAG) X(tint, FLAG) X(fit, FIT) \
    X(look, PLAIN) X(paint, PLAIN) X(paint_context, PLAIN) \
    X(id, PLAIN) X(handler, PLAIN) X(context, PLAIN) X(listen, PLAIN) X(capture, PLAIN) X(hit, HIT) \
    X(cursor, CURSOR) X(drag_cursor, CURSOR) X(tooltip, PLAIN) X(focusable, FLAG) X(trap, FLAG) X(autofocus, FLAG) \
    X(tab_index, PLAIN) X(tab_group, FLAG) X(scope, PLAIN) X(ring, PLAIN) X(no_ring, FLAG) \
    X(drag, PLAIN) X(accept, PLAIN) X(drag_data, PLAIN) X(index, PLAIN) X(area, AREA) \
    X(keep_scroll, FLAG) X(scroll_both, FLAG) X(scroll_across, FLAG) X(scroll_x, PLAIN) \
    X(layer, PLAIN) X(anchor, ANCHOR) X(anchor_to, PLAIN) X(anchor_gap, PLAIN) \
    X(match_width, FLAG) X(editor, PLAIN) X(input, PLAIN) X(placeholder, PLAIN) X(selection, PLAIN) \
    X(progress, PLAIN)

/* Fails to compile when a member is renamed or removed in vivid.h. */
#define EXISTS(name, type) \
    _Static_assert(offsetof(VividNode, name) < sizeof(VividNode), "VividNode member");
MEMBERS(EXISTS)

#define ENTRY(name, type) {#name, #name, type},
static const Field fields[] = {MEMBERS(ENTRY) {"size", "font_size", PLAIN}};
_Static_assert(COUNT(fields) <= FIELDS, "raise FIELDS");

static const Element elements[] = {
    {.name = "column", .preset = ".flow = VV_COLUMN", .fixed = "flow"},
    {.name = "row", .preset = ".flow = VV_ROW", .fixed = "flow"},
    {.name = "grid", .preset = ".flow = VV_GRID", .fixed = "flow"},
    {.name = "overlay", .preset = ".flow = VV_OVERLAY", .fixed = "flow"},
    {.name = "scroll", .preset = ".role = VV_SCROLL", .fixed = "role"},
    {.name = "toggle", .preset = ".role = VV_TOGGLE", .fixed = "role"},
    {.name = "slider", .preset = ".role = VV_SLIDER", .fixed = "role"},
    {.name = "image", .preset = ".role = VV_IMAGE", .fixed = "role"},
    {.name = "text", .preset = ".role = VV_LABEL", .fixed = "role", .words = "text"},
    {.name = "button", .preset = ".role = VV_BUTTON", .fixed = "role", .words = "text"},
    {.name = "textbox", .preset = ".role = VV_TEXTBOX", .fixed = "role", .words = "text"},
};

static const Keyword keywords[] = {
    {LENGTH, "auto", "VV_AUTO"}, {LENGTH, "fill", "VV_FILL"}, {LENGTH, "flex", "VV_FLEX"},
    {ALIGN, "start", "VV_START"}, {ALIGN, "center", "VV_CENTER"},
    {ALIGN, "end", "VV_ALIGN_END"}, {ALIGN, "stretch", "VV_STRETCH"},
    {FLOW, "column", "VV_COLUMN"}, {FLOW, "row", "VV_ROW"},
    {FLOW, "grid", "VV_GRID"}, {FLOW, "overlay", "VV_OVERLAY"},
    {ALIGN, "between", "VV_BETWEEN"}, {ALIGN, "around", "VV_AROUND"},
    {ALIGN, "evenly", "VV_EVENLY"}, {ALIGN, "baseline", "VV_BASELINE"},
    {SELF, "start", "VV_SELF_START"}, {SELF, "center", "VV_SELF_CENTER"},
    {SELF, "end", "VV_SELF_END"}, {SELF, "stretch", "VV_SELF_STRETCH"},
    {SELF, "baseline", "VV_SELF_BASELINE"},
    {FIT, "fill", "VV_FIT_FILL"}, {FIT, "contain", "VV_FIT_CONTAIN"},
    {FIT, "cover", "VV_FIT_COVER"}, {FIT, "down", "VV_FIT_DOWN"}, {FIT, "none", "VV_FIT_NONE"},
    {ANCHOR, "below", "VV_BELOW"}, {ANCHOR, "above", "VV_ABOVE"}, {ANCHOR, "before", "VV_BEFORE"},
    {ANCHOR, "after", "VV_AFTER"}, {ANCHOR, "centered", "VV_CENTERED"},
    {HIT, "block", "VV_HIT_BLOCK"}, {HIT, "none", "VV_HIT_NONE"},
    {CURSOR, "arrow", "VV_CURSOR_ARROW"}, {CURSOR, "text", "VV_CURSOR_TEXT"},
    {CURSOR, "pointer", "VV_CURSOR_POINTER"}, {CURSOR, "grab", "VV_CURSOR_GRAB"},
    {CURSOR, "column", "VV_CURSOR_COLUMN"}, {CURSOR, "row", "VV_CURSOR_ROW"},
    {TEXT_ALIGN, "start", "VV_TEXT_START"}, {TEXT_ALIGN, "center", "VV_TEXT_CENTER"},
    {TEXT_ALIGN, "end", "VV_TEXT_END"},
    {AREA, "drag", "VV_AREA_DRAG"},
};

const Element *element_named(const Token *token) {
    for (size_t i = 0; i < COUNT(elements); ++i)
        if (matches(token, elements[i].name)) return &elements[i];
    for (size_t i = 0; i < kit_element_count; ++i)
        if (matches(token, kit_elements[i].name)) return &kit_elements[i];
    return NULL;
}

static const Field *fields_of(const Element *element, size_t *count) {
    *count = element->fields ? element->count : COUNT(fields);
    return element->fields ? element->fields : fields;
}

const Field *field_named(const Element *element, const Token *token) {
    size_t count;
    const Field *all = fields_of(element, &count);
    for (size_t i = 0; i < count; ++i) if (matches(token, all[i].name)) return &all[i];
    return NULL;
}

const Field *field_member(const Element *element, const char *member) {
    return field_named(element, &(Token){NAME, member, strlen(member)});
}

const char *keyword(Type type, const Token *token) {
    for (size_t i = 0; i < COUNT(keywords); ++i)
        if (keywords[i].type == type && matches(token, keywords[i].name)) return keywords[i].value;
    for (size_t i = 0; i < kit_keyword_count; ++i)
        if (kit_keywords[i].type == type && matches(token, kit_keywords[i].name))
            return kit_keywords[i].value;
    return NULL;
}

static size_t least(size_t a, size_t b) { return a < b ? a : b; }

static size_t distance(const Token *token, const char *name) {
    enum { LIMIT = 32 };
    const size_t width = strlen(name);
    if (token->size >= LIMIT || width >= LIMIT) return LIMIT;
    size_t row[LIMIT];
    for (size_t x = 0; x <= width; ++x) row[x] = x;
    for (size_t y = 1; y <= token->size; ++y) {
        size_t corner = row[0];
        row[0] = y;
        for (size_t x = 1; x <= width; ++x) {
            const size_t above = row[x];
            const size_t swap = corner + (token->text[y - 1] != name[x - 1]);
            row[x] = least(swap, least(above, row[x - 1]) + 1);
            corner = above;
        }
    }
    return row[width];
}

static const char *closer(const Token *token, const char *best, const char *name) {
    const size_t gap = distance(token, name);
    if (gap > 2 || gap >= strlen(name)) return best;
    return !best || gap < distance(token, best) ? name : best;
}

const char *nearest_element(const Token *token) {
    const char *best = NULL;
    for (size_t i = 0; i < COUNT(elements); ++i) best = closer(token, best, elements[i].name);
    for (size_t i = 0; i < kit_element_count; ++i) best = closer(token, best, kit_elements[i].name);
    return best;
}

const char *nearest_field(const Element *element, const Token *token) {
    const char *best = NULL;
    size_t count;
    const Field *all = fields_of(element, &count);
    for (size_t i = 0; i < count; ++i) best = closer(token, best, all[i].name);
    return best;
}

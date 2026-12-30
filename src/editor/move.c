#include "editor.h"

static VvClass class_at(const VividEditor *e, size_t at) {
    const char *p = e->text + at;
    return vv_class(vv_utf8(&p));
}

static size_t back(const VividEditor *e, size_t at) {
    while (at && ((unsigned char)e->text[--at] & 0xc0) == 0x80) {}
    return at;
}

static size_t forward(const VividEditor *e, size_t at) {
    const char *p = e->text + at;
    if (at >= e->bytes) return e->bytes;
    vv_utf8(&p);
    return (size_t)(p - e->text);
}

static bool letter(VvClass c) { return c == VV_CLASS_WORD || c == VV_CLASS_IDEOGRAPH; }

static size_t word(const VividEditor *e, size_t at, bool backward) {
    if (backward) {
        while (at && !letter(class_at(e, back(e, at)))) at = back(e, at);
        if (at && class_at(e, back(e, at)) == VV_CLASS_IDEOGRAPH) return back(e, at);
        while (at && class_at(e, back(e, at)) == VV_CLASS_WORD) at = back(e, at);
        return at;
    }
    while (at < e->bytes && !letter(class_at(e, at))) at = forward(e, at);
    if (at < e->bytes && class_at(e, at) == VV_CLASS_IDEOGRAPH) return forward(e, at);
    while (at < e->bytes && class_at(e, at) == VV_CLASS_WORD) at = forward(e, at);
    return at;
}

size_t vivid_editor_step(const VividEditor *e, size_t from, VividUnit unit, bool backward) {
    if (!e) return 0;
    from = vv_snap(e, from);
    /* Word movement in a secret would show where its words are. */
    if (unit == VV_WORD && vv_masked(e)) unit = VV_LINE;
    const size_t line = vivid_editor_line_at(e, from);
    switch (unit) {
        case VV_GRAPHEME: {
            if (backward && from == e->starts[line]) return from ? from - 1 : 0;
            const size_t start = e->starts[line], end = vivid_editor_line_end(e, line);
            if (backward) return start + vv_grapheme_previous(e->text + start, from - start);
            return from >= end ? (from < e->bytes ? from + 1 : from) :
                                 start + vv_grapheme_next(e->text + start, end - start, from - start);
        }
        case VV_WORD: return word(e, from, backward);
        case VV_LINE: return backward ? e->starts[line] : vivid_editor_line_end(e, line);
        default: return backward ? 0 : e->bytes;
    }
}

void vivid_editor_move(VividEditor *e, VividUnit unit, bool backward, bool extend) {
    if (!e) return;
    vv_settle(e);
    const size_t low = vv_low(e->selection), high = vv_high(e->selection);
    const size_t to = unit == VV_GRAPHEME && low != high && !extend ? (backward ? low : high) :
                      vivid_editor_step(e, e->selection.head, unit, backward);
    vivid_editor_select(e, extend ? e->selection.anchor : to, to);
}

bool vivid_editor_delete(VividEditor *e, VividUnit unit, bool backward) {
    if (!e || vv_locked(e)) return false;
    vv_settle(e);
    size_t low = vv_low(e->selection), high = vv_high(e->selection);
    const bool selected = low != high;
    if (!selected) {
        const size_t to = vivid_editor_step(e, low, unit, backward);
        if (to == low) return false;
        if (backward) low = to;
        else high = to;
    }
    return vv_edit(e, low, high, "", !selected && unit == VV_GRAPHEME);
}

VividRange vivid_editor_around(const VividEditor *e, size_t at, VividUnit unit) {
    if (!e) return (VividRange){0, 0};
    at = vv_snap(e, at);
    const size_t line = vivid_editor_line_at(e, at), start = e->starts[line];
    const size_t end = vivid_editor_line_end(e, line);
    if (unit == VV_DOCUMENT || (unit == VV_WORD && vv_masked(e))) return (VividRange){0, e->bytes};
    if (unit == VV_LINE) return (VividRange){start, end < e->bytes ? end + 1 : end};
    if (unit == VV_GRAPHEME) return (VividRange){at, vivid_editor_step(e, at, VV_GRAPHEME, false)};
    if (start == end) return (VividRange){at, at};
    size_t low = at < end ? at : back(e, at);
    const VvClass class = class_at(e, low);
    size_t high = forward(e, low);
    if (class == VV_CLASS_IDEOGRAPH) return (VividRange){low, high};
    while (low > start && class_at(e, back(e, low)) == class) low = back(e, low);
    while (high < end && class_at(e, high) == class) high = forward(e, high);
    return (VividRange){low, high};
}

static bool matches(const char *text, const char *needle, size_t size, bool match_case) {
    if (match_case) return !memcmp(text, needle, size);
    for (size_t i = 0; i < size; ++i) {
        unsigned char a = (unsigned char)text[i], b = (unsigned char)needle[i];
        if (a >= 'A' && a <= 'Z') a += 32;
        if (b >= 'A' && b <= 'Z') b += 32;
        if (a != b) return false;
    }
    return true;
}

size_t vivid_editor_find(const VividEditor *e, const char *needle, size_t from, bool backward,
                         bool match_case) {
    const size_t size = needle ? strlen(needle) : 0;
    if (!e || !size || size > e->bytes) return SIZE_MAX;
    const size_t last = e->bytes - size;
    if (backward) {
        for (size_t at = from < last + 1 ? from : last + 1; at--;)
            if (matches(e->text + at, needle, size, match_case)) return at;
        return SIZE_MAX;
    }
    for (size_t at = from; at <= last; ++at) {
        if (match_case) {
            const char *hit = memchr(e->text + at, *needle, last - at + 1);
            if (!hit) return SIZE_MAX;
            at = (size_t)(hit - e->text);
        }
        if (matches(e->text + at, needle, size, match_case)) return at;
    }
    return SIZE_MAX;
}

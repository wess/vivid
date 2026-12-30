#include "code.h"

static bool pairs_quote(VividLanguage language, char c) {
    switch (language) {
        case VV_LANGUAGE_NONE: return false;
        case VV_LANGUAGE_MARKDOWN: return c == '`';
        case VV_LANGUAGE_RUST: case VV_LANGUAGE_JSON: return c == '"';
        case VV_LANGUAGE_GO:
            case VV_LANGUAGE_JAVASCRIPT: case VV_LANGUAGE_TYPESCRIPT: case VV_LANGUAGE_SHELL: return true;
        default: return c != '`';
    }
}

static bool quote(char c) { return c == '"' || c == '\'' || c == '`'; }

static size_t closer_at(const VvCode *c) {
    return c->closer_count && c->closers[c->closer_count - 1] <= c->editor->bytes ? c->editor->bytes -
        c->closers[c->closer_count - 1] : SIZE_MAX;
}

static void push(VvCode *c, size_t at) {
    if (c->closer_count == VV_CLOSERS)
        memmove(c->closers, c->closers + 1, --c->closer_count * sizeof(*c->closers));
    c->closers[c->closer_count++] = c->editor->bytes - at;
}

static bool overtype(VvCode *c, char typed) {
    VividEditor *e = c->editor;
    const size_t at = e->selection.head;
    while (c->closer_count && closer_at(c) < at) c->closer_count--;
    if (closer_at(c) != at || at >= e->bytes || e->text[at] != typed) return false;
    c->closer_count--;
    vivid_editor_select(e, at + 1, at + 1);
    return true;
}

static bool surround(VividEditor *e, char open, char close) {
    const size_t low = vv_low(e->selection), high = vv_high(e->selection), bytes = high - low;
    char *out = malloc(bytes + 3);
    if (!out) return false;
    out[0] = open;
    memcpy(out + 1, e->text + low, bytes);
    out[bytes + 1] = close;
    out[bytes + 2] = 0;
    const bool ok = vv_lines_splice(e, low, high, out, bytes + 2, (VividRange){e->selection.anchor + 1,
        e->selection.head + 1});
    vv_forget(e, out, bytes + 2);
    return ok;
}

static bool align(VvCode *c, char close) {
    VividEditor *e = c->editor;
    const size_t at = e->selection.head, start = vivid_editor_line_start(e, vivid_editor_line_at(e, at));
    size_t open;
    if (at == start || vv_lines_blank(e->text + start, at - start, c->tab, NULL) != at - start) return false;
    if (!vv_bracket_open(e, &c->states, at, close, &open)) return false;
    const size_t line = vivid_editor_line_at(e, open), from = vivid_editor_line_start(e, line);
    const size_t bytes = vv_lines_blank(e->text + from, vivid_editor_line_end(e, line) - from, c->tab, NULL);
    char *out = malloc(bytes + 2);
    if (!out) return false;
    memcpy(out, e->text + from, bytes);
    out[bytes] = close;
    out[bytes + 1] = 0;
    const bool ok = vv_lines_splice(e, start, at, out, bytes + 1,
        (VividRange){start + bytes + 1, start + bytes + 1});
    vv_forget(e, out, bytes + 1);
    return ok;
}

bool vv_code_type(VvCode *c, const char *text) {
    VividEditor *e = c->editor;
    if (!text || !text[0] || text[1] || !c->pairs || vv_locked(e) || e->marking) return false;
    const char t = text[0], other = vv_bracket_other(t);
    const bool opens = vv_bracket_opens(t), quotes = quote(t);
    if (!other && !quotes) return false;
    if (e->selection.anchor != e->selection.head)
        return (opens || quotes) && surround(e, t, opens ? other : t);
    if (!opens && overtype(c, t)) return true;
    if (!opens && !quotes) return align(c, t);
    const size_t at = e->selection.head;
    const char next = at < e->bytes ? e->text[at] : '\n', before = at ? e->text[at - 1] : '\n';
    if (!strchr(" \t\n;:.,=}])>", next)) return false;
    if (quotes && (!pairs_quote(c->language, t) || before == t || vv_letter(before) ||
            vv_digit(before) || before == '\\')) return false;
    if (vv_bracket_quoted(e, &c->states, at)) return false;
    const char pair[] = {t, opens ? other : t, 0};
    if (!vv_lines_splice(e, at, at, pair, 2, (VividRange){at + 1, at + 1})) return false;
    push(c, at + 1);
    return true;
}

bool vv_code_enter(VvCode *c) {
    VividEditor *e = c->editor;
    if (vv_locked(e) || e->marking) return false;
    const size_t low = vv_low(e->selection), high = vv_high(e->selection);
    const size_t start = vivid_editor_line_start(e, vivid_editor_line_at(e, low)),
        end = vivid_editor_line_end(e, vivid_editor_line_at(e, high));
    size_t blank = vv_lines_blank(e->text + start, low - start, c->tab, NULL);
    size_t before = low, after = high;
    while (before > start + blank && vv_blank(e->text[before - 1])) before--;
    while (after < end && vv_blank(e->text[after])) after++;
    const char last = before > start ? e->text[before - 1] : 0, next = after < end ? e->text[after] : 0;
    const bool colon = last == ':' && (c->language == VV_LANGUAGE_PYTHON || c->language == VV_LANGUAGE_YAML);
    const bool deeper = (vv_bracket_opens(last) || colon) && !vv_bracket_quoted(e, &c->states, before);
    const bool split = deeper && !colon && next == vv_bracket_other(last);
    char *out = malloc(blank * 2 + 70 + 3);
    if (!out) return false;
    size_t n = 0;
    out[n++] = '\n';
    memcpy(out + n, e->text + start, blank);
    n += blank;
    if (deeper) n += vv_lines_indent(out + n, c->tab, c->tab, c->hard);
    const size_t caret = low + n;
    if (split) {
        out[n++] = '\n';
        memcpy(out + n, e->text + start, blank);
        n += blank;
    }
    out[n] = 0;
    const bool ok = split ? vv_lines_splice(e, low, after, out, n, (VividRange){caret, caret}) :
        vivid_editor_insert(e, out);
    vv_forget(e, out, n);
    return ok;
}

bool vv_code_backspace(VvCode *c) {
    VividEditor *e = c->editor;
    const size_t at = e->selection.head, start = vivid_editor_line_start(e, vivid_editor_line_at(e, at));
    if (vv_locked(e) || e->marking || at != e->selection.anchor || at == start) return false;
    const char before = e->text[at - 1];
    if (closer_at(c) == at && at < e->bytes &&
            (vv_bracket_opens(before) ? vv_bracket_other(before) : before) == e->text[at]) {
        c->closer_count--;
        return vivid_editor_replace(e, at - 1, at + 1, "");
    }
    unsigned columns;
    if (c->hard || before != ' ' || vv_lines_blank(e->text + start, at - start, c->tab, &columns) != at -
            start) return false;
    size_t n = 1;
    while (n < (columns - 1) % c->tab + 1 && at - n > start && e->text[at - n - 1] == ' ') n++;
    return n > 1 && vivid_editor_replace(e, at - n, at, "");
}

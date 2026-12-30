#include "line.h"

uint32_t vv_mark_blank(const char *text, size_t bytes, uint32_t *at, uint32_t column, uint32_t most) {
    const uint32_t from = column;
    while (*at < bytes && column - from < most &&
            (text[*at] == ' ' || text[*at] == '\t' || text[*at] == '\r')) {
        column += text[*at] == '\t' ? 4 - column % 4 : text[*at] == ' ';
        ++*at;
    }
    return column - from;
}

static VividLanguage mark_language(const char *info, size_t bytes) {
    char name[24];
    size_t n = 0;
    while (n < bytes && n < sizeof(name) - 1 && !vv_blank(info[n]) && !strchr(",{:", info[n])) {
        name[n] = info[n];
        n++;
    }
    name[n] = 0;
    return vivid_language(name);
}

static bool ends(const char *text, size_t bytes, size_t at) { return at >= bytes || vv_blank(text[at]); }

static uint32_t count(const char *text, size_t bytes, size_t at, char c) {
    size_t end = at;
    while (end < bytes && text[end] == c) end++;
    return (uint32_t)(end - at);
}

static void quotes(const char *text, size_t bytes, VvMarkLine *l, unsigned most) {
    while (l->quotes < most) {
        uint32_t at = l->inner;
        const uint32_t lead = vv_mark_blank(text, bytes, &at, 0, UINT32_MAX);
        if (at >= bytes || text[at] != '>') return;
        if (!l->quotes) l->lead = lead;
        l->quotes++;
        l->inner = at + 1;
        if (l->inner < bytes && text[l->inner] == ' ') l->inner++;
    }
}

static bool rule(const char *text, size_t bytes, size_t at) {
    const char c = text[at];
    size_t n = 0;
    if (c != '-' && c != '*' && c != '_') return false;
    for (; at < bytes; ++at) {
        if (text[at] == c) n++;
        else if (!vv_blank(text[at])) return false;
    }
    return n >= 3;
}

static bool fence(const char *text, size_t bytes, uint32_t at, VvMarkLine *l, VvMarkScan *state) {
    if (at >= bytes || (text[at] != '`' && text[at] != '~')) return false;
    const uint32_t n = count(text, bytes, at, text[at]);
    if (n < 3 || (text[at] == '`' && memchr(text + at + n, '`', bytes - at - n))) return false;
    l->fence = true;
    l->info = at + n;
    vv_mark_blank(text, bytes, &l->info, 0, UINT32_MAX);
    l->language = (uint8_t)mark_language(text + l->info, bytes - l->info);
    state->fence = (uint8_t)text[at];
    state->length = n < UINT8_MAX ? (uint8_t)n : UINT8_MAX;
    state->quotes = l->quotes;
    state->language = l->language;
    return true;
}

static bool code(const char *text, size_t bytes, VvMarkLine *l, VvMarkScan *state) {
    quotes(text, bytes, l, state->quotes);
    if (l->quotes < state->quotes) {
        *state = (VvMarkScan){.before = 1};
        *l = (VvMarkLine){0};
        return false;
    }
    l->start = l->inner;
    l->indent = vv_mark_blank(text, bytes, &l->start, 0, UINT32_MAX);
    const uint32_t n = count(text, bytes, l->start, (char)state->fence);
    uint32_t after = l->start + n;
    vv_mark_blank(text, bytes, &after, 0, UINT32_MAX);
    l->language = state->language;
    l->end = (uint32_t)bytes;
    if (n >= state->length && after == bytes) {
        l->kind = VV_LINE_FENCE;
        l->content = l->start;
        *state = (VvMarkScan){.before = 1};
        return true;
    }
    l->kind = VV_LINE_CODE;
    l->content = l->inner;
    vv_mark_blank(text, bytes, &l->content, 0, state->indent);
    return true;
}

static bool item(const char *text, size_t bytes, VvMarkLine *l, VvMarkScan *state) {
    uint32_t at = l->start;
    const char c = text[at];
    if (c == '-' || c == '*' || c == '+') { l->kind = VV_LINE_BULLET; l->mark = c; at++; }
    else {
        while (at < bytes && vv_digit(text[at]) && at - l->start < 9)
            l->number = l->number * 10 + (uint32_t)(text[at++] - '0');
        if (at == l->start || at >= bytes || (text[at] != '.' && text[at] != ')')) {
            l->number = 0;
            return false;
        }
        l->mark = text[at++];
        l->kind = VV_LINE_ORDERED;
    }
    if (!ends(text, bytes, at)) { l->kind = VV_LINE_TEXT; l->mark = 0; l->number = 0; return false; }
    uint32_t space = at;
    const uint32_t width = l->indent + (at - l->start),
        wide = vv_mark_blank(text, bytes, &space, width, UINT32_MAX);
    l->content = space;
    l->columns = width + (wide && wide <= 4 ? wide : 1);
    if (space + 2 < bytes && text[space] == '[' && text[space + 2] == ']' && strchr(" xX", text[space + 1]) &&
        text[space + 1] && ends(text, bytes, space + 3)) {
        l->task = true;
        l->checked = text[space + 1] != ' ';
        l->box = space;
        l->content = space + 3;
        vv_mark_blank(text, bytes, &l->content, 0, UINT32_MAX);
    } else if (fence(text, bytes, space, l, state))
        state->indent = l->columns < 200 ? (uint8_t)l->columns : 200;
    return true;
}

static void heading(const char *text, VvMarkLine *l, uint32_t n) {
    l->kind = VV_LINE_HEADING;
    l->level = (uint8_t)n;
    l->content = l->start + n;
    while (l->content < l->end && vv_blank(text[l->content])) l->content++;
    uint32_t end = l->end;
    while (end > l->content && text[end - 1] == '#') end--;
    if (end < l->end && (end == l->content || vv_blank(text[end - 1]))) l->end = end;
    while (l->end > l->content && vv_blank(text[l->end - 1])) l->end--;
}

VvMarkLine vv_mark_line(const char *text, size_t bytes, VvMarkScan *state) {
    VvMarkLine l = {0};
    if (bytes > UINT32_MAX / 2) bytes = UINT32_MAX / 2;
    size_t end = bytes;
    while (end && vv_blank(text[end - 1])) end--;
    const bool dashes = end == 3 && !memcmp(text, "---", 3);
    if (state->front || (!state->before && dashes)) {
        l.front = !state->front || dashes || (end == 3 && !memcmp(text, "...", 3));
        l.kind = VV_LINE_FRONT;
        l.end = (uint32_t)end;
        state->front = l.front ? !state->front : 1;
        state->before = 1;
        return l;
    }
    state->before = 1;
    if (state->fence && code(text, bytes, &l, state)) return l;
    quotes(text, bytes, &l, state->outer < VV_QUOTES ? (unsigned)VV_QUOTES - state->outer : 0);
    l.start = l.inner;
    l.indent = vv_mark_blank(text, bytes, &l.start, 0, UINT32_MAX);
    l.content = l.start;
    l.columns = l.indent;
    l.end = (uint32_t)end > l.start ? (uint32_t)end : l.start;
    if (l.start >= end) return l;
    l.kind = VV_LINE_TEXT;
    const char c = text[l.start];
    const uint32_t n = c == '#' ? count(text, bytes, l.start, '#') : 0;
    if (fence(text, bytes, l.start, &l, state)) {
        l.kind = VV_LINE_FENCE;
        state->indent = l.indent < 200 ? (uint8_t)l.indent : 200;
    } else if (n && n <= 6 && ends(text, bytes, l.start + n)) heading(text, &l, n);
    else if (rule(text, bytes, l.start)) l.kind = VV_LINE_RULE;
    else if (c == '|') l.kind = VV_LINE_TABLE;
    else if (item(text, bytes, &l, state) && l.end < l.content) l.end = l.content;
    return l;
}

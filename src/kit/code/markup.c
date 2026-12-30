#include "../markdown/line.h"

static size_t code(const VvSource *s, size_t at, size_t n) {
    while (at < s->bytes) {
        const char *tick = memchr(s->text + at, '`', s->bytes - at);
        if (!tick) return 0;
        const size_t start = (size_t)(tick - s->text);
        for (at = start; at < s->bytes && s->text[at] == '`';) at++;
        if (at - start == n) return at;
    }
    return 0;
}

static void spans(VvSource *s, size_t at, size_t end) {
    bool closes = true;
    while (at < end) {
        const char c = s->text[at];
        size_t to = at + 1;
        if (c == '\\') { at += 2; continue; }
        if (c == '`') {
            while (to < end && s->text[to] == '`') to++;
            const size_t close = code(s, to, to - at);
            vv_token(s, at, close, VV_TOKEN_STRING);
            to = close ? close : to;
        } else if (c == ']' && closes && to < end && s->text[to] == '(') {
            const char *close = memchr(s->text + to, ')', end - to);
            closes = close;
            if (close) {
                vv_token(s, to, (size_t)(close - s->text) + 1, VV_TOKEN_PROPERTY);
                to = (size_t)(close - s->text) + 1;
            }
        }
        at = to;
    }
}

static void inside(VvSource *s, size_t at, VividLanguage language, VvScan *state) {
    if (language == VV_LANGUAGE_NONE || language == VV_LANGUAGE_MARKDOWN) {
        vv_token(s, at, s->bytes, VV_TOKEN_STRING);
        return;
    }
    VvSource part = {s->text + at, s->bytes - at, s->tokens ? s->tokens + s->count : NULL,
        0, s->room - s->count};
    VvScan code = {.code = state->code};
    vv_scan_line(language, &part, &code);
    state->code = code.code;
    for (unsigned i = 0; i < part.count; ++i) {
        part.tokens[i].start += (uint32_t)at;
        part.tokens[i].end += (uint32_t)at;
    }
    s->count += part.count;
}

void vv_scan_markdown(VvSource *s, VvScan *state) {
    const VvMarkLine l = vv_mark_line(s->text, s->bytes, &state->mark);
    if (l.fence || l.kind == VV_LINE_FENCE) state->code = (VvCodeScan){0};
    if (!s->room) { if (l.kind == VV_LINE_CODE) inside(s, l.content, l.language, state); return; }
    if (l.quotes && l.kind != VV_LINE_FRONT) vv_token(s, 0, l.inner, VV_TOKEN_COMMENT);
    switch (l.kind) {
        case VV_LINE_FRONT: vv_token(s, 0, s->bytes, l.front ? VV_TOKEN_PUNCTUATION : VV_TOKEN_COMMENT);
        return;
        case VV_LINE_CODE: inside(s, l.content, l.language, state); return;
        case VV_LINE_FENCE: case VV_LINE_RULE: vv_token(s, l.start, s->bytes, VV_TOKEN_PUNCTUATION); return;
        case VV_LINE_HEADING: vv_token(s, l.start, s->bytes, VV_TOKEN_KEYWORD); return;
        case VV_LINE_BULLET: case VV_LINE_ORDERED: vv_token(s, l.start, l.content, VV_TOKEN_PUNCTUATION);
        break;
        default: break;
    }
    if (l.fence) vv_token(s, l.content, s->bytes, VV_TOKEN_PUNCTUATION);
    else spans(s, l.content, s->bytes);
}

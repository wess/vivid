#include "scan.h"

static size_t string(const VvSource *s, VvCodeScan *state, size_t at) {
    const char q = (char)state->quote;
    const bool triple = state->flags & VV_TRIPLE;
    for (; at < s->bytes; ++at) {
        if (s->text[at] == '\\' && q == '"') { at++; continue; }
        if (s->text[at] != q) continue;
        if (triple && (s->bytes - at < 3 || s->text[at + 1] != q || s->text[at + 2] != q)) continue;
        *state = (VvCodeScan){0};
        return at + (triple ? 3 : 1);
    }
    if (!triple) *state = (VvCodeScan){0};
    return s->bytes;
}

static bool key(const VvSource *s, size_t at) {
    const size_t last = s->bytes - at > 200 ? at + 200 : s->bytes;
    while (at < last && (vv_blank(s->text[at]) || s->text[at] == '.' || s->text[at] == '-' ||
            vv_letter(s->text[at]) || vv_digit(s->text[at])))
        at++;
    return at < s->bytes && s->text[at] == '=';
}

void vv_scan_toml(VvSource *s, VvCodeScan *state) {
    static const char *const words[] = {"false", "inf", "nan", "true"};
    size_t at = 0;
    if (state->mode == VV_IN_STRING) {
        at = string(s, state, 0);
        vv_token(s, 0, at, VV_TOKEN_STRING);
    }
    bool before = at == 0, value = !before;
    while (at < s->bytes) {
        const char c = s->text[at];
        size_t to = at + 1;
        if (vv_blank(c)) { at = to; continue; }
        if (c == '#') { vv_token(s, at, s->bytes, VV_TOKEN_COMMENT); return; }
        if (c == '[' && before) {
            while (to < s->bytes && s->text[to] != '#') to++;
            while (to > at + 1 && vv_blank(s->text[to - 1])) to--;
            vv_token(s, at, to, VV_TOKEN_TYPE);
        } else if (c == '"' || c == '\'') {
            const bool triple = s->bytes - at >= 3 && s->text[at + 1] == c && s->text[at + 2] == c;
            *state = (VvCodeScan){.mode = VV_IN_STRING, .quote = (uint8_t)c, .flags = triple ? VV_TRIPLE : 0};
            to = string(s, state, at + (triple ? 3 : 1));
            vv_token(s, at, to, !value && key(s, to) ? VV_TOKEN_PROPERTY : VV_TOKEN_STRING);
        } else if (vv_letter(c) || vv_digit(c)) {
            while (to < s->bytes && (vv_letter(s->text[to]) || vv_digit(s->text[to]) || s->text[to] == '-'))
                to++;
            if (vv_digit(c))
                while (to < s->bytes && (vv_digit(s->text[to]) || vv_letter(s->text[to]) ||
                        strchr(":.+-", s->text[to])))
                    to++;
            const bool name = !value && key(s, to);
            vv_token(s, at, to, name ? VV_TOKEN_PROPERTY : vv_word_in(words, 4, s->text + at, to - at,
                false) ? VV_TOKEN_KEYWORD : vv_digit(c) ? VV_TOKEN_NUMBER : VV_TOKEN_NAME);
        } else {
            vv_token(s, at, to, VV_TOKEN_PUNCTUATION);
            if (c == '=') value = true;
            if (c == ',' || c == '{') value = false;
        }
        before = false;
        at = to;
    }
}

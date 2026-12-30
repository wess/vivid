#include "scan.h"

static size_t indent(const VvSource *s) {
    size_t at = 0;
    while (at < s->bytes && s->text[at] == ' ') at++;
    return at;
}

static size_t string(const VvSource *s, size_t at, char quote) {
    for (; at < s->bytes; ++at) {
        if (quote == '"' && s->text[at] == '\\') { at++; continue; }
        if (s->text[at] != quote) continue;
        if (quote == '\'' && at + 1 < s->bytes && s->text[at + 1] == quote) { at++; continue; }
        return at + 1;
    }
    return s->bytes + 1;
}

static bool ends(const VvSource *s, size_t at) { return at >= s->bytes || vv_blank(s->text[at]); }

static size_t plain(const VvSource *s, size_t at, bool flow) {
    for (; at < s->bytes; ++at) {
        const char c = s->text[at];
        if (c == ':' && ends(s, at + 1)) break;
        if (c == '#' && at && vv_blank(s->text[at - 1])) break;
        if (flow && strchr(",]}", c)) break;
    }
    while (at && vv_blank(s->text[at - 1])) at--;
    return at;
}

static VividToken scalar(const VvSource *s, size_t at, size_t to) {
    static const char *const words[] = {"false", "no", "null", "off", "on", "true", "yes"};
    if (to - at == 1 && s->text[at] == '~') return VV_TOKEN_KEYWORD;
    if (vv_word_in(words, 7, s->text + at, to - at, true)) return VV_TOKEN_KEYWORD;
    const size_t first = at + (s->text[at] == '-' && to - at > 1);
    if (vv_digit(s->text[first]) && vv_number_end(s->text, to, first) == to) return VV_TOKEN_NUMBER;
    return VV_TOKEN_STRING;
}

static bool colon(const VvSource *s, size_t at) {
    while (at < s->bytes && vv_blank(s->text[at])) at++;
    return at < s->bytes && s->text[at] == ':' && ends(s, at + 1);
}

void vv_scan_yaml(VvSource *s, VvCodeScan *state) {
    size_t at = indent(s);
    const size_t start = at;
    if (state->mode == VV_IN_BLOCK) {
        if (at >= s->bytes) return;
        if (at >= state->data) { vv_token(s, at, s->bytes, VV_TOKEN_STRING); return; }
        *state = (VvCodeScan){0};
    }
    if (state->mode == VV_IN_STRING) {
        const size_t to = string(s, 0, (char)state->quote);
        vv_token(s, start, to < s->bytes ? to : s->bytes, VV_TOKEN_STRING);
        if (to > s->bytes) return;
        *state = (VvCodeScan){0};
        at = to;
    }
    if (s->bytes == 3 && (!memcmp(s->text, "---", 3) || !memcmp(s->text, "...", 3))) {
        vv_token(s, 0, 3, VV_TOKEN_PUNCTUATION);
        return;
    }
    unsigned flow = 0;
    size_t deep = start;
    while (at < s->bytes) {
        const char c = s->text[at];
        size_t to = at + 1;
        if (vv_blank(c)) { at = to; continue; }
        if (c == '#' && (!at || vv_blank(s->text[at - 1]))) {
            vv_token(s, at, s->bytes, VV_TOKEN_COMMENT);
            return;
        }
        if ((c == '|' || c == '>') && !flow) {
            while (to < s->bytes && (vv_digit(s->text[to]) || s->text[to] == '+' || s->text[to] == '-')) to++;
            if (ends(s, to)) {
                vv_token(s, at, to, VV_TOKEN_PUNCTUATION);
                *state = (VvCodeScan){.mode = VV_IN_BLOCK, .data = (uint32_t)deep + 1};
                at = to;
                continue;
            }
        }
        if (((c == '-' || c == '?' || c == ':') && ends(s, at + 1)) || strchr("[]{},", c) || c == ':') {
            vv_token(s, at, to, VV_TOKEN_PUNCTUATION);
            if (c == '-') deep = at;
            if (c == '[' || c == '{') flow++;
            if ((c == ']' || c == '}') && flow) flow--;
        } else if (c == '&' || c == '*' || c == '!') {
            while (!ends(s, to) && !strchr(",]}", s->text[to])) to++;
            vv_token(s, at, to, VV_TOKEN_TYPE);
        } else if (c == '"' || c == '\'') {
            to = string(s, to, c);
            if (to > s->bytes) {
                *state = (VvCodeScan){.mode = VV_IN_STRING, .quote = (uint8_t)c};
                to = s->bytes;
            }
            vv_token(s, at, to, colon(s, to) ? VV_TOKEN_PROPERTY : VV_TOKEN_STRING);
        } else {
            to = plain(s, at + 1, flow);
            if (to <= at) to = at + 1;
            const bool name = colon(s, to);
            if (name) deep = at;
            vv_token(s, at, to, name ? VV_TOKEN_PROPERTY : scalar(s, at, to));
        }
        at = to;
    }
}

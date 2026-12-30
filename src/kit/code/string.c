#include "scan.h"

static size_t closes(const VvSource *s, const VvCodeScan *state, size_t at) {
    if (s->text[at] != (char)state->quote) return 0;
    if (state->flags & VV_TRIPLE)
        return s->bytes - at >= 3 && s->text[at + 1] == s->text[at] && s->text[at + 2] == s->text[at] ? 3 : 0;
    if (!(state->flags & VV_RAW)) return 1;
    size_t n = 1;
    while (n <= state->level && at + n < s->bytes && s->text[at + n] == '#') n++;
    return n == (size_t)state->level + 1 ? n : 0;
}

size_t vv_string_end(const VvScanner *c, size_t at) {
    const VvSource *s = c->s;
    VvCodeScan *state = c->state;
    const bool lasts = state->flags & (VV_TRIPLE | VV_RAW | VV_TEMPLATE);
    while (at < s->bytes) {
        const char ch = s->text[at];
        if (ch == '\\' && !(state->flags & VV_RAW) && !(c->words->rules & VV_DOUBLED)) {
            if (at + 1 >= s->bytes) return s->bytes;
            at += 2;
            continue;
        }
        if ((state->flags & VV_TEMPLATE) && ch == '$' && at + 1 < s->bytes &&
                s->text[at + 1] == '{' && state->level < 4) {
            state->data = state->data << 8;
            state->level++;
            state->mode = VV_CODE;
            return at;
        }
        const size_t n = closes(s, state, at);
        if (n && (c->words->rules & VV_DOUBLED) && at + 1 < s->bytes && s->text[at + 1] == ch) {
            at += 2;
            continue;
        }
        if (n) {
            if (state->flags & VV_RAW) state->level = 0;
            state->mode = VV_CODE;
            state->quote = state->flags = 0;
            return at + n;
        }
        at++;
    }
    if (!lasts) *state = (VvCodeScan){.level = state->level, .data = state->data};
    return s->bytes;
}

static size_t open(const VvScanner *c, size_t at, char quote, unsigned flags, unsigned hashes) {
    VvCodeScan *state = c->state;
    const bool nested = c->words->rules & VV_TEMPLATES;
    *state = (VvCodeScan){VV_IN_STRING, (uint8_t)quote, (uint8_t)flags,
        nested ? state->level : (uint8_t)hashes, nested ? state->data : 0};
    return vv_string_end(c, at);
}

size_t vv_scan_hashed(const VvScanner *c, size_t at) {
    const VvSource *s = c->s;
    size_t to = at;
    if (s->text[at] == '\'') {
        if (at + 1 < s->bytes && vv_letter(s->text[at + 1])) {
            const size_t end = vv_name_end(s->text, s->bytes, at + 1);
            size_t next = at + 2;
            while (next < s->bytes && ((unsigned char)s->text[next] & 0xc0) == 0x80) next++;
            if (next < s->bytes && s->text[next] == '\'') {
                vv_token(c->s, at, next + 1, VV_TOKEN_STRING);
                return next + 1;
            }
            vv_token(c->s, at, end, VV_TOKEN_TYPE);
            return end;
        }
        to = open(c, at + 1, '\'', 0, 0);
    } else {
        if (s->text[to] == 'b' || s->text[to] == 'c') to++;
        const bool raw = to < s->bytes && s->text[to] == 'r';
        to += raw;
        unsigned hashes = 0;
        while (raw && to < s->bytes && s->text[to] == '#' && hashes < 200) { to++; hashes++; }
        if (to >= s->bytes || (s->text[to] != '"' && (raw || s->text[to] != '\''))) return at;
        to = open(c, to + 1, s->text[to], raw ? VV_RAW : 0, hashes);
    }
    vv_token(c->s, at, to, VV_TOKEN_STRING);
    return to;
}

size_t vv_scan_quoted(const VvScanner *c, size_t at) {
    const VvSource *s = c->s;
    const unsigned rules = c->words->rules;
    const char q = s->text[at];
    size_t to = at;
    if (q == '`' && (rules & VV_TEMPLATES)) to = open(c, at + 1, q, VV_TEMPLATE, 0);
    else if (q == '`' && (rules & VV_BACKTICKS)) to = open(c, at + 1, q, VV_RAW, 0);
    else if (q == '"' && (rules & VV_DOUBLED)) {
        const char *end = memchr(s->text + at + 1, '"', s->bytes - at - 1);
        to = end ? (size_t)(end - s->text) + 1 : s->bytes;
        vv_token(c->s, at, to, VV_TOKEN_PROPERTY);
        return to;
    } else if (q == '"' || (q == '\'' && (rules & VV_SINGLE))) {
        const bool triple = (rules & VV_TRIPLES) && s->bytes - at >= 3 &&
            s->text[at + 1] == q && s->text[at + 2] == q;
        to = open(c, at + (triple ? 3 : 1), q, triple ? VV_TRIPLE : 0, 0);
    } else return at;
    vv_token(c->s, at, to, VV_TOKEN_STRING);
    return to;
}

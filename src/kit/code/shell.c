#include "scan.h"

static uint32_t hash(const char *text, size_t bytes) { return (uint32_t)vv_hash(17, text, bytes) | 1; }

static bool special(char c) { return c && strchr("@*#?$!-", c); }

static size_t variable(const VvSource *s, size_t at) {
    if (at + 1 >= s->bytes) return at;
    const char c = s->text[at + 1];
    if (c == '{') {
        const char *end = memchr(s->text + at, '}', s->bytes - at);
        return end ? (size_t)(end - s->text) + 1 : s->bytes;
    }
    if (special(c) || vv_digit(c)) return at + 2;
    return vv_letter(c) ? vv_name_end(s->text, s->bytes, at + 1) : at;
}

static size_t string(VvSource *s, VvCodeScan *state, size_t from, size_t at) {
    const char q = (char)state->quote;
    while (at < s->bytes && s->text[at] != q) {
        const size_t name = q == '"' && s->text[at] == '$' ? variable(s, at) : at;
        if (name > at) {
            vv_token(s, from, at, VV_TOKEN_STRING);
            vv_token(s, at, name, VV_TOKEN_PROPERTY);
            from = at = name;
        } else at += q == '"' && s->text[at] == '\\' ? 2 : 1;
    }
    if (at < s->bytes) { at++; *state = (VvCodeScan){0}; }
    else at = s->bytes;
    vv_token(s, from, at, VV_TOKEN_STRING);
    return at;
}

static size_t heredoc(const VvSource *s, size_t at, VvCodeScan *next) {
    size_t to = at + 2;
    if (to < s->bytes && s->text[to] == '<') return to + 1;
    const bool tabs = to < s->bytes && s->text[to] == '-';
    to += tabs;
    while (to < s->bytes && vv_blank(s->text[to])) to++;
    const char q = to < s->bytes && (s->text[to] == '"' || s->text[to] == '\'') ? s->text[to] : 0;
    to += q != 0;
    const size_t name = to;
    while (to < s->bytes && (q ? s->text[to] != q : vv_letter(s->text[to]) || vv_digit(s->text[to]))) to++;
    if (to == name) return at + 2;
    *next = (VvCodeScan){VV_IN_HEREDOC, 0, tabs ? VV_TABS : 0, 0, hash(s->text + name, to - name)};
    return q && to < s->bytes ? to + 1 : to;
}

typedef struct { bool command, assigns; } Place;

static size_t word(VvSource *s, size_t at, Place *p) {
    static const char *const names[] = {"case", "for", "function", "in", "select"};
    const VvWords *w = &vv_words_shell;
    size_t to = at;
    while (to < s->bytes && !vv_blank(s->text[to]) && s->text[to] && !strchr("\"'`$|&;()<>=#", s->text[to]))
        to += s->text[to] == '\\' ? 2 : 1;
    if (to > s->bytes) to = s->bytes;
    if (to == at) return at;
    const size_t size = to - at;
    if (p->command && to < s->bytes && s->text[to] == '=' && vv_name_end(s->text, s->bytes, at) == to) {
        vv_token(s, at, to, VV_TOKEN_PROPERTY);
        p->assigns = true;
        return to;
    }
    if (size == 1 && strchr("{}!", s->text[at])) {
        vv_token(s, at, to, VV_TOKEN_PUNCTUATION);
        p->command = true;
        return to;
    }
    if (vv_word_in(w->keywords, w->keyword_count, s->text + at, size, false)) {
        vv_token(s, at, to, VV_TOKEN_KEYWORD);
        p->command = !vv_word_in(names, 5, s->text + at, size, false);
        return to;
    }
    const bool builtin = vv_word_in(w->types, w->type_count, s->text + at, size, false);
    const bool call = to + 1 < s->bytes && s->text[to] == '(' && s->text[to + 1] == ')';
    const bool number = vv_digit(s->text[at]) && vv_number_end(s->text, to, at) == to;
    vv_token(s, at, to, (p->command && !p->assigns) || builtin || call ? VV_TOKEN_FUNCTION :
        number ? VV_TOKEN_NUMBER : VV_TOKEN_NAME);
    p->command = false;
    return to;
}

void vv_scan_shell(VvSource *s, VvCodeScan *state) {
    size_t at = 0;
    if (state->mode == VV_IN_HEREDOC) {
        size_t start = 0;
        while ((state->flags & VV_TABS) && start < s->bytes && s->text[start] == '\t') start++;
        const bool end = hash(s->text + start, s->bytes - start) == state->data;
        vv_token(s, 0, s->bytes, end ? VV_TOKEN_PUNCTUATION : VV_TOKEN_STRING);
        if (end) *state = (VvCodeScan){0};
        return;
    }
    if (state->mode == VV_IN_STRING) at = string(s, state, 0, 0);
    VvCodeScan next = {0};
    Place p = {.command = at == 0};
    while (at < s->bytes && state->mode == VV_CODE) {
        const char c = s->text[at];
        size_t to = at + 1;
        if (vv_blank(c)) { p.command |= p.assigns; p.assigns = false; at = to; continue; }
        if (c == '#' && (!at || vv_blank(s->text[at - 1]) || s->text[at - 1] == ';')) {
            vv_token(s, at, s->bytes, VV_TOKEN_COMMENT);
            break;
        }
        if (c == '"' || c == '\'') {
            *state = (VvCodeScan){.mode = VV_IN_STRING, .quote = (uint8_t)c};
            to = string(s, state, at, to);
            p.command = false;
        } else if (c == '$' && (to = variable(s, at)) > at) {
            vv_token(s, at, to, VV_TOKEN_PROPERTY);
            p.command = false;
        } else if (c == '<' && at + 1 < s->bytes && s->text[at + 1] == '<') {
            to = heredoc(s, at, &next);
            vv_token(s, at, to, VV_TOKEN_PUNCTUATION);
        } else if ((to = word(s, at, &p)) == at) {
            to = at + 1;
            vv_token(s, at, to, VV_TOKEN_PUNCTUATION);
            if (strchr("|&;(`", c)) p = (Place){.command = true};
        }
        at = to;
    }
    if (state->mode == VV_CODE) *state = next;
}

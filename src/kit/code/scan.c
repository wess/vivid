#include "scan.h"

void vv_token(VvSource *s, size_t start, size_t end, VividToken kind) {
    if (!s->room || end <= start || kind == VV_TOKEN_TEXT) return;
    VvToken *last = s->count ? &s->tokens[s->count - 1] : NULL;
    if (last && last->kind == kind && last->end == start) { last->end = (uint32_t)end; return; }
    if (s->count < s->room) s->tokens[s->count++] = (VvToken){(uint32_t)start, (uint32_t)end, (uint8_t)kind};
}

static bool starts(const VvSource *s, size_t at, const char *text) {
    const size_t bytes = strlen(text);
    return s->bytes - at >= bytes && !memcmp(s->text + at, text, bytes);
}

static size_t comment(const VvScanner *c, size_t at) {
    const VvSource *s = c->s;
    while (at < s->bytes) {
        if (starts(s, at, "*/")) {
            at += 2;
            const bool nests = !(c->words->rules & VV_TEMPLATES);
            if (nests && c->state->level > 1) { c->state->level--; continue; }
            c->state->mode = VV_CODE;
            if (nests) c->state->level = 0;
            return at;
        } else if ((c->words->rules & VV_NESTED) && starts(s, at, "/*")) {
            if (c->state->level < UINT8_MAX) c->state->level++;
            at += 2;
        } else at++;
    }
    return at;
}

static size_t regex(const VvScanner *c, size_t at) {
    const VvSource *s = c->s;
    if (c->word) return at;
    bool class = false;
    for (size_t i = at + 1; i < s->bytes && i < at + 1000; ++i) {
        const char ch = s->text[i];
        if (ch == '\\') i++;
        else if (ch == '[') class = true;
        else if (ch == ']') class = false;
        else if (ch == '/' && !class) return vv_name_end(s->text, s->bytes, i + 1);
    }
    return at;
}

static size_t name_end(const VvScanner *c, size_t at) {
    const VvSource *s = c->s;
    size_t end = vv_name_end(s->text, s->bytes, at);
    while ((c->words->rules & VV_TEMPLATES) && end < s->bytes && s->text[end] == '$')
        end = vv_name_end(s->text, s->bytes, end + 1);
    return end;
}

static size_t word(VvScanner *c, size_t at) {
    const VvSource *s = c->s;
    const VvWords *w = c->words;
    const size_t end = name_end(c, at), size = end - at;
    const char *text = s->text + at;
    if ((w->rules & VV_PREFIXES) && size <= 2 && end < s->bytes &&
            (s->text[end] == '"' || s->text[end] == '\'')) {
        vv_token(c->s, at, end, VV_TOKEN_STRING);
        return end;
    }
    VividToken kind = VV_TOKEN_NAME;
    const bool fold = w->rules & VV_ANY_CASE;
    const bool member = !fold && at && s->text[at - 1] == '.' && !(at > 1 && s->text[at - 2] == '.') &&
                        !(size == 5 && !memcmp(text, "await", 5));
    c->word = true;
    if (!member && vv_word_in(w->keywords, w->keyword_count, text, size, fold)) {
        kind = VV_TOKEN_KEYWORD;
        c->word = false;
    } else if (!member && vv_word_in(w->types, w->type_count, text, size, fold)) kind = VV_TOKEN_TYPE;
    else if ((w->rules & VV_UPPER) && *text >= 'A' && *text <= 'Z') kind = VV_TOKEN_TYPE;
    else if (end < s->bytes && s->text[end] == '(') kind = VV_TOKEN_FUNCTION;
    else if ((w->rules & VV_HASHES) && end + 1 < s->bytes && s->text[end] == '!' && s->text[end + 1] != '=') {
        vv_token(c->s, at, end + 1, VV_TOKEN_FUNCTION);
        return end + 1;
    }
    vv_token(c->s, at, end, kind);
    return end;
}

static size_t directive(const VvScanner *c, size_t at) {
    const VvSource *s = c->s;
    size_t to = at + 1;
    while (to < s->bytes && vv_blank(s->text[to])) to++;
    const size_t name = to;
    to = vv_name_end(s->text, s->bytes, to);
    vv_token(c->s, at, to, VV_TOKEN_KEYWORD);
    if (to - name != 7 || memcmp(s->text + name, "include", 7)) return to;
    while (to < s->bytes && vv_blank(s->text[to])) to++;
    const char *end = to < s->bytes && s->text[to] == '<' ? memchr(s->text + to, '>', s->bytes - to) : NULL;
    if (!end) return to;
    vv_token(c->s, to, (size_t)(end - s->text) + 1, VV_TOKEN_STRING);
    return (size_t)(end - s->text) + 1;
}

static bool braces(const VvScanner *c, char ch) {
    VvCodeScan *state = c->state;
    if (!(c->words->rules & VV_TEMPLATES) || !state->level) return false;
    if (ch == '{' && (state->data & 0xff) < 0xff) state->data++;
    if (ch != '}' || !(state->data & 0xff) || --state->data & 0xff) return false;
    state->data >>= 8;
    state->level--;
    state->mode = VV_IN_STRING;
    state->quote = '`';
    state->flags = VV_TEMPLATE;
    return true;
}

static size_t mark(VvScanner *c, size_t at) {
    const VvSource *s = c->s;
    const unsigned rules = c->words->rules;
    const char ch = s->text[at];
    size_t to = at;
    if (ch == '#' && (rules & VV_DIRECTIVES) && !c->last) return directive(c, at);
    if (ch == '@' && (rules & VV_DECORATORS)) {
        to = at + 1;
        while (to < s->bytes && (vv_letter(s->text[to]) || vv_digit(s->text[to]) || s->text[to] == '.')) to++;
        if (to > at + 1) { vv_token(c->s, at, to, VV_TOKEN_PROPERTY); return to; }
    }
    if (ch == '#' && (rules & VV_HASHES) && at + 1 < s->bytes &&
            (s->text[at + 1] == '[' || s->text[at + 1] == '!')) {
        const char *end = memchr(s->text + at, ']', s->bytes - at);
        to = end ? (size_t)(end - s->text) + 1 : s->bytes;
        vv_token(c->s, at, to, VV_TOKEN_PROPERTY);
        return to;
    }
    if (ch == '/' && (rules & VV_REGEX) && (to = regex(c, at)) > at) {
        vv_token(c->s, at, to, VV_TOKEN_STRING);
        return to;
    }
    vv_token(c->s, at, at + 1, VV_TOKEN_PUNCTUATION);
    braces(c, ch);
    return at + 1;
}

void vv_scan_words(const VvWords *words, VvSource *s, VvCodeScan *state) {
    VvScanner c = {s, state, words, 0, false};
    const unsigned rules = words->rules;
    for (size_t at = 0, to; at < s->bytes || !at; at = to) {
        if (state->mode == VV_IN_COMMENT) {
            to = comment(&c, at);
            vv_token(s, at, to, VV_TOKEN_COMMENT);
            if (to >= s->bytes) return;
            continue;
        }
        if (state->mode == VV_IN_STRING) {
            to = vv_string_end(&c, at);
            vv_token(s, at, to, VV_TOKEN_STRING);
            if (to >= s->bytes) return;
            c.last = '"';
            c.word = true;
            continue;
        }
        if (at >= s->bytes) return;
        const char ch = s->text[at];
        to = at + 1;
        if (vv_blank(ch)) continue;
        if (words->line && starts(s, at, words->line)) {
            vv_token(s, at, s->bytes, VV_TOKEN_COMMENT);
            return;
        }
        if ((rules & VV_BLOCKS) && starts(s, at, "/*")) {
            vv_token(s, at, at + 2, VV_TOKEN_COMMENT);
            state->mode = VV_IN_COMMENT;
            if (!(rules & VV_TEMPLATES)) state->level = 1;
            to = at + 2;
            if (to >= s->bytes) return;
            continue;
        }
        if ((rules & VV_HASHES) && (ch == '\'' || ch == 'r' || ch == 'b' || ch == 'c') &&
                (to = vv_scan_hashed(&c, at)) > at) {
            c.word = true;
            continue;
        }
        if ((to = vv_scan_quoted(&c, at)) > at) { c.last = ch; c.word = true; continue; }
        if (vv_digit(ch)) {
            to = vv_number_end(s->text, s->bytes, at);
            vv_token(s, at, to, VV_TOKEN_NUMBER);
            c.word = true;
        }
        else if (vv_letter(ch) || (ch == '$' && (rules & VV_TEMPLATES) && !starts(s, at, "${")))
            to = word(&c, at);
        else { to = mark(&c, at); c.word = ch == ')' || ch == ']'; }
        c.last = s->text[to - 1];
    }
}

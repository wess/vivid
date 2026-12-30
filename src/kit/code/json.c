#include "scan.h"

static size_t string(const VvSource *s, size_t at) {
    for (at++; at < s->bytes; ++at) {
        if (s->text[at] == '\\') at++;
        else if (s->text[at] == '"') return at + 1;
    }
    return s->bytes;
}

void vv_scan_json(VvSource *s, VvCodeScan *state) {
    size_t at = 0;
    while (at < s->bytes) {
        const char c = s->text[at];
        const bool more = at + 1 < s->bytes;
        size_t to = at + 1;
        if (state->mode == VV_IN_COMMENT || (c == '/' && more && s->text[at + 1] == '*')) {
            to = at + (state->mode == VV_IN_COMMENT ? 0 : 2);
            while (to < s->bytes && !(s->text[to] == '*' && to + 1 < s->bytes && s->text[to + 1] == '/'))
                to++;
            state->mode = to < s->bytes ? VV_CODE : VV_IN_COMMENT;
            to = to < s->bytes ? to + 2 : to;
            vv_token(s, at, to, VV_TOKEN_COMMENT);
        } else if (c == '/' && more && s->text[at + 1] == '/') {
            vv_token(s, at, s->bytes, VV_TOKEN_COMMENT);
            return;
        } else if (c == '"') {
            to = string(s, at);
            size_t next = to;
            while (next < s->bytes && vv_blank(s->text[next])) next++;
            vv_token(s, at, to, next < s->bytes && s->text[next] == ':' ? VV_TOKEN_PROPERTY :
                VV_TOKEN_STRING);
        } else if (vv_digit(c)) {
            to = vv_number_end(s->text, s->bytes, at);
            vv_token(s, at, to, VV_TOKEN_NUMBER);
        } else if (vv_letter(c)) {
            static const char *const words[] = {"false", "null", "true"};
            to = vv_name_end(s->text, s->bytes, at);
            vv_token(s, at, to, vv_word_in(words, 3, s->text + at, to - at, false) ? VV_TOKEN_KEYWORD :
                VV_TOKEN_NAME);
        } else if (!vv_blank(c)) vv_token(s, at, to, VV_TOKEN_PUNCTUATION);
        at = to;
    }
}

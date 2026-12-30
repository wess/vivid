#include "json.h"

static size_t step(const char *text, size_t *at, char out[4]) {
    const char *s = text + *at;
    if (*s != '\\') { *out = *s; *at += 1; return 1; }
    *at += 2;
    switch (s[1]) {
        case 'b': *out = '\b'; return 1;
        case 'f': *out = '\f'; return 1;
        case 'n': *out = '\n'; return 1;
        case 'r': *out = '\r'; return 1;
        case 't': *out = '\t'; return 1;
        case 'u': break;
        default: *out = s[1]; return 1;
    }
    uint32_t units[2] = {0, 0};
    for (unsigned i = 0; i < 2; ++i) {
        for (unsigned k = 0; k < 4; ++k) {
            const char c = s[i * 6 + 2 + k];
            units[i] = units[i] * 16 + (uint32_t)(c <= '9' ? c - '0' : (c | 32) - 'a' + 10);
        }
        if (units[0] < 0xd800 || units[0] > 0xdbff) { *at += 4; return vv_encode(units[0], out); }
    }
    *at += 10;
    return vv_encode(0x10000 + ((units[0] - 0xd800) << 10) + (units[1] - 0xdc00), out);
}

static bool textual(const VvJson *j) { return j->kind == VV_JSON_KEY || j->kind == VV_JSON_STRING; }

bool vv_json_is(const VvJson *j, const char *text) {
    if (!textual(j)) return false;
    const size_t n = strlen(text);
    const char *raw = j->text + j->raw;
    if (!j->escaped) return n == j->length && !memcmp(raw, text, n);
    size_t used = 0;
    for (size_t at = 0; at < j->length;) {
        char part[4];
        const size_t size = step(raw, &at, part);
        if (size > n - used || memcmp(text + used, part, size)) return false;
        used += size;
    }
    return used == n;
}

size_t vv_json_text(const VvJson *j, char *out, size_t room) {
    size_t used = 0, end = 0;
    bool full = !out || !room;
    if (textual(j)) for (size_t at = 0; at < j->length;) {
        char part[4];
        const size_t size = step(j->text + j->raw, &at, part);
        full |= used + size >= room;
        if (!full) memcpy(out + used, part, size);
        used += size;
        if (!full) end = used;
    }
    if (used > end)
        while (end && ((unsigned char)out[end - 1] & 0x80))
            if (((unsigned char)out[--end] & 0xc0) == 0xc0) break;
    if (out && room) out[end] = 0;
    return used;
}

char *vv_json_copy(const VvJson *j, size_t *length) {
    if (!textual(j) || j->length == SIZE_MAX) return NULL;
    char *out = malloc(j->length + 1);
    const size_t n = out ? vv_json_text(j, out, j->length + 1) : 0;
    if (length) *length = n;
    return out;
}

bool vv_json_integer(const VvJson *j, int64_t *out) {
    if (j->kind != VV_JSON_NUMBER) return false;
    const char *s = j->text + j->raw;
    const bool negative = *s == '-';
    const uint64_t most = (uint64_t)INT64_MAX + negative;
    uint64_t value = 0;
    for (size_t i = negative; i < j->length; ++i) {
        if (s[i] < '0' || s[i] > '9') return false;
        const unsigned digit = (unsigned)(s[i] - '0');
        if (value > (most - digit) / 10) return false;
        value = value * 10 + digit;
    }
    *out = !negative ? (int64_t)value : value == most ? INT64_MIN : -(int64_t)value;
    return true;
}

bool vv_json_skip(VvJson *j) {
    if (j->kind == VV_JSON_KEY) vv_json_next(j);
    if (j->kind == VV_JSON_OBJECT || j->kind == VV_JSON_ARRAY) {
        const unsigned outside = j->depth - 1;
        while (j->depth > outside && vv_json_next(j) != VV_JSON_ERROR) {}
    }
    return j->kind != VV_JSON_ERROR;
}

void vv_json_explain(const VvJson *j, char *out, size_t room) {
    if (!out || !room) return;
    *out = 0;
    if (j->kind != VV_JSON_ERROR) return;
    size_t line = 1, column = 1;
    const size_t first = j->bytes >= 3 && !memcmp(j->text, "\xef\xbb\xbf", 3) ? 3 : 0;
    for (size_t i = first; i < j->fault && i < j->bytes; ++i) {
        const unsigned char c = (unsigned char)j->text[i];
        const bool pair = c == '\r' && i + 1 < j->bytes && j->text[i + 1] == '\n';
        if (c == '\n' || (c == '\r' && !pair)) { line++; column = 1; }
        else if (!pair && (c & 0xc0) != 0x80) column++;
    }
    snprintf(out, room, "Line %zu, column %zu: %s.", line, column, j->reason);
}

#include "json.h"

#include <stdarg.h>

enum { VALUE, FIRST_ITEM, FIRST_KEY, COLON, AFTER };

void vv_json_open(VvJson *j, const char *text, size_t bytes) {
    *j = (VvJson){.text = text ? text : "", .bytes = text ? bytes : 0, .kind = VV_JSON_NULL};
    if (j->bytes >= 3 && !memcmp(text, "\xef\xbb\xbf", 3)) j->at = 3;
}

bool vv_json_fail(VvJson *j, const char *format, ...) {
    if (j->kind == VV_JSON_ERROR) return false;
    va_list args;
    va_start(args, format);
    vsnprintf(j->reason, sizeof(j->reason), format, args);
    va_end(args);
    j->fault = j->start;
    j->kind = VV_JSON_ERROR;
    return false;
}

static VvJsonKind wrong(VvJson *j, size_t at, const char *reason) {
    j->start = at;
    vv_json_fail(j, "%s", at >= j->bytes ? "The text ends too early" : reason);
    return VV_JSON_ERROR;
}

static long unit(const VvJson *j, size_t at) {
    long value = 0;
    if (j->bytes - at < 6 || j->text[at] != '\\' || j->text[at + 1] != 'u') return -1;
    for (size_t i = at + 2; i < at + 6; ++i) {
        const int digit = vv_hexdigit(j->text[i]);
        if (digit < 0) return -1;
        value = value * 16 + digit;
    }
    return value;
}

static size_t character(const char *text, size_t left) {
    const unsigned char *p = (const unsigned char *)text;
    const size_t n = *p < 0x80 ? 1 : *p >= 0xc2 && *p < 0xe0 ? 2 : *p >= 0xe0 &&
        *p < 0xf0 ? 3 : *p >= 0xf0 && *p < 0xf5 ? 4 : 0;
    if (!n || n > left) return 0;
    for (size_t i = 1; i < n; ++i) if ((p[i] & 0xc0) != 0x80) return 0;
    const bool longer = (*p == 0xe0 && p[1] < 0xa0) || (*p == 0xf0 && p[1] < 0x90);
    const bool outside = (*p == 0xed && p[1] > 0x9f) || (*p == 0xf4 && p[1] > 0x8f);
    return longer || outside ? 0 : n;
}

static VvJsonKind string(VvJson *j, VvJsonKind kind) {
    size_t i = j->at + 1;
    j->escaped = false;
    while (i < j->bytes && j->text[i] != '"') {
        const char c = j->text[i];
        if ((unsigned char)c < 0x20) return wrong(j, i, "Line breaks and control characters need an escape");
        if (c != '\\') {
            const size_t n = character(j->text + i, j->bytes - i);
            if (!n) return wrong(j, i, "The text isn't valid UTF-8");
            i += n;
            continue;
        }
        j->escaped = true;
        if (i + 1 >= j->bytes) return wrong(j, j->bytes, "");
        if (j->text[i + 1] != 'u') {
            if (!strchr("\"\\/bfnrt", j->text[i + 1]) || !j->text[i + 1])
                return wrong(j, i, "Unknown escape");
            i += 2;
            continue;
        }
        const long first = unit(j, i);
        const bool high = first >= 0xd800 && first < 0xdc00;
        const long second = high ? unit(j, i + 6 <= j->bytes ? i + 6 : j->bytes) : 0;
        if (first < 0 || (first >= 0xdc00 && first < 0xe000) ||
            (high && (second < 0xdc00 || second > 0xdfff)))
            return wrong(j, i, "Bad \\u escape");
        i += high ? 12 : 6;
    }
    if (i >= j->bytes) return wrong(j, j->bytes, "");
    j->raw = j->at + 1;
    j->length = i - j->raw;
    j->at = i + 1;
    return j->kind = kind;
}

static size_t digits(const VvJson *j, size_t at) {
    while (at < j->bytes && j->text[at] >= '0' && j->text[at] <= '9') at++;
    return at;
}

/* strtod reads the decimal point by the locale, so this builds digits and an exponent. */
static double decimal(const char *s, size_t bytes) {
    enum { KEPT = 40 };
    char kept[KEPT + 1], text[KEPT + 24];
    int count = 0;
    long power = 0, exponent = 0;
    bool point = false;
    size_t i = *s == '-';
    for (; i < bytes && s[i] != 'e' && s[i] != 'E'; ++i) {
        if (s[i] == '.') { point = true; continue; }
        const bool keep = count < KEPT;
        if (keep && (count || s[i] != '0')) kept[count++] = s[i];
        power += keep ? -(long)point : !point;
    }
    const bool down = i + 1 < bytes && s[i + 1] == '-';
    for (i += 1; i < bytes; ++i)
        if (s[i] >= '0' && s[i] <= '9' && exponent < 100000000) exponent = exponent * 10 + (s[i] - '0');
    kept[count] = 0;
    if (!count) return 0;
    power = power + (down ? -exponent : exponent);
    snprintf(text, sizeof(text), "%s%se%ld", *s == '-' ? "-" : "", kept, power);
    return strtod(text, NULL);
}

static VvJsonKind number(VvJson *j) {
    size_t at = j->at + (j->text[j->at] == '-');
    const size_t whole = at;
    at = digits(j, at);
    if (at == whole) return wrong(j, at, "Expected a digit");
    if (at - whole > 1 && j->text[whole] == '0') return wrong(j, whole, "A number can't begin with zero");
    if (at < j->bytes && j->text[at] == '.') {
        const size_t part = at + 1;
        at = digits(j, part);
        if (at == part) return wrong(j, at, "Expected a digit");
    }
    if (at < j->bytes && (j->text[at] == 'e' || j->text[at] == 'E')) {
        size_t part = at + 1;
        if (part < j->bytes && (j->text[part] == '-' || j->text[part] == '+')) part++;
        at = digits(j, part);
        if (at == part) return wrong(j, at, "Expected a digit");
    }
    j->raw = j->at;
    j->length = at - j->at;
    j->number = decimal(j->text + j->raw, j->length);
    if (!isfinite(j->number)) return wrong(j, j->raw, "The number is out of range");
    j->at = at;
    return j->kind = VV_JSON_NUMBER;
}

static VvJsonKind word(VvJson *j, const char *text, VvJsonKind kind) {
    const size_t n = strlen(text);
    if (j->bytes - j->at < n || memcmp(j->text + j->at, text, n)) return wrong(j, j->at, "Expected a value");
    j->at += n;
    return j->kind = kind;
}

static VvJsonKind push(VvJson *j, bool array) {
    if (j->depth >= VV_JSON_DEPTH) return wrong(j, j->at, "Too many nested values");
    const uint64_t bit = UINT64_C(1) << j->depth++;
    j->arrays = array ? j->arrays | bit : j->arrays & ~bit;
    j->expect = array ? FIRST_ITEM : FIRST_KEY;
    j->at++;
    return j->kind = array ? VV_JSON_ARRAY : VV_JSON_OBJECT;
}

static VvJsonKind value(VvJson *j) {
    const char c = j->at < j->bytes ? j->text[j->at] : 0;
    j->expect = AFTER;
    switch (c) {
        case '{': return push(j, false);
        case '[': return push(j, true);
        case '"': return string(j, VV_JSON_STRING);
        case 't': return word(j, "true", VV_JSON_TRUE);
        case 'f': return word(j, "false", VV_JSON_FALSE);
        case 'n': return word(j, "null", VV_JSON_NULL);
        default: break;
    }
    return c == '-' || (c >= '0' && c <= '9') ? number(j) : wrong(j, j->at, "Expected a value");
}

static VvJsonKind key(VvJson *j) {
    if (j->at >= j->bytes || j->text[j->at] != '"') return wrong(j, j->at, "Expected a key in quotes");
    j->expect = COLON;
    return string(j, VV_JSON_KEY);
}

static void blank(VvJson *j) {
    while (j->at < j->bytes && strchr(" \t\r\n", j->text[j->at]) && j->text[j->at]) j->at++;
    j->start = j->at;
}

VvJsonKind vv_json_next(VvJson *j) {
    if (j->kind == VV_JSON_ERROR || j->kind == VV_JSON_END) return j->kind;
    blank(j);
    const char c = j->at < j->bytes ? j->text[j->at] : 0;
    const bool array = j->depth && (j->arrays >> (j->depth - 1) & 1);
    if (j->expect == VALUE) return value(j);
    if (j->expect == COLON) {
        if (c != ':') return wrong(j, j->at, "Expected ':'");
        j->at++;
        blank(j);
        return value(j);
    }
    if (j->expect == AFTER && !j->depth)
        return j->at < j->bytes ? wrong(j, j->at, "Expected the end of the text") : (j->kind = VV_JSON_END);
    if (c == (array ? ']' : '}')) {
        j->at++;
        j->depth--;
        j->expect = AFTER;
        return j->kind = VV_JSON_CLOSE;
    }
    if (j->expect == AFTER) {
        if (c != ',') return wrong(j, j->at, array ? "Expected ',' or ']'" : "Expected ',' or '}'");
        j->at++;
        blank(j);
    }
    return array ? value(j) : key(j);
}

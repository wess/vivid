#include "match.h"

static uint32_t lower(uint32_t c) {
    if (c < 0x80) return c >= 'A' && c <= 'Z' ? c + 32 : c;
    if (c >= 0xc0 && c <= 0xde && c != 0xd7) return c + 32;
    if ((c >= 0x100 && c <= 0x137) || (c >= 0x14a && c <= 0x177) ||
        (c >= 0x460 && c <= 0x4ff && !(c >= 0x4c0 && c <= 0x4cf)))
        return c | 1;
    if ((c >= 0x139 && c <= 0x148) || (c >= 0x179 && c <= 0x17e)) return c + (c & 1);
    if (c >= 0x391 && c <= 0x3ab) return c + 32;
    if (c >= 0x410 && c <= 0x42f) return c + 32;
    if (c >= 0x400 && c <= 0x40f) return c + 80;
    return c;
}

static bool starts(const char *text, const char *word, const char *end) {
    while (word < end) {
        if (!*text || lower(vv_utf8(&text)) != lower(vv_utf8(&word))) return false;
    }
    return true;
}

static bool holds(const char *text, const char *word, const char *end) {
    while (text && *text) {
        if (starts(text, word, end)) return true;
        vv_utf8(&text);
    }
    return false;
}

bool vv_matches(const char *query, const char *const *texts, size_t count) {
    for (const char *word = query; *word;) {
        const char *end = word;
        if (*word == ' ') { word++; continue; }
        while (*end && *end != ' ') end++;
        bool found = false;
        for (size_t i = 0; i < count && !found; ++i) found = holds(texts[i], word, end);
        if (!found) return false;
        word = end;
    }
    return true;
}

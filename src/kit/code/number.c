#include "scan.h"

static bool part(char c) { return vv_digit(c) || (vv_letter(c) && (unsigned char)c < 0x80); }

size_t vv_name_end(const char *text, size_t bytes, size_t at) {
    while (at < bytes && (vv_letter(text[at]) || vv_digit(text[at]))) at++;
    return at;
}

size_t vv_number_end(const char *text, size_t bytes, size_t at) {
    if (text[at] == '0' && at + 1 < bytes && strchr("xXbBoO", text[at + 1]) && text[at + 1]) {
        for (at += 2; at < bytes && part(text[at]);) at++;
        return at;
    }
    while (at < bytes && (vv_digit(text[at]) || text[at] == '_')) at++;
    if (at + 1 < bytes && text[at] == '.' && vv_digit(text[at + 1]))
        for (at++; at < bytes && (vv_digit(text[at]) || text[at] == '_');) at++;
    if (at < bytes && (text[at] == 'e' || text[at] == 'E')) {
        const size_t sign = at + 1 < bytes && (text[at + 1] == '+' || text[at + 1] == '-') ? 2 : 1;
        if (at + sign < bytes && vv_digit(text[at + sign])) at += sign;
    }
    while (at < bytes && part(text[at])) at++;
    return at;
}

static int order(const char *word, const char *text, size_t bytes, bool any_case) {
    for (size_t i = 0; i < bytes; ++i) {
        unsigned char a = (unsigned char)word[i], b = (unsigned char)text[i];
        if (any_case && b >= 'A' && b <= 'Z') b += 32;
        if (a != b) return a < b ? -1 : 1;
        if (!a) return -1;
    }
    return word[bytes] ? 1 : 0;
}

bool vv_word_in(const char *const *words, unsigned count, const char *text, size_t bytes, bool any_case) {
    unsigned low = 0, high = count;
    while (low < high) {
        const unsigned middle = low + (high - low) / 2;
        const int way = order(words[middle], text, bytes, any_case);
        if (!way) return true;
        if (way < 0) low = middle + 1;
        else high = middle;
    }
    return false;
}

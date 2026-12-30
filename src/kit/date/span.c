#include "field.h"

static bool halves(const char *text, size_t left, size_t skip, const char *pattern,
                   int year, VividDateRange *out) {
    char low[64], high[64];
    const size_t bytes = strlen(text);
    if (!left || left >= sizeof(low) || bytes - left - skip >= sizeof(high)) return false;
    memcpy(low, text, left);
    low[left] = 0;
    memcpy(high, text + left + skip, bytes - left - skip + 1);
    VividDate a, b;
    if (!vv_date_read(high, pattern, year, &b)) return false;
    const bool dated = vv_date_read(low, pattern, 0, &a);
    if (!dated && !vv_date_read(low, pattern, b.year, &a)) return false;
    if (!dated && vivid_date_compare(a, b) > 0) a = vivid_date_shift(a, -12);
    *out = vivid_date_compare(a, b) > 0 ? (VividDateRange){b, a} : (VividDateRange){a, b};
    return true;
}

bool vv_date_span(const char *text, const char *pattern, int year, VividDateRange *out) {
    static const char *const marks[] = {"\u2013", "\u2014", " - ", " to ", "/"};
    const size_t bytes = strlen(text);
    VividDate one;
    if (vv_date_read(text, pattern, year, &one)) { *out = (VividDateRange){one, one}; return true; }
    if (bytes > 128) return false;
    for (size_t m = 0; m < sizeof(marks) / sizeof(*marks); ++m)
        for (const char *at = text; (at = strstr(at, marks[m])); ++at)
            if (halves(text, (size_t)(at - text), strlen(marks[m]), pattern, year, out)) return true;
    return false;
}

#include "ai.h"

static uint64_t sum(uint64_t a, uint64_t b) { return a > UINT64_MAX - b ? UINT64_MAX : a + b; }

uint64_t vivid_usage_total(VividUsage u) { return sum(sum(u.input, u.output), u.cached); }

VividUsage vivid_usage_add(VividUsage a, VividUsage b) {
    return (VividUsage){sum(a.input, b.input), sum(a.output, b.output), sum(a.cached, b.cached)};
}

double vivid_usage_cost(VividUsage u, VividPricing p) {
    return ((double)u.input * p.input + (double)u.output * p.output + (double)u.cached * p.cached) / 1e6;
}

const char *vivid_cost_text(char out[VV_COST_TEXT], double dollars) {
    if (!isfinite(dollars) || dollars < 0) dollars = 0;
    const bool less = dollars > 0 && dollars < 0.00005;
    const int places = dollars == 0 || dollars >= 0.9995 ? 2 : dollars >= 0.00995 ? 3 : 4;
    char number[VV_DECIMAL];
    vv_decimal_text(number, less ? 0.0001 : fmin(dollars, 1e15), places, true);
    snprintf(out, VV_COST_TEXT, "%s$%.20s", less ? "<" : "", number);
    return out;
}

const char *vv_count_text(char out[VV_COUNT_TEXT], uint64_t n) {
    static const struct { uint64_t size; char mark; } units[] = {{1000, 'k'},
        {1000000, 'M'}, {1000000000, 'B'}};
    if (n < 1000) { snprintf(out, VV_COUNT_TEXT, "%u", (unsigned)n); return out; }
    for (unsigned i = 0;; ++i) {
        const uint64_t unit = units[i].size, tenth = unit / 10;
        const uint64_t whole = n / unit + (n % unit >= unit / 2),
            tenths = n / tenth + (n % tenth >= tenth / 2);
        if (i < 2 && whole >= 1000) continue;
        if (!i && tenths >= 100) snprintf(out, VV_COUNT_TEXT, "%u%c", (unsigned)whole, units[i].mark);
        else
            snprintf(out, VV_COUNT_TEXT, "%llu.%u%c", (unsigned long long)(tenths / 10),
                (unsigned)(tenths % 10), units[i].mark);
        return out;
    }
}

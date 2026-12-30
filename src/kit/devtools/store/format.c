#include "store.h"

const char *vv_dev_number(Vivid *ui, double value, int places) {
    char text[VV_DECIMAL];
    vv_decimal_text(text, isfinite(value) ? value : 0, places, false);
    const char *out = vivid_copy(ui, text, strlen(text) + 1);
    return out ? out : "";
}

static const char *padded(Vivid *ui, double value, int places, const char *unit) {
    char text[VV_DECIMAL];
    vv_decimal_text(text, value, places, true);
    const char *out = vivid_format(ui, "%s %s", text, unit);
    return out ? out : "";
}

const char *vv_dev_bytes(Vivid *ui, uint64_t bytes) {
    static const char *const units[] = {"KB", "MB", "GB", "TB"};
    if (bytes < 1024) return padded(ui, (double)bytes, 0, "B");
    double value = (double)bytes / 1024;
    unsigned unit = 0;
    while (value >= 1024 && unit < 3) { value /= 1024; unit++; }
    return padded(ui, value, unit ? 2 : 1, units[unit]);
}

const char *vv_dev_seconds(Vivid *ui, double seconds) {
    const double ms = seconds * 1000;
    if (ms >= 1000) return padded(ui, seconds, 2, "s");
    return padded(ui, ms, ms < 1 ? 2 : ms < 10 ? 1 : 0, "ms");
}

const char *vv_dev_clock(Vivid *ui, double seconds) {
    const uint64_t ms = seconds > 0 && seconds < 1e9 ? (uint64_t)(seconds * 1000) : 0;
    const char *out = vivid_format(ui, "%02u:%02u.%03u", (unsigned)(ms / 60000), (unsigned)(ms / 1000 % 60),
        (unsigned)(ms % 1000));
    return out ? out : "";
}

const char *vv_dev_count(Vivid *ui, size_t count, const char *one, const char *many) {
    char digits[32], text[48];
    const int n = snprintf(digits, sizeof(digits), "%llu", (unsigned long long)count);
    size_t out = 0;
    for (int i = 0; i < n; ++i) {
        if (i && (n - i) % 3 == 0) text[out++] = ',';
        text[out++] = digits[i];
    }
    text[out] = 0;
    const char *label = count == 1 ? one : many;
    const char *made = vivid_format(ui, *label ? "%s %s" : "%s%s", text, label);
    return made ? made : "";
}

const char *vv_dev_elide(Vivid *ui, const char *text, size_t most) {
    size_t count = 0;
    for (const char *p = text; *p; ++p) count += ((unsigned char)*p & 0xc0) != 0x80;
    if (count <= most || most < 3) return text;
    const size_t head = most / 2, tail = most - head - 1;
    const char *from = text, *to = text;
    for (size_t i = 0; *from; ++from) if (((unsigned char)*from & 0xc0) != 0x80 && i++ == head) break;
    for (size_t i = 0; *to; ++to) if (((unsigned char)*to & 0xc0) != 0x80 && i++ == count - tail) break;
    const char *out = vivid_format(ui, "%.*s\xe2\x80\xa6%s", (int)(from - text), text, to);
    return out ? out : text;
}

const char *vv_dev_place(Vivid *ui, VividDevSource source, bool whole) {
    if (!source.file || !*source.file) return "";
    const char *name = source.file;
    if (!whole) {
        for (const char *p = source.file; *p; ++p) if ((*p == '/' || *p == '\\') && p[1]) name = p + 1;
    }
    const char *out = source.line > 0 ? vivid_format(ui, "%s:%d", name, source.line) : name;
    return out ? out : name;
}

static char lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }

bool vv_dev_has(const char *text, const char *part) {
    if (!part || !*part) return true;
    if (!text) return false;
    for (; *text; ++text) {
        size_t i = 0;
        while (part[i] && lower(text[i]) == lower(part[i])) i++;
        if (!part[i]) return true;
    }
    return false;
}

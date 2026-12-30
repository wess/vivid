#include "date.h"

const char *const vv_date_months[12] = {"January", "February", "March", "April", "May", "June", "July",
    "August", "September", "October", "November", "December"};
const char *const vv_date_weekdays[7] = {"Sunday", "Monday", "Tuesday", "Wednesday",
    "Thursday", "Friday", "Saturday"};

void vv_date_put(VvDateOut *o, const char *text, size_t bytes) {
    for (size_t i = 0; i < bytes && o->used + 1 < o->room; ++i) o->at[o->used++] = text[i];
    if (o->room) o->at[o->used] = 0;
}

void vv_date_digits(VvDateOut *o, int value, int width) {
    char text[12];
    size_t at = sizeof(text);
    for (int i = 0; at && (i < width || value > 0); ++i, value /= 10) text[--at] = (char)('0' + value % 10);
    vv_date_put(o, text + at, sizeof(text) - at);
}

static size_t run(const char *s) {
    size_t n = 1;
    while (s[n] == *s) n++;
    return n;
}

size_t vivid_date_format(VividDate d, const char *p, char *out, size_t room) {
    VvDateOut o = {out, room, 0};
    if (!out || !room) return 0;
    *out = 0;
    if (!vivid_date_valid(d)) return 0;
    const char *month = vv_date_months[d.month - 1], *weekday = vv_date_weekdays[vivid_weekday(d)];
    for (p = p ? p : "YYYY-MM-DD"; *p;) {
        const size_t n = run(p);
        if (*p == 'Y') vv_date_digits(&o, d.year, 4);
        else if (*p == 'M' && n > 2) vv_date_put(&o, month, n == 3 ? 3 : strlen(month));
        else if (*p == 'M') vv_date_digits(&o, d.month, (int)n);
        else if (*p == 'D') vv_date_digits(&o, d.day, n > 1 ? 2 : 1);
        else if (*p == 'd' && n > 2) vv_date_put(&o, weekday, n == 3 ? 3 : strlen(weekday));
        else vv_date_put(&o, p, n);
        p += n;
    }
    return o.used;
}

void vv_date_iso(VividDateRange r, char out[VV_DATE_TEXT]) {
    const size_t n = vivid_date_format(r.start, NULL, out, VV_DATE_TEXT);
    if (!vivid_date_valid(r.end)) return;
    VvDateOut o = {out, VV_DATE_TEXT, n};
    vv_date_put(&o, "/", 1);
    vivid_date_format(r.end, NULL, out + o.used, VV_DATE_TEXT - o.used);
}

static bool letter(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static char lower(char c) { return c >= 'A' && c <= 'Z' ? (char)(c + 32) : c; }

static int named(const char *word, size_t bytes, const char *const *names, int count) {
    for (int i = 0; bytes >= 3 && i < count; ++i) {
        size_t at = 0;
        while (at < bytes && names[i][at] && lower(word[at]) == lower(names[i][at])) at++;
        if (at == bytes) return i;
    }
    return -1;
}

static bool ordinal(const char *word, size_t bytes) {
    static const char *const ends[] = {"st", "nd", "rd", "th"};
    for (int i = 0; i < 4 && bytes == 2; ++i)
        if (lower(word[0]) == ends[i][0] && lower(word[1]) == ends[i][1]) return true;
    return false;
}

typedef struct { int values[3], digits[3], count, month; } Parts;

static bool split(const char *s, Parts *p) {
    *p = (Parts){.month = -1};
    while (*s) {
        if (*s >= '0' && *s <= '9') {
            int value = 0, digits = 0;
            for (; *s >= '0' && *s <= '9' && digits <= 8; ++s, ++digits) value = value * 10 + (*s - '0');
            if (digits == 8 && !p->count && !*s) {
                *p = (Parts){{value / 10000, value / 100 % 100, value % 100}, {4, 2, 2}, 3, -1};
                return true;
            }
            if (digits > 4 || p->count == 3) return false;
            p->values[p->count] = value;
            p->digits[p->count++] = digits;
        } else if (letter(*s)) {
            size_t n = 0;
            while (letter(s[n])) n++;
            const int month = named(s, n, vv_date_months, 12);
            if (month >= 0 && p->month < 0) p->month = month + 1;
            else if (month >= 0 || (named(s, n, vv_date_weekdays, 7) < 0 && !(ordinal(s, n) && p->count)))
                return false;
            s += n;
        } else if (strchr(" \t,./-", *s)) s++;
        else return false;
    }
    return true;
}

static int century(int year, int digits) { return digits > 2 ? year : year < 70 ? 2000 + year : 1900 + year; }

bool vv_date_read(const char *text, const char *pattern, int year, VividDate *out) {
    Parts p;
    if (!text || !out || !split(text, &p)) return false;
    const int named_month = p.month > 0, whole = named_month ? 2 : 3;
    if (p.count != whole && !(p.count == whole - 1 && year > 0)) return false;
    VividDate d = {year, p.month, 0};
    int at = 0;
    const bool first = p.count == whole && (p.digits[0] > 2 || (named_month && p.values[0] > 31));
    if (first) { d.year = century(p.values[0], p.digits[0]); at = 1; }
    if (named_month) d.day = p.values[at++];
    else {
        const char *day = strchr(pattern ? pattern : "", 'D'), *month = strchr(pattern ? pattern : "", 'M');
        const bool day_first = !first && day && month && day < month;
        d.month = p.values[at + day_first];
        d.day = p.values[at + !day_first];
        at += 2;
        if (!first && d.month > 12 && d.day <= 12) {
            const int swap = d.month;
            d.month = d.day;
            d.day = swap;
        }
    }
    if (!first && p.count == whole) d.year = century(p.values[at], p.digits[at]);
    if (!vivid_date_valid(d)) return false;
    *out = d;
    return true;
}

bool vivid_date_parse(const char *text, const char *pattern, VividDate *date) {
    return vv_date_read(text, pattern, 0, date);
}

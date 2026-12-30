#include "date.h"

bool vivid_time_valid(VividTime t) {
    return t.hour >= 0 && t.hour < 24 && t.minute >= 0 && t.minute < 60 && t.second >= 0 && t.second < 60;
}

size_t vivid_time_format(VividTime t, bool hours24, bool seconds, char *out, size_t room) {
    VvDateOut o = {out, room, 0};
    if (!out || !room) return 0;
    *out = 0;
    if (!vivid_time_valid(t)) return 0;
    if (hours24) vv_date_digits(&o, t.hour, 2);
    else vv_date_digits(&o, t.hour % 12 ? t.hour % 12 : 12, 1);
    vv_date_put(&o, ":", 1);
    vv_date_digits(&o, t.minute, 2);
    if (seconds) { vv_date_put(&o, ":", 1); vv_date_digits(&o, t.second, 2); }
    if (!hours24) vv_date_put(&o, t.hour < 12 ? " AM" : " PM", 3);
    return o.used;
}

static const char *blank(const char *s) { while (*s == ' ' || *s == '\t') s++; return s; }

bool vivid_time_parse(const char *s, VividTime *out) {
    int parts[3] = {0}, count = 0;
    if (!s || !out) return false;
    for (s = blank(s); count < 3; ++count) {
        int digits = 0;
        for (; *s >= '0' && *s <= '9'; ++s, ++digits) {
            if (digits == 2) return false;
            parts[count] = parts[count] * 10 + (*s - '0');
        }
        if (!digits) return false;
        if (*s != ':') { count++; break; }
        s++;
    }
    s = blank(s);
    const char half = *s;
    if (half) {
        if (!strchr("aApP", half)) return false;
        s += s[1] == '.' ? 2 : 1;
        if (*s != 'm' && *s != 'M') return false;
        s += s[1] == '.' ? 2 : 1;
        if (*blank(s) || parts[0] < 1 || parts[0] > 12) return false;
        parts[0] = parts[0] % 12 + (half == 'p' || half == 'P' ? 12 : 0);
    } else if (count < 2) return false;
    const VividTime t = {parts[0], parts[1], parts[2]};
    if (!vivid_time_valid(t)) return false;
    *out = t;
    return true;
}

#include "path.h"

#define AT(p) ((p) == end ? 0 : *(p))

static const char *blank(const char *s, const char *end) {
    while (AT(s) == ' ' || AT(s) == ',' || (AT(s) >= 9 && AT(s) <= 13)) s++;
    return s;
}

static bool digit(char c) { return c >= '0' && c <= '9'; }

static double shifted(double value, int power) {
    static const double tens[] = {1, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12};
    const int most = (int)(sizeof(tens) / sizeof(*tens)) - 1;
    if (power >= -most && power <= most) return power < 0 ? value / tens[-power] : value * tens[power];
    return value * pow(10, power);
}

bool vv_scan_to(const char **text, const char *end, float *out) {
    const char *s = blank(*text, end);
    const bool negative = AT(s) == '-';
    if (AT(s) == '-' || AT(s) == '+') s++;
    uint64_t value = 0;
    int power = 0;
    bool any = false;
    for (; digit(AT(s)); ++s, any = true) {
        if (value < UINT64_C(100000000000000000)) value = value * 10 + (uint64_t)(*s - '0');
        else if (power < 1000) power++;
    }
    if (AT(s) == '.') for (++s; digit(AT(s)); ++s, any = true)
        if (value < UINT64_C(100000000000000000)) { value = value * 10 + (uint64_t)(*s - '0'); power--; }
    if (!any) return false;
    if ((AT(s) == 'e' || AT(s) == 'E') && (digit(AT(s + 1)) ||
        ((AT(s + 1) == '-' || AT(s + 1) == '+') && digit(AT(s + 2))))) {
        const bool down = *++s == '-';
        if (*s == '-' || *s == '+') s++;
        int by = 0;
        for (; digit(AT(s)); ++s) if (by < 100) by = by * 10 + (*s - '0');
        power += down ? -by : by;
    }
    const double v = value ? shifted((double)value, power) : 0;
    *out = (float)(negative ? -v : v);
    *text = s;
    return isfinite(*out);
}

bool vv_scan(const char **text, float *out) { return vv_scan_to(text, NULL, out); }

static bool flag(const char **text, const char *end, bool *out) {
    const char *s = blank(*text, end);
    if (AT(s) != '0' && AT(s) != '1') return false;
    *out = *s == '1';
    *text = s + 1;
    return true;
}

bool vv_path_data(VividPath *p, const char *s, const char *end) {
    if (!p || !s) return false;
    char command = 0, last = 0;
    float cx = 0, cy = 0;
    while ((s = blank(s, end), AT(s))) {
        if ((*s >= 'a' && *s <= 'z') || (*s >= 'A' && *s <= 'Z')) command = *s++;
        else if (!command || command == 'z' || command == 'Z') return false;
        const bool relative = command >= 'a';
        const char kind = relative ? (char)(command - 32) : command;
        const float ox = relative ? p->x : 0, oy = relative ? p->y : 0;
        float v[7];
        const unsigned wanted = kind == 'Z' ? 0 : kind == 'H' || kind == 'V' ? 1 :
            kind == 'M' || kind == 'L' || kind == 'T' ? 2 : kind == 'Q' || kind == 'S' ? 4 :
            kind == 'C' ? 6 : kind == 'A' ? 3 : 9;
        if (wanted == 9 || (!p->verb_count && kind != 'M')) return false;
        for (unsigned i = 0; i < wanted; ++i) if (!vv_scan_to(&s, end, &v[i])) return false;
        const float px = p->x, py = p->y;
        switch (kind) {
            case 'M': vivid_path_move(p, ox + v[0], oy + v[1]); command = relative ? 'l' : 'L'; break;
            case 'L': vivid_path_line(p, ox + v[0], oy + v[1]); break;
            case 'H': vivid_path_line(p, ox + v[0], p->y); break;
            case 'V': vivid_path_line(p, p->x, oy + v[0]); break;
            case 'C':
                vivid_path_cubic(p, ox + v[0], oy + v[1], ox + v[2], oy + v[3], ox + v[4], oy + v[5]);
                cx = ox + v[2]; cy = oy + v[3];
                break;
            case 'S': {
                const bool smooth = last == 'C' || last == 'S';
                vivid_path_cubic(p, smooth ? 2 * px - cx : px, smooth ? 2 * py - cy : py,
                                 ox + v[0], oy + v[1], ox + v[2], oy + v[3]);
                cx = ox + v[0]; cy = oy + v[1];
                break;
            }
            case 'Q':
                vivid_path_quad(p, ox + v[0], oy + v[1], ox + v[2], oy + v[3]);
                cx = ox + v[0]; cy = oy + v[1];
                break;
            case 'T': {
                const bool smooth = last == 'Q' || last == 'T';
                cx = smooth ? 2 * px - cx : px;
                cy = smooth ? 2 * py - cy : py;
                vivid_path_quad(p, cx, cy, ox + v[0], oy + v[1]);
                break;
            }
            case 'A': {
                bool large, sweep;
                if (!flag(&s, end, &large) || !flag(&s, end, &sweep) || !vv_scan_to(&s, end, &v[3]) ||
                    !vv_scan_to(&s, end, &v[4]))
                    return false;
                vivid_path_arc(p, v[0], v[1], v[2], large, sweep, ox + v[3], oy + v[4]);
                break;
            }
            default: vivid_path_close(p); break;
        }
        last = kind;
        if (p->failed) return false;
    }
    return p->verb_count > 0;
}

bool vivid_path_svg(VividPath *path, const char *text) { return vv_path_data(path, text, NULL); }

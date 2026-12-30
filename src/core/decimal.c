#include "../internal.h"

enum { DIGITS = 19 };

static double power(int e) {
    static const double exact[] = {1e0, 1e1, 1e2, 1e3, 1e4, 1e5, 1e6, 1e7, 1e8, 1e9, 1e10, 1e11, 1e12, 1e13,
        1e14, 1e15, 1e16, 1e17, 1e18, 1e19, 1e20, 1e21, 1e22};
    double v = 1;
    for (; e > 22; e -= 22) v *= exact[22];
    return v * exact[e];
}

static double scaled(double v, int e) {
    /* 10^-320 is a number and 10^320 isn't, so this takes two steps. */
    if (e < -300) return v / power(300) / power(-e - 300 > 300 ? 300 : -e - 300);
    return e < 0 ? v / power(-e) : v * power(e > 330 ? 330 : e);
}

bool vv_decimal(const char *s, double *value) {
    if (!s) return false;
    while (*s == ' ' || *s == '\t') s++;
    const bool minus = *s == '-';
    if (*s == '-' || *s == '+') s++;
    uint64_t digits = 0;
    int count = 0, exponent = 0;
    bool any = false, point = false;
    for (;; ++s) {
        if (*s == '.' && !point) { point = true; continue; }
        if (*s < '0' || *s > '9') break;
        any = true;
        if (count < DIGITS) {
            digits = digits * 10 + (uint64_t)(*s - '0');
            count += digits > 0;
            exponent -= point;
        } else if (exponent < 100000) exponent += !point;
    }
    if (!any) return false;
    if (*s == 'e' || *s == 'E') {
        const char *p = s + 1;
        const bool down = *p == '-';
        if (*p == '-' || *p == '+') p++;
        if (*p < '0' || *p > '9') return false;
        int e = 0;
        for (; *p >= '0' && *p <= '9'; ++p) if (e < 100000) e = e * 10 + (*p - '0');
        exponent += down ? -e : e;
        s = p;
    }
    while (*s == ' ' || *s == '\t') s++;
    if (*s) return false;
    const double v = digits ? scaled((double)digits, exponent) : 0;
    if (!isfinite(v)) return false;
    *value = minus && v != 0 ? -v : v;
    return true;
}

bool vv_decimal_same(double a, double b) {
    if (isnan(a) || isnan(b)) return isnan(a) && isnan(b);
    return a == b || fabs(a - b) <= 1e-15 * fmax(fabs(a), fabs(b));
}

static void fixed(char *out, size_t room, double v, int places, bool minus) {
    const double unit = power(places);
    double whole = floor(v), part = round((v - whole) * unit);
    if (v * unit < 9007199254740992.0) {
        const double all = round(v * unit);
        whole = floor(all / unit);
        part = all - whole * unit;
    }
    if (part >= unit) { part -= unit; whole += 1; }
    const char *sign = minus && (whole > 0 || part > 0) ? "-" : "";
    if (places)
        snprintf(out, room, "%s%llu.%0*llu", sign, (unsigned long long)whole, places,
            (unsigned long long)part);
    else snprintf(out, room, "%s%llu", sign, (unsigned long long)whole);
}

static void shortest(char *out, double v, double size, int exponent) {
    for (int close = 0; close < 2; ++close)
        for (int i = 0; i <= VV_PLACES; ++i) {
            double back;
            fixed(out, VV_DECIMAL, size, i, v < 0);
            const size_t end = strlen(out);
            if (exponent) snprintf(out + end, VV_DECIMAL - end, "e%d", exponent);
            if (vv_decimal(out, &back) && (back == v || (close && vv_decimal_same(back, v)))) return;
        }
}

void vv_decimal_text(char out[VV_DECIMAL], double v, int places, bool padded) {
    *out = 0;
    if (!isfinite(v)) return;
    double size = fabs(v);
    if (size >= 1e18 || (places < 0 && size > 0 && size < 1e-6)) {
        int e = (int)floor(log10(size));
        size = scaled(size, -e);
        if (size >= 10) { size /= 10; e++; }
        if (size < 1) { size *= 10; e--; }
        shortest(out, v, size, e);
        return;
    }
    if (places < 0) { shortest(out, v, size, 0); return; }
    fixed(out, VV_DECIMAL, size, places > VV_PLACES ? VV_PLACES : places, v < 0);
    if (padded || !strchr(out, '.')) return;
    size_t end = strlen(out);
    while (out[end - 1] == '0') out[--end] = 0;
    if (out[end - 1] == '.') out[--end] = 0;
}

int vv_decimal_places(const char *text) {
    const char *point = strchr(text, '.');
    int n = 0;
    while (point && point[1 + n] >= '0' && point[1 + n] <= '9' && n < VV_PLACES) n++;
    return n;
}

#include "json.h"

static void append(VvJsonOut *o, const char *text, size_t n) {
    if (o->out && o->used < o->room) {
        const size_t left = o->room - o->used - 1, fits = n < left ? n : left;
        memcpy(o->out + o->used, text, fits);
        o->out[o->used + fits] = 0;
    }
    o->used += n;
}

void vv_json_put(VvJsonOut *o, const char *text) { append(o, text, strlen(text)); }

void vv_json_quote(VvJsonOut *o, const char *text, size_t bytes) {
    static const char digits[] = "0123456789abcdef";
    append(o, "\"", 1);
    size_t from = 0;
    for (size_t i = 0; i < bytes; ++i) {
        const unsigned char c = (unsigned char)text[i];
        if (c >= 0x20 && c != '"' && c != '\\') continue;
        append(o, text + from, i - from);
        from = i + 1;
        const char escape[6] = {'\\', 'u', '0', '0', digits[c >> 4], digits[c & 15]};
        const char *kinds = "\"\"\\\\\nn\tt\rr", *kind = kinds;
        while (*kind && (unsigned char)*kind != c) kind += 2;
        if (*kind) append(o, (const char[]){'\\', kind[1]}, 2);
        else append(o, escape, 6);
    }
    append(o, text + from, bytes - from);
    append(o, "\"", 1);
}

void vv_json_put_number(VvJsonOut *o, double value) {
    if (!(fabs(value) < 1e12)) { vv_json_put(o, "0"); return; }
    char text[40];
    const int64_t scaled = llround(fabs(value) * 100000);
    int n = snprintf(text, sizeof(text), "%s%lld.%05lld", value < 0 && scaled ? "-" : "",
        (long long)(scaled / 100000), (long long)(scaled % 100000));
    while (n > 0 && text[n - 1] == '0') n--;
    if (n > 0 && text[n - 1] == '.') n--;
    append(o, text, (size_t)n);
}

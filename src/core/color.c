#include "../internal.h"

VividColor vivid_color(uint32_t rgb, float alpha) {
    return (VividColor){(float)((rgb >> 16) & 255) / 255, (float)((rgb >> 8) & 255) / 255,
                        (float)(rgb & 255) / 255, vv_clamp(alpha, 0, 1)};
}

static float channel(float p, float q, float t) {
    t -= floorf(t);
    if (t < 1.0f / 6) return p + (q - p) * 6 * t;
    if (t < 0.5f) return q;
    if (t < 2.0f / 3) return p + (q - p) * (2.0f / 3 - t) * 6;
    return p;
}

VividColor vivid_hsl(float hue, float saturation, float lightness, float alpha) {
    const float h = (isfinite(hue) ? hue : 0) / 360, s = vv_clamp(saturation, 0, 1);
    const float l = vv_clamp(lightness, 0, 1);
    const float q = l < 0.5f ? l * (1 + s) : l + s - l * s, p = 2 * l - q;
    return (VividColor){channel(p, q, h + 1.0f / 3), channel(p, q, h), channel(p, q, h - 1.0f / 3),
                        vv_clamp(alpha, 0, 1)};
}

VividColor vivid_mix(VividColor a, VividColor b, float t) {
    return (VividColor){a.r + (b.r - a.r) * t, a.g + (b.g - a.g) * t, a.b + (b.b - a.b) * t,
                        a.a + (b.a - a.a) * t};
}

VividColor vivid_alpha(VividColor color, float alpha) {
    color.a = vv_clamp(alpha, 0, 1);
    return color;
}

float vv_linear(float c) { return c <= 0.04045f ? c / 12.92f : powf((c + 0.055f) / 1.055f, 2.4f); }

float vv_luminance(VividColor c) {
    return 0.2126f * vv_linear(c.r) + 0.7152f * vv_linear(c.g) + 0.0722f * vv_linear(c.b);
}

float vivid_contrast(VividColor ink, VividColor fill) {
    ink = vivid_mix(fill, vivid_alpha(ink, 1), ink.a);
    const float a = vv_luminance(ink), b = vv_luminance(fill);
    return (fmaxf(a, b) + 0.05f) / (fminf(a, b) + 0.05f);
}

static const struct { const char *name; uint32_t rgb; } names[] = {
    {"aliceblue", 0xf0f8ff}, {"antiquewhite", 0xfaebd7}, {"aqua", 0x00ffff}, {"aquamarine", 0x7fffd4},
    {"azure", 0xf0ffff}, {"beige", 0xf5f5dc}, {"bisque", 0xffe4c4}, {"black", 0x000000},
    {"blanchedalmond", 0xffebcd}, {"blue", 0x0000ff}, {"blueviolet", 0x8a2be2}, {"brown", 0xa52a2a},
    {"burlywood", 0xdeb887}, {"cadetblue", 0x5f9ea0}, {"chartreuse", 0x7fff00}, {"chocolate", 0xd2691e},
    {"coral", 0xff7f50}, {"cornflowerblue", 0x6495ed}, {"cornsilk", 0xfff8dc}, {"crimson", 0xdc143c},
    {"cyan", 0x00ffff}, {"darkblue", 0x00008b}, {"darkcyan", 0x008b8b}, {"darkgoldenrod", 0xb8860b},
    {"darkgray", 0xa9a9a9}, {"darkgreen", 0x006400}, {"darkgrey", 0xa9a9a9}, {"darkkhaki", 0xbdb76b},
    {"darkmagenta", 0x8b008b}, {"darkolivegreen", 0x556b2f}, {"darkorange", 0xff8c00},
    {"darkorchid", 0x9932cc}, {"darkred", 0x8b0000}, {"darksalmon", 0xe9967a}, {"darkseagreen", 0x8fbc8f},
    {"darkslateblue", 0x483d8b}, {"darkslategray", 0x2f4f4f}, {"darkslategrey", 0x2f4f4f},
    {"darkturquoise", 0x00ced1}, {"darkviolet", 0x9400d3}, {"deeppink", 0xff1493},
    {"deepskyblue", 0x00bfff}, {"dimgray", 0x696969}, {"dimgrey", 0x696969}, {"dodgerblue", 0x1e90ff},
    {"firebrick", 0xb22222}, {"floralwhite", 0xfffaf0}, {"forestgreen", 0x228b22}, {"fuchsia", 0xff00ff},
    {"gainsboro", 0xdcdcdc}, {"ghostwhite", 0xf8f8ff}, {"gold", 0xffd700}, {"goldenrod", 0xdaa520},
    {"gray", 0x808080}, {"green", 0x008000}, {"greenyellow", 0xadff2f}, {"grey", 0x808080},
    {"honeydew", 0xf0fff0}, {"hotpink", 0xff69b4}, {"indianred", 0xcd5c5c}, {"indigo", 0x4b0082},
    {"ivory", 0xfffff0}, {"khaki", 0xf0e68c}, {"lavender", 0xe6e6fa}, {"lavenderblush", 0xfff0f5},
    {"lawngreen", 0x7cfc00}, {"lemonchiffon", 0xfffacd}, {"lightblue", 0xadd8e6}, {"lightcoral", 0xf08080},
    {"lightcyan", 0xe0ffff}, {"lightgoldenrodyellow", 0xfafad2}, {"lightgray", 0xd3d3d3},
    {"lightgreen", 0x90ee90}, {"lightgrey", 0xd3d3d3}, {"lightpink", 0xffb6c1}, {"lightsalmon", 0xffa07a},
    {"lightseagreen", 0x20b2aa}, {"lightskyblue", 0x87cefa}, {"lightslategray", 0x778899},
    {"lightslategrey", 0x778899}, {"lightsteelblue", 0xb0c4de}, {"lightyellow", 0xffffe0},
    {"lime", 0x00ff00}, {"limegreen", 0x32cd32}, {"linen", 0xfaf0e6}, {"magenta", 0xff00ff},
    {"maroon", 0x800000}, {"mediumaquamarine", 0x66cdaa}, {"mediumblue", 0x0000cd},
    {"mediumorchid", 0xba55d3}, {"mediumpurple", 0x9370db}, {"mediumseagreen", 0x3cb371},
    {"mediumslateblue", 0x7b68ee}, {"mediumspringgreen", 0x00fa9a}, {"mediumturquoise", 0x48d1cc},
    {"mediumvioletred", 0xc71585}, {"midnightblue", 0x191970}, {"mintcream", 0xf5fffa},
    {"mistyrose", 0xffe4e1}, {"moccasin", 0xffe4b5}, {"navajowhite", 0xffdead}, {"navy", 0x000080},
    {"oldlace", 0xfdf5e6}, {"olive", 0x808000}, {"olivedrab", 0x6b8e23}, {"orange", 0xffa500},
    {"orangered", 0xff4500}, {"orchid", 0xda70d6}, {"palegoldenrod", 0xeee8aa}, {"palegreen", 0x98fb98},
    {"paleturquoise", 0xafeeee}, {"palevioletred", 0xdb7093}, {"papayawhip", 0xffefd5},
    {"peachpuff", 0xffdab9}, {"peru", 0xcd853f}, {"pink", 0xffc0cb}, {"plum", 0xdda0dd},
    {"powderblue", 0xb0e0e6}, {"purple", 0x800080}, {"rebeccapurple", 0x663399}, {"red", 0xff0000},
    {"rosybrown", 0xbc8f8f}, {"royalblue", 0x4169e1}, {"saddlebrown", 0x8b4513}, {"salmon", 0xfa8072},
    {"sandybrown", 0xf4a460}, {"seagreen", 0x2e8b57}, {"seashell", 0xfff5ee}, {"sienna", 0xa0522d},
    {"silver", 0xc0c0c0}, {"skyblue", 0x87ceeb}, {"slateblue", 0x6a5acd}, {"slategray", 0x708090},
    {"slategrey", 0x708090}, {"snow", 0xfffafa}, {"springgreen", 0x00ff7f}, {"steelblue", 0x4682b4},
    {"tan", 0xd2b48c}, {"teal", 0x008080}, {"thistle", 0xd8bfd8}, {"tomato", 0xff6347},
    {"turquoise", 0x40e0d0}, {"violet", 0xee82ee}, {"wheat", 0xf5deb3}, {"white", 0xffffff},
    {"whitesmoke", 0xf5f5f5}, {"yellow", 0xffff00}, {"yellowgreen", 0x9acd32},
};

int vv_hexdigit(char c) {
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 :
           c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

static bool parse_hex(const char *s, VividColor *out) {
    int digits[8];
    unsigned n = 0;
    for (; *s; ++s) {
        if (n == 8 || (digits[n] = vv_hexdigit(*s)) < 0) return false;
        n++;
    }
    if (n != 3 && n != 4 && n != 6 && n != 8) return false;
    float c[4] = {0, 0, 0, 1};
    const unsigned width = n < 6 ? 1 : 2;
    for (unsigned i = 0; i < n / width; ++i)
        c[i] = (float)(width == 1 ? digits[i] * 17 : digits[i * 2] * 16 + digits[i * 2 + 1]) / 255;
    *out = (VividColor){c[0], c[1], c[2], c[3]};
    return true;
}

static bool parse_call(const char *s, VividColor *out) {
    const bool hsl = s[0] == 'h';
    if (strncmp(s, hsl ? "hsl" : "rgb", 3)) return false;
    s += 3;
    if (*s == 'a') s++;
    while (*s == ' ') s++;
    if (*s++ != '(') return false;
    float v[4] = {0, 0, 0, 1};
    unsigned n = 0;
    while (n < 4) {
        while (*s == ' ' || *s == ',' || *s == '/') s++;
        const char *from = s;
        float number;
        if (!vv_scan(&s, &number)) { if (s != from) return false; break; }
        const bool percent = *s == '%';
        if (percent) s++;
        else if (hsl && !n && !strncmp(s, "deg", 3)) s += 3;
        if (!*s || !strchr(" ,/)", *s)) return false;
        v[n] = n == 3 ? (percent ? number / 100 : number) :
               hsl ? (n ? number / 100 : number) : percent ? number / 100 : number / 255;
        n++;
    }
    while (*s == ' ') s++;
    if (n < 3 || *s != ')' || s[1]) return false;
    *out = hsl ? vivid_hsl(v[0], v[1], v[2], v[3]) :
        (VividColor){vv_clamp(v[0], 0, 1), vv_clamp(v[1], 0, 1), vv_clamp(v[2], 0, 1),
                     vv_clamp(v[3], 0, 1)};
    return true;
}

bool vivid_css(const char *text, VividColor *color) {
    if (!text || !color) return false;
    char low[64];
    size_t n = 0;
    while (*text == ' ') text++;
    for (; text[n] && n < sizeof(low) - 1; ++n)
        low[n] = text[n] >= 'A' && text[n] <= 'Z' ? (char)(text[n] + 32) : text[n];
    if (text[n]) return false;
    while (n && low[n - 1] == ' ') n--;
    low[n] = 0;
    if (low[0] == '#') return parse_hex(low + 1, color);
    if (!strcmp(low, "transparent")) { *color = (VividColor){0}; return true; }
    size_t from = 0, to = sizeof(names) / sizeof(*names);
    while (from < to) {
        const size_t middle = (from + to) / 2;
        const int order = strcmp(low, names[middle].name);
        if (!order) { *color = vivid_color(names[middle].rgb, 1); return true; }
        if (order < 0) to = middle; else from = middle + 1;
    }
    return parse_call(low, color);
}

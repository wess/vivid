#include "../internal.h"

static bool pairs(uint32_t c, uint32_t from, uint32_t to) {
    return c >= from && c <= to && (c - from) % 2 == 0;
}

static uint32_t lower(uint32_t c) {
    if (c < 0x80) return c >= 'A' && c <= 'Z' ? c + 32 : c;
    if ((c >= 0xc0 && c <= 0xde && c != 0xd7) || (c >= 0x391 && c <= 0x3ab) || (c >= 0x410 && c <= 0x42f))
        return c + 32;
    if (c == 0x130) return 'i';
    if (pairs(c, 0x100, 0x136) || pairs(c, 0x139, 0x147) || pairs(c, 0x14a, 0x176) ||
            pairs(c, 0x179, 0x17d) || pairs(c, 0x218, 0x21a) || pairs(c, 0x48a, 0x4be) ||
            pairs(c, 0x4d0, 0x52e)) return c + 1;
    if (c == 0x178) return 0xff;
    if (c == 0x1e9e) return 0xdf;
    if (c == 0x386) return 0x3ac;
    if (c >= 0x388 && c <= 0x38a) return c + 37;
    if (c == 0x38c) return 0x3cc;
    if (c == 0x38e || c == 0x38f) return c + 63;
    return c >= 0x400 && c <= 0x40f ? c + 80 : c;
}

static uint32_t upper(uint32_t c) {
    static const uint32_t steps[] = {32, 1, 80, 37, 38, 64, 63};
    for (size_t i = 0; i < sizeof(steps) / sizeof(*steps); ++i)
        if (c > steps[i] && c != 'i' && lower(c - steps[i]) == c) return c - steps[i];
    return c == 'i' ? 'I' : c;
}

VividKeyboardKey vv_character(uint32_t c) {
    if (c == ' ') return VV_SPACE;
    const bool control = c < ' ' || (c >= 127 && c <= 0xa0), private = c >= 0xd800 && c <= 0xf8ff;
    if (control || private || c > 0x10ffff || c == 0xfffd) return (VividKeyboardKey)0;
    c = lower(c);
    return (VividKeyboardKey)(c < 127 ? c : VV_CHARACTER + c);
}

const char *vv_key_label(VividKeyboardKey key, char buffer[8]) {
#if defined(__APPLE__)
    static const char *const signs[] = {"", "⇥", "↩", "Space", "⎋", "⌫", "⌦", "←", "→", "↑", "↓",
                                        "↖", "↘", "⇞", "⇟", "Ins", "Menu", "⇧", "⌃", "⌥", "⌘", "Fn"};
#else
    static const char *const signs[] = {"", "Tab", "Enter", "Space", "Esc", "Backspace", "Del", "Left",
                                        "Right", "Up", "Down", "Home", "End", "PgUp", "PgDn", "Ins", "Menu",
                                        "Shift", "Ctrl", "Alt", "Super", "Fn"};
#endif
    const int k = key;
    if (k >= 0 && k <= VV_FUNCTION_KEY) return signs[k];
    if (k >= VV_F1 && k <= VV_F24) { snprintf(buffer, 8, "F%d", k - VV_F1 + 1); return buffer; }
    buffer[vv_encode(upper((uint32_t)(k >= VV_CHARACTER ? k - VV_CHARACTER : k)), buffer)] = 0;
    return buffer;
}

static void guess(VvPress *t) {
    const bool shift = t->modifiers & VV_SHIFT, letter = t->key >= 'a' && t->key <= 'z';
    if (t->modifiers & VV_ALT || (shift && !letter && t->key != VV_SPACE)) return;
    const uint32_t c = t->key == VV_SPACE ? ' ' : t->key >= VV_CHARACTER ? (uint32_t)t->key -
        VV_CHARACTER : (uint32_t)t->key;
    t->text[vv_encode(shift ? upper(c) : c, t->text)] = 0;
}

static const char places[] = "\0\0001234567890-=\0\0qwertyuiop[]\0\0asdfghjkl;'`\0\\zxcvbnm,./";

VividKeyboardKey vv_scan_place(uint32_t scan) {
    return (VividKeyboardKey)(scan < sizeof(places) - 1 ? places[scan] : 0);
}

uint32_t vv_place_scan(VividKeyboardKey us) {
    for (uint32_t scan = 0; us > ' ' && us < 127 && scan < sizeof(places) - 1; ++scan)
        if (places[scan] == (char)us) return scan;
    return 0;
}

VvPress vv_typed(const VividKeystroke *from) {
    VvPress t = {.key = from->key, .base = vv_character(from->base), .position = from->position,
        .repeat = from->repeat,
        .modifiers = from->modifiers & (VV_SHIFT | VV_CONTROL | VV_ALT | VV_SUPER | VV_FUNCTION)};
    if (from->typed == lower(from->typed)) t.typed = vv_character(from->typed);
    if (!t.key) t.key = t.base ? t.base : t.typed;
    if (!vv_types(t.key, t.modifiers)) return t;
    if (!from->text) guess(&t);
    else if (strlen(from->text) < sizeof(t.text)) memcpy(t.text, from->text, strlen(from->text) + 1);
    t.stays = !t.text[0];
    return t;
}

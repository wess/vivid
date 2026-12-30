#include "../internal.h"

static const struct { const char *name; int key; } names[] = {
    {"tab", VV_TAB}, {"enter", VV_ENTER}, {"return", VV_ENTER}, {"space", VV_SPACE},
    {"escape", VV_ESCAPE}, {"esc", VV_ESCAPE}, {"backspace", VV_BACKSPACE}, {"delete", VV_DELETE},
    {"left", VV_LEFT}, {"right", VV_RIGHT}, {"up", VV_UP}, {"down", VV_DOWN}, {"home", VV_HOME},
    {"end", VV_END}, {"pageup", VV_PAGE_UP}, {"pagedown", VV_PAGE_DOWN}, {"insert", VV_INSERT},
    {"menu", VV_MENU_KEY}, {"plus", '+'}, {"minus", '-'},
};
static const struct { const char *name; unsigned bit; } modifiers[] = {
    {"cmd", VV_COMMAND}, {"secondary", VV_COMMAND}, {"ctrl", VV_CONTROL}, {"control", VV_CONTROL},
    {"alt", VV_ALT}, {"opt", VV_ALT}, {"option", VV_ALT}, {"shift", VV_SHIFT}, {"super", VV_SUPER},
    {"win", VV_SUPER}, {"fn", VV_FUNCTION},
};

static bool same(const char *text, size_t size, const char *name) {
    if (strlen(name) != size) return false;
    for (size_t i = 0; i < size; ++i) {
        const char c = text[i] >= 'A' && text[i] <= 'Z' ? (char)(text[i] + 32) : text[i];
        if (c != name[i]) return false;
    }
    return true;
}

static int key(const char *text, size_t size) {
    if ((unsigned char)*text >= 0x80) {
        const char *end = text;
        const uint32_t c = vv_utf8(&end);
        return end == text + size ? (int)vv_character(c) : 0;
    }
    if (size == 1 && *text > ' ' && *text < 127)
        return *text >= 'A' && *text <= 'Z' ? *text + 32 : *text;
    for (size_t i = 0; i < sizeof(names) / sizeof(*names); ++i)
        if (same(text, size, names[i].name)) return names[i].key;
    if ((*text == 'f' || *text == 'F') && size > 1 && size < 4) {
        int n = 0;
        for (size_t i = 1; i < size; ++i) {
            if (text[i] < '0' || text[i] > '9') return 0;
            n = n * 10 + text[i] - '0';
        }
        return n >= 1 && n <= 24 ? VV_F1 + n - 1 : 0;
    }
    return 0;
}

static unsigned modifier(const char *text, size_t size) {
    for (size_t i = 0; i < sizeof(modifiers) / sizeof(*modifiers); ++i)
        if (same(text, size, modifiers[i].name)) return modifiers[i].bit;
    return 0;
}

static int lone(unsigned bit) {
    return bit == VV_SHIFT ? VV_SHIFT_KEY : bit == VV_CONTROL ? VV_CONTROL_KEY : bit == VV_ALT ? VV_ALT_KEY :
           bit == VV_SUPER ? VV_SUPER_KEY : bit == VV_FUNCTION ? VV_FUNCTION_KEY : 0;
}

bool vv_parse_stroke(const char **text, VvStroke *out) {
    const char *s = *text;
    *out = (VvStroke){0};
    while (*s == ' ') s++;
    for (;;) {
        size_t size = 0;
        while (s[size] && s[size] != ' ' && (s[size] != '-' || !size)) size++;
        if (!size) return false;
        if (s[size] != '-') {
            out->key = (VividKeyboardKey)key(s, size);
            if (!out->key && !out->modifiers) out->key = (VividKeyboardKey)lone(modifier(s, size));
            *text = s + size;
            if (!vv_types(out->key, 0) || out->key == VV_SPACE) out->modifiers &= ~(unsigned)VV_FUNCTION;
            return out->key != 0;
        }
        const unsigned bit = modifier(s, size);
        if (!bit) return false;
        out->modifiers |= bit;
        s += size + 1;
    }
}

unsigned vv_parse_strokes(const char *text, VvStroke out[VV_CHORD]) {
    unsigned count = 0;
    while (*text) {
        if (*text == ' ') { text++; continue; }
        if (count == VV_CHORD || !vv_parse_stroke(&text, &out[count])) return 0;
        count++;
    }
    return count;
}

const char *vv_strokes_text(Vivid *ui, const VvStroke *strokes, unsigned count) {
#if defined(__APPLE__)
    static const char *const super = "cmd";
#else
    static const char *const super = "super";
#endif
    const char *const signs[] = {"shift", "ctrl", "alt", super, "fn"};
    static const unsigned bits[] = {VV_FUNCTION, VV_CONTROL, VV_ALT, VV_SHIFT, VV_SUPER};
    static const unsigned char order[] = {4, 1, 2, 0, 3};
    char text[200] = "";
    size_t n = 0;
    for (unsigned i = 0; i < count; ++i) {
        const int k = strokes[i].key;
        char part[8] = "";
        const char *name = part;
        for (size_t j = sizeof(names) / sizeof(*names); j--;) if (names[j].key == k) name = names[j].name;
        if (k >= VV_SHIFT_KEY && k <= VV_FUNCTION_KEY) name = signs[k - VV_SHIFT_KEY];
        else if (k >= VV_F1 && k <= VV_F24) snprintf(part, sizeof(part), "f%d", k - VV_F1 + 1);
        else if (name == part)
            part[vv_encode((uint32_t)(k >= VV_CHARACTER ? k - VV_CHARACTER : k), part)] = 0;
        n += (size_t)snprintf(text + n, sizeof(text) - n, "%s", i ? " " : "");
        for (size_t j = 0; j < 5 && n < sizeof(text); ++j)
            if (strokes[i].modifiers & bits[j])
                n += (size_t)snprintf(text + n, sizeof(text) - n, "%s-", signs[order[j]]);
        if (n < sizeof(text)) n += (size_t)snprintf(text + n, sizeof(text) - n, "%s", name);
        if (n >= sizeof(text)) return NULL;
    }
    return vivid_copy(ui, text, n + 1);
}

const char *vv_strokes_label(Vivid *ui, const VvStroke *strokes, unsigned count) {
    char text[200] = "", part[8];
    size_t n = 0;
    for (unsigned i = 0; i < count; ++i) {
        const unsigned m = strokes[i].modifiers;
#if defined(__APPLE__)
        const char *const control = "⌃", *alt = "⌥", *shift = "⇧", *super = "⌘", *function = "Fn ";
#else
        const char *const control = "Ctrl+", *alt = "Alt+", *shift = "Shift+",
            *super = "Super+", *function = "Fn+";
#endif
        n += (size_t)snprintf(text + n, sizeof(text) - n, "%s%s%s%s%s%s%s", i ? " " : "",
            m & VV_FUNCTION ? function : "", m & VV_CONTROL ? control : "", m & VV_ALT ? alt : "",
            m & VV_SHIFT ? shift : "", m & VV_SUPER ? super : "", vv_key_label(strokes[i].key, part));
        if (n >= sizeof(text)) return NULL;
    }
    return vivid_copy(ui, text, n + 1);
}

VvStroke vv_stroke_shown(const VvHub *hub, const VvBinding *b, unsigned at) {
    VvStroke s = b->strokes[at];
    const VividKeyboardKey key = b->position && vv_types(s.key, 0) && hub->host->key_at
        ? vv_character(hub->host->key_at(hub->host_data, s.key)) : (VividKeyboardKey)0;
    if (key) s.key = key;
    return s;
}

const char *vivid_shortcut(Vivid *ui, unsigned action) {
    const VvBinding *b = ui ? vv_binding(ui->hub, action) : NULL;
    VvStroke shown[VV_CHORD];
    if (!b) return NULL;
    for (unsigned i = 0; i < b->count; ++i) shown[i] = vv_stroke_shown(ui->hub, b, i);
    return vv_strokes_label(ui, shown, b->count);
}

const char *vivid_keys(Vivid *ui, const char *sequence) {
    VvStroke strokes[VV_CHORD];
    const unsigned count = ui && sequence ? vv_parse_strokes(sequence, strokes) : 0;
    return count ? vv_strokes_label(ui, strokes, count) : NULL;
}

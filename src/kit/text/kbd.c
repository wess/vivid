#include "../kit.h"

static void cap(Vivid *ui, VividId parent, const char *name, size_t n, float size) {
    const VividTheme *t = vivid_theme(ui);
    char text[32];
    if (n >= sizeof(text)) n = sizeof(text) - 1;
    memcpy(text, name, n);
    text[n] = 0;
    const VividId id = VV_NODE(ui, parent, .align = VV_CENTER, .justify = VV_CENTER, .pad = {2, 7, 2, 7},
        .rigid = true, .min_width = roundf(size * 1.3f + 6), .radius = t->radius[1],
        .fill = t->dark ? t->hover : t->palette[VV_HUE_GRAY][0],
        .borders = {1, 1, 2, 1}, .outline = t->border);
    VividNode line = vv_line(t, text, size, t->text);
    line.weight = 600;
    vivid_node(ui, id, line);
}

VividId vivid_kbd(Vivid *ui, VividId parent, VividKbd p) {
    const VividTheme *t = vivid_theme(ui);
    const char *s = p.keys ? p.keys : "";
    const float size = vv_letters(t, p.size, VV_XS);
    VividNode n = {.label = s, .flow = VV_ROW, .align = VV_CENTER, .gap = 4};
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, p.keys);
    VV_PLACE(n, p);
    const VividId row = vivid_node(ui, parent, n);
    for (unsigned count = 0; count < 8; ++count) {
        while (*s == ' ') s++;
        size_t part = *s ? 1 : 0;
        while (s[part] && s[part] != '+') part++;
        size_t end = part;
        while (end > 1 && s[end - 1] == ' ') end--;
        if (!end) break;
        if (count) vivid_node(ui, row, vv_line(t, "+", size, t->dimmed));
        cap(ui, row, s, end, size);
        s += part;
        if (*s == '+') s++;
    }
    return row;
}

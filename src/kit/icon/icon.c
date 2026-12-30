#include "icon.h"

static const VvIconName *find(const char *name) {
    unsigned low = 0, high = vv_icon_count;
    while (name && low < high) {
        const unsigned middle = (low + high) / 2;
        const int order = strcmp(name, vv_icon_names[middle].name);
        if (!order) return &vv_icon_names[middle];
        if (order < 0) high = middle;
        else low = middle + 1;
    }
    return NULL;
}

bool vivid_icon_known(const char *name) { return find(name) != NULL; }

void vivid_icon_names(void (*each)(const char *, void *), void *context) {
    for (unsigned i = 0; each && i < vv_icon_count; ++i) each(vv_icon_names[i].name, context);
}

static bool named(const char *slot) {
    const size_t bytes = strlen(slot);
    return bytes > 1 && slot[0] >= 'a' && slot[0] <= 'z' && strspn(slot, "abcdefghijklmnopqrstuvwxyz0123456789-") == bytes;
}

#if defined(NDEBUG)
static const bool developing = false;
#else
static const bool developing = true;
#endif

bool vv_icon_drawn(const char *slot) { return slot && *slot && (developing || find(slot) || !named(slot)); }

static const VvIconName *unknown(Vivid *ui, const char *name, VividColor *ink) {
    if (!developing) return NULL;
    bool *told = vivid_state(ui, vivid_indexkey(vivid_key("unknown icon"), vivid_key(name)), sizeof(*told), NULL);
    if (told && !*told) fprintf(stderr, "Vivid: no icon has the name \"%.80s\"\n", name);
    if (told) *told = true;
    *ink = vivid_theme(ui)->danger;
    return find("circle-question-mark");
}

static VividNode lettered(const char *text, float size, VividColor ink) {
    const float letters = fmaxf(roundf(size * 0.85f), 1);
    return (VividNode){.role = VV_LABEL, .text = text, .font_size = letters, .line_height = size / letters,
                       .min_width = size, .max_width = size * 4, .height = size, .rigid = true, .ink = ink,
                       .text_align = VV_TEXT_CENTER, .ellipsis = true};
}

static VividNode node(Vivid *ui, const char *name, float size, VividColor ink) {
    if (!name || !*name) return (VividNode){0};
    const VvIconName *icon = find(name);
    if (!icon && !named(name)) return lettered(name, size, ink);
    if (!icon) icon = unknown(ui, name, &ink);
    if (!icon) return (VividNode){0};
    if (!ui->hub->icons) ui->hub->icons = vivid_font(ui, vv_lucide, vv_lucide_bytes);
    char text[5] = {0};
    vv_encode(icon->code, text);
    const char *copy = vivid_copy(ui, text, sizeof(text));
    return (VividNode){.role = VV_LABEL, .text = copy, .font = "lucide", .font_size = size, .line_height = 1,
                       .width = size, .height = size, .rigid = true, .ink = ink, .text_align = VV_TEXT_CENTER};
}

VividId vv_icon(Vivid *ui, VividId parent, const char *name, float size, VividColor ink) {
    const VividNode n = node(ui, name, size, ink);
    return n.text ? vivid_node(ui, parent, n) : VV_NONE;
}

VividId vivid_icon(Vivid *ui, VividId parent, VividIcon p) {
    const VividTheme *t = vivid_theme(ui);
    const float size = p.size > 0 ? p.size : 16;
    VividNode n = node(ui, p.name, size, vv_unset(p.color) ? vivid_text_color(ui, parent) : vv_solid(t, p.color));
    if (!n.text) n = (VividNode){.width = size, .height = size, .rigid = true};
    n.label = p.label;
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, p.tooltip ? p.tooltip : p.name);
    VV_PLACE(n, p);
    return vivid_node(ui, parent, n);
}

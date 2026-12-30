#include "../data.h"
#include "../../surface/surface.h"

static float avatar_side(VividScale size) {
    static const float sides[] = {16, 26, 38, 56, 84};
    return sides[vv_step(size, VV_MD)];
}

static uint32_t capital(uint32_t c) {
    if ((c >= 'a' && c <= 'z') || (c >= 0xe0 && c <= 0xfe && c != 0xf7) ||
            (c >= 0x3b1 && c <= 0x3c9 && c != 0x3c2) || (c >= 0x430 && c <= 0x44f)) return c - 32;
    if (c >= 0x450 && c <= 0x45f) return c - 80;
    if (c >= 0x100 && c <= 0x137) return c & ~1u;
    return c;
}

static const char *initials(Vivid *ui, const char *name) {
    uint32_t first = 0, last = 0;
    bool space = true;
    for (const char *at = name; at && *at;) {
        const uint32_t c = vv_utf8(&at);
        const bool blank = c == ' ' || c == '\t' || c == '\n' || c == 0xa0;
        if (!blank && space && vv_class(c) != VV_CLASS_PUNCTUATION) {
            if (first) last = c;
            else first = c;
            space = false;
        }
        if (blank) space = true;
    }
    if (!first) return NULL;
    char text[9];
    size_t n = vv_encode(capital(first), text);
    if (last) n += vv_encode(capital(last), text + n);
    text[n] = 0;
    return vivid_copy(ui, text, n + 1);
}

static VividColor color_of(const char *name) {
    static const VividHue hues[] = {VV_HUE_BLUE, VV_HUE_TEAL, VV_HUE_GRAPE, VV_HUE_ORANGE, VV_HUE_PINK,
        VV_HUE_LIME, VV_HUE_INDIGO, VV_HUE_CYAN, VV_HUE_RED, VV_HUE_VIOLET, VV_HUE_GREEN, VV_HUE_YELLOW};
    if (!name || !*name) return VV_GRAY;
    return VV_TONE(hues[vivid_hash(name, strlen(name)) % (sizeof(hues) / sizeof(*hues))]);
}

VividId vivid_avatar(Vivid *ui, VividId parent, VividAvatar p) {
    const VividTheme *t = vivid_theme(ui);
    const float side = avatar_side(p.size);
    const VvSurface s = vv_surface(t, vv_unset(p.color) ? color_of(p.name) : p.color,
        p.variant ? p.variant : VV_LIGHT);
    if (!(vivid_image_size(ui, p.image).w > 0) && (p.file || p.url))
        p.image = vv_picture_shot(ui, &(VividPicture){.file = p.file, .url = p.url, .still = true,
            .width = side, .height = side}, VV_KEYED(ui, parent, p, p.name)).image;
    const bool picture = vivid_image_size(ui, p.image).w > 0;
    const char *letters = p.initials && *p.initials ? p.initials : p.icon ? NULL : initials(ui, p.name);
    VividNode n = {
        .role = VV_IMAGE, .label = p.name ? p.name : p.initials, .width = side, .height = side, .rigid = true,
        .align = VV_CENTER, .justify = VV_CENTER, .radius = vv_corner(t, p.radius ? p.radius : VV_SCALE_FULL),
        .fill = s.fill, .border = s.border.a > 0, .outline = s.border, .clip = true,
        .image = p.image, .fit = VV_FIT_COVER,
    };
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, p.name);
    VV_PLACE(n, p);
    if (picture) n.fill = (VividColor){0, 0, 0, 0};
    const VividId id = vivid_node(ui, parent, n);
    if (picture) return id;
    if (letters) {
        VividNode text = vv_line(t, letters, side * 0.4f, s.ink);
        text.weight = 600;
        text.line_height = 1;
        vivid_node(ui, id, text);
    } else vv_icon(ui, id, p.icon ? p.icon : "user", floorf(side * 0.56f), s.ink);
    return id;
}

static VividId ring(Vivid *ui, VividId parent, float side, float margin, VividColor color) {
    return VV_NODE(ui, parent, .width = side + 4, .height = side + 4, .rigid = true, .align = VV_CENTER,
                   .justify = VV_CENTER, .radius = side, .fill = color, .margin = {.left = margin});
}

VividId vivid_avatargroup(Vivid *ui, VividId parent, VividAvatarGroup p) {
    const VividTheme *t = vivid_theme(ui);
    const float side = avatar_side(p.size), over = -roundf(side * 0.3f);
    const VividColor back = vivid_tone(ui, vv_or(p.ring, t->body));
    if (!p.avatars) p.count = 0;
    const size_t total = p.total > p.count ? p.total : p.count;
    const size_t shown = p.limit && p.limit < p.count ? p.limit : p.count;
    VividNode n = {.flow = VV_ROW, .align = VV_CENTER, .label = vivid_format(ui, "%zu people", total)};
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, "avatargroup");
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    for (size_t i = 0; i < shown && id != VV_NONE; ++i) {
        VividAvatar a = p.avatars[i];
        a.size = p.size;
        a.radius = VV_SCALE_FULL;
        a.margin = (VividEdges){0};
        a.width = a.height = 0;
        if (!a.tooltip) a.tooltip = a.name;
        if (!a.key && !a.id) a.id = vivid_indexkey(VV_KEYED(ui, parent, p, "avatargroup"), i);
        vivid_avatar(ui, ring(ui, id, side, i ? over : 0, back), a);
    }
    if (total <= shown) return id;
    const VividId more = VV_NODE(ui, ring(ui, id, side, shown ? over : 0, back), .width = side,
        .height = side, .rigid = true, .align = VV_CENTER, .justify = VV_CENTER, .radius = side,
        .fill = t->palette[t->dark ? VV_HUE_DARK : VV_HUE_GRAY][t->dark ? 4 : 2]);
    VividNode text = vv_line(t, vivid_format(ui, "+%zu", total - shown),
        side * (total - shown > 99 ? 0.28f : 0.36f), t->text);
    text.weight = 600;
    vivid_node(ui, more, text);
    return id;
}

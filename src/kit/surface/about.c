#include "surface.h"

static const char *built(Vivid *ui, const VividAbout *p) {
    const char *date = p->date ? p->date : "";
    while (*date == ' ' || (*date >= 9 && *date <= 13)) date++;
    size_t n = strlen(date);
    while (n && (date[n - 1] == ' ' || (date[n - 1] >= 9 && date[n - 1] <= 13))) n--;
    const bool dated = n && !(n == 7 && !strncmp(date, "unknown", 7));
    const int size = (int)(n < 64 ? n : 64);
    if (p->build == VV_BUILD_RELEASED)
        return dated ? vivid_format(ui, "Released %.*s", size, date) : "Released build";
    return dated ? vivid_format(ui, "Development build \xc2\xb7 %.*s", size, date) : "Development build";
}

static void line(Vivid *ui, VividId parent, const char *text, VividScale size) {
    if (text)
        vivid_label(ui, parent, (VividLabel){.text = text, .size = size, .dimmed = true,
            .align = VV_TEXT_CENTER});
}

VividId vivid_about(Vivid *ui, VividId parent, VividAbout p) {
    const VividTheme *t = vivid_theme(ui);
    const float gap = t->spacing[1];
    VividNode n = {.pad = {32, 28, 32, 28}, .gap = gap, .align = VV_CENTER, .fill = t->body,
        .width = VV_FILL, .height = VV_FILL};
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, p.name);
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    if (p.image.index || p.file)
        vivid_picture(ui, id, (VividPicture){.image = p.image, .file = p.file, .width = 72, .height = 72,
            .rigid = true, .fit = VV_FIT_CONTAIN, .fallback = p.icon});
    else if (p.icon)
        vivid_themeicon(ui, id, (VividThemeIcon){.icon = p.icon, .size = VV_XL, .radius = VV_LG});
    VividNode name = vv_line(t, p.name ? p.name : "", t->text_size[3], t->text);
    name.role = VV_HEADING;
    name.weight = 600;
    vivid_node(ui, id, name);
    line(ui, id, p.tagline, VV_SM);
    if (p.version) line(ui, id, vivid_format(ui, "Version %s", p.version), VV_SM);
    if (p.date || p.build == VV_BUILD_RELEASED) line(ui, id, built(ui, &p), VV_XS);
    const VividId links = VV_NODE(ui, id, .flow = VV_ROW, .wrap = true, .justify = VV_CENTER,
        .align = VV_CENTER, .gap = gap, .pad = {gap / 2, 0, 0, 0});
    VV_NODE(ui, id, .height = VV_FILL);
    line(ui, id, p.credits, VV_XS);
    return links;
}

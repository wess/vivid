#include "../kit.h"
#include <vivid/kit/media.h>

VividId vivid_webview(Vivid *ui, VividId parent, VividWebView p) {
    const VividTheme *t = vivid_theme(ui);
    const VividWebStatus s = vivid_web_status(p.web);
    const char *label = p.label ? p.label : s.title ? s.title : "Web page";
    VividNode n = {
        .id = VV_KEYED(ui, parent, p, p.label ? p.label : "webview"), .role = VV_GROUP, .label = label,
        .width = VV_FILL, .height = 320, .fill = t->surface, .clip = true, .align = VV_STRETCH,
    };
    if (!p.plain) { n.border = 1; n.outline = t->border; n.radius = vv_corner(t, p.radius); }
    VV_PLACE(n, p);
    const VividId box = vivid_node(ui, parent, n);
    if (p.web && vivid_web_available(ui)) {
        const VividKey key = vivid_indexkey(n.id, 1);
        vivid_node(ui, box, (VividNode){.id = key, .grow = 1});
        vivid_web_show(ui, p.web, key, fmaxf(0, n.radius - n.border));
        return box;
    }
    const VividId middle = vivid_node(ui, box, (VividNode){.grow = 1, .align = VV_CENTER,
        .justify = VV_CENTER, .gap = 6, .padding = 16});
    vivid_node(ui, middle, vv_line(t, p.placeholder ? p.placeholder : "Web pages can't be shown here",
        vv_letters(t, VV_SM, VV_SM), t->dimmed));
    if (s.url) vivid_node(ui, middle, vv_line(t, s.url, vv_letters(t, VV_XS, VV_XS), t->dimmed));
    return box;
}

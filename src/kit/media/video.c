#include "../kit.h"
#include <vivid/kit/media.h>

static void measure(Vivid *ui, const VvWire *wire, VividSize size) {
    if (!wire->on && !wire->action) return;
    VividSize *last = vivid_state(ui, vivid_subkey(wire->key, "size"), sizeof(*last), NULL);
    if (!last || (last->w == size.w && last->h == size.h)) return;
    *last = size;
    if (size.w > 0) vv_send_after(ui, wire, (VividEvent){.kind = VV_CHANGE, .x = size.w, .y = size.h});
}

VividId vivid_videoview(Vivid *ui, VividId parent, VividVideoView p) {
    const VividTheme *t = vivid_theme(ui);
    const VividImage image = vivid_feed_image(ui, p.feed);
    const VividSize size = vivid_image_size(ui, image);
    VividNode n = {
        .id = VV_KEYED(ui, parent, p, p.label ? p.label : "video"), .role = VV_IMAGE,
        .label = p.label ? p.label : "Video", .width = VV_FILL, .fill = vv_or(p.background, t->surface),
        .radius = vv_corner(t, p.radius), .clip = true, .align = VV_CENTER, .justify = VV_CENTER,
    };
    VV_PLACE(n, p);
    measure(ui, &VV_WIRE(n.id, p), size);
    const bool auto_height = n.height == 0;
    if (auto_height && size.w > 0 && size.h > 0) n.aspect = size.w / size.h;
    else if (auto_height) n.min_height = fmaxf(n.min_height, 120);
    if (image.index) {
        n.image = image;
        n.fit = p.stretch ? VV_FIT_FILL : p.fit ? p.fit : VV_FIT_CONTAIN;
        return vivid_node(ui, parent, n);
    }
    n.role = VV_GROUP;
    const VividId box = vivid_node(ui, parent, n);
    vivid_node(ui, box, vv_line(t, p.placeholder ? p.placeholder : "No signal",
        vv_letters(t, VV_SM, VV_SM), t->dimmed));
    return box;
}

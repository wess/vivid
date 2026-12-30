#include "surface.h"

static const double patience = 0.2;

static void guess(VividNode *n) {
    if (!n->width) n->width = n->height ? n->aspect > 0 ? 0 : n->height : 120;
    if (!n->height && !(n->aspect > 0)) n->height = n->width > 0 ? n->width * 0.75f : 90;
}

static void sign(Vivid *ui, VividId box, const char *icon) {
    vv_icon(ui, VV_NODE(ui, box, .absolute = true, .rigid = true, .x_fraction = 0.5f, .y_fraction = 0.5f),
        icon, 20, vivid_theme(ui)->dimmed);
}

static void missing(Vivid *ui, VividRect bounds, void *context) {
    const VividId box = vv_lookup(ui, *(const VividKey *)context), icon = box ? ui->nodes[box].first : 0;
    (void)bounds;
    if (icon && ui->nodes[icon].next) ui->nodes[icon].desc.hidden = true;
}

static VividId fallback(Vivid *ui, VividId parent, const VividPicture *p, VividNode n, VividKey key) {
    n.fill = vivid_theme(ui)->hover;
    n.align = n.justify = VV_CENTER;
    n.paint = missing;
    n.paint_context = vivid_copy(ui, &key, sizeof(key));
    guess(&n);
    const VividId id = vivid_node(ui, parent, n);
    sign(ui, id, p->fallback ? p->fallback : "image-off");
    return id;
}

static void waiting(Vivid *ui, VividId parent, const VividPicture *p, VividNode n, double waited) {
    const double left = patience - waited;
    if (left > 1e-6) { vivid_animate_at(ui, vivid_time(ui) + left); vivid_node(ui, parent, n); return; }
    guess(&n);
    vv_bone(ui, &n);
    const VividId id = vivid_node(ui, parent, n);
    if (p->loading) sign(ui, id, p->loading);
}

typedef struct { VividKey key; float w, h; } Fit;
static void refit(Vivid *ui, VividRect r, void *context) {
    const Fit *f = context;
    if (vv_resized(ui, f->key, (VividSize){f->w, f->h}, r)) vivid_animate(ui);
}

VividId vivid_picture(Vivid *ui, VividId parent, VividPicture p) {
    const VividTheme *t = vivid_theme(ui);
    const char *name = p.file ? p.file : p.url;
    VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : name);
    if (!key)
        key = vivid_indexkey(vivid_key("picture"),
            vv_mix((uint64_t)(uintptr_t)(p.svg ? (const void *)p.svg : p.data) ^ p.bytes) ^ p.image.index);
    const VvShot s = vv_picture_shot(ui, &p, key);

    const VvNode *box = parent && parent <= ui->count ? &ui->nodes[parent] : NULL;
    VividNode n = {.role = VV_IMAGE, .id = key, .label = p.label, .image = s.image,
        .radius = p.radius ? vv_corner(t, p.radius) : 0, .fit = p.stretch ? VV_FIT_FILL : p.fit ? p.fit :
        VV_FIT_COVER, .ink = vv_solid(t, p.color), .tint = !vv_unset(p.color)};
    if (vv_unset(p.color)) n.ink = t->text;
    if (!p.radius && !p.circle && box && !(box->desc.padding > 0)) n.corners = box->desc.corners;
    VV_PLACE(n, p);
    if (p.circle) {
        n.radius = 9999;
        if (n.width == 0 && n.height == 0) n.width = 48;
        n.aspect = 1;
    } else {
        const bool known = s.size.w > 0 && s.size.h > 0;
        if (known && n.width == 0 && n.height == 0) n.width = s.size.w;
        if (n.width == 0 || n.height == 0)
            n.aspect = p.aspect > 0 ? p.aspect : known ? s.size.w / s.size.h : 0;
    }
    if (s.loading) { waiting(ui, parent, &p, n, s.waited); return VV_NONE; }
    if (!s.image.index) return fallback(ui, parent, &p, n, key);
    if (s.show.film) { n.paint = vv_film_watch; n.paint_context = vivid_copy(ui, &s.show, sizeof(s.show)); }
    else if (s.drawn && !(p.width > 0 && p.height > 0)) {
        VividRect last = {0};
        vivid_rect(ui, key, &last);
        const Fit made = {key, last.w, last.h};
        n.paint = refit;
        n.paint_context = vivid_copy(ui, &made, sizeof(made));
    }
    vivid_node(ui, parent, n);
    return VV_NONE;
}

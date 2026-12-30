#include "surface.h"

enum { DEEPEST = 2046, MOST = 128 * 1024 * 1024 };

static VvShot vectors(Vivid *ui, const VividPicture *p, VividKey key, VividKey source, const char *svg,
                      size_t bytes, VividSize size) {
    VividRect box = {0, 0, p->width > 0 ? p->width : 0, p->height > 0 ? p->height : 0};
    if (!(box.w > 0 && box.h > 0)) vivid_rect(ui, key, &box);
    if (!(box.w > 0 && box.h > 0)) box = (VividRect){0, 0, size.w, size.h};
    const float x = box.w / size.w, y = box.h / size.h;
    const float s = (p->fit == VV_FIT_CONTAIN || p->fit == VV_FIT_DOWN ? fminf(x, y) : fmaxf(x, y)) *
        vivid_scale(ui);
    const float k = fminf(s, DEEPEST / fmaxf(size.w, size.h));
    const VividImage image = vivid_svg(ui, vivid_subkey(source, "vector"), svg, bytes,
        (unsigned)vv_clamp(ceilf(size.w * k), 1, DEEPEST), (unsigned)vv_clamp(ceilf(size.h * k), 1, DEEPEST));
    return (VvShot){.image = image, .size = size, .drawn = true};
}

static VividAsset ask(Vivid *ui, const VividPicture *p, VividKey source) {
    const char *name = p->data ? "" : p->file ? p->file : p->url;
    const size_t text = strlen(name) + 1, bytes = sizeof(VvSource) + text;
    VvSource *made = vv_alloc(&ui->arena, bytes);
    if (!made) return (VividAsset){.stage = VV_ASSET_FAILED};
    const bool web = !p->data && !p->file;
    *made = (VvSource){.fetch = web ? ui->hub->fetcher.fetch : NULL,
        .context = web ? ui->hub->fetcher.context : NULL, .still = p->still};
    if (p->data) {
        uint64_t *ticket = vivid_state(ui, vivid_subkey(source, "parcel"), sizeof(*ticket), vv_parcel_drop);
        if (ticket && !*ticket) *ticket = vv_parcel_send(p->data, p->bytes);
        if (!ticket || !*ticket) return (VividAsset){.stage = VV_ASSET_FAILED};
        made->ticket = *ticket;
    }
    memcpy(made + 1, name, text);
    return vv_asset(ui, source, vv_picture_load, made, bytes, vv_picture_free, made->fetch != NULL);
}

static VividKey origin(const VividPicture *p, VividKey key) {
    const VividKey from = p->data ? vivid_indexkey(key, vv_mix((uint64_t)(uintptr_t)p->data) ^ p->bytes) :
                          p->file ? vivid_key(p->file) : vivid_subkey(vivid_key(p->url), "url");
    return vivid_subkey(from, p->still ? "picture" : "loaded");
}

static VvShot stored(Vivid *ui, const VividPicture *p, VividKey key) {
    const VividKey source = origin(p, key);
    const VividImage cached = vivid_image(ui, source, 0, 0, NULL, 0);
    if (cached.index) return (VvShot){.image = cached, .size = vivid_image_size(ui, cached)};
    if (!p->data && !p->file && !ui->hub->fetcher.fetch) return (VvShot){0};
    VividAsset a = ask(ui, p, source);
    VvLoaded *l = a.data;
    if (l && !l->pixels && !l->film.frames && !l->svg && !l->refused) {
        vivid_asset_drop(ui, source);
        uint64_t *ticket = p->data ? vivid_state(ui, vivid_subkey(source, "parcel"), sizeof(*ticket),
            vv_parcel_drop) : NULL;
        if (ticket) vv_parcel_drop(ticket);
        a = ask(ui, p, source);
        l = a.data;
    }
    if (!l) return (VvShot){.loading = a.stage == VV_ASSET_LOADING, .waited = a.waited};
    if (l->svg) return vectors(ui, p, key, source, l->svg, l->svg_bytes, l->size);
    if (l->film.frames) {
        VvReel *r = vivid_state(ui, vivid_subkey(key, "reel"), sizeof(*r), NULL);
        if (!r) return (VvShot){0};
        if (r->source != source) *r = (VvReel){.source = source};
        return (VvShot){.image = vv_film_image(ui, &l->film, r, key), .size = l->size, .show = {&l->film, r}};
    }
    if (!l->pixels) return (VvShot){0};
    uint8_t *pixels = l->pixels;
    l->pixels = NULL;
    const VividImage image = vv_image_adopt(ui, source, (unsigned)l->size.w, (unsigned)l->size.h, pixels);
    l->refused = !image.index;
    return (VvShot){.image = image, .size = l->size};
}

VvShot vv_picture_shot(Vivid *ui, const VividPicture *p, VividKey key) {
    if (p->image.index) return (VvShot){.image = p->image, .size = vivid_image_size(ui, p->image)};
    if (p->svg) {
        const size_t bytes = strlen(p->svg);
        return bytes ? vectors(ui, p, key, vivid_hash(p->svg, bytes), p->svg, bytes,
            vv_svg_size(p->svg, bytes)) : (VvShot){0};
    }
    if (p->data ? !p->bytes || p->bytes > MOST : !p->file && !p->url) return (VvShot){0};
    return stored(ui, p, key);
}

#include "../internal.h"

enum { LIMIT = 65536 };
static const size_t budget = 96u * 1024 * 1024;

static VvPicture *find(const VvHub *hub, VividKey key) {
    if (!hub->picture_slots) return NULL;
    const unsigned mask = hub->picture_slots - 1;
    for (unsigned i = (unsigned)vv_mix(key) & mask; hub->picture_index[i]; i = (i + 1) & mask) {
        VvPicture *p = &hub->pictures[hub->picture_index[i] - 1];
        if (p->key == key) return p;
    }
    return NULL;
}

static void insert(VvHub *hub, unsigned at) {
    const unsigned mask = hub->picture_slots - 1;
    unsigned i = (unsigned)vv_mix(hub->pictures[at].key) & mask;
    while (hub->picture_index[i]) i = (i + 1) & mask;
    hub->picture_index[i] = at + 1;
}

static bool reindex(VvHub *hub, unsigned slots) {
    if (slots != hub->picture_slots) {
        unsigned *index = realloc(hub->picture_index, slots * sizeof(*index));
        if (!index) return false;
        hub->picture_index = index;
        hub->picture_slots = slots;
    }
    memset(hub->picture_index, 0, slots * sizeof(*hub->picture_index));
    for (unsigned i = 0; i < hub->picture_count; ++i) if (hub->pictures[i].key) insert(hub, i);
    return true;
}

VvPicture *vv_picture(const Vivid *ui, VividImage image) {
    const VvHub *hub = ui->hub;
    if (!image.index || image.index > hub->picture_count) return NULL;
    VvPicture *p = &hub->pictures[image.index - 1];
    return p->key && p->generation == image.generation ? p : NULL;
}

static VividImage handle(VvHub *hub, VvPicture *p) {
    p->seen = hub->frame;
    return (VividImage){(uint32_t)(p - hub->pictures) + 1, p->generation};
}

static void clear(VvHub *hub, VvPicture *p) {
    if (p->slot >= VV_FIRST_IMAGE) {
        VvTexture *t = &hub->textures[p->slot];
        free(t->pixels);
        *t = (VvTexture){.version = ++hub->versions};
    }
    hub->picture_bytes -= p->bytes;
    free(p->pixels);
    *p = (VvPicture){0};
    if (hub->picture_slots) reindex(hub, hub->picture_slots);
}

void vv_images_free(VvHub *hub) {
    free(hub->picture_index);
    hub->picture_index = NULL;
    hub->picture_slots = 0;
    for (unsigned i = 0; i < hub->picture_count; ++i) if (hub->pictures[i].key) clear(hub, &hub->pictures[i]);
    free(hub->pictures);
    hub->pictures = NULL;
    hub->picture_count = hub->picture_capacity = 0;
}

void vv_images_trim(VvHub *hub) {
    while (hub->picture_bytes > budget) {
        VvPicture *oldest = NULL;
        for (unsigned i = 0; i < hub->picture_count; ++i) {
            VvPicture *p = &hub->pictures[i];
            if (p->key && hub->frame - p->seen > 2 &&
                (!oldest || p->seen < oldest->seen)) oldest = p;
        }
        if (!oldest) return;
        clear(hub, oldest);
    }
}

/* The GPU held the only copy of large images, so the application loads them again. */
void vv_images_lost(VvHub *hub) {
    for (unsigned i = 0; i < hub->picture_count; ++i) {
        VvPicture *p = &hub->pictures[i];
        if (p->key && p->slot >= VV_FIRST_IMAGE && !hub->textures[p->slot].pixels) clear(hub, p);
    }
}

static unsigned texture(VvHub *hub) {
    for (unsigned i = VV_FIRST_IMAGE; i < hub->texture_count; ++i)
        if (!hub->textures[i].width) return i;
    if (!vv_reserve((void **)&hub->textures, &hub->texture_capacity, (size_t)hub->texture_count + 1,
                    sizeof(*hub->textures), LIMIT)) return 0;
    hub->textures[hub->texture_count] = (VvTexture){0};
    return hub->texture_count++;
}

void vv_premultiply(uint8_t *to, const uint8_t *from, size_t pixels) {
    for (; pixels--; to += 4, from += 4) {
        const unsigned a = from[3];
        for (unsigned c = 0; c < 3; ++c) to[c] = (uint8_t)((from[c] * a + 127) / 255);
        to[3] = (uint8_t)a;
    }
}

bool vv_picture_place(Vivid *ui, VvPicture *p) {
    VvHub *hub = ui->hub;
    const unsigned slot = p->mask ? VV_MASKS : VV_COLORS;
    if (p->slot >= VV_FIRST_IMAGE || p->placed == hub->generation) return true;
    unsigned x, y;
    if (!vv_atlas_place(hub, slot, p->width, p->height, &x, &y)) { ui->overflow = true; return false; }
    vv_atlas_write(hub, slot, x, y, p->width, p->height, p->pixels, (size_t)p->width * (p->mask ? 1 : 4));
    p->uv = (VividRect){(float)x, (float)y, (float)p->width, (float)p->height};
    p->placed = hub->generation;
    return true;
}

static VvPicture *entry(VvHub *hub, VividKey key) {
    VvPicture *p = find(hub, key);
    if (p) return p;
    for (unsigned i = 0; i < hub->picture_count && !p; ++i) if (!hub->pictures[i].key) p = &hub->pictures[i];
    if (!p) {
        if (!vv_reserve((void **)&hub->pictures, &hub->picture_capacity, (size_t)hub->picture_count + 1,
                        sizeof(*hub->pictures), LIMIT)) return NULL;
        p = &hub->pictures[hub->picture_count++];
        *p = (VvPicture){0};
    }
    const unsigned slots = hub->picture_slots;
    if (hub->picture_count * 2 >= slots && !reindex(hub, slots ? slots * 2 : 64)) return NULL;
    *p = (VvPicture){.key = key, .generation = ++hub->image_generation};
    insert(hub, (unsigned)(p - hub->pictures));
    return p;
}

static bool valid(unsigned w, unsigned h, size_t stride, unsigned channels) {
    return w && h && w <= VV_IMAGE_SIDE && h <= VV_IMAGE_SIDE && stride >= (size_t)w * channels &&
           stride <= SIZE_MAX / h;
}

VividImage vv_image_adopt(Vivid *ui, VividKey key, unsigned w, unsigned h, uint8_t *pixels) {
    VvHub *hub = ui->hub;
    VvPicture *p = pixels ? find(hub, key) : NULL;
    if (p && (p->width != w || p->height != h || p->slot < VV_FIRST_IMAGE)) { clear(hub, p); p = NULL; }
    const bool small = !p && w <= VV_SMALL_IMAGE && h <= VV_SMALL_IMAGE;
    if (pixels && !p) p = entry(hub, key);
    const unsigned slot = !p || small ? 0 : p->slot ? p->slot : texture(hub);
    if (!p || (!small && !slot)) {
        if (p && !p->slot && !p->pixels) clear(hub, p);
        free(pixels);
        ui->overflow = true;
        return (VividImage){0};
    }
    const size_t bytes = (size_t)w * h * 4;
    p->width = w;
    p->height = h;
    if (small) {
        p->slot = VV_COLORS;
        p->pixels = pixels;
    } else {
        VvTexture *t = &hub->textures[slot];
        if (!t->width) t->version = ++hub->versions;
        free(t->pixels);
        t->pixels = pixels;
        t->width = w;
        t->height = h;
        t->channels = 4;
        t->revision = ++hub->revision;
        p->slot = slot;
        p->uv = (VividRect){0, 0, (float)w, (float)h};
    }
    hub->picture_bytes += bytes - p->bytes;
    p->bytes = bytes;
    return handle(hub, p);
}

VividImage vivid_image_update(Vivid *ui, VividKey key, unsigned w, unsigned h, const uint8_t *rgba,
                              size_t stride) {
    if (!ui || !key || !rgba || !valid(w, h, stride, 4)) {
        if (ui) ui->overflow = true;
        return (VividImage){0};
    }
    uint8_t *pixels = malloc((size_t)w * h * 4);
    for (unsigned y = 0; pixels && y < h; ++y)
        vv_premultiply(pixels + (size_t)y * w * 4, rgba + y * stride, w);
    return vv_image_adopt(ui, key, w, h, pixels);
}

VividImage vivid_image(Vivid *ui, VividKey key, unsigned w, unsigned h, const uint8_t *rgba, size_t stride) {
    if (!ui || !key) return (VividImage){0};
    VvPicture *p = find(ui->hub, key);
    if (p && p->width) return handle(ui->hub, p);
    if (!rgba && !w && !h) return (VividImage){0};
    return vivid_image_update(ui, key, w, h, rgba, stride);
}

VividImage vv_mask_image(Vivid *ui, VividKey key, unsigned w, unsigned h, const uint8_t *mask) {
    VvHub *hub = ui->hub;
    VvPicture *p = find(hub, key);
    if (p) clear(hub, p);
    uint8_t *pixels = valid(w, h, w, 1) && w < VV_ATLAS_MAX / 2 &&
        h < VV_ATLAS_MAX / 2 ? malloc((size_t)w * h) : NULL;
    p = pixels ? entry(hub, key) : NULL;
    if (!p) { free(pixels); ui->overflow = true; return (VividImage){0}; }
    memcpy(pixels, mask, (size_t)w * h);
    p->width = w;
    p->height = h;
    p->mask = true;
    p->pixels = pixels;
    p->bytes = (size_t)w * h;
    hub->picture_bytes += p->bytes;
    return handle(hub, p);
}

bool vv_image_failed(const Vivid *ui, VividKey key) {
    const VvPicture *p = find(ui->hub, key);
    return p && !p->width;
}

bool vivid_image_drop(Vivid *ui, VividKey key) {
    if (!ui || !key) return false;
    bool any = false;
    for (unsigned i = 0; i < ui->hub->picture_count; ++i) {
        VvPicture *p = &ui->hub->pictures[i];
        if (!p->key || (p->key != key && p->group != key)) continue;
        clear(ui->hub, p);
        any = true;
    }
    return any;
}

void vv_image_group(Vivid *ui, VividKey key, VividKey group) {
    enum { SPARE = 3 };
    VvHub *hub = ui->hub;
    VvPicture *p = find(hub, key), *oldest;
    if (!p) return;
    p->group = group;
    for (unsigned spare = SPARE + 1; spare > SPARE;) {
        spare = 0;
        oldest = NULL;
        for (unsigned i = 0; i < hub->picture_count; ++i) {
            VvPicture *o = &hub->pictures[i];
            if (!o->key || o->group != group || hub->frame - o->seen <= 2) continue;
            spare++;
            if (!oldest || o->seen < oldest->seen) oldest = o;
        }
        if (spare > SPARE) clear(hub, oldest);
    }
}

VividSize vivid_image_size(const Vivid *ui, VividImage image) {
    const VvPicture *p = ui ? vv_picture(ui, image) : NULL;
    return p ? (VividSize){(float)p->width, (float)p->height} : (VividSize){0, 0};
}

void vv_image_fail(Vivid *ui, VividKey key) {
    enum { NOTIONAL = 4096 };
    VvHub *hub = ui->hub;
    VvPicture *p = find(hub, key);
    if (p) clear(hub, p);
    p = entry(hub, key);
    if (!p) return;
    p->seen = hub->frame;
    p->bytes = NOTIONAL;
    hub->picture_bytes += NOTIONAL;
}

VividImage vivid_picture_data(Vivid *ui, VividKey key, const void *data, size_t bytes) {
    if (!ui || !key) return (VividImage){0};
    const VvPicture *known = find(ui->hub, key);
    if (known || !data || !bytes) return vivid_image(ui, key, 0, 0, NULL, 0);
    VvDecoded d = {0};
    if (!vv_decode_upright(data, bytes, 1, &d)) { vv_image_fail(ui, key); return (VividImage){0}; }
    const VividImage image = vivid_image_update(ui, key, d.width, d.height, d.rgba, (size_t)d.width * 4);
    free(d.rgba);
    free(d.delays);
    return image;
}

VividImage vivid_picture_file(Vivid *ui, const char *path) {
    if (!ui || !path) return (VividImage){0};
    const VividKey key = vivid_subkey(vivid_key(path), "picture");
    if (find(ui->hub, key)) return vivid_image(ui, key, 0, 0, NULL, 0);
    enum { MOST = 128 * 1024 * 1024 };
    size_t used = 0;
    char *data = vv_read_file(path, MOST, &used);
    const VividImage image = vivid_picture_data(ui, key, data, used);
    if (!used) vv_image_fail(ui, key);
    free(data);
    return image;
}

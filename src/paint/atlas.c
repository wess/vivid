#include "../internal.h"

enum { PAD = 1, SPARE = 4, CROWDED = 600 };

static bool resize(VvHub *hub, unsigned slot, unsigned side) {
    VvTexture *t = &hub->textures[slot];
    const size_t row = (size_t)side * t->channels;
    uint8_t *pixels = calloc(side, row);
    uint64_t *rows = malloc(side * sizeof(*rows));
    if (!pixels || !rows) { free(pixels); free(rows); return false; }
    for (unsigned y = 0; t->pixels && y < t->height; ++y)
        memcpy(pixels + y * row, t->pixels + (size_t)y * t->width * t->channels,
               (size_t)t->width * t->channels);
    free(t->pixels);
    free(t->rows);
    t->pixels = pixels;
    t->rows = rows;
    t->width = t->height = side;
    t->version = ++hub->versions;
    t->revision = ++hub->revision;
    for (unsigned y = 0; y < side; ++y) rows[y] = t->revision;
    return true;
}

bool vv_atlas_open(VvHub *hub) {
    if (!vv_reserve((void **)&hub->textures, &hub->texture_capacity, VV_FIRST_IMAGE,
                    sizeof(*hub->textures), 65536)) return false;
    memset(hub->textures, 0, VV_FIRST_IMAGE * sizeof(*hub->textures));
    hub->texture_count = VV_FIRST_IMAGE;
    hub->textures[VV_MASKS].channels = 1;
    hub->textures[VV_COLORS].channels = 4;
    hub->generation = hub->epoch = 1;
    return resize(hub, VV_MASKS, VV_ATLAS_MIN);
}

void vv_atlas_reset(VvHub *hub) {
    for (unsigned slot = 0; slot < VV_FIRST_IMAGE; ++slot) {
        VvTexture *t = &hub->textures[slot];
        hub->shelf_count[slot] = 0;
        if (!t->pixels) continue;
        const unsigned side = t->width / 2 > VV_ATLAS_MIN ? t->width / 2 : VV_ATLAS_MIN;
        free(t->pixels);
        t->pixels = NULL;
        if (!resize(hub, slot, side)) t->width = t->height = 0;
    }
    hub->cleared = hub->frame;
    hub->epoch++;
    if (hub->sprites) memset(hub->sprites, 0, hub->sprite_capacity * sizeof(*hub->sprites));
    hub->sprite_count = 0;
    hub->generation++;
    hub->atlas_full = false;
}

static bool shelve(VvHub *hub, unsigned slot, unsigned w, unsigned h, unsigned *x, unsigned *y) {
    VvTexture *t = &hub->textures[slot];
    VvShelf *best = NULL;
    unsigned bottom = 0;
    for (unsigned i = 0; i < hub->shelf_count[slot]; ++i) {
        VvShelf *s = &hub->shelves[slot][i];
        bottom = s->y + s->height;
        if (s->height >= h && s->height <= h + h / 3 + SPARE && s->x + w <= t->width &&
            (!best || s->height < best->height)) best = s;
    }
    if (!best) {
        const unsigned height = (h + SPARE - 1) / SPARE * SPARE;
        const unsigned tall = bottom + height <= t->height ? height : h;
        if (w > t->width || bottom + tall > t->height ||
            !vv_reserve((void **)&hub->shelves[slot], &hub->shelf_capacity[slot],
                        (size_t)hub->shelf_count[slot] + 1, sizeof(VvShelf), VV_ATLAS_MAX)) return false;
        best = &hub->shelves[slot][hub->shelf_count[slot]++];
        *best = (VvShelf){0, bottom, tall};
    }
    *x = best->x;
    *y = best->y;
    best->x += w;
    return true;
}

bool vv_atlas_place(VvHub *hub, unsigned slot, unsigned w, unsigned h, unsigned *x, unsigned *y) {
    VvTexture *t = &hub->textures[slot];
    w += 2 * PAD;
    h += 2 * PAD;
    if (w > VV_ATLAS_MAX || h > VV_ATLAS_MAX) return false;
    if (!t->pixels && !resize(hub, slot, VV_ATLAS_MIN)) return false;
    while (!shelve(hub, slot, w, h, x, y)) {
        t = &hub->textures[slot];
        /* Filling up soon after a reset means the page needs the room, and later that most of it is stale. */
        const bool crowded = hub->frame - hub->cleared < CROWDED;
        if (!crowded || t->width >= VV_ATLAS_MAX || !resize(hub, slot, t->width * 2)) {
            hub->atlas_full = true;
            return false;
        }
    }
    *x += PAD;
    *y += PAD;
    return true;
}

void vv_atlas_write(VvHub *hub, unsigned slot, unsigned x, unsigned y, unsigned w, unsigned h,
                    const uint8_t *pixels, size_t stride) {
    VvTexture *t = &hub->textures[slot];
    const size_t n = t->channels, row = (size_t)t->width * n;
    t->revision = ++hub->revision;
    for (unsigned i = 0; i < h + 2; ++i) {
        const unsigned source = i == 0 ? 0 : i > h ? h - 1 : i - 1;
        const uint8_t *from = pixels + source * stride;
        uint8_t *to = t->pixels + (y + i - 1) * row + (x - 1) * n;
        if (slot == VV_MASKS) {
            to[0] = to[w + 1] = 0;
            if (i == 0 || i > h) memset(to, 0, w + 2);
            else memcpy(to + 1, from, w);
        } else {
            memcpy(to, from, n);
            memcpy(to + n, from, w * n);
            memcpy(to + (w + 1) * n, from + (w - 1) * n, n);
        }
        t->rows[y + i - 1] = t->revision;
    }
}

unsigned vv_texture_rows(const VvTexture *t, uint64_t revision, unsigned *first) {
    *first = 0;
    if (!t->pixels || t->revision <= revision) return 0;
    if (!t->rows) return t->height;
    unsigned y = 0, end = t->height;
    while (y < end && t->rows[y] <= revision) y++;
    while (end > y && t->rows[end - 1] <= revision) end--;
    *first = y;
    return end - y;
}

void vv_texture_sent(VvHub *hub, unsigned slot) {
    if (hub->keep_pixels || slot < VV_FIRST_IMAGE) return;
    free(hub->textures[slot].pixels);
    hub->textures[slot].pixels = NULL;
}

VvSprite *vv_sprite(VvHub *hub, VividKey key, bool *fresh) {
    *fresh = false;
    unsigned mask = hub->sprite_capacity - 1, i = (unsigned)vv_mix(key) & mask;
    if (hub->sprite_capacity) {
        for (; hub->sprites[i].key; i = (i + 1) & mask)
            if (hub->sprites[i].key == key) return &hub->sprites[i];
    }
    /* Shapes that change all the time and cover nothing never fill the atlas, but they add up. */
    if (hub->sprite_count >= VV_MAX_SPRITES) { hub->atlas_full = true; return NULL; }
    if ((hub->sprite_count + 1) * 2 > hub->sprite_capacity) {
        const unsigned capacity = hub->sprite_capacity ? hub->sprite_capacity * 2 : 256;
        VvSprite *sprites = calloc(capacity, sizeof(*sprites));
        if (!sprites) return NULL;
        for (unsigned old = 0; old < hub->sprite_capacity; ++old) {
            if (!hub->sprites[old].key) continue;
            unsigned at = (unsigned)vv_mix(hub->sprites[old].key) & (capacity - 1);
            while (sprites[at].key) at = (at + 1) & (capacity - 1);
            sprites[at] = hub->sprites[old];
        }
        free(hub->sprites);
        hub->sprites = sprites;
        hub->epoch++;
        hub->sprite_capacity = capacity;
        mask = capacity - 1;
        i = (unsigned)vv_mix(key) & mask;
        while (sprites[i].key) i = (i + 1) & mask;
    }
    hub->sprite_count++;
    hub->sprites[i] = (VvSprite){.key = key};
    *fresh = true;
    return &hub->sprites[i];
}

const VvSprite *vv_glyph(Vivid *ui, unsigned font, uint32_t glyph, unsigned quarter) {
    VvHub *hub = ui->hub;
    bool fresh;
    const VividKey key = ((uint64_t)font + 1) << 36 | (uint64_t)glyph << 2 | quarter;
    VvSprite *s = vv_sprite(hub, key, &fresh);
    if (!s) { ui->overflow = true; return NULL; }
    if (s->ready) return s;
    VvBitmap b = {0};
    s->ready = true;
    if (!vv_font_raster(hub->fonts, font, glyph, quarter, &b) || b.width <= 0 || b.height <= 0) return s;
    unsigned x, y;
    const unsigned slot = b.color ? VV_COLORS : VV_MASKS, w = (unsigned)b.width, h = (unsigned)b.height;
    if (!vv_atlas_place(hub, slot, w, h, &x, &y)) { s->ready = false; ui->overflow = true; return s; }
    vv_atlas_write(hub, slot, x, y, w, h, b.pixels, (size_t)w * (b.color ? 4 : 1));
    *s = (VvSprite){.key = key, .uv = {(float)x, (float)y, (float)w, (float)h}, .x = b.x, .y = b.y,
                    .width = b.width, .height = b.height, .color = b.color, .ready = true};
    return s;
}

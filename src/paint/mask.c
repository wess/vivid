#include "path.h"

/* A sprite with a size but no place is drawn in tiles. A negative size can't be drawn. */
enum { WHOLE = VV_ATLAS_MAX / 2, TILE = 510, FURTHEST = 1 << 24, FULL = 1 };
static const VividKey shapes = UINT64_C(1) << 63;

static bool outline(const VividPath *path, const VvMask *s, VvOutline *out) {
    if (!(s->width > 0)) return vv_flatten(path, s->scale, out);
    VvOutline lines = {0}, cut = {0};
    bool ok = vv_flatten(path, s->scale, &lines);
    const bool dashed = ok && s->count && vv_dash(&lines, s->dashes, s->count, s->offset, &cut);
    if (ok && s->round > 0) vv_stroke_outline(&lines, s->width, out);
    else
        ok = ok && vv_stroke(dashed ? &cut : &lines, (VvPen){s->width, s->miter, (VvCap)s->cap,
            (VvJoin)s->join}, out);
    free(lines.points);
    free(cut.points);
    return ok;
}

static bool store(VvHub *hub, VvSprite *s, const uint8_t *mask, size_t stride) {
    const unsigned w = (unsigned)s->width, h = (unsigned)s->height;
    unsigned x, y;
    if (!vv_atlas_place(hub, VV_MASKS, w, h, &x, &y)) return false;
    vv_atlas_write(hub, VV_MASKS, x, y, w, h, mask, stride);
    s->uv = (VividRect){(float)x, (float)y, (float)w, (float)h};
    return true;
}

static uint8_t *cover(const VvOutline *lines, const VvMask *s, int left, int top, int w, int h) {
    uint8_t *mask = malloc((size_t)w * (size_t)h);
    int64_t work = INT64_MAX;
    if (mask && vv_coverage_within(lines, s->even_odd > 0 && s->width <= 0, false, s->x - (float)left,
            s->y - (float)top, (unsigned)w, (unsigned)h, mask, &work)) return mask;
    free(mask);
    return NULL;
}

static bool measure(const VvOutline *lines, const VvMask *s, VvSprite *sprite) {
    VividRect box;
    if (!vv_outline_bounds(lines, &box)) return true;
    const float left = floorf(box.x + s->x), top = floorf(box.y + s->y);
    const float right = ceilf(box.x + box.w + s->x), bottom = ceilf(box.y + box.h + s->y);
    if (!(left >= -FURTHEST) || !(top >= -FURTHEST) || !(right <= FURTHEST) || !(bottom <= FURTHEST))
        return false;
    if (right - left < 1 || bottom - top < 1) return true;
    sprite->x = (int)left;
    sprite->y = (int)top;
    sprite->width = (int)(right - left);
    sprite->height = (int)(bottom - top);
    return true;
}

static bool large(const VvSprite *s) { return s->width > WHOLE || s->height > WHOLE; }

static void render(VvHub *hub, const VividPath *path, const VvMask *s, VvSprite *sprite) {
    VvOutline lines = {0};
    *sprite = (VvSprite){.key = sprite->key, .ready = true};
    if (!outline(path, s, &lines) || !measure(&lines, s, sprite)) {
        sprite->width = -1;
    } else if (sprite->width && !large(sprite)) {
        uint8_t *mask = cover(&lines, s, sprite->x, sprite->y, sprite->width, sprite->height);
        sprite->ready = mask && store(hub, sprite, mask, (size_t)sprite->width);
        free(mask);
    }
    free(lines.points);
}

static VvSprite tile_at(const VvSprite *shape, int column, int row) {
    const int at[] = {column, row}, x = column * TILE, y = row * TILE;
    const int w = shape->width - x, h = shape->height - y;
    return (VvSprite){.key = vv_hash(shape->key, at, sizeof(at)) | shapes, .x = shape->x + x,
        .y = shape->y + y, .width = w < TILE ? w : TILE, .height = h < TILE ? h : TILE};
}

static bool full(VvHub *hub, VividRect *uv) {
    bool fresh;
    VvSprite *s = vv_sprite(hub, shapes | FULL, &fresh);
    if (!s) return false;
    if (!s->ready) {
        uint8_t mask[16];
        memset(mask, 255, sizeof(mask));
        s->width = s->height = 4;
        s->ready = store(hub, s, mask, 4);
    }
    *uv = (VividRect){s->uv.x + 1, s->uv.y + 1, 2, 2};
    return s->ready;
}

static bool plain(const VvSprite *tile, const uint8_t *mask, size_t stride, uint8_t value) {
    for (int y = 0; y < tile->height; ++y, mask += stride)
        if (*mask != value || memcmp(mask, mask + 1, (size_t)tile->width - 1)) return false;
    return true;
}

static void keep(VvHub *hub, VvSprite tile, const uint8_t *mask, size_t stride) {
    if (plain(&tile, mask, stride, 0)) { tile.ready = true; tile.width = 0; }
    else if (plain(&tile, mask, stride, 255)) tile.ready = full(hub, &tile.uv);
    else tile.ready = store(hub, &tile, mask, stride);
    bool fresh;
    VvSprite *s = vv_sprite(hub, tile.key, &fresh);
    if (s) *s = tile;
}

static bool ready(VvHub *hub, const VvSprite *shape, int column, int row) {
    bool fresh;
    const VvSprite *s = vv_sprite(hub, tile_at(shape, column, row).key, &fresh);
    return s && s->ready;
}

static void band(VvHub *hub, const VvSprite *shape, const VividPath *path, const VvMask *s, VvOutline *lines,
                 int row, int first, int last) {
    while (first < last && ready(hub, shape, first, row)) first++;
    while (first < last && ready(hub, shape, last - 1, row)) last--;
    if (first == last) return;
    if (!lines->count && !outline(path, s, lines)) { lines->count = 0; return; }
    const VvSprite from = tile_at(shape, first, row), to = tile_at(shape, last - 1, row);
    const int w = to.x + to.width - from.x;
    uint8_t *mask = cover(lines, s, from.x, from.y, w, from.height);
    for (int i = first; mask && i < last; ++i)
        if (!ready(hub, shape, i, row))
            keep(hub, tile_at(shape, i, row), mask + (size_t)(i - first) * TILE, (size_t)w);
    free(mask);
}

static void stamp(Vivid *ui, const VvSprite *s, float x, float y, const VvStamp *look) {
    VvInstance in = {
        .rect = {(x + (float)s->x) / ui->scale, (y + (float)s->y) / ui->scale,
                 (float)s->width / ui->scale, (float)s->height / ui->scale},
        .clip = vv_paint_clip(ui), .uv = {s->uv.x, s->uv.y, s->uv.w, s->uv.h},
        .params = {0, VV_KIND_MASK, 0, 0}, .fill = look->fill, .gradient = look->end};
    if (look->brush) vv_brush(&in, look->brush, look->area);
    vv_instance(ui, in, 0);
}

typedef struct { int first, last; } Range;

static Range within(float from, float to, int size) {
    const float most = (float)((size + TILE - 1) / TILE);
    return (Range){(int)vv_clamp(floorf(from / TILE), 0, most), (int)vv_clamp(ceilf(to / TILE), 0, most)};
}

static void tiles(Vivid *ui, const VividPath *path, const VvMask *s, VvSprite shape, float x,
                  float y, const VvStamp *look) {
    const VividRect clip = vv_paint_clip(ui);
    if (!(clip.w > 0) || !(clip.h > 0)) return;
    const float left = clip.x * ui->scale - x - (float)shape.x, top = clip.y * ui->scale - y - (float)shape.y;
    const Range across = within(left, left + clip.w * ui->scale, shape.width);
    const Range down = within(top, top + clip.h * ui->scale, shape.height);
    VvOutline lines = {0};
    for (int row = down.first; row < down.last; ++row) {
        band(ui->hub, &shape, path, s, &lines, row, across.first, across.last);
        for (int i = across.first; i < across.last; ++i) {
            bool fresh;
            const VvSprite *tile = vv_sprite(ui->hub, tile_at(&shape, i, row).key, &fresh);
            if (!tile || !tile->ready) ui->overflow = true;
            else if (tile->width) stamp(ui, tile, x, y, look);
        }
    }
    free(lines.points);
}

void vv_mask_draw(Vivid *ui, const VividPath *path, VividPoint at, const VvMask *s, VvStamp look) {
    const float x = floorf(at.x * ui->scale), y = floorf(at.y * ui->scale);
    bool fresh;
    VvSprite *sprite = vv_sprite(ui->hub, vv_hash(vv_path_hash(path), s, sizeof(*s)) | shapes, &fresh);
    if (sprite && !sprite->ready) render(ui->hub, path, s, sprite);
    if (!sprite || !sprite->ready || sprite->width < 0) ui->overflow = true;
    else if (large(sprite)) tiles(ui, path, s, *sprite, x, y, &look);
    else if (sprite->width) stamp(ui, sprite, x, y, &look);
}

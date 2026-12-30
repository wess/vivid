#include "../temp.h"
#include "../../src/kit/surface/surface.h"

static uint32_t seed;
static unsigned roll(unsigned limit) {
    seed ^= seed << 13; seed ^= seed >> 17; seed ^= seed << 5;
    return seed % limit;
}

static void view(Vivid *ui, const void *state) {
    (void)state;
    VV_NODE(ui, VV_ROOT, .width = 40, .height = 30, .fill = {1, 0, 0, 1}, .radius = 9);
}

static const uint8_t gif[] = {
    'G', 'I', 'F', '8', '9', 'a', 2, 0, 2, 0, 0x80, 0, 0, 255, 0, 0, 0, 0, 255,
    0x21, 0xff, 11, 'N', 'E', 'T', 'S', 'C', 'A', 'P', 'E', '2', '.', '0', 3, 1, 0, 0, 0,
    0x21, 0xf9, 4, 0, 10, 0, 0, 0, 0x2c, 0, 0, 0, 0, 2, 0, 2, 0, 0, 2, 2, 0x84, 0x51, 0,
    0x21, 0xf9, 4, 0, 10, 0, 0, 0, 0x2c, 0, 0, 0, 0, 2, 0, 2, 0, 0, 2, 2, 0x8c, 0x53, 0, 0x3b};
static const uint8_t webp[] = {'R', 'I', 'F', 'F', 30, 0, 0, 0, 'W', 'E', 'B', 'P', 'V', 'P', '8', 'X', 10, 0,
    0, 0, 2, 0, 0, 0, 9, 0, 0, 9, 0, 0, 'A', 'N', 'I', 'M', 6, 0, 0, 0, 0, 0, 0, 0, 0, 0};
static const uint8_t bmp[] = {'B', 'M', 70, 0, 0, 0, 0, 0, 0, 0, 54, 0, 0, 0, 40, 0, 0, 0, 2, 0, 0, 0, 2, 0,
    0, 0, 1, 0, 24, 0, 0, 0, 0, 0, 16, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 255, 0,
    255, 0, 0, 0, 255, 0, 0, 9, 9, 9, 0, 0};

static size_t damage(uint8_t *to, const uint8_t *from, size_t bytes) {
    static const uint8_t edges[] = {0, 1, 0x7f, 0x80, 0xff, 0xfe, 0x20, 0x40};
    size_t n = roll(4) ? bytes : 1 + roll((unsigned)bytes);
    memcpy(to, from, n);
    for (unsigned i = roll(8); i--;) {
        const unsigned at = roll((unsigned)(roll(3) && n > 64 ? 64 : n));
        to[at] = roll(2) ? edges[roll(sizeof(edges))] : (uint8_t)roll(256);
    }
    return n;
}

int main(int count, char **arguments) {
    const unsigned rounds = count > 1 ? (unsigned)strtoul(arguments[1], NULL, 10) : 20000;
    seed = count > 2 ? (uint32_t)strtoul(arguments[2], NULL, 10) | 1 : 0x1234567;
    Vivid *ui = vivid_create(&(VividApp){.view = view}, NULL);
    vivid_frame(ui, 64, 48, 1, 0);
    char folder[256], path[300];
    if (!temp_folder(folder, sizeof(folder))) return 1;
    snprintf(path, sizeof(path), "%s/picture.png", folder);
    static uint8_t png[65536];
    if (!vivid_png(ui, path)) return 1;
    FILE *file = fopen(path, "rb");
    const size_t size = file ? fread(png, 1, sizeof(png), file) : 0;
    if (file) fclose(file);
    remove(path);
    rmdir(folder);
    const struct { const uint8_t *data; size_t bytes; } files[] = {{png, size}, {gif, sizeof(gif)},
        {webp, sizeof(webp)}, {bmp, sizeof(bmp)}};
    unsigned shown = 0, moving = 0;
    for (unsigned i = 0; i < rounds; ++i) {
        const unsigned kind = roll(4);
        uint8_t *data = malloc(files[kind].bytes);
        const size_t bytes = i < 4 ? files[i].bytes : damage(data, files[kind].data, files[kind].bytes);
        if (i < 4) { free(data); data = malloc(bytes); memcpy(data, files[i].data, bytes); }
        else data = realloc(data, bytes);
        const VividKey key = vivid_key("image");
        const VividImage image = vivid_picture_data(ui, key, data, bytes);
        shown += image.index != 0;
        VvSource source[2] = {{.ticket = vv_parcel_send(data, bytes)}};
        VvLoaded *loaded = vv_picture_load(source);
        moving += loaded && loaded->film.frames;
        vv_picture_free(loaded);
        free(data);
        if (!(i % 16)) vivid_frame(ui, 64, 48, 1, i);
        vivid_image_drop(ui, key);
    }
    vivid_destroy(ui);
    printf("image: %u rounds, %u shown, %u moving\n", rounds, shown, moving);
    return shown && moving ? 0 : 1;
}

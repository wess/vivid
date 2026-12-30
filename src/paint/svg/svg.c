#include "svg.h"

static uint8_t *render(VvHub *hub, const char *svg, size_t bytes, unsigned w, unsigned h, bool *colored) {
    int64_t work = VV_SVG_WORK;
    size_t memory = VV_SVG_MEMORY;
    VvSvgDoc doc = {.text = svg, .bytes = bytes, .memory = &memory, .work = &work};
    VvLayer canvas = {.box = {0, 0, (int)w, (int)h}};
    VvScratch scratch = {0};
    struct VvLetterBook *book = NULL;
    VvSvg c = {.hub = hub, .book = &book, .doc = &doc, .to = &canvas, .scratch = &scratch};
    if (vv_svg_parse(&doc) && (canvas.pixels = calloc((size_t)w * h, 4)))
        vv_svg_draw(&c, VV_IDENTITY, (float)w, (float)h);
    vv_scratch_free(&scratch);
    vv_letter_book_free(book);
    vv_svg_free(&doc);
    *colored = c.colored;
    return (uint8_t *)canvas.pixels;
}

VividImage vivid_svg(Vivid *ui, VividKey key, const char *svg, size_t bytes, unsigned w, unsigned h) {
    if (!ui || !key) return (VividImage){0};
    const VividKey own = vivid_subkey(key, "svg"), sized = vivid_indexkey(own, (uint64_t)w << 32 | h);
    const VividImage cached = vivid_image(ui, sized, 0, 0, NULL, 0);
    if (cached.index || !svg || !bytes || bytes > INT32_MAX || !w || !h || w > 2046 || h > 2046)
        return cached;
    if (vv_image_failed(ui, own)) return cached;
    VividImage image = {0};
    bool colored = false;
    uint8_t *pixels = render(ui->hub, svg, bytes, w, h, &colored);
    if (!pixels) {
        vv_image_fail(ui, own);
        vv_image_group(ui, own, key);
        return image;
    }
    if (colored) image = vv_image_adopt(ui, sized, w, h, pixels);
    else {
        for (size_t i = 0; i < (size_t)w * h; ++i) pixels[i] = pixels[i * 4 + 3];
        image = vv_mask_image(ui, sized, w, h, pixels);
        free(pixels);
    }
    vv_image_group(ui, sized, key);
    return image;
}

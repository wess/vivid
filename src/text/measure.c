#include "../paint/path.h"

bool vivid_font_exists(Vivid *ui, const char *family) {
    return ui && family && *family && (vv_font_system(family) || vv_font_known(ui->hub->fonts, family));
}

VividFontMetrics vivid_font_metrics(Vivid *ui, const VividText *t) {
    enum { SIZE = 64 };
    if (!ui || !t) return (VividFontMetrics){0};
    const float by = (t->size > 0 ? t->size : 14) / SIZE;
    const unsigned font = vv_font_open(ui->hub->fonts, &(VvWish){t->font, t->features,
        t->weight ? t->weight : 400, t->italic, SIZE});
    VvFontMetrics m;
    VvFontDetail d;
    vv_font_metrics(ui->hub->fonts, font, &m);
    vv_font_detail(ui->hub->fonts, font, &d);
    return (VividFontMetrics){m.ascent * by, m.descent * by, d.gap * by, m.xheight * by, d.cap * by,
                              m.underline * by, d.strike * by, m.thickness * by};
}

static bool glyph(VvFonts *fonts, const VvGlyph *g, VividPath *path, VividRect *out) {
    vivid_path_clear(path);
    if (vv_font_outline(fonts, g->font, g->glyph, path))
        return path->verb_count > 1 && vv_path_bounds(path, out);
    VvBitmap b;
    if (!vv_font_raster(fonts, g->font, g->glyph, 0, &b) || b.width <= 0) return false;
    *out = (VividRect){(float)b.x, (float)b.y, (float)b.width, (float)b.height};
    return true;
}

VividRect vivid_text_ink(Vivid *ui, const VividText *text) {
    VividRect all = {0}, box;
    VividPath *path = ui && text ? vivid_path() : NULL;
    if (!path) return all;
    const VvArenaMark mark = vv_mark(&ui->arena);
    const VvText *t = vv_text(ui, text);
    const VvShape *s = t && t->paragraphs ? t->shapes[0] : NULL;
    float pen = 0, right = 0, bottom = 0;
    bool any = false;
    for (unsigned i = 0; s && i < s->count; ++i) {
        const VvGlyph *g = &s->glyphs[i];
        if (glyph(ui->hub->fonts, g, path, &box)) {
            const float x = pen + g->x + box.x, y = box.y - g->y;
            all.x = any ? fminf(all.x, x) : x;
            all.y = any ? fminf(all.y, y) : y;
            right = any ? fmaxf(right, x + box.w) : x + box.w;
            bottom = any ? fmaxf(bottom, y + box.h) : y + box.h;
            any = true;
        }
        pen += g->advance;
    }
    vv_rewind(&ui->arena, mark);
    vivid_path_free(path);
    return any ? (VividRect){all.x / ui->scale, all.y / ui->scale, (right - all.x) / ui->scale,
        (bottom - all.y) / ui->scale} : all;
}

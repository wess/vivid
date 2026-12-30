#include "check.h"
#include "../src/paint/path.h"

static void view(Vivid *ui, const void *state) { (void)ui; (void)state; }

static float width(Vivid *ui, const char *text, const char *font, const char *features, unsigned weight) {
    return vivid_measure(ui, &(VividText){.text = text, .size = 40, .font = font, .features = features,
        .weight = weight}, 0).w;
}

static unsigned glyphs(Vivid *ui, const char *text, const char *font, const char *features) {
    const VvText *t = vv_text(ui, &(VividText){.text = text, .size = 40, .font = font,
        .features = features, .weight = 400});
    return t->shapes[0]->count;
}

static void parsing(void) {
    VvFeature f[VV_FEATURES];
    CHECK(vv_font_features("tnum, -calt cv02=3 +ss01", f) == 4);
    CHECK(f[0].tag == 0x746e756d && f[0].value == 1 && f[1].value == 0 && f[2].value == 3 && f[3].value == 1);
    CHECK(!vv_font_features(NULL, f) && !vv_font_features("", f) &&
        !vv_font_features("abc abcde liga= liga=x liga=123456789 -", f));
    CHECK(vv_font_features("aaaa aaaa aaaa aaaa aaaa aaaa aaaa aaaa aaaa aaaa aaaa aaaa aaaa aaaa aaaa aaaa aaaa aaaa",
        f) == VV_FEATURES);
    VvFamily n[VV_FAMILIES];
    CHECK(vv_font_families(" 'Fira Code' ,, \"Menlo\",serif", n) == 3 && !strcmp(n[0].name, "Fira Code") &&
        !strcmp(n[1].name, "Menlo") && !strcmp(n[2].name, "serif"));
    CHECK(!vv_font_families(NULL, n) && !vv_font_families(" , '' ", n) &&
        vv_font_families("a,b,c,d,e,f,g,h,i,j", n) == VV_FAMILIES);
    char large[400];
    memset(large, 'x', sizeof(large) - 1);
    large[sizeof(large) - 1] = 0;
    CHECK(!vv_font_families(large, n));
}

static void lists(Vivid *ui) {
    const char *const text = "Hamburg 0123";
    const float mono = width(ui, text, VV_MONO, NULL, 400), sans = width(ui, text, NULL, NULL, 400);
    CHECK(mono > 0 && sans > 0 && mono != sans);
    CHECK(width(ui, text, "No Such Font, monospace", NULL, 400) == mono);
    CHECK(width(ui, text, "monospace, No Such Font", NULL, 400) == mono &&
        width(ui, text, "monospace, serif", NULL, 400) == mono);
    CHECK(width(ui, text, "No Such Font", NULL, 400) == sans &&
        width(ui, text, "system-ui", NULL, 400) == sans);
    CHECK(!vivid_font_exists(ui, "No Such Font") && !vivid_font_exists(ui, "") &&
        vivid_font_exists(ui, VV_MONO) && vivid_font_exists(ui, VV_SANS));
}

static void features(Vivid *ui) {
    static const char *const fonts[] = {"Times New Roman", "Hoefler Text", "DejaVu Sans",
        "Calibri", "Gabriola"};
    unsigned seen = 0;
    for (unsigned i = 0; i < 5; ++i) {
        if (!vivid_font_exists(ui, fonts[i]) || glyphs(ui, "fi", fonts[i], NULL) != 1) continue;
        seen++;
        CHECK(glyphs(ui, "fi", fonts[i], "-liga") == 2 && glyphs(ui, "fi", fonts[i], "liga=1") == 1);
    }
    if (!seen) printf("font: no font with a ligature here\n");
    const float kerned = width(ui, "AVAVAV", "Times New Roman, DejaVu Sans", NULL, 400);
    CHECK(width(ui, "AVAVAV", "Times New Roman, DejaVu Sans", "-kern", 400) >= kerned);
}

static void measures(Vivid *ui) {
    const VividText text = {.text = "x", .size = 100, .weight = 400};
    const VividFontMetrics m = vivid_font_metrics(ui, &text);
    CHECK(m.ascent > 60 && m.ascent < 140 && m.descent > 10 && m.descent < 60 && m.cap > m.xheight &&
        m.xheight > 35 && m.ascent > m.cap);
    CHECK(m.strike > 10 && m.strike < m.xheight && m.underline > 0 && m.thickness > 1 &&
        m.thickness < 15 && m.gap >= 0);
    const VividRect x = vivid_text_ink(ui, &text),
        space = vivid_text_ink(ui, &(VividText){.text = "  ", .size = 100});
    CHECK(fabsf(-x.y - m.xheight) < 6 && fabsf(x.h - m.xheight) < 6 && x.w > 30 && x.w < 80 && space.w == 0);
    const VividRect two = vivid_text_ink(ui, &(VividText){.text = "xx", .size = 100});
    CHECK(two.w > x.w * 1.8f && two.h == x.h);
}

static void outlines(Vivid *ui) {
    VvFonts *f = ui->hub->fonts;
    VividPath *path = vivid_path();
    const char *const text = "Agj&8.";
    const VvText *t = vv_text(ui, &(VividText){.text = text, .size = 100, .weight = 400});
    const VvShape *s = t->shapes[0];
    CHECK(s->count == 6);
    for (unsigned i = 0; i < s->count; ++i) {
        VividRect box = {0};
        VvBitmap b = {0};
        vivid_path_clear(path);
        CHECK(vv_font_outline(f, s->glyphs[i].font, s->glyphs[i].glyph, path) && vv_path_bounds(path, &box));
        CHECK(vv_font_raster(f, s->glyphs[i].font, s->glyphs[i].glyph, 0, &b) && !b.color);
        CHECK(fabsf(box.x - (float)b.x) < 3 && fabsf(box.y - (float)b.y) < 3);
        CHECK(fabsf(box.w - (float)b.width) < 4 && fabsf(box.h - (float)b.height) < 4);
    }
    CHECK(!vv_font_outline(f, 60000, 1, path));
    vivid_path_clear(path);
    const VvText *blank = vv_text(ui, &(VividText){.text = " ", .size = 100, .weight = 400});
    CHECK(vv_font_outline(f, blank->shapes[0]->glyphs[0].font, blank->shapes[0]->glyphs[0].glyph, path) &&
        !path->verb_count);
    vivid_path_free(path);
}

static bool load(Vivid *ui, const char *name) {
    FILE *file = fopen(name, "rb");
    if (!file) return false;
    static uint8_t data[1 << 21];
    const size_t n = fread(data, 1, sizeof(data), file);
    fclose(file);
    return n < sizeof(data) && vivid_font(ui, data, n);
}

static void weights(Vivid *ui) {
    static const char *const files[][3] = {
        {"/System/Library/Fonts/Supplemental/Georgia.ttf",
        "/System/Library/Fonts/Supplemental/Georgia Bold.ttf", "Georgia"},
        {"/usr/share/fonts/truetype/dejavu/DejaVuSerif.ttf",
        "/usr/share/fonts/truetype/dejavu/DejaVuSerif-Bold.ttf", "DejaVu Serif"},
        {"C:\\windows\\Fonts\\georgia.ttf", "C:\\windows\\Fonts\\georgiab.ttf", "Georgia"},
    };
    for (unsigned i = 0; i < 3; ++i) {
        const float light = width(ui, "Weight", files[i][2], NULL, 400),
            heavy = width(ui, "Weight", files[i][2], NULL, 700);
        Vivid *other = vivid_create(&(VividApp){.title = "Weights", .view = view}, NULL);
        if (load(other, files[i][1]) && load(other, files[i][0])) {
            CHECK(heavy > light && width(other, "Weight", files[i][2], NULL, 400) == light);
            CHECK(width(other, "Weight", files[i][2], NULL, 700) == heavy);
        }
        vivid_destroy(other);
    }
}

int main(void) {
    parsing();
    Vivid *ui = vivid_create(&(VividApp){.title = "Fonts", .view = view}, NULL);
    vivid_frame(ui, 100, 100, 1, 0);
    lists(ui);
    features(ui);
    measures(ui);
    outlines(ui);
    weights(ui);
    vivid_destroy(ui);
    return REPORT("Font");
}

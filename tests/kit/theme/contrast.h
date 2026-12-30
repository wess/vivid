static unsigned cell(VividColor ink, VividColor fill, VividColor behind) {
    fill = vivid_mix(behind, vivid_alpha(fill, 1), fill.a);
    const float ratio = vivid_contrast(ink, fill);
    CHECK(ratio >= 1 && ratio <= 21.01f);
    printf(" %5.2f%c", (double)ratio, ratio < 4.5f ? '*' : ' ');
    return ratio < 4.5f;
}

static void contrast(void) {
    static const char *const heads[] = {"text", "on box", "dimmed", "on box", "primary", "success",
        "warning", "danger", "info"};
    static const float tones[] = {VV_TONE_PRIMARY, VV_TONE_SUCCESS, VV_TONE_WARNING,
        VV_TONE_DANGER, VV_TONE_INFO};
    VividThemes *all = vivid_themes(true);
    unsigned low = 0;
    printf("Contrast of text and of filled buttons. * is below 4.5\n%-15s", "");
    for (unsigned i = 0; i < 9; ++i) printf(" %-6s", heads[i]);
    printf("\n");
    for (size_t i = 0; i < vivid_themes_count(all); ++i) {
        const VividTheme *t = vivid_themes_at(all, i);
        printf("%-15s", t->id);
        low += cell(t->text, t->body, t->body) + cell(t->text, t->surface, t->body);
        low += cell(t->dimmed, t->body, t->body) + cell(t->dimmed, t->surface, t->body);
        for (unsigned k = 0; k < 5; ++k) {
            const VvSurface s = vv_surface(t, VV_TONE(tones[k]), VV_FILLED);
            CHECK(vivid_contrast(s.ink, s.fill) >= 4.5f);
            low += cell(s.ink, s.fill, t->body);
        }
        printf("\n");
        CHECK(vivid_contrast(t->text, t->body) >= 4);
    }
    for (size_t i = 0; i < 2; ++i) {
        const VividTheme *t = vivid_themes_at(all, i);
        CHECK(vivid_contrast(t->dimmed, t->body) >= 4.5f && vivid_contrast(t->dimmed, t->surface) >= 4.5f);
        printf("Filled in %s:", t->id);
        for (unsigned hue = 0; hue < VV_HUES; ++hue) {
            const VvSurface s = vv_surface(t, VV_TONE(hue), VV_FILLED);
            CHECK(vivid_contrast(s.ink, s.fill) >= 4.5f);
            printf(" %s", vv_hue_names[hue]);
            low += cell(s.ink, s.fill, t->body);
        }
        printf("\n");
    }
    printf("%u pairs are below 4.5\n", low);
    vivid_themes_free(all);
}

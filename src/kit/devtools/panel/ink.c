#include "../devtools.h"

static VividColor legible(const VvInk *ink, VividColor color, VividColor strong) {
    const VividColor grounds[] = {ink->chrome, ink->content,
        vivid_mix(ink->content, vivid_alpha(ink->hover, 1), ink->hover.a),
        vivid_mix(ink->content, color, 0.1f)};
    for (unsigned step = 0; step < 10; ++step) {
        const VividColor at = vivid_mix(color, strong, step * 0.1f);
        bool enough = true;
        for (unsigned i = 0; enough && i < 4; ++i) enough = vivid_contrast(at, grounds[i]) >= 4.55f;
        if (enough) return at;
    }
    return strong;
}

static VividColor behind(VividColor fill, VividColor text) {
    const VividColor away = vivid_contrast(text, VV_COLOR(0x000000)) > vivid_contrast(text,
        VV_COLOR(0xffffff)) ? VV_COLOR(0x000000) : VV_COLOR(0xffffff);
    for (unsigned step = 0; step < 10; ++step) {
        const VividColor at = vivid_mix(fill, away, step * 0.05f);
        if (vivid_contrast(text, at) >= 4.55f) return at;
    }
    return vivid_mix(fill, away, 0.5f);
}

void vv_dev_ink(VvInk *out, const Vivid *ui) {
    const VividTheme *t = vivid_theme(ui);
    const bool dark = t->dark;
    const unsigned word = dark ? 4 : 7, box = dark ? 8 : 2;
    const VividColor plain = dark ? t->palette[VV_HUE_DARK][8] : t->body;
    *out = (VvInk){
        .theme = t, .chrome = dark ? t->palette[VV_HUE_DARK][7] : t->palette[VV_HUE_GRAY][1],
        .active = dark ? t->palette[VV_HUE_DARK][5] : t->body, .content = plain,
        .stripe = dark ? t->palette[VV_HUE_DARK][7] : t->palette[VV_HUE_GRAY][0], .hover = t->hover,
        .selected = t->primary, .on_selected = vv_readable(t->primary), .text = t->text, .dim = t->dimmed,
        .line = t->border, .accent = vv_surface(t, t->primary, VV_SUBTLE).ink,
        .tag = t->palette[VV_HUE_VIOLET][dark ? 3 : 7], .attribute = t->palette[VV_HUE_ORANGE][dark ? 4 : 9],
        .value = t->palette[VV_HUE_BLUE][word], .property = t->palette[VV_HUE_TEAL][dark ? 4 : 8],
        .margin = t->palette[VV_HUE_ORANGE][box], .border = t->palette[VV_HUE_YELLOW][box],
        .padding = t->palette[VV_HUE_GREEN][box], .inner = t->palette[VV_HUE_BLUE][box],
        .success = t->palette[VV_HUE_GREEN][dark ? 4 : 8], .warning = t->palette[VV_HUE_YELLOW][dark ? 4 : 9],
        .danger = t->palette[VV_HUE_RED][dark ? 4 : 8], .info = t->palette[VV_HUE_CYAN][dark ? 4 : 8],
    };    out->selected = behind(out->selected, out->on_selected);
    out->text = legible(out, out->text, vv_readable(out->content));
    VividColor *const words[] = {&out->dim, &out->accent, &out->tag, &out->attribute, &out->value,
        &out->property, &out->success, &out->warning, &out->danger, &out->info};
    for (unsigned i = 0; i < sizeof(words) / sizeof(*words); ++i)
        *words[i] = legible(out, *words[i], out->text);
}

#include "../kit.h"

static const VividColor clear = {0, 0, 0, 0};

static bool named(VividColor c, unsigned *hue) {
    if (c.a >= 0) return false;
    *hue = (unsigned)vv_clamp(c.r, 0, VV_TONE_DIMMED);
    return true;
}

static VividColor semantic(const VividTheme *t, unsigned tone) {
    switch (tone) {
        case VV_TONE_SUCCESS: return t->success;
        case VV_TONE_WARNING: return t->warning;
        case VV_TONE_DANGER: return t->danger;
        case VV_TONE_INFO: return t->info;
        case VV_TONE_TEXT: return t->text;
        case VV_TONE_DIMMED: return t->dimmed;
        default: return t->primary;
    }
}

VividColor vv_solid(const VividTheme *t, VividColor color) {
    unsigned hue;
    if (vv_unset(color)) return t->primary;
    if (!named(color, &hue)) return color;
    return hue < VV_HUES ? t->palette[hue][t->shade] : semantic(t, hue);
}

VividColor vv_soft(const VividTheme *t, VividColor color) {
    unsigned hue;
    if (named(color, &hue) && hue < VV_HUES)
        return t->dark ? vivid_alpha(t->palette[hue][5], 0.2f) : t->palette[hue][0];
    return vivid_alpha(vv_solid(t, color), t->dark ? 0.22f : 0.12f);
}

VividColor vv_readable(VividColor c) {
    const float light = vv_luminance(c);
    return light > 0.179f * 2 ? (VividColor){0, 0, 0, 1} : (VividColor){1, 1, 1, 1};
}

static const VividColor *shades(const VividTheme *t, VividColor color) {
    static const uint8_t hues[] = {[VV_TONE_SUCCESS - VV_HUES] = VV_HUE_GREEN,
        [VV_TONE_WARNING - VV_HUES] = VV_HUE_YELLOW, [VV_TONE_DANGER - VV_HUES] = VV_HUE_RED,
        [VV_TONE_INFO - VV_HUES] = VV_HUE_CYAN};
    unsigned hue = t->hue;
    if (named(color, &hue) && hue < VV_HUES) return t->palette[hue];
    if (hue == VV_TONE_TEXT || hue == VV_TONE_DIMMED) return NULL;
    if (hue == VV_TONE_SUCCESS || hue == VV_TONE_WARNING || hue == VV_TONE_DANGER || hue == VV_TONE_INFO)
        hue = hues[hue - VV_HUES];
    else hue = t->hue;
    const VividColor solid = vv_solid(t, color);
    return memcmp(&solid, &t->palette[hue][t->shade], sizeof(solid)) ? NULL : t->palette[hue];
}

static unsigned reach(const VividColor *ramp, unsigned at, bool darker,
                      const VividColor *grounds, unsigned count) {
    for (unsigned i = at;; i = darker ? i + 1 : i - 1) {
        const VividColor c = vv_legible(ramp[i], grounds, count);
        if (!memcmp(&c, &ramp[i], sizeof(c)) || i == (darker ? 9 : 0)) return i;
    }
}

VividColor vv_ink(const VividTheme *t, VividColor color) {
    const VividColor grounds[] = {t->body, t->surface, t->hover}, *ramp = shades(t, color);
    return vv_legible(ramp ? ramp[reach(ramp, t->dark ? 4 : 6, !t->dark, grounds, 3)] : vv_solid(t, color),
        grounds, 3);
}

static VvSurface family(const VividTheme *t, const VividColor *ramp, VividVariant variant) {
    const bool dark = t->dark;
    const VividColor plain[] = {t->body, t->surface, t->hover}, white = {1, 1, 1, 1};
    if (variant == VV_LIGHT)
        return dark ? (VvSurface){vivid_alpha(ramp[5], 0.2f), vivid_alpha(ramp[5], 0.3f), ramp[2], clear} :
                      (VvSurface){ramp[0], ramp[1], ramp[8], clear};
    if (variant == VV_WHITE)
        return (VvSurface){white, t->palette[VV_HUE_GRAY][0],
            ramp[reach(ramp, t->shade, true, &white, 1)], clear};
    if (variant == VV_OUTLINE || variant == VV_SUBTLE || variant == VV_TRANSPARENT) {
        const VividColor accent = ramp[reach(ramp, dark ? 4 : 6, !dark, plain, 3)];
        const float tint = variant == VV_TRANSPARENT ? 0 : dark && variant == VV_SUBTLE ? 0.15f : 0.08f;
        return (VvSurface){clear, tint ? vivid_alpha(accent, tint) : clear, accent,
            variant == VV_OUTLINE ? accent : clear};
    }
    const VividColor ink = vv_readable(ramp[t->shade]);
    const unsigned at = ink.r > 0 ? reach(ramp, t->shade, true, &ink, 1) : t->shade;
    return (VvSurface){ramp[at], at < 9 ? ramp[at + 1] : vivid_mix(ramp[9], (VividColor){0, 0, 0, 1}, 0.15f),
        ink, clear};
}

static VvSurface fixed(const VividTheme *t, VividColor c, VividVariant variant) {
    const bool dark = t->dark;
    switch (variant) {
        case VV_LIGHT:
            return (VvSurface){vivid_alpha(c, dark ? 0.2f : 0.12f),
                vivid_alpha(c, dark ? 0.28f : 0.2f), c, clear};
        case VV_OUTLINE: return (VvSurface){clear, vivid_alpha(c, 0.08f), c, c};
        case VV_SUBTLE: return (VvSurface){clear, vivid_alpha(c, dark ? 0.15f : 0.08f), c, clear};
        case VV_TRANSPARENT: return (VvSurface){clear, clear, c, clear};
        case VV_WHITE: return (VvSurface){{1, 1, 1, 1}, t->palette[VV_HUE_GRAY][0], c, clear};
        default: {
            const VividColor to = dark ? (VividColor){1, 1, 1, c.a} : (VividColor){0, 0, 0, c.a};
            return (VvSurface){c, vivid_mix(c, to, 0.12f), vv_readable(c), clear};
        }
    }
}

static VvSurface chosen(const VividTheme *t, VividColor color, VividVariant variant) {
    if (variant == VV_NEUTRAL) return (VvSurface){t->surface, t->hover, t->text, t->border};
    const VividColor *ramp = shades(t, color);
    return ramp ? family(t, ramp, variant) : fixed(t, vv_solid(t, color), variant);
}

VvSurface vv_surface(const VividTheme *t, VividColor color, VividVariant variant) {
    return vv_legible_surface(t, chosen(t, color, variant));
}

VividVariantColors vivid_variant(const Vivid *ui, VividVariant variant, VividColor color) {
    return vv_surface(vivid_theme(ui), color, variant);
}

VividColor vivid_tone(const Vivid *ui, VividColor color) {
    return color.a < 0 ? vv_solid(vivid_theme(ui), color) : color;
}

VividColor vivid_shade(const Vivid *ui, VividHue hue, unsigned step) {
    const VividTheme *t = vivid_theme(ui);
    if ((unsigned)hue >= VV_HUES) return semantic(t, (unsigned)hue);
    return t->palette[hue][step < 9 ? step : 9];
}

static float scaled(const float steps[5], VividScale step, VividScale fallback) {
    return step == VV_SCALE_NONE ? 0 : steps[vv_step(step, fallback)];
}

float vv_space(const VividTheme *t, VividScale step, VividScale fallback) {
    return scaled(t->spacing, step, fallback);
}

float vv_letters(const VividTheme *t, VividScale step, VividScale fallback) {
    return scaled(t->text_size, step, fallback);
}

float vv_corner(const VividTheme *t, VividScale step) {
    if (step == VV_SCALE_AUTO) step = t->corners;
    return step == VV_SCALE_FULL ? 9999 : scaled(t->radius, step, VV_SM);
}

float vv_square(VividScale step, VividScale fallback) {
    static const float sides[] = {18, 22, 28, 34, 44};
    return sides[vv_step(step, fallback)];
}

#include "options.h"
#include "../tree/tree.h"
#include "../../theme/theme.h"

static int by_type(const void *type, const void *entry) {
    return strcmp(type, ((const VvOptions *)entry)->type);
}

const VvOptions *vv_dev_options_find(const char *type) {
    return type ? bsearch(type, vv_dev_options, vv_dev_option_count, sizeof(*vv_dev_options), by_type) : NULL;
}

static const char *spelled(const VvWords *words, int value) {
    return value > 0 && (size_t)value < words->count ? words->items[value] : NULL;
}

static bool number(char out[VV_OPTION_ROOM], double value) {
    char text[VV_DECIMAL];
    if (value == 0) return false;
    snprintf(out, VV_OPTION_ROOM, "%s", isfinite(value) ? vv_dev_short(text, value) :
        isnan(value) ? "nan" : "infinity");
    return true;
}

static bool whole(char out[VV_OPTION_ROOM], int64_t value) {
    snprintf(out, VV_OPTION_ROOM, "%lld", (long long)value);
    return value != 0;
}

static bool positive(char out[VV_OPTION_ROOM], uint64_t value) {
    snprintf(out, VV_OPTION_ROOM, "%llu", (unsigned long long)value);
    return value != 0;
}

static bool words(char out[VV_OPTION_ROOM], const char *text) {
    if (!text || !*text) return false;
    VvPack p = {.base = out};
    vv_dev_pack_text(&p, text, VV_OPTION_ROOM - 4);
    return true;
}

static const char *tone(float at) {
    static const char *const tones[] = {"primary", "success", "warning", "danger", "info", "text", "dimmed"};
    const unsigned hue = (unsigned)vv_clamp(at, 0, VV_TONE_DIMMED);
    if (hue < VV_HUES) return vv_hue_names[hue];
    return hue >= VV_TONE_PRIMARY ? tones[hue - VV_TONE_PRIMARY] : NULL;
}

static bool color(char out[VV_OPTION_ROOM], VividColor c) {
    return c.a < 0 ? words(out, tone(c.r)) : vv_dev_color(out, c);
}

bool vv_dev_option_read(const VvOption *o, const void *options, char out[VV_OPTION_ROOM]) {
    const void *at = (const char *)options + o->at;
    switch (o->kind) {
        case VV_OPTION_FLAG: return words(out, *(const bool *)at ? "true" : NULL);
        case VV_OPTION_WORD: {
            int value;
            memcpy(&value, at, sizeof(value));
            const char *word = spelled(&vv_dev_words_of[o->words], value);
            return word ? words(out, word) : whole(out, value);
        }
        case VV_OPTION_COLOR: return color(out, *(const VividColor *)at);
        case VV_OPTION_TEXT: return words(out, *(const char *const *)at);
        case VV_OPTION_FLOAT: return number(out, (double)*(const float *)at);
        case VV_OPTION_DOUBLE: return number(out, *(const double *)at);
        case VV_OPTION_INT: return whole(out, *(const int *)at);
        case VV_OPTION_UNSIGNED: return positive(out, *(const unsigned *)at);
        case VV_OPTION_SIZE: return positive(out, *(const size_t *)at);
        case VV_OPTION_INT64: return whole(out, *(const int64_t *)at);
        case VV_OPTION_UINT64: return positive(out, *(const uint64_t *)at);
    }
    return false;
}

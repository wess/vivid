#include "theme.h"

const VvThemeColor vv_theme_colors[VV_THEME_COLORS] = {
    {"primary", offsetof(VividTheme, primary)}, {"body", offsetof(VividTheme, body)},
    {"surface", offsetof(VividTheme, surface)}, {"surfacehover", offsetof(VividTheme, hover)},
    {"text", offsetof(VividTheme, text)}, {"dimmed", offsetof(VividTheme, dimmed)},
    {"border", offsetof(VividTheme, border)}, {"selection", offsetof(VividTheme, selection)},
    {"success", offsetof(VividTheme, success)}, {"warning", offsetof(VividTheme, warning)},
    {"danger", offsetof(VividTheme, danger)}, {"info", offsetof(VividTheme, info)},
};

const char *const vv_hue_names[VV_HUES] = {
    "dark", "gray", "red", "pink", "grape", "violet", "indigo", "blue", "cyan", "teal", "green",
    "lime", "yellow", "orange",
};

const char *const vv_scale_names[VV_SCALE_FULL + 1] = {"", "xs", "sm", "md", "lg", "xl", "none", "full"};

void vv_title_case(const char *id, char *out, size_t room) {
    size_t used = 0;
    bool start = true;
    if (!room) return;
    for (; *id && used + 1 < room; ++id) {
        const bool gap = *id == ' ' || *id == '-' || *id == '_';
        if (gap) { start = used > 0; continue; }
        if (start && used && used + 2 < room) out[used++] = ' ';
        out[used++] = start && *id >= 'a' && *id <= 'z' ? (char)(*id - 32) : *id;
        start = false;
    }
    out[used] = 0;
}

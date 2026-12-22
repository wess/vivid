#include "palette.h"

static void nav(Vivid *ui, VividId parent, const char *label, const char *key, unsigned action,
                bool selected) {
    VV_NODE(ui, parent, .text = label, .role = VV_BUTTON, .key = key, .action = action,
        .width = VV_FILL, .height = 35, .padding = 10, .radius = 7, .font_size = 13, .bold = selected,
        .ink = selected ? SAGE : MUTED,
        .fill = selected ? VV_COLOR(0x2b4140) : vivid_hovered(ui, key) ? PANEL : SURFACE);
}

static void brand(Vivid *ui, VividId parent) {
    VividId mark = VV_NODE(ui, parent, .width = 30, .height = 30, .radius = 7,
        .fill = SAGE, .gradient = VV_COLOR(0x55a18d), .use_gradient = true, .flow = VV_OVERLAY);
    VV_NODE(ui, mark, .absolute = true, .x = 7, .y = 9, .width = 4, .height = 13,
            .radius = 2, .fill = FIELD);
    VV_NODE(ui, mark, .absolute = true, .x = 13, .y = 13, .width = 4, .height = 9,
            .radius = 2, .fill = FIELD);
    VV_NODE(ui, mark, .absolute = true, .x = 19, .y = 7, .width = 4, .height = 15,
            .radius = 2, .fill = FIELD);
    LABEL(ui, parent, "Vivid", 17, LIGHT, .bold = true, .width = VV_FILL);
}

void kitchen_view(Vivid *ui, const void *state) {
    const Kitchen *m = state;
    const bool sidebar = vivid_width(ui) >= 900, wide = vivid_width(ui) >= 670;
    const VividId app = VV_NODE(ui, VV_ROOT, .width = VV_FILL, .height = VV_FILL, .fill = BG);
    const VividId header = VV_NODE(ui, app, .width = VV_FILL, .height = 57, .flow = VV_ROW,
        .align = VV_CENTER, .padding = 16, .gap = 10, .fill = TOP_BG, .border = 1, .outline = LINE);
    brand(ui, header);
    LABEL(ui, header, vivid_backend(), 12, SAGE, .bold = true);
    const VividId body = VV_NODE(ui, app, .width = VV_FILL, .height = VV_FILL, .flow = VV_ROW);
    if (sidebar) {
        const VividId rail = VV_NODE(ui, body, .width = 172, .height = VV_FILL, .padding = 13,
            .gap = 8, .fill = SURFACE, .border = 1, .outline = LINE);
        nav(ui, rail, "Overview", "overview", TOP, m->section == 0);
        nav(ui, rail, "Controls", "controls", CONTROLS, m->section == 1);
        nav(ui, rail, "Keyboard", "keyboard", DETAILS, m->section == 2);
    }
    const VividId viewport = VV_NODE(ui, body, .width = VV_FILL, .height = VV_FILL, .padding = 22,
        .gap = 13, .role = VV_SCROLL, .key = "content", .label = "KitchenSink gallery",
        .scroll = m->scroll, .action = SCROLL, .clip = true, .align = VV_STRETCH);
    kitchen_hero(ui, viewport, m);
    LABEL(ui, viewport, "Controls", 21, LIGHT, .bold = true, .width = VV_FILL);
    kitchen_controls(ui, viewport, m, wide);
    kitchen_details(ui, viewport, m);
}

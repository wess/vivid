#include "palette.h"

#include <math.h>
#include <stdio.h>

static void motion(Vivid *ui, VividId parent, const Kitchen *m) {
    VividId row = VV_NODE(ui, parent, .width = VV_FILL, .height = 29, .flow = VV_ROW, .align = VV_CENTER);
    LABEL(ui, row, "Spring motion", 14, LIGHT, .width = VV_FILL, .bold = true);
    const float t = vivid_spring(ui, vivid_key("motiontrack"), m->motion ? 1 : 0, 0.25f);
    VividId toggle = VV_NODE(ui, row, .key = "motion", .label = "Spring motion", .action = MOTION,
        .role = VV_TOGGLE, .width = 42, .height = 24, .radius = 12, .clip = true,
        .checked = m->motion, .fill = m->motion ? SAGE : LINE);
    VV_NODE(ui, toggle, .absolute = true, .x = 3 + 18 * t, .y = 3,
            .width = 18, .height = 18, .radius = 9, .fill = FIELD);
}

static void slider(Vivid *ui, VividId parent, const Kitchen *m) {
    char display[32];
    snprintf(display, sizeof(display), "%u%%", (unsigned)roundf(m->density * 100));
    VividId line = VV_NODE(ui, parent, .width = VV_FILL, .height = 19, .flow = VV_ROW);
    LABEL(ui, line, "Particle density", 13, MUTED, .width = VV_FILL);
    LABEL(ui, line, display, 13, SAGE, .width = 38, .bold = true);
    const float value = m->motion ? vivid_spring(ui, vivid_key("densitytrack"), m->density, 0.16f) :
                                    m->density;
    const VividId knob = VV_NODE(ui, parent, .key = "density", .label = "Particle density",
        .role = VV_SLIDER, .action = DENSITY, .width = VV_FILL, .height = 20, .value = m->density,
        .radius = 7, .fill = FIELD, .align = VV_STRETCH, .justify = VV_CENTER, .clip = true);
    VV_NODE(ui, knob, .width = 1, .width_fraction = value, .height = 8, .radius = 4, .fill = SAGE);
    VV_NODE(ui, knob, .absolute = true, .x_fraction = value, .y = 3,
        .width = 14, .height = 14, .radius = 7, .fill = LIGHT);
}

static void name_field(Vivid *ui, VividId parent, const Kitchen *m) {
    LABEL(ui, parent, "Scene name", 14, LIGHT, .width = VV_FILL, .bold = true);
    VV_NODE(ui, parent, .text = m->name, .caret_bytes = m->cursor, .role = VV_TEXTBOX, .key = "name", .label = "Scene name",
        .action = NAME, .width = VV_FILL, .height = 36, .padding = 9, .radius = 7,
        .border = 1, .outline = LINE, .fill = FIELD, .ink = LIGHT, .font_size = 14);
}

void kitchen_controls(Vivid *ui, VividId parent, const Kitchen *m, bool wide) {
    const VividId cards = VV_NODE(ui, parent, .width = VV_FILL, .flow = VV_GRID, .gap = 12,
                                 .columns = wide ? 2 : 1);
    VividId a = CARD(ui, cards, .height = 132);
    motion(ui, a, m);
    slider(ui, a, m);
    VividId b = CARD(ui, cards, .height = 132);
    name_field(ui, b, m);
    const char *modes[] = {"Palette  ·  Juniper", "Palette  ·  Dusk", "Palette  ·  Ember"};
    VV_NODE(ui, b, .text = modes[m->mode], .role = VV_BUTTON, .key = "palette", .action = MODE,
        .width = VV_FILL, .height = 28, .padding = 7, .radius = 6, .fill = SURFACE,
        .ink = SAGE, .font_size = 12);
}

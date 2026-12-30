#include "palette.h"
#include <math.h>
#include <stdio.h>

void kitchen_details(Vivid *ui, VividId parent, const Kitchen *m) {
    const VividId card = CARD(ui, parent, .height = 176);
    const VividId heading = VV_NODE(ui, card, .width = VV_FILL, .height = 25, .flow = VV_ROW,
                                   .align = VV_CENTER, .gap = 8);
    LABEL(ui, heading, "Scene preview", 15, LIGHT, .bold = true, .width = VV_FILL);
    VV_NODE(ui, heading, .text = m->stress ? "Stop stress" : "Stress test", .role = VV_BUTTON,
        .key = "stress", .action = STRESS, .width = 91, .height = 25, .padding = 6,
        .radius = 6, .fill = FIELD, .border = 1, .outline = LINE, .ink = MUTED, .font_size = 12);
    const VividId plot = VV_NODE(ui, card, .width = VV_FILL, .height = 88, .radius = 7, .clip = true,
                                .fill = FIELD, .flow = VV_ROW, .gap = 3, .padding = 7, .align = VV_ALIGN_END);
    const VividColor palette[] = {SAGE, VV_COLOR(0xb4adf4), PEACH};
    float peak = vivid_spring(ui, vivid_key("peak"), m->density, m->motion ? 0.22f : 0);
    const unsigned count = vivid_width(ui) >= 740 ? 40 : 26;
    for (unsigned i = 0; i < count; ++i) {
        float wave = 0.54f + 0.28f * sinf((float)i * 0.32f + (float)(m->runs % 10)) +
                     0.14f * cosf((float)i * 0.69f);
        VV_NODE(ui, plot, .width = VV_FILL, .height = 5 + 64 * wave * peak, .radius = 2,
            .fill = palette[m->mode], .gradient = VV_RGBA(0x4f8d85, 0.55f), .use_gradient = true);
    }
    if (m->stress) {
        for (unsigned i = 0; i < 1000; ++i) {
            const unsigned x = (i * 113) % 421;
            const unsigned y = (i * 53) % 70;
            VV_NODE(ui, plot, .absolute = true, .x = (float)x, .y = (float)y, .width = 2,
                .height = 2, .radius = 1, .fill = VV_RGBA(0xffffff, 0.47f));
        }
    }
    char status[96];
    snprintf(status, sizeof(status), "%u %s  /  %s  /  %s", m->runs, m->runs == 1 ? "run" : "runs",
             m->motion ? "Motion enabled" : "Motion paused", m->stress ? "1,000 particles" : vivid_backend());
    LABEL(ui, card, status, 11, MUTED, .width = VV_FILL);
    VividId notes = CARD(ui, parent, .height = 104);
    LABEL(ui, notes, "Keyboard", 15, LIGHT, .bold = true, .width = VV_FILL);
    LABEL(ui, notes,
        "Tab moves focus. Enter activates buttons.\nArrow keys adjust the slider or move the text cursor.",
        13, MUTED, .width = VV_FILL);
}

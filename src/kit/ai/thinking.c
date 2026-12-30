#include "ai.h"
#include <vivid/kit/feedback.h>

VividId vivid_thinking(Vivid *ui, VividId parent, VividThinking p) {
    const VividTheme *t = vivid_theme(ui);
    VividNode n = {.flow = VV_ROW, .align = VV_CENTER, .gap = 8};
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, p.label ? p.label : "Thinking");
    VV_PLACE(n, p);
    const VividId row = vivid_node(ui, parent, n);
    vivid_loader(ui, row, (VividLoader){.label = p.label ? p.label : "Thinking",
        .size = p.size ? p.size : VV_SM, .color = vv_or(p.color, VV_DIMMED)});
    if (p.label) {
        VividNode label = vv_line(t, p.label, vv_letters(t, p.size, VV_SM), t->dimmed);
        label.ellipsis = true;
        vivid_node(ui, row, label);
    }
    return row;
}

#include "ai.h"
#include <vivid/kit/feedback.h>

float vivid_tokenmeter_fraction(uint64_t used, uint64_t limit) {
    return limit ? (float)fmin((double)used / (double)limit, 1) : 0;
}

VividId vivid_tokenmeter(Vivid *ui, VividId parent, VividTokenMeter p) {
    const VividTheme *t = vivid_theme(ui);
    const float size = vv_letters(t, p.size, VV_XS), full = vivid_tokenmeter_fraction(p.used, p.limit);
    const VividColor color = full >= 0.9f ? VV_DANGER : full >= 0.75f ? VV_CAUTION : VV_ACCENT;
    char used[VV_COUNT_TEXT], limit[VV_COUNT_TEXT];
    VividNode n = {.gap = 3, .align = VV_STRETCH};
    if (p.key || p.id || p.tooltip) n.id = VV_KEYED(ui, parent, p, p.label ? p.label : "Tokens");
    VV_PLACE(n, p);
    const VividId box = vivid_node(ui, parent, n);
    const VividId line = VV_NODE(ui, box, .flow = VV_ROW, .align = VV_CENTER,
        .justify = VV_BETWEEN, .gap = 8);
    if (p.label) {
        VividNode label = vv_line(t, p.label, size, t->dimmed);
        label.ellipsis = true;
        vivid_node(ui, line, label);
    }
    VividNode numbers = vv_line(t, vivid_format(ui, "%s / %s", vv_count_text(used, p.used),
        vv_count_text(limit, p.limit)), size, full >= 0.75f ? vv_ink(t, color) : t->dimmed);
    numbers.rigid = true;
    vivid_node(ui, line, numbers);
    if (!p.no_bar)
        vivid_progress(ui, box, (VividProgress){.value = full * 100, .size = VV_XS, .color = color,
            .label = p.label ? p.label : "Tokens used"});
    return box;
}

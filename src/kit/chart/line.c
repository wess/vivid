#include "chart.h"

VividId vivid_linechart(Vivid *ui, VividId parent, VividLineChart p) {
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "Chart");
    VividNode box = {0};
    VV_PLACE(box, p);
    return vv_chart_make(ui, parent, box, (VvChart){
        .wire = VV_WIRE(key, p), .form = VV_LINES, .zero = p.fill, .stroke = p.stroke > 0 ? p.stroke : 2,
            .fill = p.fill ? 0.15f : 0, .dots = p.dots}, VV_PLAN(p));
}

VividId vivid_areachart(Vivid *ui, VividId parent, VividAreaChart p) {
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "Chart");
    VividNode box = {0};
    VV_PLACE(box, p);
    return vv_chart_make(ui, parent, box, (VvChart){
        .wire = VV_WIRE(key, p), .form = p.overlaid ? VV_LINES : VV_BANDS, .stacked = !p.overlaid,
            .zero = true, .stroke = p.stroke > 0 ? p.stroke : 1.5f, .fill = 0.25f}, VV_PLAN(p));
}

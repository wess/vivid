#include "chart.h"

VividId vivid_barchart(Vivid *ui, VividId parent, VividBarChart p) {
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "Chart");
    VividNode box = {0};
    VV_PLACE(box, p);
    VvPlan plan = VV_PLAN(p);
    plan.varied = p.varied;
    plan.colors = p.colors;
    plan.color_count = p.color_count;
    return vv_chart_make(ui, parent, box, (VvChart){
        .wire = VV_WIRE(key, p), .form = VV_BARS, .stacked = p.stacked,
            .space = p.space < 0 ? 0 : p.space > 0 ? fminf(p.space, 0.9f) : 0.3f,
            .thickness = p.thickness > 0 ? p.thickness : 32}, plan);
}

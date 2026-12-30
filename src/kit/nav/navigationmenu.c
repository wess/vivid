#include "../overlay/strip.h"
#include <vivid/kit/nav.h>

VividId vivid_navigationmenu(Vivid *ui, VividId parent, VividNavigationMenu p) {
    const VvMetrics m = vv_metrics(p.size);
    const VividKey key = VV_KEYED(ui, parent, p, "Navigation");
    VividNode box = {.label = "Navigation"};
    VV_PLACE(box, p);
    return vv_strip(ui, parent, box, (VvStrip){.wire = VV_WIRE(key, p), .items = p.items,
        .count = p.items ? p.count : 0, .size = p.size, .height = m.height - 4, .pad = m.pad - 8,
        .text = m.text, .gap = 4, .active = p.active, .chevrons = true});
}

#include "../devtools.h"

const char *const vv_dev_phases[VV_DEV_PHASES] = {"Stalled", "DNS", "Connect", "TLS", "Request", "Response"};

VividColor vv_dev_phase(const VvInk *ink, unsigned phase) {
    const VividColor colors[VV_DEV_PHASES] = {ink->dim, ink->info, ink->warning, ink->success,
        ink->accent, ink->tag};
    return colors[phase < VV_DEV_PHASES ? phase : 0];
}

typedef struct { float from, width; struct { float at, width; VividColor color; } parts[VV_DEV_PHASES];
    unsigned count; } Bars;

static void paint(Vivid *ui, VividRect r, void *context) {
    const Bars *b = context;
    const float h = vv_min(r.h, 9), y = r.y + (r.h - h) / 2;
    for (unsigned i = 0; i < b->count; ++i) {
        const float x = r.x + b->parts[i].at * r.w;
        vivid_draw_rect(ui, (VividRect){x, y,
            vv_min(vv_max(b->parts[i].width * r.w, 2), vv_max(r.x + r.w - x, 1)), h}, b->parts[i].color, 1);
    }
}

void vv_dev_waterfall(Vivid *ui, VividId parent, const VvPanel *p, const VividDevRequest *r,
                      double from, double to, bool lit) {
    const double span = to - from > 1e-9 ? to - from : 1;
    Bars b = {0};
    double at = r->started;
    for (unsigned i = 0; i < VV_DEV_PHASES; ++i) {
        if (r->phases[i] <= 0) continue;
        b.parts[b.count].at = (float)fmin((at - from) / span, 0.98);
        b.parts[b.count].width = (float)(r->phases[i] / span);
        b.parts[b.count++].color = lit ? p->ink.on_selected : vv_dev_phase(&p->ink, i);
        at += r->phases[i];
    }
    if (!b.count) {
        const double length = r->state == VV_DEV_PENDING && r->duration <= 0 ? to - r->started : r->duration;
        b.count = 1;
        b.parts[0].at = (float)fmin((r->started - from) / span, 0.98);
        b.parts[0].width = (float)(length / span);
        b.parts[0].color = lit ? p->ink.on_selected : r->state == VV_DEV_PENDING ? p->ink.dim : p->ink.accent;
    }
    VV_NODE(ui, parent, .width = VV_FILL, .height = VV_FLEX(1), .paint = paint,
        .paint_context = vivid_copy(ui, &b, sizeof(b)));
}

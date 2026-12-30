#include "../devtools.h"

static const double budget = 1.0 / 60;

typedef struct { VividColor good, bad, line; unsigned count; float heights[VV_DEV_FRAMES]; } Graph;

static void paint(Vivid *ui, VividRect r, void *context) {
    const Graph *g = context;
    const float step = r.w / VV_DEV_FRAMES;
    vivid_draw_dashes(ui, (VividPoint){r.x, r.y + r.h / 2},
        (VividPoint){r.x + r.w, r.y + r.h / 2}, 1, 3, g->line);
    for (unsigned i = 0; i < g->count; ++i) {
        const float h = vv_max(vv_min(g->heights[i], 1) * r.h, 1);
        const float x = r.x + r.w - (float)(g->count - i) * step;
        vivid_draw_rect(ui, (VividRect){x, r.y + r.h - h, vv_max(step - 0.5f, 0.5f), h},
            g->heights[i] > 0.5f ? g->bad : g->good, 0);
    }
}

void vv_dev_graph(Vivid *ui, VividId parent, const VvPanel *p) {
    const VvDev *dev = p->dev;
    Graph g = {.good = p->ink.success, .bad = p->ink.danger, .line = p->ink.dim, .count = dev->frame_count};
    double sum = 0, most = 0;
    unsigned nodes = 0;
    for (unsigned i = 0; i < g.count; ++i) {
        const VvFrameRecord *f = vv_dev_frame_at(dev, i);
        g.heights[i] = (float)(f->build / (budget * 2));
        sum += f->build;
        most = fmax(most, f->build);
        nodes = f->nodes;
    }
    const VividId box = VV_NODE(ui, parent, .pad = {8, 8, 8, 8}, .gap = 6, .align = VV_STRETCH, .rigid = true,
        .outline = p->ink.line, .borders = {0, 0, 1, 0});
    if (!g.count) {
        VividNode n = vv_dev_words(p,
            dev->recording ? "Waiting for a frame. Still windows don\xe2\x80\x99t draw any." :
            "Start recording to measure frames.", p->ink.dim);
        n.wrap = true;
        vivid_node(ui, box, n);
        return;
    }
    const VividId line = VV_NODE(ui, box, .flow = VV_ROW, .gap = 14, .wrap = true);
    const char *const facts[] = {vv_dev_count(ui, g.count, "frame", "frames"),
        vivid_format(ui, "Average %s", vv_dev_seconds(ui, sum / g.count)),
        vivid_format(ui, "Slowest %s", vv_dev_seconds(ui, most)), vv_dev_count(ui, nodes, "node", "nodes")};
    for (unsigned i = 0; i < 4; ++i)
        vivid_node(ui, line,
            vv_dev_words(p, facts[i], i == 2 && most > budget ? p->ink.danger : p->ink.text));
    VV_NODE(ui, box, .role = VV_IMAGE, .label = "Build time of each frame", .height = 46, .width = VV_FILL,
        .rigid = true, .fill = p->ink.stripe, .radius = 3, .paint = paint,
        .paint_context = vivid_copy(ui, &g, sizeof(g)), .clip = true);
}

#include "../internal.h"

static VividId next_node(const Vivid *ui, VividId top, VividId id) {
    if (ui->nodes[id].first && !ui->nodes[id].desc.hidden) return ui->nodes[id].first;
    while (id != top && !ui->nodes[id].next) id = ui->nodes[id].parent;
    return id == top ? 0 : ui->nodes[id].next;
}

static VividId group(const Vivid *ui, VividId top, VividId id) {
    do id = ui->nodes[id].parent; while (id && id != top && !ui->nodes[id].desc.tab_group);
    return id == top ? 0 : id;
}

static unsigned level(const Vivid *ui, VividId top, VividId id) {
    unsigned n = 0;
    while ((id = group(ui, top, id))) n++;
    return n;
}

static bool tabbable(const Vivid *ui, VividId top, VividId id) {
    if (!vv_focusable(&ui->nodes[id])) return false;
    for (; id; id = group(ui, top, id)) if (ui->nodes[id].desc.tab_index < 0) return false;
    return true;
}

static bool precedes(const Vivid *ui, VividId top, VividId a, VividId b, bool earlier) {
    unsigned x = level(ui, top, a), y = level(ui, top, b);
    const bool outer = x < y;
    for (; x > y; --x) a = group(ui, top, a);
    for (; y > x; --y) b = group(ui, top, b);
    if (a == b) return outer;
    for (VividId p = group(ui, top, a), q = group(ui, top, b); p != q; p = group(ui, top, a),
            q = group(ui, top, b)) {
        a = p;
        b = q;
    }
    const int i = ui->nodes[a].desc.tab_index, j = ui->nodes[b].desc.tab_index;
    return i < j || (i == j && earlier);
}

static bool belongs(const Vivid *ui, VividId top, VividId id, VividId scope) {
    while (id && id != scope) id = group(ui, top, id);
    return id == scope;
}

static VividId edge(const Vivid *ui, VividId top, VividId in, bool last) {
    VividId best = 0;
    for (VividId id = next_node(ui, top, top); id; id = next_node(ui, top, id))
        if (tabbable(ui, top, id) && belongs(ui, top, id, in) &&
                (!best || precedes(ui, top, best, id, true) == last))
            best = id;
    return best;
}

static VividId aside(const Vivid *ui, VividId top, VividId *from, bool backward) {
    VividId out = 0, near = 0;
    for (VividId id = *from; id; id = group(ui, top, id)) if (ui->nodes[id].desc.tab_index < 0) out = id;
    if (!out) return 0;
    const VividId scope = group(ui, top, out);
    for (VividId id = backward ? next_node(ui, top, top) : next_node(ui, top, out); id && id != out;
            id = next_node(ui, top, id)) {
        if (!tabbable(ui, top, id) || !belongs(ui, top, id, scope)) continue;
        near = id;
        if (!backward) break;
    }
    if (!near) {
        const VividId end = scope ? edge(ui, top, scope, !backward) : 0;
        *from = end ? end : scope;
        return 0;
    }
    if (near == scope) return near;
    while (group(ui, top, near) != scope) near = group(ui, top, near);
    return edge(ui, top, near, backward);
}

VividId vv_tab_step(const Vivid *ui, VividId top, VividId current, bool backward) {
    if (current == top) current = 0;
    const VividId beside = aside(ui, top, &current, backward);
    if (beside) return beside;
    VividId best = 0, wrap = 0;
    bool passed = false;
    for (VividId id = next_node(ui, top, top); id; id = next_node(ui, top, id)) {
        if (id == current) { passed = true; continue; }
        if (!tabbable(ui, top, id)) continue;
        const bool ahead = !current || precedes(ui, top, current, id, passed) != backward;
        if (ahead && (!best || precedes(ui, top, best, id, true) == backward)) best = id;
        if (!wrap || precedes(ui, top, wrap, id, true) == backward) wrap = id;
    }
    return best ? best : wrap;
}

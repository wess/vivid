#include "ai.h"
#include <vivid/kit/markdown.h>

enum { BLINK = 450 };

typedef struct { VividId first, last; float em; VividColor ink; } Caret;

static bool written(const Vivid *ui, VividId id, VividId first) {
    const VvNode *n = &ui->nodes[id];
    if (!n->text || !n->desc.text || !*n->desc.text) return false;
    for (; id >= first; id = ui->nodes[id].parent)
        if (ui->nodes[id].desc.role == VV_BUTTON || ui->nodes[id].desc.hidden) return false;
    return true;
}

static const VvNode *frame_of(const Vivid *ui, VividId id, VividId first) {
    for (id = ui->nodes[id].parent; id >= first; id = ui->nodes[id].parent)
        if (ui->nodes[id].desc.role == VV_SCROLL || ui->nodes[id].desc.clip) return &ui->nodes[id];
    return NULL;
}

VividRect vv_stream_caret(Vivid *ui, VividId first, VividId last, VividRect box, float em) {
    const float width = em * 0.5f, height = em * 1.1f;
    VividRect line = {box.x, box.y, 0, em * 1.6f};
    for (VividId id = last; id >= first && id; --id) {
        if (!written(ui, id, first)) continue;
        VvNode *n = &ui->nodes[id];
        const VividEdges pad = vv_padding(&n->desc);
        const float room = fmaxf(0, n->rect.w - pad.left - pad.right);
        vv_text_wrap(ui, n->text, n->desc.wrap ? room : -1);
        line = vv_text_caret(ui, n->text, room, strlen(n->desc.text));
        line.x += n->rect.x + pad.left + 2;
        line.y += n->rect.y + pad.top;
        const VvNode *frame = frame_of(ui, id, first);
        if (frame) line.x = vv_clamp(line.x, frame->rect.x, frame->rect.x + fmaxf(0, frame->rect.w - width));
        break;
    }
    return (VividRect){line.x, line.y + (line.h - height) / 2, width, height};
}

static void paint(Vivid *ui, VividRect box, void *context) {
    const Caret *c = context;
    const VividRect seen = vv_paint_clip(ui), r = vv_stream_caret(ui, c->first, c->last, box, c->em);
    if (r.x >= seen.x + seen.w || r.y >= seen.y + seen.h || r.x + r.w <= seen.x || r.y + r.h <= seen.y)
        return;
    if (!vivid_reduced_motion(ui)) {
        const double half = BLINK / 1000.0, turns = floor(vivid_time(ui) / half + 1e-6);
        vivid_animate_at(ui, (turns + 1) * half);
        if (fmod(turns, 2) != 0) return;
    }
    vivid_draw_rect(ui, r, c->ink, 1);
}

VividId vivid_streamingtext(Vivid *ui, VividId parent, VividStreamingText p) {
    const VividTheme *t = vivid_theme(ui);
    const float em = vv_letters(t, p.size, VV_SM);
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "Streaming text");
    VividNode n = {.id = vivid_subkey(key, "stream"), .align = VV_STRETCH};
    if (!p.no_caret && !(p.text && *p.text)) n.min_height = ceilf(em * 1.6f);
    VV_PLACE(n, p);
    const VividId box = vivid_node(ui, parent, n);
    if (box == VV_NONE) return box;
    const VividId first = vivid_markdownview(ui, box, (VividMarkdownView){.text = p.text, .id = key,
        .label = p.label, .size = p.size, .ink = p.ink, .breaks = p.breaks, .action = p.action,
        .index = p.index, .on = p.on, .context = p.context, .disabled = p.disabled});
    if (p.no_caret || first == VV_NONE) return box;
    const Caret made = {first, ui->count, em, vv_or(p.ink, t->text)};
    VV_NODE(ui, box, .absolute = true, .width = VV_FILL, .height = VV_FILL, .hit = VV_HIT_NONE,
        .paint = paint, .paint_context = vivid_copy(ui, &made, sizeof(made)));
    return box;
}

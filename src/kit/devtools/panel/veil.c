#include "../devtools.h"

enum { LAYER = 99000 };

typedef struct {
    VividRect rect, area;
    VividEdges margin, border, padding;
    const char *name, *size;
    VvInk ink;
    bool full;
} Lit;

static VividRect grow(VividRect r, VividEdges e, float by) {
    return (VividRect){r.x - e.left * by, r.y - e.top * by, vv_max(r.w + (e.left + e.right) * by, 0),
        vv_max(r.h + (e.top + e.bottom) * by, 0)};
}

static void ring(Vivid *ui, VividRect out, VividRect in, VividColor color) {
    const float below = in.y + in.h, after = in.x + in.w;
    vivid_draw_rect(ui, (VividRect){out.x, out.y, out.w, in.y - out.y}, color, 0);
    vivid_draw_rect(ui, (VividRect){out.x, below, out.w, out.y + out.h - below}, color, 0);
    vivid_draw_rect(ui, (VividRect){out.x, in.y, in.x - out.x, in.h}, color, 0);
    vivid_draw_rect(ui, (VividRect){after, in.y, out.x + out.w - after, in.h}, color, 0);
}

static void tag(Vivid *ui, const Lit *l) {
    const VividTheme *t = l->ink.theme;
    const VividText name = {.text = l->name, .size = 11, .weight = 600, .font = vv_face(t)};
    const VividText size = {.text = l->size, .size = 11, .font = vv_face(t)};
    const VividSize a = vivid_measure(ui, &name, 0), b = vivid_measure(ui, &size, 0);
    const float w = a.w + b.w + 22, h = a.h + 8;
    const float right = l->area.x + l->area.w, end = l->area.y + l->area.h;
    float y = l->rect.y + l->rect.h + 4;
    if (y + h > end) y = l->rect.y - h - 4;
    if (y < l->area.y) y = vv_max(l->area.y, vv_min(l->rect.y + 4, end - h));
    const float x = vv_max(l->area.x, vv_min(l->rect.x, right - w));
    vivid_draw_quad(ui, (VividQuad){.rect = {x, y, w, h}, .fill = t->surface, .outline = t->border,
        .border = 1, .radius = 4});
    vivid_draw_text(ui, (VividPoint){x + 8, y + 4}, &name, 0, l->ink.tag);
    vivid_draw_text(ui, (VividPoint){x + 14 + a.w, y + 4}, &size, 0, t->text);
}

static void paint(Vivid *ui, VividRect bounds, void *context) {
    const Lit *l = context;
    (void)bounds;
    vivid_draw_clip(ui, l->area);
    if (l->full) {
        const VividRect inside = grow(l->rect, l->border, -1), inner = grow(inside, l->padding, -1);
        ring(ui, grow(l->rect, l->margin, 1), l->rect, vivid_alpha(l->ink.margin, 0.55f));
        ring(ui, l->rect, inside, vivid_alpha(l->ink.border, 0.6f));
        ring(ui, inside, inner, vivid_alpha(l->ink.padding, 0.55f));
        vivid_draw_rect(ui, inner, vivid_alpha(l->ink.inner, 0.5f), 0);
        tag(ui, l);
    } else {
        vivid_draw_quad(ui, (VividQuad){.rect = l->rect, .outline = l->ink.accent,
            .border = 1.5f, .radius = 2});
    }
    vivid_draw_unclip(ui);
}

static bool picked(Vivid *ui, const VividEvent *e, void *context) {
    VvPanel *p = vv_dev_panel_find(ui, *(const uint64_t *)context);
    if (!p || !p->picking || p->target != ui) return false;
    if (e->kind == VV_HOVER && e->value <= 0) { p->over = 0; ui->dirty = true; return false; }
    if (e->kind != VV_POINTER_MOVE && e->kind != VV_POINTER_DOWN && e->kind != VV_HOVER)
        return e->kind == VV_MENU;
    if (e->kind == VV_POINTER_DOWN && e->button != VV_PRIMARY) { vv_dev_panel_pick(p, false); return true; }
    const VividPoint at = e->kind == VV_HOVER ? ui->pointer : (VividPoint){e->x, e->y};
    const VvReader reader = vv_dev_reader(p->dev, p);
    const uint32_t found = vv_dev_tree_place(&p->tree, vv_dev_tree_at(ui, at.x, at.y, &reader));
    const uint64_t element = found < p->tree.count ? p->tree.items[found].name_id : 0;
    if (e->kind == VV_POINTER_DOWN) {
        vv_dev_panel_pick(p, false);
        if (element) { vv_dev_panel_tab(p, VV_DEV_ELEMENTS); vv_dev_panel_select(p, element, true); }
        return true;
    }
    if (p->over == element) return false;
    p->over = element;
    return true;
}

static void take(Vivid *ui, VividId layer, const VvPanel *p) {
    VividRect hole;
    if (p->ui != ui || !vivid_rect(ui, p->key, &hole)) hole = (VividRect){0, ui->height, 0, 0};
    const float right = hole.x + hole.w, below = hole.y + hole.h;
    const VividRect sides[] = {{0, 0, ui->width, hole.y}, {0, below, ui->width, ui->height - below},
                               {0, hole.y, hole.x, hole.h}, {right, hole.y, ui->width - right, hole.h}};
    for (unsigned i = 0; i < 4; ++i) {
        const VividRect r = sides[i];
        if (!(r.w > 0) || !(r.h > 0)) continue;
        VV_NODE(ui, layer, .id = vivid_indexkey(p->veil, i + 1), .absolute = true, .x = r.x, .y = r.y,
            .width = r.w, .height = r.h, .cursor = VV_CURSOR_CROSSHAIR, .focusable = true,
            .tab_index = VV_KEEP_FOCUS, .no_ring = true, .label = "Select an element", .handler = picked,
            .context = vivid_copy(ui, &p->serial, sizeof(p->serial)));
    }
}

static VividRect beside(const Vivid *ui, const VvPanel *p) {
    VividRect r, all = {0, 0, ui->width, ui->height};
    if (p->ui != ui || !vivid_rect(ui, p->key, &r)) return all;
    if (r.x > 0 && r.x + r.w >= ui->width - 1) all.w = r.x;
    else if (r.y > 0 && r.y + r.h >= ui->height - 1) all.h = r.y;
    return all;
}

static bool lights(const VvPanel *p) {
    return p->tab == VV_DEV_ELEMENTS || p->tab == VV_DEV_LAYERS || p->tab == VV_DEV_AUDIT;
}

void vv_dev_panel_veil(Vivid *ui, VvPanel *p) {
    const uint64_t element = p->over ? p->over : p->aimed && lights(p) && !p->picking ? p->selected : 0;
    const uint32_t at = element ? vv_dev_tree_find(&p->tree, element) : UINT32_MAX;
    p->lit.element = 0;
    vv_dev_ink(&p->ink, ui);
    if (at == UINT32_MAX && !p->picking) return;
    const VividId box = VV_NODE(ui, VV_ROOT, .id = p->veil, .absolute = true);
    if (box == VV_NONE) return;
    const VividId layer = VV_NODE(ui, box, .layer = LAYER, .width = VV_FILL,
        .height = VV_FILL, .flow = VV_OVERLAY);
    if (layer == VV_NONE) return;
    if (at != UINT32_MAX && at) {
        const VvElement *e = &p->tree.items[at];
        p->lit.element = element;
        p->lit.rect = e->rect;
        const Lit l = {.rect = e->rect, .area = beside(ui, p), .margin = e->margin, .border = e->border,
            .padding = e->padding, .name = vivid_format(ui, "%s", e->name), .ink = p->ink,
            .full = p->over != 0, .size = vivid_format(ui, "%s \xc3\x97 %s", vv_dev_number(ui, e->rect.w, 1),
            vv_dev_number(ui, e->rect.h, 1))};
        VV_NODE(ui, layer, .absolute = true, .width = VV_FILL, .height = VV_FILL, .hit = VV_HIT_NONE,
            .paint = paint, .paint_context = vivid_copy(ui, &l, sizeof(l)));
    }
    if (p->picking) take(ui, layer, p);
}

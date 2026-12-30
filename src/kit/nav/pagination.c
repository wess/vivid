#include "pages.h"
#include "rove.h"

#include <vivid/kit/nav.h>

typedef struct { VvWire wire; VvRove rove; } Pages;

static bool go(Vivid *ui, const VividEvent *e, void *context) {
    const Pages *p = context;
    if (e->kind != VV_PRESS) return vv_rove_key(ui, &p->rove, e);
    vv_send(ui, &p->wire, (VividEvent){.kind = VV_CHANGE, .index = e->index, .value = (float)e->index});
    return true;
}

typedef struct { VividKey key; int64_t to; const char *icon, *text, *label; bool current,
    disabled, stop; } Cell;

static void cell(Vivid *ui, VividId row, const VividPagination *p, Pages *pages, Cell c) {
    static const float sides[] = {26, 32, 38, 44, 50};
    const VividTheme *t = vivid_theme(ui);
    const unsigned step = vv_step(p->size, VV_SM);
    const VvSurface s = vv_surface(t, p->color, c.current ? VV_FILLED : VV_NEUTRAL);
    const VividId id = VV_NODE(ui, row, .role = VV_BUTTON, .label = c.label ? c.label : c.text, .id = c.key,
        .index = c.to, .min_width = sides[step], .height = sides[step], .pad = {0, 6, 0, 6},
        .align = VV_CENTER, .justify = VV_CENTER, .rigid = true, .radius = vv_corner(t, p->radius),
        .border = !c.current, .outline = s.border, .checked = c.current, .fill = !c.disabled &&
        vivid_key_hovered(ui, c.key) ? s.hover : s.fill, .ring = t->primary, .handler = go, .context = pages,
        .focusable = true, .tab_index = c.stop ? 0 : -1, .disabled = c.disabled,
        .fade = c.disabled ? 0.4f : 0);
    if (c.icon) vv_icon(ui, id, c.icon, t->text_size[step] + 2, s.ink);
    else vivid_node(ui, id, vv_line(t, c.text, t->text_size[step], s.ink));
}

VividId vivid_pagination(Vivid *ui, VividId parent, VividPagination p) {
    const VividTheme *t = vivid_theme(ui);
    const VividKey key = VV_KEYED(ui, parent, p, "Pagination");
    const int64_t total = p.total < 1 ? 1 : p.total, page = p.page < 1 ? 1 : p.page > total ? total : p.page;
    int64_t numbers[VV_PAGE_CELLS];
    Cell cells[VV_PAGE_CELLS + 4];
    const size_t count = vv_pages(numbers, page, total, p.siblings ? p.siblings : 1,
        p.boundaries ? p.boundaries : 1);
    const bool first = page == 1, last = page == total;
    size_t n = 0, stop = 0;
    if (p.edges)
        cells[n++] = (Cell){.key = vivid_subkey(key, "first"), .to = 1, .icon = "chevrons-left",
            .label = "First page", .disabled = first};
    if (!p.no_arrows)
        cells[n++] = (Cell){.key = vivid_subkey(key, "back"), .to = page - 1, .icon = "chevron-left",
            .label = "Previous page", .disabled = first};
    for (size_t i = 0; i < count; ++i) {
        if (numbers[i] == page) stop = n;
        cells[n++] = (Cell){.key = numbers[i] ? vivid_indexkey(vivid_subkey(key, "page"),
            (uint64_t)numbers[i]) : 0, .to = numbers[i],
            .text = vivid_format(ui, "%lld", (long long)numbers[i]), .current = numbers[i] == page};
    }
    if (!p.no_arrows)
        cells[n++] = (Cell){.key = vivid_subkey(key, "next"), .to = last ? page : page + 1,
            .icon = "chevron-right", .label = "Next page", .disabled = last};
    if (p.edges)
        cells[n++] = (Cell){.key = vivid_subkey(key, "last"), .to = total, .icon = "chevrons-right",
            .label = "Last page", .disabled = last};
    const Pages made = {VV_WIRE(key, p), vv_rove(ui, n)};
    Pages *pages = vivid_copy(ui, &made, sizeof(made));
    VividNode box = {.role = VV_LIST, .label = "Pages", .id = key, .flow = VV_ROW, .align = VV_CENTER,
        .gap = 6, .row_gap = 6, .wrap = true};
    VV_PLACE(box, p);
    const VividId row = vivid_node(ui, parent, box);
    if (!pages || !made.rove.count) return row;
    for (size_t i = 0; i < n; ++i) {
        made.rove.keys[i] = cells[i].key;
        if (cells[i].disabled && !p.disabled && vivid_key_focused(ui, cells[i].key))
            ui->focus = cells[stop].key;
    }
    const size_t tab = vv_rove_stop(ui, &made.rove, stop);
    const float side = (float[]){26, 32, 38, 44, 50}[vv_step(p.size, VV_SM)];
    for (size_t i = 0; i < n; ++i) {
        if (!cells[i].key) {
            const VividId gap = VV_NODE(ui, row, .width = side, .height = side, .align = VV_CENTER,
                .justify = VV_CENTER, .rigid = true);
            vv_icon(ui, gap, "ellipsis", t->text_size[vv_step(p.size, VV_SM)], t->dimmed);
            continue;
        }
        cells[i].stop = i == tab;
        cells[i].disabled |= p.disabled;
        cell(ui, row, &p, pages, cells[i]);
    }
    return row;
}

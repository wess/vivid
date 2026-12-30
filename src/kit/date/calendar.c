#include "calendar.h"

typedef struct { float cell, letters; } Size;

static VividKey part(const VvCalendar *c, const char *name, size_t i) {
    return vivid_indexkey(vivid_subkey(c->wire.key, name), i);
}

static bool same(VividDate a, VividDate b) { return !vivid_date_compare(a, b); }

static bool press_day(Vivid *ui, const VividEvent *e, void *context) {
    const VvCalendar *c = context;
    VvPages *p = c->pages;
    if (e->index < 0 || e->index >= VV_CELLS) return false;
    if (e->kind == VV_HOVER) {
        const int at = (int)e->index + 1;
        if (e->value > 0) p->over = at;
        else if (p->over == at) p->over = 0;
        return c->ranged;
    }
    if (e->kind != VV_PRESS) return false;
    vv_calendar_choose(ui, c, c->days[e->index]);
    return true;
}

static bool press_page(Vivid *ui, const VividEvent *e, void *context) {
    if (e->kind == VV_PRESS) vv_calendar_pick(ui, context, (int)e->index);
    return e->kind == VV_PRESS;
}

static bool press_turn(Vivid *ui, const VividEvent *e, void *context) {
    if (e->kind == VV_PRESS) vv_calendar_turn(ui, context, (int)e->index);
    return e->kind == VV_PRESS;
}

static bool press_title(Vivid *ui, const VividEvent *e, void *context) {
    if (e->kind == VV_PRESS) vv_calendar_zoom(ui, context, 1);
    return e->kind == VV_PRESS;
}

static VividNode control(const VvCalendar *c, VividKey key, VividHandler handler, int64_t index) {
    return (VividNode){.role = VV_BUTTON, .id = key, .index = index, .handler = handler,
        .context = (void *)(uintptr_t)c, .focusable = true, .tab_index = VV_KEEP_FOCUS, .no_ring = true,
        .disabled = c->wire.disabled, .align = VV_CENTER, .justify = VV_CENTER};
}

static void header(Vivid *ui, VividId parent, const VvCalendar *c, Size s) {
    const VividTheme *t = vivid_theme(ui);
    const VvPages *p = c->pages;
    const float side = roundf(s.cell * 0.9f);
    const int from = vv_calendar_years(p->month.year);
    const char *title = p->zoom == VV_YEARS ? vivid_format(ui, "%d \u2013 %d", from, from + 11)
        : p->zoom == VV_MONTHS ? vivid_format(ui, "%d", p->month.year)
        : vivid_format(ui, "%s %d", vv_date_months[p->month.month - 1], p->month.year);
    const VividId row = VV_NODE(ui, parent, .flow = VV_ROW, .align = VV_CENTER, .gap = 2);
    VividNode n = control(c, vivid_subkey(c->wire.key, "title"), press_title, 0);
    n.label = vivid_format(ui, p->zoom == VV_DAYS ? "%s, choose a month" :
        p->zoom == VV_MONTHS ? "%s, choose a year" : "%s", title);
    n.disabled |= p->zoom == VV_YEARS;
    n.flow = VV_ROW;
    n.gap = 4;
    n.height = side;
    n.pad = VV_XY(8, 0);
    n.radius = vv_corner(t, VV_SCALE_AUTO);
    n.fill = !n.disabled && vivid_key_hovered(ui, n.id) ? t->hover : (VividColor){0};
    const VividId button = vivid_node(ui, row, n);
    VividNode words = vv_line(t, title, s.letters + 1, t->text);
    words.weight = 600;
    vivid_node(ui, button, words);
    if (p->zoom != VV_YEARS) vv_icon(ui, button, "chevron-down", s.letters, t->dimmed);
    VV_NODE(ui, row, .width = VV_FLEX(1));
    static const char *const units[] = {"month", "year", "years"};
    for (int way = -1; way <= 1; way += 2) {
        VividNode arrow = control(c, part(c, "turn", way > 0), press_turn, way);
        arrow.label = vivid_format(ui, "%s %s", way < 0 ? "Previous" : "Next", units[p->zoom]);
        arrow.disabled |= !vv_calendar_more(c, way);
        arrow.width = arrow.height = side;
        arrow.rigid = true;
        arrow.radius = vv_corner(t, VV_SCALE_AUTO);
        arrow.fade = arrow.disabled && !c->wire.disabled ? 0.65f : 0;
        arrow.fill = !arrow.disabled && vivid_key_hovered(ui, arrow.id) ? t->hover : (VividColor){0};
        vv_icon(ui, vivid_node(ui, row, arrow), way < 0 ? "chevron-left" : "chevron-right",
            s.letters + 3, t->text);
    }
}

static VividDateRange band(Vivid *ui, const VvCalendar *c) {
    VividDateRange r = c->range;
    if (!c->ranged || !vivid_date_valid(r.start)) return (VividDateRange){0};
    const int over = c->pages->over - 1;
    if (!vivid_date_valid(r.end))
        r.end = over >= 0 && over < VV_CELLS && vivid_date_valid(c->days[over]) ? c->days[over]
        : vivid_key_focused(ui, c->wire.key) && vivid_focus_visible(ui) ? c->pages->cursor : r.start;
    return vivid_date_compare(r.end, r.start) < 0 ? (VividDateRange){r.end, r.start} : r;
}

static void day(Vivid *ui, VividId row, const VvCalendar *c, Size s, VividDateRange tint, int i) {
    const VividTheme *t = vivid_theme(ui);
    const VividDate d = c->days[i];
    if (!vivid_date_valid(d)) { VV_NODE(ui, row, .width = s.cell, .height = s.cell, .rigid = true); return; }
    const bool here = d.month == c->pages->month.month, chosen = same(d, c->range.start) ||
        (c->ranged && same(d, c->range.end));
    const bool from = same(d, tint.start), to = same(d, tint.end), inside = vivid_date_valid(tint.start) &&
    !same(tint.start, tint.end)
        && vivid_date_compare(d, tint.start) >= 0 && vivid_date_compare(d, tint.end) <= 0;
    const float radius = vv_corner(t, VV_SCALE_AUTO), left = from || i % 7 == 0 ? radius : 0, right = to ||
        i % 7 == 6 ? radius : 0;
    const bool lit = !c->off[i] && !c->wire.disabled && vivid_key_hovered(ui, part(c, "day", (size_t)i));
    char text[64];
    vivid_date_format(d, "dddd, MMMM D, YYYY", text, sizeof(text));
    VividNode n = control(c, part(c, "day", (size_t)i), press_day, i);
    n.label = vivid_format(ui, "%s", text);
    n.checked = chosen;
    n.disabled |= c->off[i];
    n.width = n.height = s.cell;
    n.rigid = true;
    n.align = n.justify = VV_STRETCH;
    n.fill = inside ? vv_soft(t, t->primary) : (VividColor){0};
    n.corners = (VividCorners){left, right, right, left};
    const VividId cell = vivid_node(ui, row, n);
    const bool ringed = same(d, c->pages->cursor) && vivid_key_focused(ui, c->wire.key) &&
        vivid_focus_visible(ui);
    const bool now = same(d, c->today);
    const VividColor ink = chosen ? vv_filled(t, t->primary).ink : here ? t->text : t->dimmed;
    const VividId face = VV_NODE(ui, cell, .height = VV_FILL, .align = VV_CENTER, .justify = VV_CENTER,
        .radius = radius, .fill = chosen ? vv_filled(t, t->primary).fill : lit &&
        !inside ? t->hover : (VividColor){0}, .border = ringed ? 2 : now && !chosen ? 1 : 0,
        .outline = ringed && chosen ? t->text : t->primary);
    VividNode number = vv_line(t, vivid_format(ui, "%d", d.day), s.letters,
        vivid_alpha(ink, c->off[i] ? 0.35f : 1));
    number.weight = now || chosen ? 600 : 400;
    vivid_node(ui, face, number);
}

static void days(Vivid *ui, VividId parent, const VvCalendar *c, Size s) {
    const VividTheme *t = vivid_theme(ui);
    const VividDateRange tint = band(ui, c);
    const VividId head = VV_NODE(ui, parent, .flow = VV_ROW,
        .height = roundf(s.cell * 0.8f), .align = VV_CENTER);
    for (int i = 0; i < 7; ++i) {
        VividNode n = vv_line(t, vivid_format(ui, "%.2s", vv_date_weekdays[((int)c->first % 7 + i) % 7]),
            s.letters - 2, t->dimmed);
        n.width = s.cell;
        n.text_align = VV_TEXT_CENTER;
        vivid_node(ui, head, n);
    }
    for (int i = 0; i < VV_CELLS; i += 7) {
        const VividId row = VV_NODE(ui, parent, .flow = VV_ROW);
        for (int at = i; at < i + 7; ++at) day(ui, row, c, s, tint, at);
    }
}

static void coarse(Vivid *ui, VividId parent, const VvCalendar *c, Size s) {
    const VividTheme *t = vivid_theme(ui);
    const VvPages *p = c->pages;
    const bool years = p->zoom == VV_YEARS;
    const int from = vv_calendar_years(p->month.year);
    const VividId grid = VV_NODE(ui, parent, .flow = VV_GRID, .columns = 3, .gap = 4,
        .height = roundf(s.cell * 0.8f) + 6 * s.cell, .rows = 4, .pad = {4, 0, 0, 0});
    for (int i = 0; i < 12; ++i) {
        const int year = years ? from + i : p->month.year, month = years ? 0 : i + 1;
        const VividDate v = c->range.start;
        const bool chosen = vivid_date_valid(v) && v.year == year && (years || v.month == month);
        const bool now = c->today.year == year && (years || c->today.month == month);
        const bool ringed = p->cursor.year == year && (years || p->cursor.month == month)
            && vivid_key_focused(ui, c->wire.key) && vivid_focus_visible(ui);
        VividNode n = control(c, part(c, "page", (size_t)i), press_page, i);
        const char *text = years ? vivid_format(ui, "%d", year) : vivid_format(ui, "%.3s", vv_date_months[i]);
        n.label = years ? text : vivid_format(ui, "%s %d", vv_date_months[i], year);
        n.checked = chosen;
        n.disabled |= !vv_calendar_open(c, year, month);
        n.height = VV_FILL;
        n.radius = vv_corner(t, VV_SCALE_AUTO);
        n.fill = chosen ? vv_filled(t, t->primary).fill : !n.disabled &&
            vivid_key_hovered(ui, n.id) ? t->hover : (VividColor){0};
        n.border = ringed ? 2 : now && !chosen ? 1 : 0;
        n.outline = ringed && chosen ? t->text : t->primary;
        const VividColor ink = chosen ? vv_filled(t, t->primary).ink : t->text;
        const VividId cell = vivid_node(ui, grid, n);
        vivid_node(ui, cell,
            vv_line(t, text, s.letters, vivid_alpha(ink, n.disabled && !c->wire.disabled ? 0.35f : 1)));
    }
}

static void follow(VvCalendar *c, VividDate month) {
    VvPages *p = c->pages;
    const bool moved = !p->ready || !same(p->seen.start, c->range.start) || !same(p->seen.end, c->range.end);
    const VividDate value = c->range.start;
    if (moved && (vivid_date_valid(value) || !p->ready)) {
        VividDate at = vivid_date_valid(value) ? value : c->today;
        if (vivid_date_valid(c->min) && vivid_date_compare(at, c->min) < 0) at = c->min;
        if (vivid_date_valid(c->max) && vivid_date_compare(at, c->max) > 0) at = c->max;
        p->cursor = at;
        p->month = (VividDate){at.year, at.month, 1};
    }
    p->seen = c->range;
    p->ready = true;
    month.day = 1;
    if (c->controlled) p->month = month;
    if (p->cursor.year == p->month.year && p->cursor.month == p->month.month) return;
    const int most = vivid_month_days(p->month.year, p->month.month);
    p->cursor = (VividDate){p->month.year, p->month.month, p->cursor.day > most ? most : p->cursor.day};
}

VividId vv_calendar(Vivid *ui, VividId parent, VividCalendar p, bool always) {
    static const Size sizes[] = {{26, 12}, {30, 13}, {34, 14}, {40, 16}, {46, 18}};
    const Size s = sizes[vv_step(p.size, VV_SM)];
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : "Calendar");
    VvPages *pages = vivid_state(ui, vivid_subkey(key, "pages"), sizeof(VvPages), NULL);
    VvCalendar made = {
        .wire = VV_WIRE(key, p), .month_action = p.month_action, .pages = pages, .ranged = p.ranged,
        .always = always, .range = p.ranged ? p.range : (VividDateRange){.start = p.value}, .min = p.min,
        .max = p.max, .first = p.first, .today = vivid_date_valid(p.today) ? p.today : vivid_today(),
    };
    if (!pages) return VV_NONE;
    if (!vivid_date_valid(made.range.start)) made.range = (VividDateRange){0};
    if (!vivid_date_valid(made.range.end)) made.range.end = (VividDate){0};
    p.month.day = 1;
    made.controlled = vivid_date_valid(p.month);
    made.first = (VividWeekday)((unsigned)p.first % 7);
    follow(&made, p.month);
    const int64_t from = vivid_date_days(vv_calendar_first(pages->month, made.first));
    const int64_t low = vivid_date_days((VividDate){1, 1, 1}),
        high = vivid_date_days((VividDate){9999, 12, 31});
    const int64_t start = from == low ? low - (int64_t)((unsigned)(VV_MONDAY - (int)made.first + 7) % 7) :
        from;
    for (int i = 0; i < VV_CELLS && pages->zoom == VV_DAYS; ++i) {
        if (start + i < low || start + i > high) { made.off[i] = true; continue; }
        made.days[i] = vivid_date_from(start + i);
        made.off[i] = !vv_calendar_within(made.days[i], p.min, p.max) ||
            (p.blocked && p.blocked(made.days[i], p.blocked_context));
    }
    VvCalendar *c = vivid_copy(ui, &made, sizeof(made));
    if (!c) return VV_NONE;
    char text[64];
    vivid_date_format(pages->cursor, "dddd, MMMM D, YYYY", text, sizeof(text));
    VividNode n = {.role = VV_GROUP, .id = key,
        .label = vivid_format(ui, "%s, %s", p.label ? p.label : "Calendar", text), .width = 7 * s.cell,
        .rigid = true, .focusable = true, .no_ring = true, .disabled = p.disabled,
        .fade = p.disabled ? 0.5f : 0, .align = VV_STRETCH, .handler = vv_calendar_key, .context = c};
    VV_PLACE(n, p);
    const VividId id = vivid_node(ui, parent, n);
    header(ui, id, c, s);
    if (pages->zoom == VV_DAYS) days(ui, id, c, s);
    else coarse(ui, id, c, s);
    return id;
}

VividId vivid_calendar(Vivid *ui, VividId parent, VividCalendar p) {
    return vv_calendar(ui, parent, p, false);
}

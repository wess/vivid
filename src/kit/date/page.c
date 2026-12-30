#include "calendar.h"

static bool earlier(VividDate a, VividDate b) { return vivid_date_compare(a, b) < 0; }

bool vv_calendar_within(VividDate d, VividDate min, VividDate max) {
    if (!vivid_date_valid(d)) return false;
    return !(vivid_date_valid(min) && earlier(d, min)) && !(vivid_date_valid(max) && earlier(max, d));
}

VividDate vv_calendar_first(VividDate d, VividWeekday first) {
    d.day = 1;
    return vivid_date_add(d, -(((int)vivid_weekday(d) - (int)first % 7 + 7) % 7));
}

int vv_calendar_years(int year) { return (year - 1) / 12 * 12 + 1; }

bool vv_calendar_open(const VvCalendar *c, int year, int month) {
    const VividDate from = {year, month ? month : 1, 1}, to = {year, month ? month : 12,
        vivid_month_days(year, month ? month : 12)};
    if (!vivid_date_valid(from)) return false;
    return !(vivid_date_valid(c->min) && earlier(to, c->min)) &&
        !(vivid_date_valid(c->max) && earlier(c->max, from));
}

bool vv_calendar_more(const VvCalendar *c, int direction) {
    const VividDate m = c->pages->month;
    VividDate edge;
    if (c->pages->zoom == VV_DAYS) edge = direction < 0 ? vivid_date_add(m, -1) : vivid_date_shift(m, 1);
    else if (c->pages->zoom == VV_MONTHS)
        edge = direction < 0 ? (VividDate){m.year - 1, 12, 31} : (VividDate){m.year + 1, 1, 1};
    else {
        const int from = vv_calendar_years(m.year);
        edge = direction < 0 ? (VividDate){from - 1, 12, 31} : (VividDate){from + 12, 1, 1};
    }
    if (!vivid_date_valid(edge) || !vivid_date_compare(edge, m)) return false;
    return direction < 0 ? !vivid_date_valid(c->min) || !earlier(edge, c->min)
                         : !vivid_date_valid(c->max) || !earlier(c->max, edge);
}

static void show(Vivid *ui, const VvCalendar *c, VividDate day) {
    VvPages *p = c->pages;
    VividDate month = {day.year, day.month, 1};
    if (!vivid_date_valid(month) || !vivid_date_compare(month, p->month)) return;
    if (!c->controlled) p->month = month;
    if (c->month_action) {
        char text[VV_DATE_TEXT];
        VvWire wire = c->wire;
        wire.action = c->month_action;
        vv_date_iso((VividDateRange){.start = month}, text);
        vv_send(ui, &wire, (VividEvent){.kind = VV_CHANGE, .text = text, .data = &month});
    }
}

static void go(Vivid *ui, const VvCalendar *c, VividDate day) {
    if (vivid_date_valid(c->min) && earlier(day, c->min)) day = c->min;
    if (vivid_date_valid(c->max) && earlier(c->max, day)) day = c->max;
    c->pages->cursor = day;
    show(ui, c, day);
}

void vv_calendar_turn(Vivid *ui, const VvCalendar *c, int direction) {
    static const int months[] = {1, 12, 144};
    if (!vv_calendar_more(c, direction)) return;
    const VividDate to = vivid_date_shift(c->pages->cursor, (int64_t)direction * months[c->pages->zoom]);
    go(ui, c, to);
}

void vv_calendar_zoom(Vivid *ui, const VvCalendar *c, int by) {
    const int to = (int)c->pages->zoom + by;
    (void)ui;
    if (to >= VV_DAYS && to <= VV_YEARS) c->pages->zoom = (VvZoom)to;
}

void vv_calendar_pick(Vivid *ui, const VvCalendar *c, int position) {
    VividDate to = c->pages->cursor;
    const bool years = c->pages->zoom == VV_YEARS;
    if (years) to.year = vv_calendar_years(c->pages->month.year) + position;
    else to.month = position + 1;
    if (position < 0 || position > 11 || !vv_calendar_open(c, to.year, years ? 0 : to.month)) return;
    const int days = vivid_month_days(to.year, to.month);
    if (to.day > days) to.day = days;
    c->pages->zoom = years ? VV_MONTHS : VV_DAYS;
    go(ui, c, to);
}

void vv_calendar_choose(Vivid *ui, const VvCalendar *c, VividDate day) {
    VividDateRange next = {.start = day};
    int at = 0;
    while (at < VV_CELLS && vivid_date_compare(c->days[at], day)) at++;
    if (at == VV_CELLS || c->off[at] || !vivid_date_valid(day)) return;
    if (c->ranged && vivid_date_valid(c->range.start) && !vivid_date_valid(c->range.end)) {
        const bool swap = earlier(day, c->range.start);
        next = swap ? (VividDateRange){day, c->range.start} : (VividDateRange){c->range.start, day};
    }
    const bool same = !vivid_date_compare(next.start, c->range.start) &&
        !vivid_date_compare(next.end, c->range.end);
    go(ui, c, day);
    if (same && !c->always) return;
    c->pages->seen = next;
    char text[VV_DATE_TEXT];
    vv_date_iso(next, text);
    vv_send(ui, &c->wire, (VividEvent){.kind = VV_CHANGE, .text = text, .data = &next});
}

static bool coarse(Vivid *ui, const VvCalendar *c, VividKeyboardKey key) {
    const int unit = c->pages->zoom == VV_YEARS ? 12 : 1;
    const VividDate at = c->pages->cursor;
    int by;
    switch (key) {
        case VV_LEFT: by = -1; break;
        case VV_RIGHT: by = 1; break;
        case VV_UP: by = -3; break;
        case VV_DOWN: by = 3; break;
        case VV_ENTER: case VV_SPACE:
            vv_calendar_pick(ui, c, c->pages->zoom == VV_YEARS ? at.year -
                vv_calendar_years(at.year) : at.month - 1);
            return true;
        default: return false;
    }
    go(ui, c, vivid_date_shift(at, by * unit));
    return true;
}

bool vv_calendar_key(Vivid *ui, const VividEvent *e, void *context) {
    const VvCalendar *c = context;
    const VividDate at = c->pages->cursor;
    const int weekday = ((int)vivid_weekday(at) - (int)c->first % 7 + 7) % 7;
    if (e->kind != VV_KEY_DOWN) return false;
    if (e->modifiers & (VV_CONTROL | VV_ALT)) {
        if (e->keyboard != VV_UP && e->keyboard != VV_DOWN) return false;
        vv_calendar_zoom(ui, c, e->keyboard == VV_UP ? 1 : -1);
        return true;
    }
    if (e->modifiers & VV_SUPER) return false;
    if (e->keyboard == VV_PAGE_UP || e->keyboard == VV_PAGE_DOWN) {
        const int way = e->keyboard == VV_PAGE_UP ? -1 : 1;
        if (c->pages->zoom == VV_DAYS && e->modifiers & VV_SHIFT) go(ui, c, vivid_date_shift(at, way * 12));
        else vv_calendar_turn(ui, c, way);
        return true;
    }
    if (c->pages->zoom != VV_DAYS) {
        if (e->keyboard != VV_ESCAPE) return coarse(ui, c, e->keyboard);
        c->pages->zoom = VV_DAYS;
        return true;
    }
    switch (e->keyboard) {
        case VV_LEFT: go(ui, c, vivid_date_add(at, -1)); return true;
        case VV_RIGHT: go(ui, c, vivid_date_add(at, 1)); return true;
        case VV_UP: go(ui, c, vivid_date_add(at, -7)); return true;
        case VV_DOWN: go(ui, c, vivid_date_add(at, 7)); return true;
        case VV_HOME: go(ui, c, vivid_date_add(at, -weekday)); return true;
        case VV_END: go(ui, c, vivid_date_add(at, 6 - weekday)); return true;
        case VV_ENTER: case VV_SPACE: vv_calendar_choose(ui, c, at); return true;
        default: return false;
    }
}

#include "field.h"

typedef enum { HOUR, MINUTE, SECOND, HALF } Part;
typedef struct { int column; } Spot;
typedef struct {
    VvWire wire;
    VvDrop *drop;
    Spot *spot;
    VividTime time;
    bool any, hours24, seconds;
    int step, second_step;
    Part parts[4];
    int columns;
} Clock;
enum { ROW = 28, TALL = 7 * ROW, WIDE = 52 };

static int rows(const Clock *c, Part part) {
    if (part == HOUR) return c->hours24 ? 24 : 12;
    if (part == HALF) return 2;
    const int step = part == MINUTE ? c->step : c->second_step;
    return (59 + step) / step;
}

static int place(const Clock *c, Part part) {
    const VividTime t = c->time;
    if (part == HOUR) return c->hours24 ? t.hour : t.hour % 12;
    if (part == HALF) return t.hour / 12;
    const int step = part == MINUTE ? c->step : c->second_step, at = part == MINUTE ? t.minute : t.second;
    return at % step ? -1 : at / step;
}

static VividTime with(const Clock *c, Part part, int row) {
    VividTime t = c->time;
    if (part == HOUR) t.hour = c->hours24 ? row : row + t.hour / 12 * 12;
    else if (part == HALF) t.hour = t.hour % 12 + row * 12;
    else if (part == MINUTE) t.minute = row * c->step;
    else t.second = row * c->second_step;
    return t;
}

static void send(Vivid *ui, const Clock *c, const VividTime *next) {
    char text[16] = "";
    if (!next && !c->any) return;
    if (next && c->any && !memcmp(next, &c->time, sizeof(*next))) return;
    VividTime copy = next ? *next : (VividTime){0};
    vivid_time_format(copy, true, true, text, next ? sizeof(text) : 0);
    vv_send(ui, &c->wire, (VividEvent){.kind = VV_CHANGE, .text = text, .data = next ? &copy : NULL});
}

static VvEntered commit(Vivid *ui, const void *context, const char *text) {
    const Clock *c = context;
    VividTime t;
    if (!text[strspn(text, " \t")]) { send(ui, c, NULL); return VV_TYPED_OK; }
    if (!vivid_time_parse(text, &t)) return VV_TYPED_ODD;
    send(ui, c, &t);
    return VV_TYPED_OK;
}

static VividKey column_key(const Clock *c, Part part) {
    return vivid_indexkey(vivid_subkey(c->wire.key, "column"), (uint64_t)part);
}

static int64_t *shown(Vivid *ui, const Clock *c, Part part) {
    return vivid_state(ui, vivid_subkey(column_key(c, part), "row"), sizeof(int64_t), NULL);
}

static bool pick(Vivid *ui, const VividEvent *e, void *context) {
    const Clock *c = context;
    if (e->kind != VV_PRESS || e->index < 0) return false;
    const int column = (int)(e->index / 100), row = (int)(e->index % 100);
    if (column >= c->columns || row >= rows(c, c->parts[column])) return false;
    const VividTime next = with(c, c->parts[column], row);
    int64_t *still = shown(ui, c, c->parts[column]);
    if (still) *still = row + 2;
    c->spot->column = column;
    send(ui, c, &next);
    if (column == c->columns - 1) vv_date_done(c->drop);
    return true;
}

static bool keys(Vivid *ui, const VividEvent *e, void *context) {
    const Clock *c = context;
    Spot *spot = c->spot;
    if (e->kind != VV_KEY_DOWN || e->modifiers & (VV_CONTROL | VV_ALT | VV_SUPER)) return false;
    const Part part = c->parts[spot->column];
    const int count = rows(c, part), at = place(c, part);
    int to;
    switch (e->keyboard) {
        case VV_LEFT: if (spot->column) spot->column--; return true;
        case VV_RIGHT: if (spot->column < c->columns - 1) spot->column++; return true;
        case VV_HOME: to = 0; break;
        case VV_END: to = count - 1; break;
        case VV_UP: case VV_DOWN: {
            const int way = e->keyboard == VV_UP ? -1 : 1;
            const int below = part == MINUTE ? c->time.minute / c->step : part == SECOND ? c->time.second /
                c->second_step : 0;
            to = !c->any && at >= 0 ? at : at >= 0 ? at + way : below + (way > 0);
            to = (to + count) % count;
            break;
        }
        case VV_ENTER: case VV_SPACE:
            if (!c->any) send(ui, c, &c->time);
            vv_date_done(c->drop);
            return true;
        default: return false;
    }
    const VividTime next = with(c, part, to);
    send(ui, c, &next);
    return true;
}

static void column(Vivid *ui, VividId parent, const Clock *c, int index) {
    static const char *const names[] = {"Hour", "Minute", "Second", "Half of the day"};
    const VividTheme *t = vivid_theme(ui);
    const Part part = c->parts[index];
    const VividKey key = column_key(c, part);
    const int count = rows(c, part), at = place(c, part);
    const bool active = c->spot->column == index && vivid_focus_visible(ui);
    int64_t *seen = shown(ui, c, part);
    if (seen && *seen != at + 2) {
        *seen = at + 2;
        if (at >= 0)
            vivid_scroll_set(ui, key, (VividPoint){0, fmaxf(0, (float)(at * ROW - (TALL - ROW) / 2))});
    }
    const VividId list = VV_NODE(ui, parent, .role = VV_SCROLL, .id = key, .label = names[part],
        .keep_scroll = true, .width = WIDE, .height = TALL, .rigid = true, .align = VV_STRETCH);
    for (int i = 0; i < count; ++i) {
        const int hour = part == HOUR && !c->hours24 && i == 0 ? 12 : i;
        const char *text = part == HALF ? i ? "PM" : "AM" : part == HOUR &&
            !c->hours24 ? vivid_format(ui, "%d", hour)
            : vivid_format(ui, "%02d", part == MINUTE ? i * c->step : part == SECOND ? i *
                c->second_step : hour);
        const bool on = i == at && c->any, ringed = active && i == at;
        const VividKey id = vivid_indexkey(vivid_subkey(key, "option"), (uint64_t)i);
        const VividId row = VV_NODE(ui, list, .role = VV_LIST_ITEM, .id = id, .index = index * 100 + i,
            .label = text, .checked = on, .height = ROW, .rigid = true, .align = VV_CENTER,
            .justify = VV_CENTER, .radius = vv_corner(t, VV_SCALE_AUTO), .focusable = true,
            .tab_index = VV_KEEP_FOCUS, .no_ring = true, .handler = pick, .context = (void *)(uintptr_t)c,
            .fill = on ? vv_filled(t, t->primary).fill : vivid_key_hovered(ui, id) ? t->hover :
            (VividColor){0}, .border = ringed ? 2 : 0, .outline = on ? t->text : t->primary);
        vivid_node(ui, row, vv_line(t, text, 13, on ? vv_filled(t, t->primary).ink : t->text));
    }
}

VividId vivid_timepicker(Vivid *ui, VividId parent, VividTimePicker p) {
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : p.placeholder ? p.placeholder : "Time");
    VvDrop *drop = vv_date_drop(ui, key);
    Spot *spot = vivid_state(ui, vivid_subkey(key, "spot"), sizeof(Spot), NULL);
    if (!drop || !spot) return VV_NONE;
    if (!drop->open) *spot = (Spot){0};
    Clock made = {
        .wire = VV_WIRE(key, p), .drop = drop, .spot = spot, .any = p.value && vivid_time_valid(*p.value),
        .hours24 = p.hours24, .seconds = p.seconds, .step = !p.step ? 5 : p.step > 30 ? 30 : (int)p.step,
        .second_step = !p.second_step ? 5 : p.second_step > 30 ? 30 : (int)p.second_step,
        .parts = {HOUR, MINUTE}, .columns = 2,
    };
    made.time = made.any ? *p.value : (VividTime){12, 0, 0};
    if (p.seconds) made.parts[made.columns++] = SECOND;
    if (!p.hours24) made.parts[made.columns++] = HALF;
    const Clock *c = vivid_copy(ui, &made, sizeof(made));
    if (!c) return VV_NONE;
    char text[32] = "", sample[32];
    if (made.any) vivid_time_format(made.time, p.hours24, p.seconds, text, sizeof(text));
    vivid_time_format((VividTime){14, 30, 0}, p.hours24, p.seconds, sample, sizeof(sample));
    VvField field = VV_FIELD_OF(p);
    if (!field.error && drop->wrong) field.error = vivid_format(ui, "Enter a time such as %s.", sample);
    VividNode box = {0};
    VV_PLACE(box, p);
    const VividId popup = vv_date_field(ui, parent, box, drop, (VvDateField){
        .wire = made.wire, .field = field, .text = vivid_format(ui, "%s", text), .icon = "clock",
            .open_label = "Choose a time", .placeholder = p.placeholder ? p.placeholder : "Pick a time",
            .clearable = p.clearable, .size = p.size, .radius = p.radius, .commit = commit, .context = c});
    if (!popup) return VV_NONE;
    const VividId row = VV_NODE(ui, popup, .role = VV_GROUP, .id = vivid_subkey(key, "clock"),
        .label = vivid_format(ui, "Time, %s", *text ? text : "none"), .flow = VV_ROW, .gap = 4, .padding = 6,
        .focusable = true, .no_ring = true, .handler = keys, .context = (void *)(uintptr_t)c);
    for (int i = 0; i < made.columns; ++i) column(ui, row, c, i);
    return VV_NONE;
}

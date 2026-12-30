#include "calendar.h"
#include "field.h"

typedef struct { VividDateRange half; bool on; } Draft;
typedef struct {
    VvWire wire;
    VvDrop *drop;
    Draft *draft;
    VividDateRange value;
    VividDate min, max, today;
    VividDayTest blocked;
    void *blocked_context;
    const char *format;
    bool ranged;
} Pick;

static void send(Vivid *ui, const Pick *p, VividDateRange next) {
    char text[VV_DATE_TEXT] = "";
    if (!vivid_date_compare(next.start, p->value.start) && !vivid_date_compare(next.end, p->value.end))
        return;
    vv_date_iso(next, text);
    vv_send(ui, &p->wire, (VividEvent){.kind = VV_CHANGE, .text = text, .data = &next});
}

static bool closed(const Pick *p, VividDate d) {
    return !vv_calendar_within(d, p->min, p->max) || (p->blocked && p->blocked(d, p->blocked_context));
}

static VvEntered commit(Vivid *ui, const void *context, const char *text) {
    const Pick *p = context;
    VividDateRange next = {0};
    text += strspn(text, " \t");
    if (!*text) { send(ui, p, next); return VV_TYPED_OK; }
    if (p->ranged ? !vv_date_span(text, p->format, p->today.year, &next) : !vv_date_read(text, p->format,
        p->today.year, &next.start))
        return VV_TYPED_ODD;
    if (closed(p, next.start) || (p->ranged && closed(p, next.end))) return VV_TYPED_BLOCKED;
    send(ui, p, next);
    return VV_TYPED_OK;
}

static bool picked(Vivid *ui, const VividEvent *e, void *context) {
    const Pick *p = context;
    if (e->kind != VV_CHANGE || !e->data) return true;
    const VividDateRange next = *(const VividDateRange *)e->data;
    if (p->ranged && !vivid_date_valid(next.end)) {
        *p->draft = (Draft){next, true};
        return true;
    }
    vv_date_done(p->drop);
    send(ui, p, next);
    return true;
}

static const char *words(Vivid *ui, VividDateRange r, const Pick *p) {
    char from[64], to[64];
    if (!vivid_date_valid(r.start)) return "";
    vivid_date_format(r.start, p->format, from, sizeof(from));
    if (!p->ranged) return vivid_format(ui, "%s", from);
    vivid_date_format(r.end, p->format, to, sizeof(to));
    return vivid_format(ui, "%s \u2013 %s", from, *to ? to : "\u2026");
}

VividId vivid_datepicker(Vivid *ui, VividId parent, VividDatePicker p) {
    const VividKey key = VV_KEYED(ui, parent, p, p.label ? p.label : p.placeholder ? p.placeholder : "Date");
    VvDrop *drop = vv_date_drop(ui, key);
    Draft *draft = vivid_state(ui, vivid_subkey(key, "draft"), sizeof(Draft), NULL);
    if (!drop || !draft) return VV_NONE;
    if (!drop->open) *draft = (Draft){0};
    const Pick made = {
        .wire = VV_WIRE(key, p), .drop = drop, .draft = draft, .ranged = p.ranged, .min = p.min, .max = p.max,
        .value = p.ranged ? p.range : (VividDateRange){.start = p.value}, .blocked = p.blocked,
        .blocked_context = p.blocked_context, .today = vivid_date_valid(p.today) ? p.today : vivid_today(),
        .format = vivid_format(ui, "%s", p.format && *p.format ? p.format : "MMM D, YYYY"),
    };
    const Pick *pick = vivid_copy(ui, &made, sizeof(made));
    if (!pick || !made.format) return VV_NONE;
    char sample[64];
    vivid_date_format(made.today, made.format, sample, sizeof(sample));
    VvField field = VV_FIELD_OF(p);
    if (!field.error && drop->wrong)
        field.error = drop->wrong == VV_TYPED_BLOCKED ? "This date isn't available."
        : vivid_format(ui, "Enter a date such as %s.", sample);
    VividNode box = {0};
    VV_PLACE(box, p);
    const VividDateRange shown = draft->on ? draft->half : made.value;
    const VividId popup = vv_date_field(ui, parent, box, drop, (VvDateField){
        .wire = made.wire, .field = field, .text = words(ui, shown, pick), .icon = "calendar",
            .open_label = "Open calendar", .placeholder = p.placeholder ? p.placeholder :
            p.ranged ? "Pick a range" : "Pick a date", .clearable = p.clearable, .size = p.size,
            .radius = p.radius, .commit = commit, .context = pick});
    if (!popup) return VV_NONE;
    const VividId pad = VV_NODE(ui, popup, .padding = 10);
    vv_calendar(ui, pad, (VividCalendar){
        .id = vivid_subkey(key, "calendar"), .label = p.label, .value = made.value.start, .ranged = p.ranged,
            .range = shown, .min = p.min, .max = p.max, .blocked = p.blocked,
            .blocked_context = p.blocked_context, .today = made.today, .first = p.first, .size = p.size,
            .on = picked, .context = (void *)(uintptr_t)pick}, true);
    return VV_NONE;
}

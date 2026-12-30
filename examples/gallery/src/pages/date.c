#include "../page.h"

enum { DAY = 1, STAY, WORK, BIRTH, TRIP, MEETING, ALARM, STOP, OPENS };

/* A fixed day, so the page looks the same every time. */
static const VividDate today = {2026, 7, 14};
static struct {
    VividDate day, work, birth, meeting;
    VividDateRange stay, trip;
    VividTime alarm, stop, opens;
    bool has_opens;
} form = {
    .day = {2026, 7, 21}, .stay = {{2026, 7, 8}, {2026, 7, 17}}, .birth = {1985, 12, 10},
    .trip = {{2026, 8, 3}, {2026, 8, 14}}, .alarm = {6, 45, 0}, .stop = {14, 5, 30},
};

static bool weekend(VividDate day, void *context) {
    const VividWeekday w = vivid_weekday(day);
    (void)context;
    return w == VV_SATURDAY || w == VV_SUNDAY;
}

static void view(Vivid *ui, VividId parent) {
    Section("Calendar") Row(.row_gap = 20, .column_gap = 40, .align = VV_START, .wrap = true) {
        Calendar(.key = "day", .label = "Day", .value = form.day, .today = today, .action = DAY);
        Calendar(.key = "stay", .label = "Stay", .ranged = true, .range = form.stay, .today = today,
            .first = VV_MONDAY, .action = STAY);
        Calendar(.key = "work", .label = "Workday", .value = form.work, .today = today, .min = {2026, 7, 6},
            .max = {2026, 8, 21}, .blocked = weekend, .action = WORK);
        Calendar(.key = "off", .label = "Disabled", .value = {2026, 7, 2}, .today = today,
            .size = VV_XS, .disabled = true);
    }
    Section("DatePicker") Row(.row_gap = 16, .column_gap = 24, .align = VV_START, .wrap = true) {
        DatePicker("Birthday", .value = form.birth, .today = today, .max = today, .action = BIRTH,
            .clearable = true, .width = 260, .note = "Type a date, or press the calendar.");
        DatePicker("Trip", .ranged = true, .range = form.trip, .today = today, .action = TRIP,
            .clearable = true, .width = 260);
        DatePicker("Meeting", .value = form.meeting, .today = today, .min = today, .blocked = weekend,
            .required = true, .format = "ddd, D MMMM YYYY", .first = VV_MONDAY,
            .action = MEETING, .width = 260);
        DatePicker("Disabled date", .value = {2026, 7, 4}, .today = today, .disabled = true, .width = 260);
        DatePicker("Late date", .value = {2026, 7, 4}, .today = today,
            .error = "This was before the deadline.", .width = 260);
    }
    Section("TimePicker") Row(.row_gap = 16, .column_gap = 24, .align = VV_START, .wrap = true) {
        TimePicker("Alarm", .value = &form.alarm, .action = ALARM, .width = 180);
        TimePicker("Stopped at", .value = &form.stop, .hours24 = true, .seconds = true,
            .action = STOP, .width = 180);
        TimePicker("Opens", .value = form.has_opens ? &form.opens : NULL, .step = 15, .clearable = true,
            .action = OPENS, .width = 180);
        TimePicker("Disabled time", .value = &form.stop, .disabled = true, .width = 180);
    }
}

static bool update(VividEvent e) {
    if (e.kind != VV_CHANGE) return false;
    const VividDateRange *r = e.data;
    const VividTime *t = e.data;
    switch (e.action) {
        case DAY: form.day = r->start; return true;
        case WORK: form.work = r->start; return true;
        case STAY: form.stay = *r; return true;
        case BIRTH: form.birth = r->start; return true;
        case TRIP: form.trip = *r; return true;
        case MEETING: form.meeting = r->start; return true;
        case ALARM: if (t) form.alarm = *t; return true;
        case STOP: if (t) form.stop = *t; return true;
        case OPENS: form.has_opens = t != NULL; if (t) form.opens = *t; return true;
        default: return false;
    }
}

const Page page_date = {"Dates", "calendar", view, update};

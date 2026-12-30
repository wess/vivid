#include "../check.h"

#include <vivid/kit.h>
#include "../../src/kit/date/calendar.h"
#include "../../src/kit/date/field.h"

typedef struct {
    VividDate day, month, picked;
    VividDateRange stay, trip;
    VividTime time;
    bool timed, frozen, disabled, hours24;
    unsigned sent, months;
    char text[40];
} State;
enum { DAY = 1, MONTH, STAY, PICKED, TRIP, TIME };
static const VividDate today = {2026, 7, 14};

static bool sunday(VividDate d, void *context) {
    return *(const bool *)context && vivid_weekday(d) == VV_SUNDAY;
}

static const bool yes = true;

static void view(Vivid *ui, const void *data) {
    const State *s = data;
    Column(.padding = 20, .gap = 20, .align = VV_START) {
        Calendar(.key = "day", .label = "Day", .value = s->day, .today = today, .month = s->month,
            .month_action = MONTH, .min = {2026, 2, 10}, .blocked = sunday,
            .blocked_context = (void *)(uintptr_t)&yes, .action = DAY, .disabled = s->disabled);
        Calendar(.key = "stay", .ranged = true, .range = s->stay, .today = today,
            .first = VV_MONDAY, .action = STAY);
        DatePicker("Picked", .key = "picked", .value = s->picked, .today = today, .max = {2030, 1, 1},
            .blocked = sunday, .blocked_context = (void *)(uintptr_t)&yes, .action = PICKED,
            .clearable = true, .width = 260, .disabled = s->disabled);
        DatePicker("Trip", .key = "trip", .ranged = true, .range = s->trip, .today = today,
            .action = TRIP, .width = 260);
        TimePicker("Time", .key = "time", .value = s->timed ? &s->time : NULL, .hours24 = s->hours24,
            .seconds = s->hours24, .action = TIME, .clearable = true, .width = 160, .disabled = s->disabled);
        Calendar(.key = "start", .value = {1, 1, 1}, .today = today, .first = VV_MONDAY);
        Calendar(.key = "end", .value = {9999, 12, 31}, .today = today);
        Calendar(.key = "odd", .value = {2026, 2, 31}, .min = {2030, 1, 1}, .max = {2020, 1, 1},
            .first = (VividWeekday)99);
        TimePicker("Odd", .value = &(VividTime){99, -4, 7000}, .step = 4000000000u);
    }
}

static bool update(void *data, VividEvent e) {
    State *s = data;
    if (e.kind != VV_CHANGE) return false;
    const VividDateRange *r = e.data;
    if (e.action == MONTH) {
        s->months++;
        if (!s->frozen) s->month = *(const VividDate *)e.data;
        return true;
    }
    s->sent++;
    snprintf(s->text, sizeof(s->text), "%s", e.text ? e.text : "");
    if (s->frozen) return false;
    switch (e.action) {
        case DAY: s->day = r->start; return true;
        case STAY: s->stay = *r; return true;
        case PICKED: s->picked = r->start; return true;
        case TRIP: s->trip = *r; return true;
        case TIME: s->timed = e.data != NULL; if (e.data) s->time = *(const VividTime *)e.data; return true;
        default: return false;
    }
}

static double now;
static bool still(const Vivid *ui) { return !vivid_changed(ui) && !isfinite(vivid_deadline(ui)); }
static void frame(Vivid *ui) { vivid_frame(ui, 600, 1900, 1, now += 0.016); }
static void click(Vivid *ui, VividRect r) {
    vivid_pointer(ui, r.x + r.w / 2, r.y + r.h / 2, 1);
    frame(ui);
    vivid_pointer(ui, r.x + r.w / 2, r.y + r.h / 2, 0);
    frame(ui);
}

static void press(Vivid *ui, VividKeyboardKey k, unsigned modifiers) {
    vivid_keyboard(ui, k, modifiers);
    frame(ui);
}

static VividKey part(VividKey key, const char *name, size_t i) {
    return vivid_indexkey(vivid_subkey(key, name), i);
}

static void click_part(Vivid *ui, VividKey key, const char *name, size_t i) {
    VividRect r;
    CHECK(vivid_rect(ui, part(key, name, i), &r));
    click(ui, r);
}

static bool is(VividDate d, int year, int month, int day) {
    return !vivid_date_compare(d, (VividDate){year, month, day});
}

static void type(Vivid *ui, const char *key, const char *text) {
    vivid_focus(ui, key);
    frame(ui);
    vivid_keyboard(ui, 'a', VV_COMMAND);
    if (*text) vivid_text(ui, text); else vivid_keyboard(ui, VV_BACKSPACE, 0);
    frame(ui);
}

static bool shows(Vivid *ui, const char *words) {
    char *text = tree_text(ui);
    const bool found = strstr(text, words) != NULL;
    free(text);
    return found;
}

static void arithmetic(void) {
    CHECK(vivid_weekday((VividDate){1970, 1, 1}) == VV_THURSDAY &&
        vivid_weekday((VividDate){2026, 7, 14}) == VV_TUESDAY);
    CHECK(vivid_weekday((VividDate){2000, 1, 1}) == VV_SATURDAY &&
        vivid_weekday((VividDate){1899, 12, 31}) == VV_SUNDAY);
    CHECK(vivid_month_days(2024, 2) == 29 && vivid_month_days(1900, 2) == 28 &&
        vivid_month_days(2000, 2) == 29 && !vivid_month_days(2026, 13));
    CHECK(is(vivid_date_shift((VividDate){2026, 1, 31}, 1), 2026, 2, 28) &&
        is(vivid_date_shift((VividDate){2026, 1, 31}, -2), 2025, 11, 30));
    CHECK(is(vivid_date_shift((VividDate){2024, 2, 29}, 12), 2025, 2, 28) &&
        is(vivid_date_shift((VividDate){2026, 12, 5}, 1), 2027, 1, 5));
    CHECK(is(vivid_date_shift((VividDate){5, 3, 1}, INT64_MIN), 1, 1, 1) &&
        is(vivid_date_shift((VividDate){5, 3, 1}, INT64_MAX), 9999, 12, 31));
    CHECK(is(vivid_date_add((VividDate){2024, 2, 28}, 2), 2024, 3, 1) &&
        is(vivid_date_add((VividDate){2026, 1, 1}, -1), 2025, 12, 31));
    CHECK(is(vivid_date_add((VividDate){2026, 1, 1}, INT64_MAX), 9999, 12, 31) &&
        is(vivid_date_from(INT64_MIN), 1, 1, 1));
    CHECK(!vivid_date_valid((VividDate){0}) && !vivid_date_valid((VividDate){2026, 2, 29}) &&
        !vivid_date_valid((VividDate){10000, 1, 1}));
    VividDate d = {1, 1, 1};
    int weekday = VV_MONDAY, wrong = 0;
    for (int64_t n = vivid_date_days(d);; ++n, weekday = (weekday + 1) % 7) {
        wrong += vivid_date_days(d) != n || vivid_date_compare(vivid_date_from(n), d) ||
            (int)vivid_weekday(d) != weekday;
        if (is(d, 9999, 12, 31)) break;
        if (++d.day <= vivid_month_days(d.year, d.month)) continue;
        d.day = 1;
        if (++d.month > 12) { d.month = 1; d.year++; }
    }
    CHECK(!wrong);
    CHECK(is(vv_calendar_first(today, VV_SUNDAY), 2026, 6, 28) &&
        is(vv_calendar_first(today, VV_MONDAY), 2026, 6, 29));
    CHECK(vv_calendar_years(1) == 1 && vv_calendar_years(12) == 1 && vv_calendar_years(13) == 13);
    CHECK(vivid_date_valid(vivid_today()));
}

static void formats(void) {
    static const struct { const char *pattern, *text; } all[] = {
        {"YYYY-MM-DD", "2026-07-04"}, {"MMM D, YYYY", "Jul 4, 2026"}, {"dddd, D MMMM YYYY",
        "Saturday, 4 July 2026"},
        {"ddd M/D", "Sat 7/4"}, {NULL, "2026-07-04"}, {"", ""}, {"at", "at"},
    };
    char out[64], tiny[5];
    for (size_t i = 0; i < sizeof(all) / sizeof(*all); ++i) {
        CHECK(vivid_date_format((VividDate){2026, 7, 4}, all[i].pattern, out,
            sizeof(out)) == strlen(all[i].text));
        CHECK(!strcmp(out, all[i].text));
    }
    CHECK(vivid_date_format((VividDate){2026, 7, 4}, NULL, tiny, sizeof(tiny)) == 4 && !strcmp(tiny, "2026"));
    CHECK(!vivid_date_format((VividDate){0}, NULL, out, sizeof(out)) && !*out);
    vivid_time_format((VividTime){14, 5, 9}, false, false, out, sizeof(out));
    CHECK(!strcmp(out, "2:05 PM"));
    vivid_time_format((VividTime){0, 5, 9}, false, true, out, sizeof(out));
    CHECK(!strcmp(out, "12:05:09 AM"));
    vivid_time_format((VividTime){14, 5, 9}, true, false, out, sizeof(out));
    CHECK(!strcmp(out, "14:05"));
}

static void parsing(void) {
    static const struct { const char *text, *pattern; int year, month, day; } good[] = {
        {"2026-07-04", NULL, 2026, 7, 4}, {"Jul 4, 2026", NULL, 2026, 7, 4}, {"4 july 2026", NULL, 2026, 7,
        4}, {"Sat, Jul 4th, 2026", NULL, 2026, 7, 4}, {"7/4/2026", NULL, 2026, 7, 4}, {"4/7/2026",
        "DD/MM/YYYY", 2026, 7, 4}, {"25/12/99", "MM/DD/YYYY", 1999, 12, 25}, {"20260704", NULL, 2026, 7, 4},
        {" 2026.7.4 ", NULL, 2026, 7, 4}, {"Feb 29 2024", NULL, 2024, 2, 29}, {"September 1, 30", NULL, 2030,
        9, 1}, {"2026 Jul 4", NULL, 2026, 7, 4},
    };
    static const char *const bad[] = {"", "x", "2026-13-01", "Feb 30, 2026", "7/4", "1/2/3/4",
        "Jul Jul 4 2026", "99999999999999999999", "Ju 4, 2026", "Jul 4, 2026!", "00/00/0000", "-",
        "\xff\xfe", "2026-07-04T10:00"};
    VividDate d;
    for (size_t i = 0; i < sizeof(good) / sizeof(*good); ++i) {
        CHECK(vivid_date_parse(good[i].text, good[i].pattern, &d) &&
            is(d, good[i].year, good[i].month, good[i].day));
    }
    for (size_t i = 0; i < sizeof(bad) / sizeof(*bad); ++i) CHECK(!vivid_date_parse(bad[i], NULL, &d));
    CHECK(vv_date_read("jul 4", NULL, 2026, &d) && is(d, 2026, 7, 4) &&
        vv_date_read("4.7", "D.M", 2026, &d) && is(d, 2026, 7, 4));
    VividDateRange r;
    CHECK(vv_date_span("Aug 3, 2026 \u2013 Aug 14, 2026", NULL, 2026, &r) && is(r.start, 2026, 8, 3) &&
        is(r.end, 2026, 8, 14));
    CHECK(vv_date_span("Dec 28 to Jan 3, 2027", NULL, 2026, &r) && is(r.start, 2026, 12, 28) &&
        is(r.end, 2027, 1, 3));
    CHECK(vv_date_span("2026-07-09/2026-07-04", NULL, 2026, &r) && is(r.start, 2026, 7, 4) &&
        is(r.end, 2026, 7, 9));
    CHECK(vv_date_span("jul 4 - jul 9", NULL, 2026, &r) && is(r.end, 2026, 7, 9));
    CHECK(vv_date_span("Jul 4", NULL, 2026, &r) && is(r.end, 2026, 7, 4) &&
        !vv_date_span("Jul 4 to", NULL, 2026, &r));
    char iso[VV_DATE_TEXT];
    vv_date_iso(r, iso);
    static const struct { const char *text; int hour, minute, second; } times[] = {
        {"14:05", 14, 5, 0}, {"2:05pm", 14, 5, 0}, {" 09:30 ", 9, 30, 0}, {"12 AM", 0, 0, 0}, {"12:00 p.m.",
        12, 0, 0}, {"23:59:59", 23, 59, 59},
    };
    static const char *const wrong[] = {"", "25:00", "13:00 PM", "0:30 am", "9", "9:60", "9:5:", "9:30 xm",
        "9:30 pmx", "009:30", ":30"};
    VividTime t;
    for (size_t i = 0; i < sizeof(times) / sizeof(*times); ++i)
        CHECK(vivid_time_parse(times[i].text, &t) && t.hour == times[i].hour && t.minute == times[i].minute &&
            t.second == times[i].second);
    for (size_t i = 0; i < sizeof(wrong) / sizeof(*wrong); ++i) CHECK(!vivid_time_parse(wrong[i], &t));
}

static void calendar(Vivid *ui, State *s) {
    const VividKey day = vivid_key("day");
    click_part(ui, day, "day", 11);
    CHECK(is(s->day, 2026, 7, 9) && !strcmp(s->text, "2026-07-09"));
    unsigned sent = s->sent;
    click_part(ui, day, "day", 11);
    click_part(ui, day, "day", 14);
    CHECK(s->sent == sent && is(s->day, 2026, 7, 9));
    click_part(ui, day, "day", 40);
    CHECK(is(s->day, 2026, 8, 7) && is(s->month, 2026, 8, 1) && s->months == 1);
    click_part(ui, day, "turn", 0);
    CHECK(is(s->month, 2026, 7, 1) && s->months == 2 && is(s->day, 2026, 8, 7));
    s->day = (VividDate){2026, 7, 9};
    frame(ui);
    CHECK(vivid_focus(ui, "day"));
    press(ui, VV_RIGHT, 0);
    press(ui, VV_DOWN, 0);
    press(ui, VV_ENTER, 0);
    CHECK(is(s->day, 2026, 7, 17));
    press(ui, VV_HOME, 0);
    sent = s->sent;
    press(ui, VV_SPACE, 0);
    CHECK(s->sent == sent);
    press(ui, VV_END, 0);
    press(ui, VV_ENTER, 0);
    CHECK(is(s->day, 2026, 7, 18));
    press(ui, VV_PAGE_UP, 0);
    press(ui, VV_ENTER, 0);
    CHECK(is(s->day, 2026, 6, 18));
    press(ui, VV_PAGE_UP, VV_SHIFT);
    press(ui, VV_ENTER, 0);
    CHECK(is(s->day, 2026, 2, 10) && is(s->month, 2026, 2, 1));
    press(ui, VV_LEFT, 0);
    press(ui, VV_PAGE_UP, 0);
    CHECK(is(s->month, 2026, 2, 1));
    click(ui, (VividRect){0});
    VividRect r;
    CHECK(vivid_rect(ui, vivid_subkey(day, "title"), &r));
    click(ui, r);
    CHECK(vivid_rect(ui, vivid_subkey(day, "title"), &r));
    click(ui, r);
    CHECK(vivid_rect(ui, part(day, "page", 0), &r) && !vivid_rect(ui, part(day, "day", 0), &r));
    click_part(ui, day, "page", 11);
    click_part(ui, day, "page", 4);
    CHECK(is(s->month, 2028, 5, 1));
    vivid_focus(ui, "day");
    press(ui, VV_UP, VV_ALT);
    press(ui, VV_LEFT, 0);
    press(ui, VV_UP, 0);
    CHECK(is(s->month, 2028, 1, 1));
    press(ui, VV_ENTER, 0);
    press(ui, VV_ENTER, 0);
    CHECK(s->day.year == 2028 && s->day.month == 1);
    press(ui, VV_UP, VV_CONTROL);
    press(ui, VV_ESCAPE, 0);
    CHECK(vivid_rect(ui, part(day, "day", 0), &r));
    s->frozen = true;
    click_part(ui, day, "turn", 1);
    CHECK(is(s->month, 2028, 1, 1));
    s->frozen = false;
}

static void ranges(Vivid *ui, State *s) {
    const VividKey stay = vivid_key("stay");
    click_part(ui, stay, "day", 16);
    CHECK(is(s->stay.start, 2026, 7, 15) && !s->stay.end.day && !strcmp(s->text, "2026-07-15"));
    click_part(ui, stay, "day", 9);
    CHECK(is(s->stay.start, 2026, 7, 8) && is(s->stay.end, 2026, 7, 15) &&
        !strcmp(s->text, "2026-07-08/2026-07-15"));
    click_part(ui, stay, "day", 20);
    CHECK(is(s->stay.start, 2026, 7, 19) && !s->stay.end.day);
    click_part(ui, stay, "day", 20);
    CHECK(is(s->stay.end, 2026, 7, 19));
}

static void picker(Vivid *ui, State *s) {
    const VividKey key = vivid_key("picked"), inner = vivid_subkey(key, "calendar");
    VividRect r;
    type(ui, "picked", "jul 7 2026");
    const unsigned sent = s->sent;
    CHECK(!s->picked.day);
    press(ui, VV_ENTER, 0);
    CHECK(is(s->picked, 2026, 7, 7) && s->sent == sent + 1);
    static const char *const bad[] = {"soon", "Jul 12, 2026", "Jan 2, 2030"};
    for (int i = 0; i < 3; ++i) {
        type(ui, "picked", bad[i]);
        press(ui, VV_ENTER, 0);
        CHECK(is(s->picked, 2026, 7, 7) && s->sent == sent + 1);
        CHECK(shows(ui, i ? "This date isn't available." : "Enter a date such as Jul 14, 2026."));
    }
    press(ui, VV_ESCAPE, 0);
    CHECK(!shows(ui, "This date isn't available.") && shows(ui, "Jul 7, 2026"));
    press(ui, VV_DOWN, 0);
    frame(ui);
    CHECK(vivid_rect(ui, inner, &r) && vivid_key_focused(ui, inner));
    press(ui, VV_RIGHT, 0);
    press(ui, VV_ENTER, 0);
    frame(ui);
    CHECK(is(s->picked, 2026, 7, 8) && !vivid_rect(ui, inner, &r) && vivid_key_focused(ui, key));
    CHECK(vivid_rect(ui, vivid_subkey(key, "open"), &r));
    click(ui, r);
    CHECK(vivid_rect(ui, inner, &(VividRect){0}));
    click(ui, r);
    frame(ui);
    CHECK(!vivid_rect(ui, inner, &(VividRect){0}));
    click(ui, r);
    press(ui, VV_ESCAPE, 0);
    frame(ui);
    CHECK(!vivid_rect(ui, inner, &(VividRect){0}) && vivid_key_focused(ui, key));
    click(ui, r);
    click(ui, (VividRect){560, 5, 2, 2});
    CHECK(!vivid_rect(ui, inner, &(VividRect){0}));
    type(ui, "picked", "2026-07-20");
    press(ui, VV_TAB, 0);
    CHECK(is(s->picked, 2026, 7, 20));
    CHECK(vivid_rect(ui, vivid_subkey(key, "clear"), &r));
    click(ui, r);
    CHECK(!s->picked.day && !*s->text);
    s->frozen = true;
    type(ui, "picked", "2026-07-20");
    press(ui, VV_ENTER, 0);
    CHECK(!s->picked.day && !vivid_rect(ui, vivid_subkey(key, "clear"), &r));
    s->frozen = false;
}

static void trips(Vivid *ui, State *s) {
    const VividKey key = vivid_key("trip"), inner = vivid_subkey(key, "calendar");
    unsigned sent = s->sent;
    vivid_focus(ui, "trip");
    press(ui, VV_DOWN, VV_ALT);
    frame(ui);
    click_part(ui, inner, "day", 5);
    CHECK(s->sent == sent && vivid_rect(ui, inner, &(VividRect){0}));
    click_part(ui, inner, "day", 3);
    CHECK(s->sent == sent + 1 && is(s->trip.start, 2026, 7, 1) && is(s->trip.end, 2026, 7, 3));
    CHECK(!vivid_rect(ui, inner, &(VividRect){0}));
    vivid_focus(ui, "trip");
    press(ui, VV_DOWN, 0);
    frame(ui);
    click_part(ui, inner, "day", 20);
    press(ui, VV_ESCAPE, 0);
    frame(ui);
    CHECK(s->sent == sent + 1 && is(s->trip.end, 2026, 7, 3));
    type(ui, "trip", "aug 3 to aug 14");
    press(ui, VV_ENTER, 0);
    CHECK(is(s->trip.start, 2026, 8, 3) && is(s->trip.end, 2026, 8, 14));
    type(ui, "trip", "");
    press(ui, VV_ENTER, 0);
    CHECK(!s->trip.start.day);
}

static void times(Vivid *ui, State *s) {
    const VividKey key = vivid_key("time"), clock = vivid_subkey(key, "clock"),
        columns = vivid_subkey(key, "column");
    type(ui, "time", "2:07 pm");
    press(ui, VV_ENTER, 0);
    CHECK(s->timed && s->time.hour == 14 && s->time.minute == 7 && !strcmp(s->text, "14:07:00"));
    press(ui, VV_DOWN, 0);
    frame(ui);
    CHECK(vivid_key_focused(ui, clock));
    CHECK(vivid_scroll_offset(ui, vivid_indexkey(columns, 1)).y == 0);
    press(ui, VV_UP, 0);
    CHECK(s->time.hour == 13);
    press(ui, VV_RIGHT, 0);
    press(ui, VV_DOWN, 0);
    CHECK(s->time.minute == 10);
    press(ui, VV_UP, 0);
    press(ui, VV_UP, 0);
    press(ui, VV_UP, 0);
    CHECK(s->time.minute == 55);
    frame(ui);
    CHECK(vivid_scroll_offset(ui, vivid_indexkey(columns, 1)).y == vivid_scroll_limit(ui,
        vivid_indexkey(columns, 1)).y);
    press(ui, VV_RIGHT, 0);
    press(ui, VV_RIGHT, 0);
    press(ui, VV_UP, 0);
    CHECK(s->time.hour == 1);
    click_part(ui, vivid_indexkey(columns, 0), "option", 0);
    CHECK(s->time.hour == 0 && vivid_rect(ui, clock, &(VividRect){0}));
    click_part(ui, vivid_indexkey(columns, 3), "option", 1);
    CHECK(s->time.hour == 12 && !vivid_rect(ui, clock, &(VividRect){0}));
    type(ui, "time", "25:00");
    press(ui, VV_ENTER, 0);
    CHECK(s->time.hour == 12);
    type(ui, "time", "");
    press(ui, VV_ENTER, 0);
    CHECK(!s->timed && !*s->text);
    s->hours24 = true;
    press(ui, VV_DOWN, 0);
    frame(ui);
    press(ui, VV_ENTER, 0);
    CHECK(s->timed && s->time.hour == 12 && s->time.minute == 0);
}

static void edges(Vivid *ui, State *s) {
    VividRect r;
    vivid_focus(ui, "start");
    press(ui, VV_LEFT, 0);
    press(ui, VV_UP, 0);
    press(ui, VV_PAGE_UP, 0);
    press(ui, VV_ENTER, 0);
    CHECK(vivid_rect(ui, part(vivid_key("start"), "day", 0), &r));
    vivid_focus(ui, "end");
    press(ui, VV_RIGHT, 0);
    press(ui, VV_PAGE_DOWN, VV_SHIFT);
    press(ui, VV_UP, VV_ALT);
    press(ui, VV_UP, VV_ALT);
    press(ui, VV_PAGE_DOWN, 0);
    press(ui, VV_DOWN, 0);
    press(ui, VV_ENTER, 0);
    s->disabled = true;
    frame(ui);
    const unsigned sent = s->sent, months = s->months;
    click_part(ui, vivid_key("day"), "day", 20);
    click_part(ui, vivid_key("day"), "turn", 0);
    CHECK(vivid_rect(ui, vivid_subkey(vivid_key("picked"), "open"), &r));
    click(ui, r);
    CHECK(s->sent == sent && s->months == months &&
        !vivid_rect(ui, vivid_subkey(vivid_key("picked"), "calendar"), &r));
    CHECK(!vivid_focus(ui, "day") && !vivid_focus(ui, "picked"));
    for (int i = 0; i < 60; ++i) frame(ui);
    CHECK(still(ui));
    CHECK(shows(ui, "Friday, December 31, 9999") && shows(ui, "Next month"));
}

int main(void) {
    State s = {.month = {2026, 7, 1}};
    const VividApp app = {.view = view, .update = update};
    Vivid *ui = vivid_create(&app, &s);
    arithmetic();
    formats();
    parsing();
    frame(ui);
    frame(ui);
    calendar(ui, &s);
    ranges(ui, &s);
    picker(ui, &s);
    trips(ui, &s);
    times(ui, &s);
    edges(ui, &s);
    vivid_destroy(ui);
    return REPORT("Date");
}

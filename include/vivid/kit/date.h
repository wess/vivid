#ifndef VIVID_KIT_DATE_H
#define VIVID_KIT_DATE_H

#include <vivid/kit/input.h>

/* A day in the Gregorian calendar, in the years 1 to 9999. A zero day means no date. */
typedef struct { int year, month, day; } VividDate;
typedef struct { VividDate start, end; } VividDateRange;
typedef enum {
    VV_SUNDAY, VV_MONDAY, VV_TUESDAY, VV_WEDNESDAY, VV_THURSDAY, VV_FRIDAY, VV_SATURDAY
} VividWeekday;

bool vivid_date_valid(VividDate date);
/* Below zero when a is earlier, and above zero when it is later. */
int vivid_date_compare(VividDate a, VividDate b);
int vivid_month_days(int year, int month);
VividWeekday vivid_weekday(VividDate date);
/* Days since January 1, 1970. */
int64_t vivid_date_days(VividDate date);
VividDate vivid_date_from(int64_t days);
/* These stop at the first and the last year. Moving by months keeps the day where the month has
   it, so a month after January 31 is the last day of February. */
VividDate vivid_date_add(VividDate date, int64_t days);
VividDate vivid_date_shift(VividDate date, int64_t months);
/* The day in the computer's time zone. */
VividDate vivid_today(void);
/* Replaces YYYY, MM, M, MMM, MMMM, DD, D, ddd and dddd in a pattern, such as "MMM D, YYYY" for
   Jul 4, 2026. Returns the length, and cuts text that doesn't fit. */
size_t vivid_date_format(VividDate date, const char *pattern, char *out, size_t room);
/* Reads dates such as 2026-07-04, Jul 4, 2026 and 7/4/2026. The pattern tells which number is
   the day when the text doesn't. */
bool vivid_date_parse(const char *text, const char *pattern, VividDate *date);

/* A time of day on a 24 hour clock. */
typedef struct { int hour, minute, second; } VividTime;
bool vivid_time_valid(VividTime time);
/* Such as 2:05 PM or 14:05. Returns the length. */
size_t vivid_time_format(VividTime time, bool hours24, bool seconds, char *out, size_t room);
/* Reads times such as 14:05, 2:05 pm, 2 PM and 14:05:30. */
bool vivid_time_parse(const char *text, VividTime *time);

/* Returns true for days that can't be chosen. It runs with the view, and when a date is typed. */
typedef bool (*VividDayTest)(VividDate day, void *context);

/* Sends VV_CHANGE with a VividDateRange in data, and its dates as text such as
   2026-07-04/2026-07-09. A single date is the start of the range. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *label; /* Describes the calendar to assistive technology. */
    VividDate value;
    bool ranged;          /* Picks two dates. The first press sends a range without an end. */
    VividDateRange range; /* Takes the place of value. */
    VividDate min, max;
    VividDayTest blocked;
    void *blocked_context; /* Must outlive the frame. */
    VividDate month; /* The month on show. The calendar keeps its own when this is zero. */
    unsigned month_action; /* Receives VV_CHANGE with the first day of each new month on show. */
    VividDate today;      /* The computer's date by default. */
    VividWeekday first;   /* The first day of the week. */
    VividScale size;      /* VV_SM by default. */
} VividCalendar;
VividId vivid_calendar(Vivid *ui, VividId parent, VividCalendar p);
#define Calendar(...) VV_MAKE(vivid_calendar, VividCalendar, __VA_ARGS__)

/* A typed date, with a calendar below it. Sends VV_CHANGE as Calendar does, but only with whole
   ranges. Removing the text sends an empty range. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VV_FIELD;
    VividDate value;
    bool ranged;          /* Picks two dates. */
    VividDateRange range; /* Takes the place of value. */
    VividDate min, max;
    VividDayTest blocked;
    void *blocked_context; /* Must outlive the frame. */
    VividDate today;      /* The computer's date by default. */
    VividWeekday first;   /* The first day of the week. */
    const char *format;   /* "MMM D, YYYY" by default. See vivid_date_format. */
    const char *placeholder;
    bool clearable; /* Shows a button that removes the date. */
    VividScale size, radius; /* VV_SM by default. */
} VividDatePicker;
VividId vivid_datepicker(Vivid *ui, VividId parent, VividDatePicker p);
#define DatePicker(...) VV_MAKE_TEXT(vivid_datepicker, VividDatePicker, label, __VA_ARGS__)

/* A typed time, with a list for each part below it. Sends VV_CHANGE with a VividTime in data, and
   text such as 14:05:00. Data is NULL when the text was removed. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VV_FIELD;
    const VividTime *value; /* NULL shows the placeholder. */
    bool hours24; /* 12 hours with AM and PM by default. */
    bool seconds;
    unsigned step;        /* Minutes between the choices, 5 by default. Any minute can be typed. */
    unsigned second_step; /* 5 by default. */
    const char *placeholder;
    bool clearable; /* Shows a button that removes the time. */
    VividScale size, radius; /* VV_SM by default. */
} VividTimePicker;
VividId vivid_timepicker(Vivid *ui, VividId parent, VividTimePicker p);
#define TimePicker(...) VV_MAKE_TEXT(vivid_timepicker, VividTimePicker, label, __VA_ARGS__)

#endif

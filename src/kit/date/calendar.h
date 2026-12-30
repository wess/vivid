#ifndef VV_KIT_CALENDAR_H
#define VV_KIT_CALENDAR_H

#include "date.h"

typedef enum { VV_DAYS, VV_MONTHS, VV_YEARS } VvZoom;
enum { VV_CELLS = 42 };

typedef struct {
    VividDate month;
    VividDate cursor;
    int over;
    VividDateRange seen;
    VvZoom zoom;
    bool ready;
} VvPages;

typedef struct {
    VvWire wire;
    unsigned month_action;
    VvPages *pages;
    VividDateRange range;
    VividDate min, max, today;
    VividWeekday first;
    bool ranged, controlled, always;
    VividDate days[VV_CELLS];
    bool off[VV_CELLS];
} VvCalendar;

VividDate vv_calendar_first(VividDate day, VividWeekday first);
int vv_calendar_years(int year);
bool vv_calendar_open(const VvCalendar *calendar, int year, int month);
bool vv_calendar_within(VividDate day, VividDate min, VividDate max);
bool vv_calendar_more(const VvCalendar *calendar, int direction);

void vv_calendar_turn(Vivid *ui, const VvCalendar *calendar, int direction);
void vv_calendar_choose(Vivid *ui, const VvCalendar *calendar, VividDate day);
void vv_calendar_pick(Vivid *ui, const VvCalendar *calendar, int position);
void vv_calendar_zoom(Vivid *ui, const VvCalendar *calendar, int by);
bool vv_calendar_key(Vivid *ui, const VividEvent *event, void *calendar);

VividId vv_calendar(Vivid *ui, VividId parent, VividCalendar p, bool always);

#endif

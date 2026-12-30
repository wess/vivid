#include "date.h"

#include <time.h>

static const int64_t first_day = -719162, last_day = 2932896;

static bool leap(int year) { return year % 4 == 0 && (year % 100 != 0 || year % 400 == 0); }

int vivid_month_days(int year, int month) {
    if (month < 1 || month > 12) return 0;
    return month == 2 ? 28 + leap(year) : 30 + ((month + (month > 7)) & 1);
}

bool vivid_date_valid(VividDate d) {
    return d.year >= 1 && d.year <= 9999 && d.day >= 1 && d.day <= vivid_month_days(d.year, d.month);
}

int vivid_date_compare(VividDate a, VividDate b) {
    if (a.year != b.year) return a.year < b.year ? -1 : 1;
    if (a.month != b.month) return a.month < b.month ? -1 : 1;
    return (a.day > b.day) - (a.day < b.day);
}

int64_t vivid_date_days(VividDate d) {
    if (!vivid_date_valid(d)) return 0;
    const int64_t year = d.month <= 2 ? d.year - 1 : d.year, era = year / 400, rest = year - era * 400;
    const int64_t day = (153 * ((d.month + 9) % 12) + 2) / 5 + d.day - 1;
    return era * 146097 + rest * 365 + rest / 4 - rest / 100 + day - 719468;
}

VividDate vivid_date_from(int64_t days) {
    days = days < first_day ? first_day : days > last_day ? last_day : days;
    const int64_t all = days + 719468, era = all / 146097, rest = all - era * 146097;
    const int64_t year = (rest - rest / 1460 + rest / 36524 - rest / 146096) / 365;
    const int64_t day = rest - (365 * year + year / 4 - year / 100), month = (5 * day + 2) / 153;
    VividDate d = {(int)(year + era * 400), (int)(month < 10 ? month + 3 : month - 9),
                   (int)(day - (153 * month + 2) / 5 + 1)};
    if (d.month <= 2) d.year++;
    return d;
}

VividWeekday vivid_weekday(VividDate d) {
    return (VividWeekday)((vivid_date_days(d) - first_day + VV_MONDAY) % 7);
}

VividDate vivid_date_add(VividDate d, int64_t days) {
    const int64_t from = vivid_date_days(d), most = last_day - first_day;
    return vivid_date_from(from + (days < -most ? -most : days > most ? most : days));
}

VividDate vivid_date_shift(VividDate d, int64_t months) {
    const int64_t most = 9999 * 12;
    if (!vivid_date_valid(d)) return d;
    int64_t at = (int64_t)d.year * 12 + d.month - 1 +
        (months < -most ? -most : months > most ? most : months);
    if (at < 12) return (VividDate){1, 1, 1};
    if (at >= (most + 12)) return (VividDate){9999, 12, 31};
    d.year = (int)(at / 12);
    d.month = (int)(at % 12) + 1;
    const int days = vivid_month_days(d.year, d.month);
    if (d.day > days) d.day = days;
    return d;
}

VividDate vivid_today(void) {
    const time_t now = time(NULL);
    struct tm local;
#if defined(_WIN32)
    if (localtime_s(&local, &now)) return vivid_date_from((int64_t)now / 86400);
#else
    if (!localtime_r(&now, &local)) return vivid_date_from((int64_t)now / 86400);
#endif
    return (VividDate){local.tm_year + 1900, local.tm_mon + 1, local.tm_mday};
}

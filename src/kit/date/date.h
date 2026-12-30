#ifndef VV_KIT_DATE_H
#define VV_KIT_DATE_H

#include "../kit.h"
#include <vivid/kit/date.h>

extern const char *const vv_date_months[12];
extern const char *const vv_date_weekdays[7];
bool vv_date_read(const char *text, const char *pattern, int year, VividDate *date);
enum { VV_DATE_TEXT = 32 };
void vv_date_iso(VividDateRange range, char out[VV_DATE_TEXT]);
typedef struct { char *at; size_t room, used; } VvDateOut;
void vv_date_put(VvDateOut *out, const char *text, size_t bytes);
void vv_date_digits(VvDateOut *out, int value, int width);

#endif

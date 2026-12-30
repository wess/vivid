#ifndef VV_KIT_DATE_FIELD_H
#define VV_KIT_DATE_FIELD_H

#include "date.h"

typedef enum { VV_TYPED_OK, VV_TYPED_ODD, VV_TYPED_BLOCKED } VvEntered;

typedef struct {
    VividEditor *editor;
    VividKey shown;
    bool open, typed, stale;
    VvEntered wrong;
} VvDrop;
VvDrop *vv_date_drop(Vivid *ui, VividKey key);
void vv_date_done(VvDrop *drop);

typedef struct {
    VvWire wire;
    VvField field;
    const char *text;
    const char *placeholder, *icon, *open_label;
    bool clearable;
    VividScale size, radius;
    VvEntered (*commit)(Vivid *ui, const void *context, const char *text);
    const void *context;
} VvDateField;
VividId vv_date_field(Vivid *ui, VividId parent, VividNode box, VvDrop *drop, VvDateField field);

bool vv_date_span(const char *text, const char *pattern, int year, VividDateRange *range);

#endif

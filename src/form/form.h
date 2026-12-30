#ifndef VV_FORM_H
#define VV_FORM_H

#include "../internal.h"
#include <vivid/form.h>

typedef struct {
    char *name, *first, *value;
    const VividRule *rules;
    size_t count;
    char *error;
    bool touched;
} VvFormField;

struct VividForm { VvFormField *fields; size_t count; };

const char *vv_form_wrong(const VividForm *form, const VvFormField *field, char room[VV_FORM_MESSAGE]);

#endif

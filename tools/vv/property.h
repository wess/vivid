#ifndef VV_PROPERTY_H
#define VV_PROPERTY_H

#include "schema.h"

typedef enum { NAMED, WORDS, BARE } Form;

typedef struct {
    const Field *field;
    Form form;
    size_t start, name, colon, value, end;
} Property;

typedef struct {
    Property items[FIELDS];
    size_t count;
} Properties;

bool properties_read(const Source *source, const Element *element, size_t open, size_t close,
                     Properties *properties);
const Property *properties_find(const Properties *properties, const char *member);

#endif

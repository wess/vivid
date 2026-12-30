#ifndef VV_SCHEMA_H
#define VV_SCHEMA_H

#include "token.h"

enum { FIELDS = 192 };
typedef enum {
    PLAIN, LENGTH, ALIGN, FLOW, FLAG, SELF, FIT, ANCHOR, HIT, CURSOR, TEXT_ALIGN, AREA, COLOR,
    KIT = 100, TYPES = 1000
} Type;

typedef struct {
    const char *name, *member;
    Type type;
} Field;

typedef struct {
    const char *name, *preset;
    const char *fixed;
    const char *words;
    const char *call, *type;
    const Field *fields;
    size_t count;
} Element;

typedef struct { Type type; const char *name, *value; } Keyword;

/* Generated from the kit's headers. */
extern const Element kit_elements[];
extern const size_t kit_element_count;
extern const Keyword kit_keywords[];
extern const size_t kit_keyword_count;

const Element *element_named(const Token *token);
const Field *field_named(const Element *element, const Token *token);
const Field *field_member(const Element *element, const char *member);
const char *keyword(Type type, const Token *token);
const char *nearest_element(const Token *token);
const char *nearest_field(const Element *element, const Token *token);

#endif

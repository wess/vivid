#ifndef VV_KIT_JSON_H
#define VV_KIT_JSON_H

#include "../../internal.h"

/* Allocates nothing and never recurses, so untrusted text is safe to read. */
enum { VV_JSON_DEPTH = 64 };
typedef enum {
    VV_JSON_ERROR, VV_JSON_END, VV_JSON_NULL, VV_JSON_FALSE, VV_JSON_TRUE, VV_JSON_NUMBER, VV_JSON_STRING,
    VV_JSON_KEY, VV_JSON_OBJECT, VV_JSON_ARRAY,
    VV_JSON_CLOSE
} VvJsonKind;

typedef struct {
    const char *text;
    size_t bytes, at;
    VvJsonKind kind;
    size_t start;
    size_t raw, length;
    bool escaped;
    double number;
    unsigned depth;
    uint64_t arrays;
    uint8_t expect;
    size_t fault;
    char reason[112];
} VvJson;

/* The text must stay in place while the reader is in use. */
void vv_json_open(VvJson *json, const char *text, size_t bytes);
VvJsonKind vv_json_next(VvJson *json);
bool vv_json_skip(VvJson *json);
bool vv_json_fail(VvJson *json, const char *format, ...)
#if defined(__GNUC__)
    __attribute__((format(printf, 2, 3)))
#endif
    ;
void vv_json_explain(const VvJson *json, char *out, size_t room);

bool vv_json_is(const VvJson *json, const char *text);
/* Returns the full length, which can be more than fits. */
size_t vv_json_text(const VvJson *json, char *out, size_t room);
/* The caller frees it. */
char *vv_json_copy(const VvJson *json, size_t *length);
bool vv_json_integer(const VvJson *json, int64_t *out);

typedef struct { char *out; size_t room, used; } VvJsonOut;
void vv_json_put(VvJsonOut *out, const char *text);
void vv_json_quote(VvJsonOut *out, const char *text, size_t bytes);
void vv_json_put_number(VvJsonOut *out, double value);

#endif

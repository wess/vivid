#ifndef VIVID_FORM_H
#define VIVID_FORM_H

#include <vivid/event.h>

/* The application keeps the form in its state. Give each input the name of its field as its key. */
typedef struct VividForm VividForm;

typedef enum {
    VV_RULE_REQUIRED = 1, /* More than spaces. Every other rule accepts an empty value. */
    VV_RULE_MIN_LENGTH, VV_RULE_MAX_LENGTH, /* Counted in characters, against limit. */
    VV_RULE_EMAIL,
    VV_RULE_NUMBER,
    VV_RULE_MIN, VV_RULE_MAX, /* A number, against limit. */
    VV_RULE_ONE_OF,           /* One of options. */
    VV_RULE_SAME,             /* Equal to the field named by other. */
    VV_RULE_CUSTOM            /* The valid or the check function decides. */
} VividRuleKind;

typedef struct {
    VividRuleKind kind;
    double limit;
    const char *const *options;
    size_t count;
    const char *other;
    bool (*valid)(const char *value, const VividForm *form, void *context);
    void *context;
    const char *message; /* Takes the place of the built-in English one. */
    /* Decides in place of valid, and can write what is wrong. Room is VV_FORM_MESSAGE bytes with
       the zero at the end. */
    bool (*check)(const char *value, const VividForm *form, void *context, char *message, size_t room);
} VividRule;
enum { VV_FORM_MESSAGE = 256 };

typedef struct {
    const char *name, *value;
    const VividRule *rules; /* Rules and their strings must outlive the form. */
    size_t count;
} VividFormField;

/* Copies the names and values. Returns NULL without memory or with a missing name. */
VividForm *vivid_form(const VividFormField *fields, size_t count);
void vivid_form_free(VividForm *form);

/* An unknown field has an empty value. */
const char *vivid_form_value(const VividForm *form, const char *name);
/* A field that has an error is checked again as it changes. */
bool vivid_form_set(VividForm *form, const char *name, const char *value);
/* Takes changes from the inputs, and checks a field when it loses focus. False for other events. */
bool vivid_form_event(VividForm *form, VividEvent event);

/* The error to show, or NULL. */
const char *vivid_form_error(const VividForm *form, const char *name);
/* Shows an error from elsewhere, such as a server. A change of the field clears it. */
void vivid_form_fail(VividForm *form, const char *name, const char *message);
/* Checks one field or all of them, and updates the errors. */
bool vivid_form_check(VividForm *form, const char *name);
bool vivid_form_submit(VividForm *form);
/* Whether every rule passes right now. It doesn't show errors. */
bool vivid_form_valid(const VividForm *form);
/* Whether a field, or with NULL any field, differs from its first value. */
bool vivid_form_dirty(const VividForm *form, const char *name);
/* Whether a field was changed, checked or left. */
bool vivid_form_touched(const VividForm *form, const char *name);
void vivid_form_reset(VividForm *form);

#endif

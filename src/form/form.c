#include "form.h"

static void drop(char *s) {
    if (s) vivid_erase(s, strlen(s));
    free(s);
}

static bool put(char **slot, const char *s) {
    char *next = vv_strdup(s);
    if (s && !next) return false;
    drop(*slot);
    *slot = next;
    return true;
}

VividForm *vivid_form(const VividFormField *fields, size_t count) {
    if ((!fields && count) || count > SIZE_MAX / sizeof(VvFormField)) return NULL;
    VividForm *f = calloc(1, sizeof(*f));
    if (!f) return NULL;
    if (count && !(f->fields = calloc(count, sizeof(*f->fields)))) { free(f); return NULL; }
    for (size_t i = 0; i < count; ++i) {
        VvFormField *to = &f->fields[f->count++];
        const char *value = fields[i].value ? fields[i].value : "";
        if (!fields[i].name || !put(&to->name, fields[i].name) || !put(&to->first, value) ||
                !put(&to->value, value)) {
            vivid_form_free(f);
            return NULL;
        }
        to->rules = fields[i].rules;
        to->count = fields[i].count;
    }
    return f;
}

void vivid_form_free(VividForm *f) {
    if (!f) return;
    for (size_t i = 0; i < f->count; ++i) {
        VvFormField *x = &f->fields[i];
        drop(x->name); drop(x->first); drop(x->value); drop(x->error);
    }
    free(f->fields);
    free(f);
}

static VvFormField *form_field(const VividForm *f, const char *name) {
    for (size_t i = 0; f && name && i < f->count; ++i)
        if (!strcmp(f->fields[i].name, name)) return &f->fields[i];
    return NULL;
}

const char *vivid_form_value(const VividForm *f, const char *name) {
    const VvFormField *x = form_field(f, name);
    return x ? x->value : "";
}

static bool check(VividForm *f, VvFormField *x) {
    char room[VV_FORM_MESSAGE];
    const char *wrong = vv_form_wrong(f, x, room);
    x->touched = true;
    put(&x->error, wrong);
    return !wrong;
}

static bool set(VividForm *f, VvFormField *x, const char *value) {
    if (!put(&x->value, value ? value : "")) return false;
    x->touched = true;
    if (x->error) check(f, x);
    for (size_t i = 0; i < f->count; ++i)
        for (size_t r = 0; f->fields[i].error && f->fields[i].rules && r < f->fields[i].count; ++r)
            if (f->fields[i].rules[r].kind == VV_RULE_SAME && f->fields[i].rules[r].other &&
                !strcmp(f->fields[i].rules[r].other, x->name)) { check(f, &f->fields[i]); break; }
    return true;
}

bool vivid_form_set(VividForm *f, const char *name, const char *value) {
    VvFormField *x = form_field(f, name);
    return x && set(f, x, value);
}

bool vivid_form_event(VividForm *f, VividEvent e) {
    for (size_t i = 0; f && e.key && i < f->count; ++i) {
        VvFormField *x = &f->fields[i];
        if (vivid_key(x->name) != e.key) continue;
        if (e.kind == VV_CHANGE && e.text) return set(f, x, e.text);
        if (e.kind == VV_FOCUS && e.value <= 0 && (x->touched || *x->value)) { check(f, x); return true; }
        return false;
    }
    return false;
}

const char *vivid_form_error(const VividForm *f, const char *name) {
    const VvFormField *x = form_field(f, name);
    return x ? x->error : NULL;
}

void vivid_form_fail(VividForm *f, const char *name, const char *message) {
    VvFormField *x = form_field(f, name);
    if (x) put(&x->error, message);
}

bool vivid_form_check(VividForm *f, const char *name) {
    VvFormField *x = form_field(f, name);
    return x && check(f, x);
}

bool vivid_form_submit(VividForm *f) {
    bool good = f != NULL;
    for (size_t i = 0; f && i < f->count; ++i) good &= check(f, &f->fields[i]);
    return good;
}

bool vivid_form_valid(const VividForm *f) {
    char room[VV_FORM_MESSAGE];
    for (size_t i = 0; f && i < f->count; ++i) if (vv_form_wrong(f, &f->fields[i], room)) return false;
    return f != NULL;
}

bool vivid_form_dirty(const VividForm *f, const char *name) {
    for (size_t i = 0; f && i < f->count; ++i)
        if ((!name || !strcmp(f->fields[i].name, name)) && strcmp(f->fields[i].value, f->fields[i].first))
            return true;
    return false;
}

bool vivid_form_touched(const VividForm *f, const char *name) {
    const VvFormField *x = form_field(f, name);
    return x && x->touched;
}

void vivid_form_reset(VividForm *f) {
    for (size_t i = 0; f && i < f->count; ++i) {
        VvFormField *x = &f->fields[i];
        put(&x->value, x->first);
        put(&x->error, NULL);
        x->touched = false;
    }
}

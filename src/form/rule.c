#include "form.h"

static bool blank(const char *s) {
    while (*s == ' ' || (*s >= 9 && *s <= 13)) s++;
    return !*s;
}

static bool email(const char *s) {
    const char *at = strchr(s, '@');
    if (!at || at == s || strchr(at + 1, '@') || strpbrk(s, " \t\r\n")) return false;
    const char *dot = strrchr(at + 1, '.');
    return dot && at[1] != '.' && dot[1] && !strstr(at, "..");
}

static size_t letters(const char *s) {
    size_t n = 0;
    for (; *s; ++s) n += ((unsigned char)*s & 0xc0) != 0x80;
    return n;
}

static bool among(const VividRule *r, const char *value) {
    for (size_t i = 0; r->options && i < r->count; ++i)
        if (r->options[i] && !strcmp(r->options[i], value)) return true;
    return false;
}

static void finish(char room[VV_FORM_MESSAGE]) {
    room[VV_FORM_MESSAGE - 1] = 0;
    const size_t bytes = strlen(room);
    size_t start = bytes;
    while (start && ((unsigned char)room[start - 1] & 0xc0) == 0x80) start--;
    const unsigned char lead = start ? (unsigned char)room[start - 1] : 0;
    const size_t needs = lead >= 0xf0 ? 3 : lead >= 0xe0 ? 2 : lead >= 0xc0;
    if (bytes - start < needs) room[start - 1] = 0;
}

static bool custom(const VividForm *f, const VividRule *r, const char *value, char room[VV_FORM_MESSAGE]) {
    room[0] = 0;
    if (r->check(value, f, r->context, room, VV_FORM_MESSAGE)) return true;
    finish(room);
    return false;
}

static bool passes(const VividForm *f, const VividRule *r, const char *value, char room[VV_FORM_MESSAGE]) {
    double number;
    if (r->kind == VV_RULE_CUSTOM && r->check) return custom(f, r, value, room);
    if (r->kind == VV_RULE_CUSTOM) return !r->valid || r->valid(value, f, r->context);
    if (r->kind == VV_RULE_SAME) return !strcmp(value, vivid_form_value(f, r->other));
    if (r->kind == VV_RULE_REQUIRED) return !blank(value);
    if (blank(value)) return true;
    switch (r->kind) {
        case VV_RULE_MIN_LENGTH: return (double)letters(value) >= r->limit;
        case VV_RULE_MAX_LENGTH: return (double)letters(value) <= r->limit;
        case VV_RULE_EMAIL: return email(value);
        case VV_RULE_NUMBER: return vv_decimal(value, &number);
        case VV_RULE_MIN: return vv_decimal(value, &number) && number >= r->limit;
        case VV_RULE_MAX: return vv_decimal(value, &number) && number <= r->limit;
        case VV_RULE_ONE_OF: return among(r, value);
        default: return true;
    }
}

static const char *message(const VividRule *r, char room[VV_FORM_MESSAGE]) {
    char limit[VV_DECIMAL];
    if (r->kind == VV_RULE_CUSTOM && r->check && *room) return room;
    if (r->message) return r->message;
    vv_decimal_text(limit, r->limit, -1, false);
    const char *plural = r->limit == 1 ? "" : "s";
    switch (r->kind) {
        case VV_RULE_REQUIRED: return "Fill in this field";
        case VV_RULE_MIN_LENGTH:
            snprintf(room, VV_FORM_MESSAGE, "Use at least %s character%s", limit, plural);
        return room;
        case VV_RULE_MAX_LENGTH: snprintf(room, VV_FORM_MESSAGE, "Use at most %s character%s", limit, plural);
        return room;
        case VV_RULE_EMAIL: return "Enter an email address, such as name@example.com";
        case VV_RULE_NUMBER: return "Enter a number";
        case VV_RULE_MIN: snprintf(room, VV_FORM_MESSAGE, "Enter a number of at least %s", limit);
        return room;
        case VV_RULE_MAX: snprintf(room, VV_FORM_MESSAGE, "Enter a number of at most %s", limit); return room;
        case VV_RULE_ONE_OF: return "Choose one of the options";
        case VV_RULE_SAME: return "These don't match";
        default: return "This isn't valid";
    }
}

const char *vv_form_wrong(const VividForm *form, const VvFormField *field, char room[VV_FORM_MESSAGE]) {
    for (size_t i = 0; field->rules && i < field->count; ++i)
        if (!passes(form, &field->rules[i], field->value, room)) return message(&field->rules[i], room);
    return NULL;
}

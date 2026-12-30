#include "property.h"

#include <string.h>

static size_t argument_end(const Token *tokens, size_t i, size_t close) {
    for (size_t depth = 0; i < close; ++i) {
        if (mark(&tokens[i], '(') || mark(&tokens[i], '[') || mark(&tokens[i], '{')) depth++;
        else if (mark(&tokens[i], ')') || mark(&tokens[i], ']') || mark(&tokens[i], '}')) depth--;
        else if (!depth && mark(&tokens[i], ',')) return i;
    }
    return close;
}

const Property *properties_find(const Properties *properties, const char *member) {
    for (size_t i = 0; i < properties->count; ++i)
        if (!strcmp(properties->items[i].field->member, member)) return &properties->items[i];
    return NULL;
}

static bool unknown(const Source *source, const Element *element, const Token *token) {
    const char *near = nearest_field(element, token);
    return report(source, token, "unknown property '%.*s'%s%s%s", (int)token->size, token->text,
                  near ? ", did you mean '" : "", near ? near : "", near ? "'?" : "");
}

static bool read(const Source *source, const Element *element, bool first, Property *p) {
    const Token *tokens = source->tokens, *name = &tokens[p->name];
    const size_t after = significant(tokens, p->name + 1);
    p->form = NAMED;
    if (name->kind == NAME && after < p->end && mark(&tokens[after], ':')) {
        p->field = field_named(element, name);
        p->colon = after;
        p->value = significant(tokens, after + 1);
        if (!p->field) return unknown(source, element, name);
        return p->value < p->end ||
               report(source, name, "'%s' needs a value after the colon", p->field->name);
    }
    if (first && element->words) {
        p->form = WORDS;
        p->field = field_member(element, element->words);
        p->value = p->name;
        return true;
    }
    if (name->kind != NAME || after < p->end)
        return report(source, name, "%s(...) takes properties such as gap: 8", element->name);
    p->form = BARE;
    p->field = field_named(element, name);
    if (!p->field) return unknown(source, element, name);
    return p->field->type == FLAG ||
           report(source, name, "'%s' needs a value, as in %s: ...", p->field->name, p->field->name);
}

static bool allowed(const Source *source, const Element *element, const Properties *properties,
                    const Property *p) {
    const Token *name = &source->tokens[p->name];
    if (element->fixed && !strcmp(p->field->member, element->fixed))
        return report(source, name, "%s(...) already sets '%s'", element->name, element->fixed);
    return !properties_find(properties, p->field->member) ||
           report(source, name, "'%s' is set twice", p->field->name);
}

bool properties_read(const Source *source, const Element *element, size_t open, size_t close,
                     Properties *properties) {
    const Token *tokens = source->tokens;
    properties->count = 0;
    for (size_t i = open + 1; i < close; ++i)
        if (tokens[i].kind == DIRECTIVE)
            return report(source, &tokens[i], "move this directive outside %s(...)", element->name);
    for (size_t start = open + 1; significant(tokens, start) < close;) {
        Property p = {.start = start, .name = significant(tokens, start),
                      .end = argument_end(tokens, start, close)};
        if (p.name == p.end) return report(source, &tokens[p.end], "expected a property before ','");
        if (!read(source, element, start == open + 1, &p) ||
            !allowed(source, element, properties, &p)) return false;
        properties->items[properties->count++] = p;
        start = p.end + (p.end < close);
    }
    const Property *action = properties_find(properties, "action");
    return !action || element->call || properties_find(properties, "key") ||
           report(source, &tokens[action->name], "'action' needs a 'key' on the same element");
}

#include "lower.h"

#include "place.h"
#include "property.h"

static void copy(FILE *out, const Token *tokens, size_t from, size_t to) {
    for (size_t i = from; i < to; ++i) fwrite(tokens[i].text, 1, tokens[i].size, out);
}

static size_t closing(const Token *tokens, size_t open) {
    size_t depth = 0;
    for (size_t i = open; tokens[i].kind != END; ++i) {
        if (mark(&tokens[i], '(') || mark(&tokens[i], '[') || mark(&tokens[i], '{')) depth++;
        else if ((mark(&tokens[i], ')') || mark(&tokens[i], ']') || mark(&tokens[i], '}')) &&
                 !--depth) return mark(&tokens[i], ')') ? i : 0;
    }
    return 0;
}

static void write_value(FILE *out, const Token *tokens, const Property *p) {
    const size_t after = significant(tokens, p->value + 1);
    const bool call = after < p->end && mark(&tokens[after], '(');
    const char *constant = keyword(p->field->type, &tokens[p->value]);
    const bool flex = constant && matches(&tokens[p->value], "flex");
    if (constant && (flex ? call : after >= p->end)) {
        fputs(constant, out);
        copy(out, tokens, p->value + 1, p->end);
    } else {
        copy(out, tokens, p->value, p->end);
    }
}

static void write_property(FILE *out, const Token *tokens, const Property *p) {
    copy(out, tokens, p->start, p->name);
    fprintf(out, ".%s", p->field->member);
    if (p->form == BARE) {
        fputs(" = true", out);
        copy(out, tokens, p->name + 1, p->end);
        return;
    }
    if (p->form == NAMED) {
        copy(out, tokens, p->name + 1, p->colon);
        fputs(" =", out);
        copy(out, tokens, p->colon + 1, p->value);
    } else {
        fputs(" = ", out);
    }
    write_value(out, tokens, p);
}

static void write_node(FILE *out, const Token *tokens, const Element *element,
                       const Properties *properties, size_t name, size_t open, size_t close) {
    fprintf(out, "%s(ui, parent, (%s){", element->call ? element->call : "vivid_node",
            element->type ? element->type : "VividNode");
    copy(out, tokens, name + 1, open);
    fprintf(out, "%s, ", element->preset);
    if (element->words && !element->call && !properties_find(properties, "ink"))
        fputs(".ink = VV_COLOR(0xffffff), ", out);
    size_t end = open + 1;
    for (size_t i = 0; i < properties->count; ++i) {
        const Property *p = &properties->items[i];
        write_property(out, tokens, p);
        end = p->end;
        if (end < close) {
            copy(out, tokens, end, end + 1);
            end++;
        }
    }
    copy(out, tokens, end, close);
    fputs("})", out);
}

static size_t write_element(FILE *out, const Source *source, const Element *element, size_t name) {
    const Token *tokens = source->tokens;
    const size_t open = significant(tokens, name + 1), close = closing(tokens, open);
    if (!close) return report(source, &tokens[open], "unclosed '(' after '%s'", element->name);
    Properties properties;
    if (!properties_read(source, element, open, close, &properties)) return 0;
    const size_t after = significant(tokens, close + 1);
    const bool block = mark(&tokens[after], '{');
    if (!block && !mark(&tokens[after], ';'))
        return report(source, &tokens[close], "expected ';' or '{' after %s(...)", element->name);
    if (block) fputs("{ const VividId vv_id = ", out);
    write_node(out, tokens, element, &properties, name, open, close);
    if (block) fputs(", parent = vv_id; (void)parent;", out);
    if (block && element->call) fputs(" if (vv_id != VV_NONE) {", out);
    copy(out, tokens, close + 1, after);
    if (!block) fputc(';', out);
    return after + 1;
}

static bool own_call(const Token *tokens, size_t name) {
    const size_t first = significant(tokens, significant(tokens, name + 1) + 1);
    return matches(&tokens[first], "ui") && mark(&tokens[significant(tokens, first + 1)], ',');
}

static bool misspelled(const Source *source, size_t name) {
    const Token *tokens = source->tokens;
    const size_t property = significant(tokens, significant(tokens, name + 1) + 1);
    if (tokens[property].kind != NAME ||
        !mark(&tokens[significant(tokens, property + 1)], ':')) return false;
    const char *near = nearest_element(&tokens[name]);
    report(source, &tokens[name], "unknown element '%.*s'%s%s%s", (int)tokens[name].size,
           tokens[name].text, near ? ", did you mean '" : "", near ? near : "", near ? "'?" : "");
    return true;
}

bool lower(const Source *source, FILE *out) {
    const Token *tokens = source->tokens;
    Place place = {0};
    for (size_t i = 0; tokens[i].kind != END;) {
        const Token *token = &tokens[i];
        if (token->kind == SPACE || token->kind == DIRECTIVE) {
            copy(out, tokens, i, i + 1);
            i++;
            continue;
        }
        size_t last = i;
        bool guarded = false;
        if (place.ready && token->kind == NAME && mark(&tokens[significant(tokens, i + 1)], '(')) {
            const Element *element = own_call(tokens, i) ? NULL : element_named(token);
            if (!element && misspelled(source, i)) return false;
            if (element) {
                const size_t after = write_element(out, source, element, i);
                if (!after) return false;
                last = after - 1;
                guarded = element->call && mark(&tokens[last], '{');
            }
        }
        if (last == i) copy(out, tokens, i, i + 1);
        if (mark(&tokens[last], '}') && place.depth && place.scopes[place.depth - 1].guarded) fputc('}', out);
        if (!place_advance(&place, &tokens[last]))
            return report(source, &tokens[last], "brackets are nested more than %d deep", NESTING);
        if (guarded) place.scopes[place.depth - 1].guarded = true;
        i = last + 1;
    }
    return true;
}

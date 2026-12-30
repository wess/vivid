#include "place.h"

static bool in_block(const Place *place) {
    return place->depth && place->scopes[place->depth - 1].open == '{';
}

static bool value_keyword(const Token *token) {
    return matches(token, "return") || matches(token, "sizeof") || matches(token, "case");
}

bool place_advance(Place *place, const Token *token) {
    const char c = token->kind == MARK ? *token->text : 0;
    const bool head = place->head;
    unsigned *ternaries = place->depth ? &place->scopes[place->depth - 1].ternaries : NULL;
    place->head = token->kind == NAME && !value_keyword(token);
    place->ready = false;
    if (c == '(' || c == '[' || c == '{') {
        if (place->depth == NESTING) return false;
        place->scopes[place->depth].open = c;
        place->scopes[place->depth].head = c == '(' && head;
        place->scopes[place->depth].guarded = false;
        place->scopes[place->depth++].ternaries = 0;
        place->ready = c == '{';
    } else if (c == ')' || c == ']' || c == '}') {
        const bool closed = place->depth && place->scopes[--place->depth].head;
        place->ready = in_block(place) && (c == '}' || closed);
    } else if (c == ';') {
        if (ternaries) *ternaries = 0;
        place->ready = in_block(place);
    } else if (c == '?') {
        if (ternaries) ++*ternaries;
    } else if (c == ':') {
        if (ternaries && *ternaries) --*ternaries;
        else place->ready = in_block(place);
    } else if (matches(token, "else") || matches(token, "do")) {
        place->ready = in_block(place);
    }
    return true;
}

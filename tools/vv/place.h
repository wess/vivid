#ifndef VV_PLACE_H
#define VV_PLACE_H

#include "token.h"

enum { NESTING = 256 };

typedef struct {
    struct {
        char open;
        bool head;
        bool guarded;
        unsigned ternaries;
    } scopes[NESTING];
    size_t depth;
    bool ready;
    bool head;
} Place;

bool place_advance(Place *place, const Token *token);

#endif

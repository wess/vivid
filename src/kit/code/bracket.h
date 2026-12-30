#ifndef VV_CODE_BRACKET_H
#define VV_CODE_BRACKET_H

#include "states.h"

typedef struct { size_t at, other; bool found, matched; } VvPair;
/* Looks through at most about 128 KB. */
VvPair vv_bracket_pair(const VividEditor *e, const VvStates *s, size_t offset);
bool vv_bracket_open(const VividEditor *e, const VvStates *s, size_t offset, char close, size_t *at);
bool vv_bracket_quoted(const VividEditor *e, const VvStates *s, size_t offset);
char vv_bracket_other(char c);
static inline bool vv_bracket_opens(char c) { return c == '(' || c == '[' || c == '{'; }

#endif

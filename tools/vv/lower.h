#ifndef VV_LOWER_H
#define VV_LOWER_H

#include "token.h"

#include <stdio.h>

/* Writes C with the same line numbers as the view source. Reports errors and returns false. */
bool lower(const Source *source, FILE *out);

#endif

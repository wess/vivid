#ifndef VV_CODE_HIGHLIGHT_H
#define VV_CODE_HIGHLIGHT_H

#include "scan.h"

typedef struct { const VvToken *tokens; unsigned count; } VvTokens;

VvToken *vv_code_scan(VividLanguage language, const char *text, size_t bytes, unsigned *count);
VvTokens vv_code_tokens(Vivid *ui, VividLanguage language, const char *text, size_t bytes);
/* Colors holds VV_TOKENS entries, or is NULL for the theme's. */
const VividSpan *vv_code_part(Vivid *ui, VvTokens tokens, size_t start, size_t end,
                              const VividColor *colors, size_t *count);
const VividSpan *vv_code_spans(Vivid *ui, VividLanguage language, const char *text,
                               size_t bytes, size_t *count);
void vv_code_text(Vivid *ui, VividId parent, VividLanguage language, VvTokens tokens, const char *text,
                  size_t bytes, VividNode style);
VividColor vv_code_fill(const VividTheme *t);
void vv_code_colors(Vivid *ui, const VividColor *custom, const VividColor *grounds, unsigned count,
                    VividColor colors[VV_TOKENS]);

#endif

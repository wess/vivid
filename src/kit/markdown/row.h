#ifndef VV_MARKDOWN_ROW_H
#define VV_MARKDOWN_ROW_H

#include "inline.h"

bool vv_mark_show(VvArena *arena, const char *text, uint32_t bytes, const VvMarkLine *is, bool marks,
                  VividMarkdownRow *row);
void vv_mark_sizes(const VvMarkLine *is, VividMarkdownRow *row);

#endif

#ifndef VV_MARKDOWN_LINE_H
#define VV_MARKDOWN_LINE_H

#include "../code/scan.h"
#include <vivid/kit/parse.h>

enum { VV_QUOTES = 16 };

typedef VividMarkdownLine VvMarkLine;

VvMarkLine vv_mark_line(const char *text, size_t bytes, VvMarkScan *state);
uint32_t vv_mark_blank(const char *text, size_t bytes, uint32_t *at, uint32_t column, uint32_t most);

#endif

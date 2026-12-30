#ifndef VV_CODE_LINES_H
#define VV_CODE_LINES_H

#include "../../editor/editor.h"
#include "../../editor/view.h"
#include "scan.h"

typedef struct { size_t first, last; } VvLines;
VvLines vv_lines_of(const VividEditor *e);
typedef struct { size_t at, remove, bytes; const char *insert; } VvLineEdit;
typedef VvLineEdit (*VvLineEach)(const char *line, size_t bytes, const void *context);
bool vv_lines_edit(VividEditor *e, VvLineEach each, const void *context);
bool vv_lines_splice(VividEditor *e, size_t start, size_t end, const char *text,
                     size_t bytes, VividRange selection);
void vv_code_line(Vivid *ui, VvLook *look, const char *text, size_t bytes, unsigned tab,
                  VividLanguage language, VvScan state, const VividColor *colors, bool measure);
size_t vv_lines_blank(const char *line, size_t bytes, unsigned tab, unsigned *columns);
/* Room holds at least 65 bytes. */
size_t vv_lines_indent(char *out, unsigned columns, unsigned tab, bool hard);

#endif

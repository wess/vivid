#ifndef VV_CODE_H
#define VV_CODE_H

#include "../input/input.h"
#include <vivid/kit/code.h>
#include "bracket.h"
#include "highlight.h"
#include "lines.h"

enum { VV_CLOSERS = 8, VV_MATCHES = 100000 };

typedef struct {
    bool open, replacing, cased;
    VividEditor *query, *with;
    size_t *matches;
    unsigned capacity, count;
    size_t scanned;
    size_t origin;
    uint64_t source, revision, asked;
    bool asked_cased;
} VvFind;

/* Message is only valid while the view runs. */
typedef struct { VividDiagnostic about; size_t index; } VvProblem;

typedef struct {
    VividKey key;
    VvWire wire;
    VividEditor *editor;
    VividLanguage language;
    VividHighlight highlight;
    void *highlight_context;
    VvStates states;
    VvFind find;
    VividColor colors[VV_TOKENS];
    VividColor ink, active, match, match_now, bracket, gutter, gutter_active, line;
    VividColor severities[4];
    float size, row, cell;
    unsigned tab;
    bool hard, readonly, pairs, finds, menu;
    bool flipped;
    bool leaving;
    const VvProblem *problems;
    size_t problem_count;
    const VividMark *marks;
    size_t mark_count;
    VvPair pair;
    uint64_t pair_source, pair_revision;
    size_t pair_at;
    size_t closers[VV_CLOSERS];
    unsigned closer_count;
    size_t hover;
    double hover_since;
    VividPoint hover_at;
    size_t drag;
} VvCode;

VividKey vv_code_scroll(VividKey key);
void vv_code_touch(Vivid *ui, VvCode *c, uint64_t revision, bool reveal);
bool vv_code_focused(Vivid *ui, const VvCode *c);

void vv_code_look(Vivid *ui, const VividEditor *e, size_t line, bool measure, VvLook *look, void *context);
void vv_code_under(Vivid *ui, VividRect bounds, void *context);

void vv_gutter(Vivid *ui, VividId parent, VvCode *c, float width);
float vv_gutter_width(const VvCode *c);

bool vv_code_key(Vivid *ui, VvCode *c, const VividEvent *event);
bool vv_code_type(VvCode *c, const char *text);
bool vv_code_enter(VvCode *c);
bool vv_code_backspace(VvCode *c);

void vv_problems(Vivid *ui, VvCode *c, const VividDiagnostic *diagnostics, size_t count);
size_t vv_problem_from(const VvCode *c, size_t line);
VividRange vv_problem_range(const VvCode *c, const VvProblem *p);
bool vv_problem_next(VvCode *c, bool back);
void vv_problem_hover(Vivid *ui, VvCode *c, const VividEvent *event);
void vv_problem_popup(Vivid *ui, VividId parent, VvCode *c);
void vv_problem_strip(Vivid *ui, VividId parent, const VvCode *c);

size_t vv_find_text(const char *text, size_t bytes, const char *needle, size_t size, size_t from, bool cased);
void vv_find_open(Vivid *ui, VvCode *c, bool replace);
void vv_find_close(Vivid *ui, VvCode *c);
bool vv_find_step(VvCode *c, bool back);
void vv_find_first(VvCode *c);
bool vv_find_run(VvCode *c);
unsigned vv_find_current(const VvCode *c);
bool vv_find_replace(VvCode *c, bool all);
void vv_find_bar(Vivid *ui, VividId parent, VvCode *c);
void vv_find_free(VvFind *f);

#endif

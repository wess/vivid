#ifndef VIVID_EDITOR_INTERNAL_H
#define VIVID_EDITOR_INTERNAL_H
#include "../internal.h"

enum { VV_CHANGES = 16 };

typedef struct {
    size_t at, removed_bytes, inserted_bytes;
    char *removed, *inserted;
    VividRange before, after;
} VvEdit;

typedef struct { uint64_t revision; size_t line, removed, added; } VvChange;

struct VividEditor {
    uint64_t id; /* Never used again, unlike an address. */
    unsigned holders;
    bool dead; /* The application freed it, but a window still holds it. */
    VividEditorOptions options;
    bool shown;
    char *text;
    size_t bytes, capacity;
    size_t *starts;
    unsigned lines, starts_capacity;
    uint64_t revision;
    VividRange selection, marked;
    bool marking;
    VvEdit *edits;
    unsigned edit_count, edit_capacity, edit_at;
    size_t history;
    bool open;
    bool locked;
    VvChange changes[VV_CHANGES];
    VividHighlight highlight;
    void *highlight_context;
};

static inline size_t vv_low(VividRange r) { return r.anchor < r.head ? r.anchor : r.head; }
static inline size_t vv_high(VividRange r) { return r.anchor < r.head ? r.head : r.anchor; }
static inline bool vv_masked(const VividEditor *e) { return e->options.secret && !e->shown; }
static inline bool vv_locked(const VividEditor *e) { return e->dead || e->options.readonly || e->locked; }
bool vv_splice(VividEditor *e, size_t start, size_t end, const char *text, size_t bytes);
/* Valid UTF-8 with plain newlines. The caller frees it with vv_forget. */
char *vv_clean(const VividEditor *e, const char *text, size_t *bytes);
void vv_forget(const VividEditor *e, char *text, size_t bytes);
bool vv_edit(VividEditor *e, size_t start, size_t end, const char *text, bool join);
void vv_history_clear(VividEditor *e);
size_t vv_snap(const VividEditor *e, size_t at);
void vv_unmark(VividEditor *e);
void vv_settle(VividEditor *e);

#endif

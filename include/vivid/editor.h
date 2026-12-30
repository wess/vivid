#ifndef VIVID_EDITOR_H
#define VIVID_EDITOR_H

#include <vivid/event.h>
#include <vivid/node.h>

/* Text, selection and undo history. It draws nothing, so it works without a window. */
typedef struct {
    bool multiline, readonly;
    bool secret;       /* Shows dots, blocks copy and erases memory. */
    size_t limit;      /* Largest size in bytes. Zero selects 64 MiB. */
    unsigned tab;      /* Spaces for each Tab press. Zero leaves Tab to focus. */
} VividEditorOptions;

VividEditor *vivid_editor(VividEditorOptions options);
/* Any time, also in an event of the editor. A window that shows it keeps its picture until the next
   frame. */
void vivid_editor_free(VividEditor *editor);

const char *vivid_editor_text(const VividEditor *editor);
size_t vivid_editor_length(const VividEditor *editor);
uint64_t vivid_editor_revision(const VividEditor *editor);
/* Replaces everything and clears the history. */
bool vivid_editor_set(VividEditor *editor, const char *text);

typedef struct { size_t anchor, head; } VividRange;
VividRange vivid_editor_selection(const VividEditor *editor);
void vivid_editor_select(VividEditor *editor, size_t anchor, size_t head);
/* Replaces a range as one undo step. The selection moves to the end of the text. */
bool vivid_editor_replace(VividEditor *editor, size_t start, size_t end, const char *text);
/* The same, with a selection of your choice in the new text. */
bool vivid_editor_splice(VividEditor *editor, size_t start, size_t end, const char *text, VividRange selection);
/* Replaces the selection, joining the previous insertion's undo step. */
bool vivid_editor_insert(VividEditor *editor, const char *text);
bool vivid_editor_undo(VividEditor *editor);
bool vivid_editor_redo(VividEditor *editor);
bool vivid_editor_can_undo(const VividEditor *editor);
bool vivid_editor_can_redo(const VividEditor *editor);
/* Ends the current undo step. */
void vivid_editor_commit(VividEditor *editor);

typedef enum { VV_GRAPHEME, VV_WORD, VV_LINE, VV_DOCUMENT } VividUnit;
size_t vivid_editor_step(const VividEditor *editor, size_t from, VividUnit unit, bool backward);
void vivid_editor_move(VividEditor *editor, VividUnit unit, bool backward, bool extend);
bool vivid_editor_delete(VividEditor *editor, VividUnit unit, bool backward);
/* The word, line or document around an offset. */
VividRange vivid_editor_around(const VividEditor *editor, size_t at, VividUnit unit);

/* Lines end at a newline and count from zero. */
size_t vivid_editor_lines(const VividEditor *editor);
size_t vivid_editor_line_start(const VividEditor *editor, size_t line);
size_t vivid_editor_line_end(const VividEditor *editor, size_t line);
size_t vivid_editor_line_at(const VividEditor *editor, size_t offset);

/* Finds text from an offset. Returns SIZE_MAX when there is no match. */
size_t vivid_editor_find(const VividEditor *editor, const char *needle, size_t from,
                         bool backward, bool match_case);

VividRange vivid_editor_marked(const VividEditor *editor);
bool vivid_editor_mark(VividEditor *editor, const char *text, size_t start, size_t end);

/* Applies a key with the platform's editing shortcuts. Returns false for other keys. */
bool vivid_editor_key(Vivid *ui, VividEditor *editor, VividKeyboardKey key, unsigned modifiers);

/* Styles for the lines on screen. Set by code and Markdown editors. */
typedef void (*VividHighlight)(const VividEditor *editor, size_t start, size_t end,
                               void (*span)(void *sink, VividSpan span), void *sink, void *context);
void vivid_editor_highlight(VividEditor *editor, VividHighlight highlight, void *context);

/* The caret's rectangle at an offset, in the node that showed the editor in the last frame. */
bool vivid_editor_rect(Vivid *ui, VividKey key, size_t offset, VividRect *rect);
/* The offset at a point in the window, or SIZE_MAX when no editor has the key. */
size_t vivid_editor_at(Vivid *ui, VividKey key, VividPoint point);

#endif

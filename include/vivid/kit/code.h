#ifndef VIVID_KIT_CODE_H
#define VIVID_KIT_CODE_H

#include <vivid/editor.h>
#include <vivid/kit/language.h>

typedef enum { VV_SEVERITY_ERROR, VV_SEVERITY_WARNING, VV_SEVERITY_INFO, VV_SEVERITY_HINT } VividSeverity;
/* A problem in a line, which counts from zero. Start and end are bytes in the line. The whole
   line is marked when they are equal. */
typedef struct {
    size_t line, start, end;
    VividSeverity severity;
    const char *message;
} VividDiagnostic;

/* A colored background behind a range of the text, such as a search result. */
typedef struct { size_t start, end; VividColor color; } VividMark;

/* The application makes the text model with vivid_editor and frees it. Edits send VV_CHANGE, and
   Command+Enter or Control+Enter sends VV_SUBMIT. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VividEditor *editor;
    const char *label; /* For assistive technology. */
    const char *placeholder;
    VividLanguage language;
    /* Takes the place of language, for other highlighters. It runs for the lines on screen. */
    VividHighlight highlight;
    void *highlight_context;
    const VividDiagnostic *diagnostics;
    size_t diagnostic_count;
    const VividMark *marks;
    size_t mark_count;
    const VividColor *tokens; /* VV_TOKENS colors. Transparent ones follow the theme. */
    float size;               /* Text size. Zero selects 13. */
    unsigned tab;             /* Columns between tab stops. Zero selects 4, and 16 is the most. */
    unsigned rows;            /* The least height, in lines. */
    bool hard_tabs;           /* Indents with tab characters instead of spaces. */
    bool readonly;
    bool wrap; /* Where long lines wrap at first. Alt+Z changes it. */
    bool no_numbers;
    bool no_pairs;            /* Leaves brackets and quotes alone. */
    bool no_find;             /* Leaves Command+F or Control+F to the application. */
    bool no_menu;             /* Leaves right-clicks to the application. */
    bool bare;                /* No border and no rounded corners. */
    bool autofocus;
    /* These follow the theme when they are transparent. */
    VividColor background, ink, caret, selection, active, gutter, gutter_active, placeholder_ink;
} VividCodeEditor;
/* Returns the node of the text, which has the component's key. */
VividId vivid_codeeditor(Vivid *ui, VividId parent, VividCodeEditor p);
#define CodeEditor(...) VV_MAKE_TEXT(vivid_codeeditor, VividCodeEditor, editor, __VA_ARGS__)

/* The editor's commands, for menus and toolbars. Each returns false when it changes nothing.
   They use the selection, and each edit is one undo step. */
bool vivid_code_comment(VividEditor *editor, VividLanguage language);
/* Columns between tab stops, or zero for 4. */
bool vivid_code_indent(VividEditor *editor, unsigned tab, bool hard_tabs);
bool vivid_code_outdent(VividEditor *editor, unsigned tab);
bool vivid_code_move(VividEditor *editor, bool up);
bool vivid_code_duplicate(VividEditor *editor, bool up);
bool vivid_code_delete(VividEditor *editor);
/* Opens the find bar of the editor with a key, with fields for replacing if replace is true. */
void vivid_code_find(Vivid *ui, VividKey key, bool replace);

#endif

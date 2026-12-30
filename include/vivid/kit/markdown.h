#ifndef VIVID_KIT_MARKDOWN_H
#define VIVID_KIT_MARKDOWN_H

#include <vivid/editor.h>
#include <vivid/kit/base.h>

/* Adds a picture for a Markdown image under parent. VV_NONE shows the words of the image instead.
   The strings are only valid during the call. */
typedef VividId (*VividMarkdownImage)(Vivid *ui, VividId parent, const char *url, const char *words, void *context);

/* Links send VV_URL, so check the address before you open it. The box of a task sends VV_CHANGE
   with the whole new text, and needs an action or a handler. */
typedef struct {
    VV_BOX;
    VV_SEND;
    const char *text;
    const char *label;      /* For assistive technology. */
    VividScale size;        /* Of the text. VV_SM by default. */
    VividColor color;       /* Links and checked boxes. The primary color by default. */
    VividColor ink;
    unsigned lines;         /* Shows only this many lines of the source. */
    bool breaks;            /* Keeps the line breaks inside a paragraph, as in a chat. */
    bool no_copy;           /* Leaves out the button that copies code. */
    VividMarkdownImage image;
    void *image_context;
} VividMarkdownView;
VividId vivid_markdownview(Vivid *ui, VividId parent, VividMarkdownView p);
#define MarkdownView(...) VV_MAKE_TEXT(vivid_markdownview, VividMarkdownView, text, __VA_ARGS__)

/* The application makes the text model with vivid_editor and frees it. Edits send VV_CHANGE, links
   VV_URL with Command or Control held, and Command+Enter VV_SUBMIT outside of a task. */
typedef struct {
    VV_BOX;
    VV_SEND;
    VividEditor *editor;
    const char *label; /* For assistive technology. */
    const char *placeholder;
    float size;              /* Text size. Zero selects 15. */
    unsigned rows;           /* The least height, in lines of text. */
    unsigned tab;            /* Spaces that Tab adds. Zero selects 4. */
    bool readonly;
    bool no_menu;            /* Leaves right-clicks to the application. */
    bool bare;               /* No border and no rounded corners. */
    bool autofocus;
    const VividColor *tokens; /* VV_TOKENS colors for code, as in vivid/kit/code.h. */
    /* These follow the theme when they are transparent. Color is for links, boxes and quotes. */
    VividColor color, background, ink, caret, selection, code, placeholder_ink;
} VividMarkdownEditor;
/* Returns the node of the text, which has the component's key. */
VividId vivid_markdowneditor(Vivid *ui, VividId parent, VividMarkdownEditor p);
#define MarkdownEditor(...) VV_MAKE_TEXT(vivid_markdowneditor, VividMarkdownEditor, editor, __VA_ARGS__)

/* The editor's commands, for menus and toolbars. Each returns false when it changes nothing, and
   each edit is one undo step. */
/* Puts a mark such as "**", "*" or "`" around the selection or the word at the caret, or takes it
   away again. */
bool vivid_markdown_mark(VividEditor *editor, const char *mark);
/* Makes the selection the words of a link, and puts the caret where the address goes. */
bool vivid_markdown_link(VividEditor *editor);
/* Checks or clears the box of a task. Lines count from zero. */
bool vivid_markdown_task(VividEditor *editor, size_t line);

#endif

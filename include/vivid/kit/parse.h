#ifndef VIVID_KIT_PARSE_H
#define VIVID_KIT_PARSE_H

#include <vivid/kit/language.h>

/* The Markdown parsers behind MarkdownView and MarkdownEditor, for views of your own. They take
   any text, and their time grows with its length. Offsets are in bytes. */

typedef enum {
    VV_LINE_BLANK, VV_LINE_TEXT, VV_LINE_HEADING, VV_LINE_BULLET, VV_LINE_ORDERED, VV_LINE_FENCE,
    VV_LINE_CODE, VV_LINE_RULE, VV_LINE_TABLE, VV_LINE_FRONT
} VividMarkdownKind;

/* What one line is. Offsets are from its start. Columns count a tab as up to four. */
typedef struct {
    uint8_t kind;           /* A VividMarkdownKind. */
    uint8_t quotes;         /* How many quotes it is in, up to 16. */
    uint8_t level;          /* 1 to 6 for headings. */
    char mark;              /* The list marker's character. A dot or a parenthesis for numbers. */
    bool task, checked;     /* A list item with a box. */
    bool fence;             /* Starts code. True for a fence, and for a list item that holds one. */
    bool front;             /* The first or last line of the front matter. */
    uint8_t language;       /* Of the code, as a VividLanguage. */
    uint32_t lead;          /* Columns before the first quote mark. */
    uint32_t inner;         /* After the quote marks. */
    uint32_t indent;        /* Columns between inner and start. */
    uint32_t start;         /* The marker, or the content when there is none. */
    uint32_t content, end;  /* Without markers, or spaces at the end. */
    uint32_t columns;       /* From inner to the content. */
    uint32_t box;           /* The bracket of a task. */
    uint32_t number;
    uint32_t info; /* Where the name of the code's language starts. */
} VividMarkdownLine;
/* Classifies a line without its newline. The state goes from each line to the next, starts as zero,
   and is the one of vivid_code_scan. */
VividMarkdownLine vivid_markdown_line(const char *line, size_t bytes, VividCodeState *state);

enum {
    VV_IS_BOLD = 1, VV_IS_ITALIC = 2, VV_IS_STRIKE = 4, VV_IS_MARKED = 8, VV_IS_CODE = 16,
    VV_IS_LINK = 32,  /* The words of a link, without its target. */
    VV_IS_BREAK = 64, /* HTML that stands for a new line. */
    VV_IS_SYNTAX = 128 /* Marks, to hide or to draw faint. */
};
typedef struct { uint32_t start, end, link; uint8_t flags; } VividMarkdownRun; /* Link counts from one. */
typedef enum { VV_TO_PAGE, VV_TO_IMAGE, VV_TO_NOTE, VV_TO_SITE, VV_TO_MAIL } VividMarkdownTarget;
/* A note is a link in double brackets. Sites and mail have no scheme. */
typedef struct {
    uint32_t start, end, words, words_end, target, target_end;
    uint8_t kind; /* A VividMarkdownTarget. */
} VividMarkdownLink;
typedef struct {
    const VividMarkdownRun *runs;   /* These cover the text. */
    const VividMarkdownLink *links; /* In order. None is inside another. */
    unsigned run_count, link_count;
} VividMarkdownInline;
/* Finds emphasis, code, links and images. The result is frame storage. Without memory, or with a
   text over 1 MB, it is all one plain run. */
VividMarkdownInline vivid_markdown_inline(Vivid *ui, const char *text, size_t bytes);
/* The address of a link without its escapes, and with a scheme, as frame storage. The text is the
   one that the link was found in. Check an address before you open it. */
const char *vivid_markdown_target(Vivid *ui, const char *text, const VividMarkdownLink *link);

/* One line as an editor draws it. */
typedef struct { uint32_t source, shown, source_bytes, shown_bytes; } VividMarkdownPart;
typedef struct {
    VividMarkdownLine line;
    const char *text;
    size_t bytes, source_bytes;
    const VividMarkdownRun *runs;   /* These cover what is shown. */
    const VividMarkdownPart *parts; /* What is shown of the source, in order. The rest is hidden. */
    const VividMarkdownLink *links; /* With offsets in the source. */
    unsigned run_count, part_count, link_count;
    float size, line_height; /* In em, and as a multiple of the size. */
    float above, below;      /* Space around it, in em. */
} VividMarkdownRow;
/* A line as frame storage, without its marks or with them as syntax. List markers are never in the
   text. Lines of code have no runs: vivid_code_scan colors them. */
VividMarkdownRow vivid_markdown_row(Vivid *ui, const char *line, size_t bytes, VividCodeState *state, bool marks);
/* Offsets in what is shown for offsets in the source, and the other way around. */
size_t vivid_markdown_shown(const VividMarkdownRow *row, size_t source);
size_t vivid_markdown_source(const VividMarkdownRow *row, size_t shown);

/* Mark is '>' for quotes, '-', '*' or '+' for bullets, and '.' or ')' for numbers. Column and width
   count from the text of the one around it. */
typedef struct { char mark; uint16_t column, width; uint32_t number; } VividMarkdownNest;
typedef struct { const char *text; uint32_t bytes; VividMarkdownInline line; } VividMarkdownProse;
typedef enum { VV_BLOCK_TEXT, VV_BLOCK_HEADING, VV_BLOCK_CODE, VV_BLOCK_TABLE, VV_BLOCK_RULE } VividMarkdownBlockKind;
typedef struct {
    uint8_t kind; /* A VividMarkdownBlockKind. */
    uint8_t level, language;
    uint8_t depth;       /* How many quotes and items it is in, up to 16. What nests deeper is text. */
    uint8_t shared;      /* How many of those hold the block before it too. The rest start here. */
    bool spaced;         /* Blank lines came before it. */
    bool task, checked;
    bool safe;           /* Parsing can start again here. */
    bool head;           /* The table's first row is a header. */
    uint32_t start;      /* The first line, in the source. */
    uint32_t box;        /* In the source: the character in a task's brackets, or a table's second line. */
    uint32_t rows, columns; /* Of a table, with up to 64 columns. Code has its lines in rows. */
    const VividMarkdownNest *nest;
    const VividMarkdownProse *cells;
    const uint8_t *aligns; /* VividTextAlign for each column. */
    VividMarkdownProse prose; /* The text without line breaks that don't count, or the code. */
} VividMarkdownBlock;

/* A parsed text. When it only grew at the end, as a reply in a chat does, just its last blocks are
   parsed again. It needs no window, so any one thread can use it. */
typedef struct VividMarkdown VividMarkdown;
VividMarkdown *vivid_markdown(void);
void vivid_markdown_free(VividMarkdown *doc);
/* Takes a copy of a text. Breaks keeps the line breaks inside a paragraph. Returns false without
   memory, or with a text over 64 MB. Then nothing changes. */
bool vivid_markdown_set(VividMarkdown *doc, const char *text, size_t bytes, bool breaks);
/* The blocks in order, until the next change. */
const VividMarkdownBlock *vivid_markdown_blocks(const VividMarkdown *doc, size_t *count);

#endif

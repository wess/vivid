#ifndef VIVID_KIT_LANGUAGE_H
#define VIVID_KIT_LANGUAGE_H

#include <vivid/kit/base.h>

typedef enum {
    VV_LANGUAGE_NONE, VV_LANGUAGE_RUST, VV_LANGUAGE_SQL, VV_LANGUAGE_JSON, VV_LANGUAGE_TOML,
    VV_LANGUAGE_PYTHON, VV_LANGUAGE_JAVASCRIPT, VV_LANGUAGE_TYPESCRIPT, VV_LANGUAGE_GO,
    VV_LANGUAGE_C, VV_LANGUAGE_MARKDOWN, VV_LANGUAGE_YAML, VV_LANGUAGE_SHELL, VV_LANGUAGES
} VividLanguage;
/* The language for a name, an alias or a file, such as "Rust", "js" or "src/main.c". */
VividLanguage vivid_language(const char *name);
/* The name to show, such as "TypeScript". */
const char *vivid_language_name(VividLanguage language);

typedef enum {
    VV_TOKEN_TEXT, VV_TOKEN_KEYWORD, VV_TOKEN_NAME, VV_TOKEN_NUMBER, VV_TOKEN_STRING,
    VV_TOKEN_COMMENT, VV_TOKEN_PUNCTUATION, VV_TOKEN_TYPE, VV_TOKEN_FUNCTION,
    VV_TOKEN_PROPERTY, /* Keys, attributes and shell variables. */
    VV_TOKENS
} VividToken;
/* The color of a token in the theme in use. */
VividColor vivid_token_color(const Vivid *ui, VividToken token);

/* Highlighting for views of your own. */

/* A part of a line, in bytes from its start. The tokens of a line are in order and don't overlap.
   What is between them is plain text. */
typedef struct { uint32_t start, end; uint8_t kind; /* A VividToken. */ } VividCodeToken;
/* What goes over from one line to the next, such as an open comment. It is zero at the start. */
typedef struct { uint64_t data[2]; } VividCodeState;
/* Finds the tokens of one line without its newline, and returns how many it filled in. A line has
   at most one for each byte, and none over 20,000 bytes. */
size_t vivid_code_scan(VividLanguage language, const char *line, size_t bytes, VividCodeState *state,
                       VividCodeToken *tokens, size_t capacity);
/* The colors of a short text, for the spans of a node. They are frame storage. The work is only
   done again when the text changes. */
const VividSpan *vivid_code_spans(Vivid *ui, VividLanguage language, const char *text, size_t bytes, size_t *count);

/* The lines of a long text that changes. After a change it only looks at the lines that are
   different, and at those after them whose colors that changes. */
typedef struct VividCodeLines VividCodeLines;
VividCodeLines *vivid_code_lines(void);
void vivid_code_lines_free(VividCodeLines *lines);
/* Takes a copy of a text. The same text again costs a comparison. Returns false without memory
   or with a text over 64 MB, and then nothing changes. */
bool vivid_code_lines_set(VividCodeLines *lines, VividLanguage language, const char *text, size_t bytes);
size_t vivid_code_lines_count(const VividCodeLines *lines); /* One for an empty text. */
/* A line without its newline, and without a zero at the end. NULL when there is no such line. */
const char *vivid_code_lines_at(const VividCodeLines *lines, size_t line, size_t *bytes);
/* What the lines before a line left open, for vivid_code_scan or vivid_markdown_row. */
VividCodeState vivid_code_lines_state(const VividCodeLines *lines, size_t line);
size_t vivid_code_lines_tokens(const VividCodeLines *lines, size_t line, VividCodeToken *tokens, size_t capacity);
const VividSpan *vivid_code_lines_spans(Vivid *ui, const VividCodeLines *lines, size_t line, size_t *count);

#endif

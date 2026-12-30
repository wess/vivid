#ifndef VV_CODE_SCAN_H
#define VV_CODE_SCAN_H

#include "../kit.h"
#include <vivid/kit/language.h>

/* What carries over from one line to the next. All zero at the start. */
typedef struct {
    uint8_t mode;
    uint8_t quote;
    uint8_t flags;
    uint8_t level;
    uint32_t data;
} VvCodeScan;
typedef enum { VV_CODE, VV_IN_COMMENT, VV_IN_STRING, VV_IN_HEREDOC, VV_IN_BLOCK, VV_IN_DIRECTIVE } VvMode;
enum { VV_TRIPLE = 1, VV_RAW = 2, VV_TABS = 4, VV_TEMPLATE = 8 };

typedef struct {
    uint8_t fence;
    uint8_t length, indent, quotes;
    uint8_t language;
    uint8_t front;
    uint8_t before;
    uint8_t outer;
} VvMarkScan;

typedef struct { VvCodeScan code; VvMarkScan mark; } VvScan;
static inline bool vv_same_scan(const VvScan *a, const VvScan *b) { return !memcmp(a, b, sizeof(*a)); }

VvScan vv_scan_open(const VividCodeState *state);
void vv_scan_close(VividCodeState *state, const VvScan *scan);

typedef VividCodeToken VvToken;

/* Without room, a scan only updates the state. */
typedef struct {
    const char *text;
    size_t bytes;
    VvToken *tokens;
    unsigned count, room;
} VvSource;
enum { VV_LONG_LINE = 20000 };

void vv_token(VvSource *s, size_t start, size_t end, VividToken kind);
void vv_scan_line(VividLanguage language, VvSource *s, VvScan *state);

void vv_scan_json(VvSource *s, VvCodeScan *state);
void vv_scan_toml(VvSource *s, VvCodeScan *state);
void vv_scan_yaml(VvSource *s, VvCodeScan *state);
void vv_scan_shell(VvSource *s, VvCodeScan *state);
void vv_scan_markdown(VvSource *s, VvScan *state);

typedef struct {
    const char *const *keywords, *const *types;
    unsigned keyword_count, type_count;
    const char *line;
    unsigned rules;
} VvWords;
enum {
    VV_BLOCKS = 1,
    VV_NESTED = 2,
    VV_ANY_CASE = 4,
    VV_UPPER = 8,
    VV_SINGLE = 16,
    VV_DOUBLED = 32,
    VV_BACKTICKS = 64,
    VV_TEMPLATES = 128,
    VV_TRIPLES = 256,
    VV_HASHES = 512,
    VV_DIRECTIVES = 1024,
    VV_DECORATORS = 2048,
    VV_REGEX = 4096,
    VV_PREFIXES = 8192
};
extern const VvWords vv_words_rust, vv_words_sql, vv_words_python, vv_words_javascript,
    vv_words_typescript, vv_words_go, vv_words_c, vv_words_shell;
bool vv_word_in(const char *const *words, unsigned count, const char *text, size_t bytes, bool any_case);
typedef struct { VvSource *s; VvCodeScan *state; const VvWords *words; char last; bool word; } VvScanner;
size_t vv_string_end(const VvScanner *c, size_t at);
size_t vv_scan_quoted(const VvScanner *c, size_t at);
size_t vv_scan_hashed(const VvScanner *c, size_t at);
void vv_scan_words(const VvWords *words, VvSource *s, VvCodeScan *state);

const char *vv_comment_prefix(VividLanguage language);

size_t vv_number_end(const char *text, size_t bytes, size_t at);
size_t vv_name_end(const char *text, size_t bytes, size_t at);
static inline bool vv_digit(char c) { return c >= '0' && c <= '9'; }

static inline bool vv_letter(char c) {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_' || (unsigned char)c >= 0x80;
}

static inline bool vv_blank(char c) { return c == ' ' || c == '\t' || c == '\r'; }

#endif

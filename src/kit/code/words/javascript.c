#include "../scan.h"

static const char *const keywords[] = {
    "async", "await", "break", "case", "catch", "class", "const", "continue", "debugger", "default",
    "delete", "do", "else", "export", "extends", "false", "finally", "for", "from", "function",
    "if", "import", "in", "instanceof", "let", "new", "null", "of", "return",
    "static", "super", "switch", "this", "throw", "true", "try", "typeof", "undefined", "var",
    "void", "while", "with", "yield"
};
const VvWords vv_words_javascript = {
    keywords, NULL, sizeof(keywords) / sizeof(*keywords), 0,
    "//", VV_BLOCKS | VV_UPPER | VV_SINGLE | VV_TEMPLATES | VV_REGEX | VV_DECORATORS
};

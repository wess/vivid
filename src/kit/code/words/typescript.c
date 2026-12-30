#include "../scan.h"

static const char *const keywords[] = {
    "abstract", "as", "asserts", "async", "await", "break", "case", "catch", "class", "const",
    "continue", "debugger", "declare", "default", "delete", "do", "else", "enum", "export",
    "extends", "false", "finally", "for", "from", "function", "if", "implements", "import",
    "in", "infer", "instanceof", "interface", "is", "keyof", "let", "namespace", "new", "null",
    "of", "override", "private", "protected", "public", "readonly", "return", "satisfies",
    "static", "super", "switch", "this", "throw", "true", "try", "type", "typeof", "undefined",
    "var", "void", "while", "with", "yield"
};
static const char *const types[] = {
    "any", "bigint", "boolean", "never", "number", "object", "string", "symbol", "unknown", "void"
};
const VvWords vv_words_typescript = {
    keywords, types, sizeof(keywords) / sizeof(*keywords), sizeof(types) / sizeof(*types),
    "//", VV_BLOCKS | VV_UPPER | VV_SINGLE | VV_TEMPLATES | VV_REGEX | VV_DECORATORS
};

#include "../scan.h"

static const char *const keywords[] = {
    "break", "case", "chan", "const", "continue", "default", "defer", "else", "fallthrough",
    "false", "for", "func", "go", "goto", "if", "import", "interface", "iota", "map", "nil",
    "package", "range", "return", "select", "struct", "switch", "true", "type", "var"
};
static const char *const types[] = {
    "any", "bool", "byte", "comparable", "complex128", "complex64", "error", "float32", "float64",
    "int", "int16", "int32", "int64", "int8", "rune", "string", "uint", "uint16", "uint32",
    "uint64", "uint8", "uintptr"
};
const VvWords vv_words_go = {
    keywords, types, sizeof(keywords) / sizeof(*keywords), sizeof(types) / sizeof(*types),
    "//", VV_BLOCKS | VV_UPPER | VV_SINGLE | VV_BACKTICKS
};

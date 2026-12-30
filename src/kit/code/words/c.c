#include "../scan.h"

static const char *const keywords[] = {
    "NULL", "_Alignas", "_Alignof", "_Atomic", "_Generic", "_Noreturn", "_Static_assert",
    "_Thread_local", "alignas", "alignof", "auto", "break", "case", "class", "const", "constexpr",
    "continue", "default", "delete", "do", "else", "enum", "extern", "false", "for", "friend",
    "goto", "if", "inline", "namespace", "new", "nullptr", "operator", "private", "protected",
    "public", "register", "restrict", "return", "sizeof", "static", "static_assert", "struct",
    "switch", "template", "this", "thread_local", "throw", "true", "try", "typedef", "typename",
    "typeof", "union", "using", "virtual", "volatile", "while"
};
static const char *const types[] = {
    "FILE", "_Bool", "_Complex", "bool", "char", "double", "float", "int", "int16_t", "int32_t",
    "int64_t", "int8_t", "intptr_t", "long", "ptrdiff_t", "short", "signed", "size_t", "ssize_t",
    "uint16_t", "uint32_t", "uint64_t", "uint8_t", "uintptr_t", "unsigned", "void", "wchar_t"
};
const VvWords vv_words_c = {
    keywords, types, sizeof(keywords) / sizeof(*keywords), sizeof(types) / sizeof(*types),
    "//", VV_BLOCKS | VV_SINGLE | VV_DIRECTIVES
};

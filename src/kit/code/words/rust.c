#include "../scan.h"

static const char *const keywords[] = {
    "Self", "as", "async", "await", "break", "const", "continue", "crate", "dyn", "else", "enum",
    "extern", "false", "fn", "for", "if", "impl", "in", "let", "loop", "match", "mod", "move",
    "mut", "pub", "ref", "return", "self", "static", "struct", "super", "trait", "true", "type",
    "union", "unsafe", "use", "where", "while"
};
static const char *const types[] = {
    "bool", "char", "f32", "f64", "i128", "i16", "i32", "i64", "i8", "isize", "str", "u128", "u16",
    "u32", "u64", "u8", "usize"
};
const VvWords vv_words_rust = {
    keywords, types, sizeof(keywords) / sizeof(*keywords), sizeof(types) / sizeof(*types),
    "//", VV_BLOCKS | VV_NESTED | VV_UPPER | VV_HASHES
};

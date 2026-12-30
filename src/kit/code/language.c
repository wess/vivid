#include "scan.h"

typedef struct { const char *name; VividLanguage language; } Name;

static const char *const titles[VV_LANGUAGES] = {
    "Plain text", "Rust", "SQL", "JSON", "TOML", "Python", "JavaScript", "TypeScript", "Go", "C",
    "Markdown", "YAML", "Shell"
};
static const Name names[] = {
    {"rust", VV_LANGUAGE_RUST}, {"rs", VV_LANGUAGE_RUST}, {"sql", VV_LANGUAGE_SQL}, {"psql", VV_LANGUAGE_SQL},
    {"json", VV_LANGUAGE_JSON}, {"jsonc", VV_LANGUAGE_JSON}, {"json5", VV_LANGUAGE_JSON},
    {"jsonl", VV_LANGUAGE_JSON}, {"toml", VV_LANGUAGE_TOML}, {"python", VV_LANGUAGE_PYTHON},
    {"py", VV_LANGUAGE_PYTHON}, {"pyi", VV_LANGUAGE_PYTHON}, {"javascript", VV_LANGUAGE_JAVASCRIPT},
    {"js", VV_LANGUAGE_JAVASCRIPT}, {"jsx", VV_LANGUAGE_JAVASCRIPT}, {"mjs", VV_LANGUAGE_JAVASCRIPT},
    {"cjs", VV_LANGUAGE_JAVASCRIPT}, {"typescript", VV_LANGUAGE_TYPESCRIPT}, {"ts", VV_LANGUAGE_TYPESCRIPT},
    {"tsx", VV_LANGUAGE_TYPESCRIPT}, {"mts", VV_LANGUAGE_TYPESCRIPT}, {"cts", VV_LANGUAGE_TYPESCRIPT},
    {"go", VV_LANGUAGE_GO}, {"golang", VV_LANGUAGE_GO}, {"c", VV_LANGUAGE_C}, {"h", VV_LANGUAGE_C},
    {"cpp", VV_LANGUAGE_C}, {"c++", VV_LANGUAGE_C}, {"cc", VV_LANGUAGE_C}, {"cxx", VV_LANGUAGE_C},
    {"hpp", VV_LANGUAGE_C}, {"hh", VV_LANGUAGE_C}, {"m", VV_LANGUAGE_C}, {"markdown", VV_LANGUAGE_MARKDOWN},
    {"md", VV_LANGUAGE_MARKDOWN}, {"yaml", VV_LANGUAGE_YAML}, {"yml", VV_LANGUAGE_YAML},
    {"shell", VV_LANGUAGE_SHELL}, {"sh", VV_LANGUAGE_SHELL}, {"bash", VV_LANGUAGE_SHELL},
    {"zsh", VV_LANGUAGE_SHELL}, {"console", VV_LANGUAGE_SHELL}
};

static bool same(const char *a, const char *b) {
    for (; *a && *b; ++a, ++b) if ((*a >= 'A' && *a <= 'Z' ? *a + 32 : *a) != *b) return false;
    return *a == *b;
}

VividLanguage vivid_language(const char *name) {
    if (!name) return VV_LANGUAGE_NONE;
    for (const char *p = name; *p; ++p) if (*p == '.' || *p == '/' || *p == '\\') name = p + 1;
    for (size_t i = 0; i < sizeof(names) / sizeof(*names); ++i)
        if (same(name, names[i].name)) return names[i].language;
    return VV_LANGUAGE_NONE;
}

const char *vivid_language_name(VividLanguage language) {
    return titles[(unsigned)language < VV_LANGUAGES ? language : VV_LANGUAGE_NONE];
}

static const VvWords *words_of(VividLanguage language) {
    switch (language) {
        case VV_LANGUAGE_RUST: return &vv_words_rust;
        case VV_LANGUAGE_SQL: return &vv_words_sql;
        case VV_LANGUAGE_PYTHON: return &vv_words_python;
        case VV_LANGUAGE_JAVASCRIPT: return &vv_words_javascript;
        case VV_LANGUAGE_TYPESCRIPT: return &vv_words_typescript;
        case VV_LANGUAGE_GO: return &vv_words_go;
        case VV_LANGUAGE_C: return &vv_words_c;
        case VV_LANGUAGE_SHELL: return &vv_words_shell;
        default: return NULL;
    }
}

const char *vv_comment_prefix(VividLanguage language) {
    if (language == VV_LANGUAGE_TOML || language == VV_LANGUAGE_YAML) return "#";
    const VvWords *words = words_of(language);
    return words ? words->line : NULL;
}

void vv_scan_line(VividLanguage language, VvSource *s, VvScan *state) {
    if (s->bytes > VV_LONG_LINE) return;
    switch (language) {
        case VV_LANGUAGE_JSON: vv_scan_json(s, &state->code); return;
        case VV_LANGUAGE_TOML: vv_scan_toml(s, &state->code); return;
        case VV_LANGUAGE_YAML: vv_scan_yaml(s, &state->code); return;
        case VV_LANGUAGE_SHELL: vv_scan_shell(s, &state->code); return;
        case VV_LANGUAGE_MARKDOWN: vv_scan_markdown(s, state); return;
        default: break;
    }
    const VvWords *words = words_of(language);
    if (words) vv_scan_words(words, s, &state->code);
}

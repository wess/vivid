#include "../scan.h"

static const char *const keywords[] = {
    "case", "coproc", "do", "done", "elif", "else", "esac", "fi", "for", "function", "if", "in",
    "select", "then", "time", "until", "while"
};
static const char *const types[] = {
    "alias", "bg", "break", "builtin", "cd", "command", "continue", "declare", "echo", "eval",
    "exec", "exit", "export", "false", "fg", "getopts", "hash", "jobs", "kill", "let", "local",
    "popd", "printf", "pushd", "pwd", "read", "readonly", "return", "set", "shift", "source",
    "test", "trap", "true", "type", "typeset", "ulimit", "umask", "unalias", "unset", "wait"
};
const VvWords vv_words_shell = {
    keywords, types, sizeof(keywords) / sizeof(*keywords), sizeof(types) / sizeof(*types),
    "#", 0
};

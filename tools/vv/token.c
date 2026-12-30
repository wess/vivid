#include "token.h"

#include <ctype.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static bool letter(char c) {
    return isalpha((unsigned char)c) || c == '_' || (unsigned char)c >= 0x80;
}

static bool digit(char c) { return isdigit((unsigned char)c); }

static size_t comment(const char *p) {
    if (p[0] == '/' && p[1] == '*') {
        const char *end = strstr(p + 2, "*/");
        return end ? (size_t)(end - p) + 2 : strlen(p);
    }
    if (p[0] != '/' || p[1] != '/') return 0;
    size_t n = 2;
    while (p[n] && p[n] != '\n') n += p[n] == '\\' && p[n + 1] == '\n' ? 2 : 1;
    return n;
}

static size_t quoted(const char *p) {
    size_t n = 1;
    while (p[n] && p[n] != '\n' && p[n] != p[0]) n += p[n] == '\\' && p[n + 1] ? 2 : 1;
    return n + (p[n] == p[0]);
}

static size_t directive(const char *p) {
    size_t n = 0;
    while (p[n] && p[n] != '\n') {
        const size_t skipped = p[n] == '"' ? quoted(p + n) : comment(p + n);
        n += skipped ? skipped : p[n] == '\\' && p[n + 1] == '\n' ? 2 : 1;
    }
    return n;
}

static size_t number(const char *p) {
    size_t n = 1;
    while (letter(p[n]) || digit(p[n]) || p[n] == '.' ||
           ((p[n] == '+' || p[n] == '-') && strchr("eEpP", p[n - 1]))) n++;
    return n;
}

static Token next(const char *p, bool fresh) {
    size_t n = 0;
    while (p[n] && isspace((unsigned char)p[n])) n++;
    if (n || (n = comment(p))) return (Token){SPACE, p, n};
    if (!*p) return (Token){END, p, 0};
    if (fresh && *p == '#') return (Token){DIRECTIVE, p, directive(p)};
    if (*p == '"' || *p == '\'') return (Token){STRING, p, quoted(p)};
    if (digit(*p) || (*p == '.' && digit(p[1]))) return (Token){NUMBER, p, number(p)};
    if (!letter(*p)) return (Token){MARK, p, 1};
    while (letter(p[n]) || digit(p[n])) n++;
    return (Token){NAME, p, n};
}

bool tokenize(Source *source) {
    size_t count = 0, room = 0;
    bool fresh = true;
    Token token = {.text = source->text};
    source->tokens = NULL;
    do {
        token = next(token.text + token.size, fresh);
        if (token.kind != SPACE) fresh = false;
        else if (memchr(token.text, '\n', token.size)) fresh = true;
        if (count == room) {
            room = room ? room * 2 : 1024;
            Token *grown = realloc(source->tokens, room * sizeof(*grown));
            if (!grown) return false;
            source->tokens = grown;
        }
        source->tokens[count++] = token;
    } while (token.kind != END);
    return true;
}

size_t significant(const Token *tokens, size_t i) {
    while (tokens[i].kind == SPACE || tokens[i].kind == DIRECTIVE) i++;
    return i;
}

bool matches(const Token *token, const char *text) {
    return token->size == strlen(text) && !memcmp(token->text, text, token->size);
}

bool mark(const Token *token, char value) {
    return token->kind == MARK && *token->text == value;
}

bool report(const Source *source, const Token *token, const char *format, ...) {
    unsigned line = 1, column = 1;
    for (const char *p = source->text; p < token->text; ++p) {
        column = *p == '\n' ? 1 : column + 1;
        line += *p == '\n';
    }
    fprintf(stderr, "%s:%u:%u: error: ", source->path, line, column);
    va_list args;
    va_start(args, format);
    vfprintf(stderr, format, args);
    va_end(args);
    fputc('\n', stderr);
    return false;
}

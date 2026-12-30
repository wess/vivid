#ifndef VV_TOKEN_H
#define VV_TOKEN_H

#include <stdbool.h>
#include <stddef.h>

/* SPACE covers comments, and passes through to the output unchanged like DIRECTIVE. */
typedef enum { END, SPACE, DIRECTIVE, NAME, NUMBER, STRING, MARK } Kind;

typedef struct {
    Kind kind;
    const char *text;
    size_t size;
} Token;

typedef struct {
    const char *path, *text;
    Token *tokens;
} Source;

bool tokenize(Source *source);
size_t significant(const Token *tokens, size_t i);
bool matches(const Token *token, const char *text);
bool mark(const Token *token, char value);
bool report(const Source *source, const Token *token, const char *format, ...);

#endif

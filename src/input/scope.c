#include "../internal.h"

typedef struct { const char *at; const char *const *scopes; unsigned count, depth; bool failed; } Reader;

enum { NOWHERE = -1, ANYWHERE = 0 };

static int any(Reader *r);

static void blank(Reader *r) { while (*r->at == ' ') r->at++; }

static size_t name(const char *s) {
    size_t n = 0;
    while (s[n] && !strchr(" !&|()>", s[n])) n++;
    return n;
}

static bool has(const char *scope, const char *word, size_t size) {
    while (*scope) {
        while (*scope == ' ') scope++;
        const size_t n = strcspn(scope, " ");
        if (n == size && !memcmp(scope, word, size)) return true;
        scope += n;
    }
    return false;
}

static int path(Reader *r) {
    unsigned from = 0;
    for (;;) {
        const char *const word = r->at;
        const size_t size = name(word);
        if (!size) { r->failed = true; return NOWHERE; }
        r->at += size;
        blank(r);
        if (*r->at != '>') {
            for (unsigned i = r->count; i > from; --i) if (has(r->scopes[i - 1], word, size)) return (int)i;
            return NOWHERE;
        }
        while (from < r->count && !has(r->scopes[from], word, size)) from++;
        from += from < r->count;
        r->at++;
        blank(r);
    }
}

static int both(int a, int b) { return a == NOWHERE || b == NOWHERE ? NOWHERE : a > b ? a : b; }

static int either(int a, int b) {
    if (a == NOWHERE || b == NOWHERE) return a == NOWHERE ? b : a;
    return a == ANYWHERE || b == ANYWHERE ? ANYWHERE : a > b ? a : b;
}

static int one(Reader *r) {
    blank(r);
    if (++r->depth > 32) r->failed = true;
    if (r->failed) return NOWHERE;
    int result;
    if (*r->at == '!') {
        r->at++;
        result = one(r) == NOWHERE ? ANYWHERE : NOWHERE;
    } else if (*r->at == '(') {
        r->at++;
        result = any(r);
        blank(r);
        if (*r->at == ')') r->at++;
        else r->failed = true;
    } else {
        result = path(r);
    }
    r->depth--;
    return result;
}

static int all(Reader *r) {
    int result = one(r);
    for (blank(r); !r->failed && r->at[0] == '&' && r->at[1] == '&'; blank(r)) {
        r->at += 2;
        result = both(result, one(r));
    }
    return result;
}

static int any(Reader *r) {
    int result = all(r);
    for (blank(r); !r->failed && r->at[0] == '|' && r->at[1] == '|'; blank(r)) {
        r->at += 2;
        result = either(result, all(r));
    }
    return result;
}

bool vv_scope_valid(const char *expression) {
    Reader r = {.at = expression};
    any(&r);
    return !r.failed && !*r.at;
}

int vv_scope_depth(const char *expression, const char *const *scopes, unsigned count) {
    if (!expression) return (int)count;
    Reader r = {.at = expression, .scopes = scopes, .count = count};
    const int result = any(&r);
    if (r.failed || *r.at || result == NOWHERE) return -1;
    return result == ANYWHERE ? (int)count : result;
}

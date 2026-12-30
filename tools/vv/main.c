#include "lower.h"

#include <stdlib.h>
#include <string.h>

static char *load(const char *path) {
    FILE *in = fopen(path, "rb");
    if (!in) return NULL;
    size_t size = 0, room = 0;
    char *text = NULL;
    for (int c = 0; c != EOF;) {
        c = fgetc(in);
        if (size + 1 >= room) {
            room = room ? room * 2 : 4096;
            char *grown = realloc(text, room);
            if (!grown) break;
            text = grown;
        }
        if (c == '\n' && size && text[size - 1] == '\r') size--;
        text[size++] = (char)(c == EOF ? 0 : c);
    }
    const bool valid = text && feof(in) && !ferror(in) && strlen(text) + 1 == size;
    fclose(in);
    if (valid && !strncmp(text, "\xEF\xBB\xBF", 3)) memmove(text, text + 3, size - 3);
    if (valid) return text;
    free(text);
    return NULL;
}

static void line(const char *path, FILE *out) {
    fputs("#line 1 \"", out);
    for (; *path; ++path) {
        if (*path == '\\' || *path == '"') fputc('\\', out);
        fputc(*path, out);
    }
    fputs("\"\n", out);
}

int main(int argc, char **argv) {
    if (argc != 2) {
        fputs("usage: view FILE\n", stderr);
        return 2;
    }
    char *text = load(argv[1]);
    if (!text) {
        fprintf(stderr, "%s: error: cannot read this file as text\n", argv[1]);
        return 1;
    }
    Source source = {.path = argv[1], .text = text};
    line(argv[1], stdout);
    const bool ok = tokenize(&source) && lower(&source, stdout) && !fflush(stdout) && !ferror(stdout);
    free(source.tokens);
    free(text);
    return !ok;
}

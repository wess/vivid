#include "../devtools.h"
#include "../../theme/theme.h"

#if defined(_WIN32)
#include <direct.h>
#define vv_cwd _getcwd
#else
#include <unistd.h>
#define vv_cwd getcwd
#endif

enum { MOST = 2 * 1024 * 1024, PATH = 4096 };

void vv_dev_file_free(VvPanel *p) {
    free(p->file.path);
    free(p->file.text);
    free(p->file.lines);
    memset(&p->file, 0, sizeof(p->file));
    p->source = (VividDevSource){0};
}

static bool absolute(const char *path) {
    return *path == '/' || *path == '\\' ||
        (((*path >= 'a' && *path <= 'z') || (*path >= 'A' && *path <= 'Z')) && path[1] == ':');
}

static char *text_of(const char *path, size_t *bytes) {
    char folder[PATH], full[PATH];
    char *text = vv_read_file(path, MOST, bytes);
    if (text || absolute(path) || !vv_cwd(folder, sizeof(folder))) return text;
    for (unsigned i = 0; !text && i < 32; ++i) {
        const int n = snprintf(full, sizeof(full), "%s/%s", folder, path);
        if (n > 0 && n < PATH) text = vv_read_file(full, MOST, bytes);
        char *slash = strrchr(folder, '/'), *back = strrchr(folder, '\\');
        if (back && (!slash || back > slash)) slash = back;
        if (!slash || slash == folder) break;
        *slash = 0;
    }
    return text;
}

bool vv_dev_file_load(VvPanel *p) {
    size_t bytes = 0;
    if (!p->file.path) return false;
    p->file.text = text_of(p->file.path, &bytes);
    char *text = p->file.text ? realloc(p->file.text, bytes + 1) : NULL;
    if (!text) {
        free(p->file.text);
        p->file.text = NULL;
        p->file.error = "This file can\xe2\x80\x99t be read. It is missing, or larger than 2 MB.";
        return false;
    }
    p->file.text = text;
    text[bytes] = 0;
    if (memchr(text, 0, bytes)) { p->file.error = "This isn\xe2\x80\x99t a text file."; return false; }
    unsigned count = 1;
    for (size_t i = 0; i < bytes; ++i) count += text[i] == '\n';
    p->file.lines = malloc(count * sizeof(*p->file.lines));
    if (!p->file.lines) { p->file.error = "There is no memory for this file."; return false; }
    p->file.count = 0;
    p->file.lines[p->file.count++] = 0;
    for (size_t i = 0; i < bytes; ++i) {
        if (text[i] != '\n') continue;
        text[i] = 0;
        if (i && text[i - 1] == '\r') text[i - 1] = 0;
        p->file.lines[p->file.count++] = (uint32_t)(i + 1);
    }
    return true;
}

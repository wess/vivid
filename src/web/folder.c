#if !defined(_WIN32) && !defined(_GNU_SOURCE)
#define _GNU_SOURCE 1
#endif
#include "web.h"

#include <sys/stat.h>

/* A page may come from anywhere, so a path can't leave the folder. */
static const size_t largest = 256u * 1024 * 1024;

static const char *kind(const char *path) {
    static const char *const kinds[][2] = {
        {"html", "text/html"}, {"htm", "text/html"}, {"js", "text/javascript"}, {"mjs", "text/javascript"},
        {"css", "text/css"}, {"json", "application/json"}, {"map", "application/json"}, {"txt", "text/plain"},
        {"svg", "image/svg+xml"}, {"png", "image/png"}, {"jpg", "image/jpeg"}, {"jpeg", "image/jpeg"},
        {"gif", "image/gif"}, {"webp", "image/webp"}, {"avif", "image/avif"}, {"ico", "image/x-icon"},
        {"woff2", "font/woff2"}, {"woff", "font/woff"}, {"ttf", "font/ttf"}, {"otf", "font/otf"},
        {"wasm", "application/wasm"}, {"mp4", "video/mp4"}, {"webm", "video/webm"}, {"mp3", "audio/mpeg"},
        {"wav", "audio/wav"}, {"pdf", "application/pdf"}, {"xml", "text/xml"},
    };
    const char *dot = strrchr(path, '.');
    for (size_t i = 0; dot && i < sizeof(kinds) / sizeof(*kinds); ++i)
        if (!strcmp(dot + 1, kinds[i][0])) return kinds[i][1];
    return "application/octet-stream";
}

static bool plain(const char *path, char *out, size_t room) {
    size_t n = 0;
    while (*path == '/') ++path;
    for (; *path && *path != '?' && *path != '#'; ++path) {
        unsigned char c = (unsigned char)*path;
        if (c == '%') {
            const int high = vv_hexdigit(path[1]), low = high < 0 ? -1 : vv_hexdigit(path[2]);
            if (low < 0) return false;
            c = (unsigned char)(high * 16 + low);
            path += 2;
            if (c == '/') return false;
        }
        if (c < 32 || c == 127 || c == '\\' || c == ':' || n + 1 >= room) return false;
        out[n++] = (char)c;
    }
    out[n] = 0;
    for (const char *part = out;; ++part) {
        const size_t length = strcspn(part, "/");
        if (!length || part[0] == '.') return false;
        part += length;
        if (!*part) return true;
    }
}

static char *joined(const char *folder, const char *name) {
    const size_t a = strlen(folder), b = strlen(name);
    char *path = malloc(a + b + 2);
    if (path) snprintf(path, a + b + 2, "%s/%s", folder, name);
    return path;
}

#if defined(_WIN32)
#include <windows.h>
static HANDLE handle(const char *path, DWORD flags) {
    wchar_t *name = vv_widen(path);
    HANDLE file = name ? CreateFileW(name, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, flags, NULL) :
        INVALID_HANDLE_VALUE;
    free(name);
    return file;
}

static bool within(HANDLE file, const char *folder) {
    static wchar_t root[4096], full[4096];
    HANDLE base = handle(folder, FILE_FLAG_BACKUP_SEMANTICS);
    const DWORD a = base == INVALID_HANDLE_VALUE ? 0 : GetFinalPathNameByHandleW(base, root, 4096, 0);
    const DWORD b = GetFinalPathNameByHandleW(file, full, 4096, 0);
    if (base != INVALID_HANDLE_VALUE) CloseHandle(base);
    return a && b && a < 4096 && b < 4096 && b > a && !wcsncmp(root, full, a) && full[a] == L'\\';
}

static uint8_t *load(const char *folder, const char *name, size_t *bytes) {
    char *path = joined(folder, name);
    HANDLE file = path ? handle(path, 0) : INVALID_HANDLE_VALUE;
    free(path);
    if (file == INVALID_HANDLE_VALUE) return NULL;
    LARGE_INTEGER size = {0};
    uint8_t *data = within(file, folder) && GetFileSizeEx(file, &size) && size.QuadPart >= 0 &&
                    (size_t)size.QuadPart <= largest ? malloc((size_t)size.QuadPart + 1) : NULL;
    DWORD got = 0;
    if (data && (!ReadFile(file, data, (DWORD)size.QuadPart, &got, NULL) || got != (DWORD)size.QuadPart)) {
        free(data);
        data = NULL;
    }
    CloseHandle(file);
    *bytes = got;
    return data;
}
#else
static uint8_t *load(const char *folder, const char *name, size_t *bytes) {
    char *path = joined(folder, name), *root = realpath(folder, NULL),
        *full = path ? realpath(path, NULL) : NULL;
    const size_t n = root ? strlen(root) : 0;
    const bool inside = n && full && !strncmp(full, root, n) && (full[n] == '/' || root[n - 1] == '/');
    struct stat info;
    FILE *file = inside && !stat(full, &info) && S_ISREG(info.st_mode) ? fopen(full, "rb") : NULL;
    free(path);
    free(root);
    free(full);
    if (!file) return NULL;
    uint8_t *data = NULL;
    if (!fstat(fileno(file), &info) && S_ISREG(info.st_mode) && info.st_size >= 0 &&
        (size_t)info.st_size <= largest)
        data = malloc((size_t)info.st_size + 1);
    if (data) *bytes = fread(data, 1, (size_t)info.st_size, file);
    fclose(file);
    return data;
}
#endif

uint8_t *vv_web_file(const VividWeb *web, const char *path, size_t *bytes, const char **type) {
    char name[2048];
    *bytes = 0;
    if (!web->folder || !path || !plain(path, name, sizeof(name))) return NULL;
    uint8_t *data = load(web->folder, name, bytes);
    *type = kind(name);
    return data;
}

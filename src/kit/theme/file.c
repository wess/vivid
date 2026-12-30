#include "theme.h"

#ifdef _WIN32
#include <windows.h>

#else
#include <dirent.h>
#endif

typedef struct { char **names; size_t count, room; } Names;

static void keep(Names *list, const char *name, const char *ending) {
    enum { MOST = 1000 };
    const size_t n = strlen(name), end = strlen(ending);
    if (n <= end || *name == '.' || strcmp(name + n - end, ending) || list->count == MOST) return;
    if (list->count == list->room) {
        const size_t room = list->room ? list->room * 2 : 16;
        char **grown = realloc(list->names, room * sizeof(*grown));
        if (!grown) return;
        list->names = grown;
        list->room = room;
    }
    char *copy = malloc(n + 1);
    if (!copy) return;
    memcpy(copy, name, n + 1);
    list->names[list->count++] = copy;
}

static int order(const void *a, const void *b) {
    return strcmp(*(char *const *)a, *(char *const *)b);
}

char **vv_list_files(const char *folder, const char *ending, size_t *count) {
    Names list = {0};
#ifdef _WIN32
    const size_t n = strlen(folder);
    char *pattern = malloc(n + 3);
    if (pattern) { memcpy(pattern, folder, n); memcpy(pattern + n, "/*", 3); }
    WCHAR *name = pattern ? vv_widen(pattern) : NULL;
    WIN32_FIND_DATAW found;
    HANDLE search = name ? FindFirstFileW(name, &found) : INVALID_HANDLE_VALUE;
    if (search != INVALID_HANDLE_VALUE) {
        do {
            char text[MAX_PATH * 3];
            if (!(found.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) &&
                WideCharToMultiByte(CP_UTF8, 0, found.cFileName, -1, text, sizeof(text), NULL, NULL))
                keep(&list, text, ending);
        } while (FindNextFileW(search, &found));
        FindClose(search);
    }
    free(name);
    free(pattern);
#else
    DIR *dir = opendir(folder);
    if (dir) {
        for (const struct dirent *entry; (entry = readdir(dir));) keep(&list, entry->d_name, ending);
        closedir(dir);
    }
#endif
    if (list.count > 1) qsort(list.names, list.count, sizeof(*list.names), order);
    *count = list.count;
    return list.names;
}

#if defined(_WIN32)
#include "host.h"

#include <shellapi.h>
#include <shlobj.h>

static WCHAR *full(const char *path) {
    WCHAR *wide = win_wide(path);
    const DWORD n = wide ? GetFullPathNameW(wide, 0, NULL, NULL) : 0;
    WCHAR *out = n ? malloc(n * sizeof(*out)) : NULL;
    const DWORD used = out ? GetFullPathNameW(wide, n, out, NULL) : 0;
    free(wide);
    if (used && used < n) return out;
    free(out);
    return NULL;
}

static bool reveal(const WCHAR *path) {
    PIDLIST_ABSOLUTE item = NULL;
    if (FAILED(SHParseDisplayName(path, NULL, &item, 0, NULL))) return false;
    const HRESULT hr = SHOpenFolderAndSelectItems(item, 0, NULL, 0);
    CoTaskMemFree(item);
    return SUCCEEDED(hr);
}

bool win_open(void *data, const char *target, int how) {
    WinApp *app = data;
    WCHAR *wide = how ? full(target) : win_wide(target);
    if (!wide) return false;
    /* The shell may handle messages while it works, so no window may draw or close until it returns. */
    const bool pumping = app->pumping;
    app->pumping = true;
    SHELLEXECUTEINFOW run = {.cbSize = sizeof(run), .fMask = SEE_MASK_FLAG_NO_UI | SEE_MASK_NOASYNC,
        .lpFile = wide, .nShow = SW_SHOWNORMAL};
    const bool ok = how == 2 ? reveal(wide) : ShellExecuteExW(&run) != 0;
    app->pumping = pumping;
    free(wide);
    win_wake(app);
    return ok;
}

bool win_recent(void *data, const char *path) {
    (void)data;
    WCHAR *wide = full(path);
    if (wide) SHAddToRecentDocs(SHARD_PATHW, wide);
    free(wide);
    return wide != NULL;
}

char *win_app_path(void *data) {
    (void)data;
    for (DWORD size = MAX_PATH; size <= 32768 * 2; size *= 2) {
        WCHAR *path = malloc(size * sizeof(*path));
        const DWORD n = path ? GetModuleFileNameW(NULL, path, size) : 0;
        char *out = n && n < size ? win_utf8(path, (int)n) : NULL;
        free(path);
        if (out || !n) return out;
    }
    return NULL;
}

char *win_helper(void *data, const char *name) {
    char *own = win_app_path(data), *slash = own ? strrchr(own, '\\') : NULL, *out = NULL;
    const char *dot = strrchr(name, '.');
    const char *end = dot && !_stricmp(dot, ".exe") ? "" : ".exe";
    const size_t bytes = slash ? (size_t)(slash + 1 - own) + strlen(name) + strlen(end) + 1 : 0;
    if (bytes && bytes < 32768 && (out = malloc(bytes)))
        snprintf(out, bytes, "%.*s%s%s", (int)(slash + 1 - own), own, name, end);
    WCHAR *wide = out ? win_wide(out) : NULL;
    const DWORD about = wide ? GetFileAttributesW(wide) : INVALID_FILE_ATTRIBUTES;
    free(wide);
    free(own);
    if (about != INVALID_FILE_ATTRIBUTES && !(about & FILE_ATTRIBUTE_DIRECTORY)) return out;
    free(out);
    return NULL;
}

bool win_characters(void) {
    INPUT keys[4] = {0};
    const WORD codes[] = {VK_LWIN, VK_OEM_PERIOD, VK_OEM_PERIOD, VK_LWIN};
    for (unsigned i = 0; i < 4; ++i) {
        keys[i].type = INPUT_KEYBOARD;
        keys[i].ki.wVk = codes[i];
        keys[i].ki.dwFlags = i > 1 ? KEYEVENTF_KEYUP : 0;
    }
    return SendInput(4, keys, sizeof(*keys)) == 4;
}
#else
typedef int vivid_shell_unused;
#endif

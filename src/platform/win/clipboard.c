#if defined(_WIN32)
#include "host.h"

bool win_clipboard_open(void *data) {
    const WinApp *app = data;
    for (unsigned i = 0; i < 8; ++i) {
        if (OpenClipboard(app->service)) return true;
        Sleep(5);
    }
    return false;
}

bool win_clipboard_put(unsigned format, const void *bytes, size_t n) {
    const HGLOBAL memory = format ? GlobalAlloc(GMEM_MOVEABLE, n) : NULL;
    void *to = memory ? GlobalLock(memory) : NULL;
    if (to) {
        memcpy(to, bytes, n);
        GlobalUnlock(memory);
        if (SetClipboardData(format, memory)) return true;
    }
    if (memory) GlobalFree(memory);
    return false;
}

/* Windows programs expect both characters at the end of a line. */
static char *lines(const char *text) {
    size_t n = strlen(text), extra = 0;
    for (size_t i = 0; i < n; ++i) extra += text[i] == '\n' && (!i || text[i - 1] != '\r');
    char *out = malloc(n + extra + 1), *to = out;
    if (!out) return NULL;
    for (size_t i = 0; i < n; ++i) {
        if (text[i] == '\n' && (!i || text[i - 1] != '\r')) *to++ = '\r';
        *to++ = text[i];
    }
    *to = 0;
    return out;
}

static bool conceal(void) {
    static const WCHAR *const marks[] = {L"ExcludeClipboardContentFromMonitorProcessing",
                                         L"CanIncludeInClipboardHistory", L"CanUploadToCloudClipboard"};
    const DWORD no = 0;
    for (size_t i = 0; i < sizeof(marks) / sizeof(*marks); ++i)
        if (!win_clipboard_put(RegisterClipboardFormatW(marks[i]), &no, sizeof(no))) return false;
    return true;
}

static bool set(void *data, const char *text, bool secret, const void *metadata, size_t bytes) {
    char *full = lines(text);
    WCHAR *wide = win_wide(full);
    bool ok = false;
    if (wide && win_clipboard_open(data)) {
        ok = EmptyClipboard() && (!secret || conceal()) &&
             win_clipboard_put(CF_UNICODETEXT, wide, (wcslen(wide) + 1) * sizeof(*wide)) &&
             (!bytes || win_clipboard_put_metadata(metadata, bytes));
        CloseClipboard();
    }
    if (wide && secret) SecureZeroMemory(wide, wcslen(wide) * sizeof(*wide));
    if (full && secret) SecureZeroMemory(full, strlen(full));
    free(wide);
    free(full);
    return ok;
}

bool win_clipboard_set(void *data, const char *text, bool primary) {
    return !primary && set(data, text, false, NULL, 0);
}

bool win_clipboard_set_secret(void *data, const char *text) { return set(data, text, true, NULL, 0); }

bool win_clipboard_set_with(void *data, const char *text, const void *metadata, size_t bytes) {
    return set(data, text, false, metadata, bytes);
}

char *win_clipboard(void *data, bool primary) {
    if (primary || !IsClipboardFormatAvailable(CF_UNICODETEXT) || !win_clipboard_open(data)) return NULL;
    const HGLOBAL memory = GetClipboardData(CF_UNICODETEXT);
    const WCHAR *wide = memory ? GlobalLock(memory) : NULL;
    char *out = NULL;
    if (wide) {
        size_t n = 0;
        const size_t limit = GlobalSize(memory) / sizeof(*wide);
        while (n < limit && n < INT_MAX && wide[n]) n++;
        out = win_utf8(wide, (int)n);
        GlobalUnlock(memory);
    }
    CloseClipboard();
    char *to = out;
    for (const char *from = out; from && *from; ++from) if (*from != '\r' || from[1] != '\n') *to++ = *from;
    if (to) *to = 0;
    return out;
}
#else
typedef int vivid_clipboard_win_unused;
#endif

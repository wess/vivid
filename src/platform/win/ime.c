#if defined(_WIN32)
#include "host.h"

#include <imm.h>

static WCHAR *read(HIMC ime, DWORD kind, LONG *units) {
    const LONG bytes = ImmGetCompositionStringW(ime, kind, NULL, 0);
    *units = bytes > 0 ? bytes / (LONG)sizeof(WCHAR) : 0;
    WCHAR *text = calloc((size_t)*units + 1, sizeof(*text));
    if (text && *units) ImmGetCompositionStringW(ime, kind, text, (DWORD)bytes);
    return text;
}

static size_t bytes(const WCHAR *text, LONG units) {
    return units > 0 ? (size_t)WideCharToMultiByte(CP_UTF8, 0, text, units, NULL, 0, NULL, NULL) : 0;
}

static void range(HIMC ime, LONG units, LONG *start, LONG *end) {
    const LONG cursor = ImmGetCompositionStringW(ime, GCS_CURSORPOS, NULL, 0) & 0xffff;
    BYTE *kinds = calloc((size_t)units + 1, 1);
    const LONG n = kinds ? ImmGetCompositionStringW(ime, GCS_COMPATTR, kinds, (DWORD)units) : 0;
    LONG from = 0;
    while (from < n && kinds[from] != ATTR_TARGET_CONVERTED && kinds[from] != ATTR_TARGET_NOTCONVERTED)
        from++;
    LONG to = from;
    while (to < n && kinds[to] == kinds[from]) to++;
    *start = to > from ? from : cursor < units ? cursor : units;
    *end = to > from ? to : *start;
    free(kinds);
}

static void compose(WinWindow *w, LPARAM what) {
    const HIMC ime = ImmGetContext(w->hwnd);
    LONG units, start, end;
    if (!ime) return;
    if (what & GCS_RESULTSTR) {
        WCHAR *wide = read(ime, GCS_RESULTSTR, &units);
        char *text = win_utf8(wide, -1);
        w->marked = false;
        if (text) vivid_text(w->ui, text);
        free(text);
        free(wide);
    }
    if (what & GCS_COMPSTR) {
        WCHAR *wide = read(ime, GCS_COMPSTR, &units);
        char *text = win_utf8(wide, -1);
        if (text) {
            range(ime, units, &start, &end);
            w->marked = vivid_compose(w->ui, text, bytes(wide, start), bytes(wide, end)) && *text;
        }
        free(text);
        free(wide);
    }
    ImmReleaseContext(w->hwnd, ime);
}

static RECT caret(const WinWindow *w) {
    const float s = (float)w->dpi / USER_DEFAULT_SCREEN_DPI;
    VividRect r = w->ui->caret;
    vv_text_spot(w->ui, &r);
    return (RECT){(LONG)(r.x * s), (LONG)(r.y * s), (LONG)((r.x + r.w) * s) + 1, (LONG)((r.y + r.h) * s)};
}

static void follow(const WinWindow *w) {
    const HIMC ime = ImmGetContext(w->hwnd);
    if (!ime) return;
    const RECT r = caret(w);
    COMPOSITIONFORM text = {.dwStyle = CFS_POINT, .ptCurrentPos = {r.left, r.top}};
    CANDIDATEFORM list = {.dwStyle = CFS_EXCLUDE, .ptCurrentPos = {r.left, r.bottom}, .rcArea = r};
    ImmSetCompositionWindow(ime, &text);
    ImmSetCandidateWindow(ime, &list);
    ImmReleaseContext(w->hwnd, ime);
}

void win_ime_commit(WinWindow *w) {
    const HIMC ime = w->composing ? ImmGetContext(w->hwnd) : NULL;
    if (!ime) return;
    ImmNotifyIME(ime, NI_COMPOSITIONSTR, CPS_COMPLETE, 0);
    ImmReleaseContext(w->hwnd, ime);
}

/* The field already kept its unfinished text, so the input method must not send it too. */
static void cancel(WinWindow *w) {
    const HIMC ime = w->composing ? ImmGetContext(w->hwnd) : NULL;
    w->composing = w->marked = false;
    if (!ime) return;
    w->dropping = true;
    ImmNotifyIME(ime, NI_COMPOSITIONSTR, CPS_CANCEL, 0);
    w->dropping = false;
    ImmReleaseContext(w->hwnd, ime);
}

bool win_ime_settle(WinWindow *w) {
    VvTextTarget t;
    if (!w->composing || !w->marked || (vv_text_target(w->ui, &t) && t.marking)) return false;
    cancel(w);
    return true;
}

void win_caret(void *data, Vivid *ui, bool active, VividRect at) {
    (void)at;
    WinWindow *w = data && ui ? ui->window : NULL;
    if (!w || w->closed) return;
    VvTextTarget t;
    /* An input method must not see a password. */
    const bool typing = vv_text_target(ui, &t) ? !t.secret : active && !vv_editor_focused(ui);
    if (!win_ime_settle(w) && !typing) cancel(w);
    if (typing != w->typing || !w->ready) {
        ImmAssociateContextEx(w->hwnd, NULL, typing ? IACE_DEFAULT : 0);
        w->typing = typing;
    }
    if (w->composing) follow(w);
}

static bool position(const WinWindow *w, IMECHARPOSITION *to) {
    RECT r = caret(w), all;
    if (!w->typing || !GetClientRect(w->hwnd, &all)) return false;
    MapWindowPoints(w->hwnd, NULL, (POINT *)&r, 2);
    MapWindowPoints(w->hwnd, NULL, (POINT *)&all, 2);
    to->pt = (POINT){r.left, r.top};
    to->cLineHeight = (UINT)(r.bottom - r.top);
    to->rcDocument = all;
    return true;
}

bool win_ime(WinWindow *w, UINT message, WPARAM wp, LPARAM lp, LRESULT *out) {
    if (w->dropping && (message == WM_IME_COMPOSITION || message == WM_IME_ENDCOMPOSITION)) return true;
    VvTextTarget t;
    if (message == WM_IME_STARTCOMPOSITION && vv_text_target(w->ui, &t)) {
        w->composing = true;
        w->marked = false;
        follow(w);
        return true;
    }
    if (message == WM_IME_REQUEST && wp == IMR_QUERYCHARPOSITION && lp) {
        *out = position(w, (IMECHARPOSITION *)lp);
        return *out != 0;
    }
    if (message == WM_KILLFOCUS) win_ime_commit(w);
    if (!w->composing) return false;
    if (message == WM_IME_COMPOSITION) {
        if (win_ime_settle(w)) return true;
        if (lp) compose(w, lp);
        else vivid_compose(w->ui, "", 0, 0);
        return true;
    }
    if (message == WM_IME_ENDCOMPOSITION) {
        w->composing = w->marked = false;
        vivid_compose(w->ui, "", 0, 0);
        return true;
    }
    return false;
}
#else
typedef int vivid_ime_unused;
#endif

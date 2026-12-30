#if defined(_WIN32)
#include "host.h"

#include <process.h>

enum { RUNNING, DONE, ORPHAN };

static void discard(WinAsk *a) {
    for (unsigned i = 0; i < a->count; ++i) free(a->list[i]);
    free(a->list);
    free(a->title);
    free(a->button);
    free(a->directory);
    free(a->name);
    free(a->detail);
    free(a->files);
    free(a);
}

static unsigned __stdcall run(void *data) {
    WinAsk *a = data;
    win_dialog(a);
    if (atomic_exchange(&a->state, DONE) == ORPHAN) discard(a);
    else win_wake(a->app);
    return 0;
}

static bool copy(WinAsk *a, const char *const *list, const WCHAR *before) {
    size_t n = 0;
    while (list && list[n] && n < 64) n++;
    a->list = n ? calloc(n, sizeof(*a->list)) : NULL;
    if (n && !a->list) return false;
    for (; a->count < n; ++a->count) {
        WCHAR *text = win_wide(list[a->count]);
        const size_t size = text ? wcslen(before) + wcslen(text) + 1 : 0;
        WCHAR *out = size ? malloc(size * sizeof(*out)) : NULL;
        if (out) { wcscpy(out, before); wcscat(out, text); }
        free(text);
        if (!out) return false;
        a->list[a->count] = out;
    }
    return true;
}

static bool begin(WinApp *app, Vivid *ui, WinAsk *a, unsigned action) {
    const WinWindow *w = win_find(app, ui);
    a->app = app;
    a->ui = ui;
    a->owner = w->hwnd;
    a->action = action;
    unsigned id = 0;
    a->thread = (HANDLE)_beginthreadex(NULL, 0, run, a, CREATE_SUSPENDED, &id);
    if (!a->thread) { discard(a); return false; }
    a->id = id;
    a->next = app->asks;
    app->asks = a;
    ResumeThread(a->thread);
    return true;
}

bool win_pick(void *data, Vivid *ui, const VividPicker *p, unsigned action) {
    WinAsk *a = win_find(data, ui) ? calloc(1, sizeof(*a)) : NULL;
    if (!a) return false;
    a->folders = p->folders;
    a->multiple = p->multiple;
    a->save = p->save;
    a->title = win_wide(p->title);
    a->button = win_wide(p->button);
    a->directory = win_wide(p->directory);
    a->name = win_wide(p->name);
    if (!p->folders && !copy(a, p->types, L"*.")) { discard(a); return false; }
    return begin(data, ui, a, action);
}

bool win_prompt(void *data, Vivid *ui, const VividPrompt *p, unsigned action) {
    WinAsk *a = win_find(data, ui) && win_prompt_ready() ? calloc(1, sizeof(*a)) : NULL;
    if (!a) return false;
    a->prompt = true;
    a->level = p->level;
    a->answer = -1;
    a->title = win_wide(p->title);
    a->detail = win_wide(p->detail);
    a->name = win_wide(ui->app.title ? ui->app.title : "Vivid");
    if (!a->title || !copy(a, p->buttons, L"")) { discard(a); return false; }
    return begin(data, ui, a, action);
}

static void finish(WinAsk *a) {
    WaitForSingleObject(a->thread, INFINITE);
    CloseHandle(a->thread);
}

void win_asks(WinApp *app) {
    for (WinAsk **at = &app->asks; *at;) {
        WinAsk *a = *at;
        if (atomic_load(&a->state) != DONE) { at = &a->next; continue; }
        *at = a->next;
        finish(a);
        Vivid *ui = win_find(app, a->ui) ? a->ui : NULL;
        if (ui && a->prompt)
            vv_app_event(ui, (VividEvent){.kind = VV_REPLY, .action = a->action, .index = a->answer});
        else if (ui) vv_app_event(ui, (VividEvent){.kind = VV_FILES, .action = a->action, .text = a->files});
        discard(a);
        at = &app->asks;
    }
}

static BOOL CALLBACK dismiss(HWND hwnd, LPARAM data) {
    (void)data;
    if (IsWindowVisible(hwnd)) PostMessageW(hwnd, WM_CLOSE, 0, 0);
    return TRUE;
}

void win_asks_cancel(WinApp *app, const Vivid *ui) {
    for (WinAsk **at = &app->asks; *at;) {
        WinAsk *a = *at;
        if (a->ui != ui) { at = &a->next; continue; }
        *at = a->next;
        MSG m;
        for (unsigned i = 0; i < 40 && atomic_load(&a->state) == RUNNING; ++i) {
            EnumThreadWindows(a->id, dismiss, 0);
            MsgWaitForMultipleObjectsEx(1, &a->thread, 50, QS_SENDMESSAGE, 0);
            PeekMessageW(&m, NULL, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE);
        }
        if (atomic_exchange(&a->state, ORPHAN) == DONE) { finish(a); discard(a); }
        else CloseHandle(a->thread);
    }
}
#else
typedef int vivid_ask_unused;
#endif

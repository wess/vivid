#if defined(_WIN32)
#include "host.h"

#include <ole2.h>
#include <shellapi.h>

struct WinDrop {
    IDropTarget target;
    LONG references;
    WinWindow *window;
    POINT last;
    bool files;
};

static WinDrop *self(IDropTarget *t) { return (WinDrop *)(void *)t; }

static Vivid *live(const WinDrop *d) {
    return d->files && d->window && !d->window->closed ? d->window->ui : NULL;
}

static HRESULT STDMETHODCALLTYPE query(IDropTarget *t, REFIID id, void **out) {
    *out = IsEqualGUID(id, &IID_IUnknown) || IsEqualGUID(id, &IID_IDropTarget) ? t : NULL;
    if (!*out) return E_NOINTERFACE;
    IDropTarget_AddRef(t);
    return S_OK;
}

static ULONG STDMETHODCALLTYPE retain(IDropTarget *t) {
    return (ULONG)InterlockedIncrement(&self(t)->references);
}

static ULONG STDMETHODCALLTYPE let_go(IDropTarget *t) {
    const LONG left = InterlockedDecrement(&self(t)->references);
    if (!left) free(self(t));
    return (ULONG)left;
}

static VividPoint place(const WinDrop *d, POINTL at) {
    POINT p = {at.x, at.y};
    const float scale = (float)d->window->dpi / USER_DEFAULT_SCREEN_DPI;
    ScreenToClient(d->window->hwnd, &p);
    return (VividPoint){(float)p.x / scale, (float)p.y / scale};
}

static HRESULT STDMETHODCALLTYPE over(IDropTarget *t, DWORD keys, POINTL at, DWORD *effect) {
    WinDrop *d = self(t);
    Vivid *ui = live(d);
    (void)keys;
    *effect = ui ? *effect & DROPEFFECT_COPY : DROPEFFECT_NONE;
    if (!ui || (at.x == d->last.x && at.y == d->last.y)) return S_OK;
    const VividPoint p = place(d, at);
    d->last = (POINT){at.x, at.y};
    vivid_drag_files(ui, p.x, p.y, true);
    win_wake(d->window->app);
    return S_OK;
}

static FORMATETC wanted(void) {
    return (FORMATETC){.cfFormat = CF_HDROP, .dwAspect = DVASPECT_CONTENT, .lindex = -1,
        .tymed = TYMED_HGLOBAL};
}

static HRESULT STDMETHODCALLTYPE enter(IDropTarget *t, IDataObject *data, DWORD keys,
                                       POINTL at, DWORD *effect) {
    FORMATETC format = wanted();
    self(t)->files = data && IDataObject_QueryGetData(data, &format) == S_OK;
    self(t)->last = (POINT){at.x + 1, at.y};
    return over(t, keys, at, effect);
}

static HRESULT STDMETHODCALLTYPE leave(IDropTarget *t) {
    WinDrop *d = self(t);
    Vivid *ui = live(d);
    if (ui) { vivid_drag_files(ui, 0, 0, false); win_wake(d->window->app); }
    d->files = false;
    return S_OK;
}

char *win_paths(void *from) {
    const HDROP drop = from;
    const UINT count = DragQueryFileW(drop, UINT_MAX, NULL, 0);
    char *list = NULL;
    size_t used = 0;
    for (UINT i = 0; i < count; ++i) {
        const UINT n = DragQueryFileW(drop, i, NULL, 0);
        WCHAR *path = n ? calloc((size_t)n + 1, sizeof(*path)) : NULL;
        if (path && DragQueryFileW(drop, i, path, n + 1)) win_append(&list, &used, path);
        free(path);
    }
    return list;
}

static HRESULT STDMETHODCALLTYPE drop(IDropTarget *t, IDataObject *data, DWORD keys,
                                      POINTL at, DWORD *effect) {
    WinDrop *d = self(t);
    Vivid *ui = live(d);
    FORMATETC format = wanted();
    STGMEDIUM medium = {0};
    char *list = NULL;
    (void)keys;
    if (ui && data && SUCCEEDED(IDataObject_GetData(data, &format, &medium))) {
        list = win_paths(medium.hGlobal);
        ReleaseStgMedium(&medium);
    }
    *effect = list ? *effect & DROPEFFECT_COPY : DROPEFFECT_NONE;
    if (!list) return leave(t);
    const VividPoint p = place(d, at);
    WinApp *app = d->window->app;
    d->files = false;
    vivid_drop_files(ui, p.x, p.y, list);
    win_wake(app);
    free(list);
    return S_OK;
}

WinDrop *win_drop_open(WinWindow *w) {
    static IDropTargetVtbl methods = {query, retain, let_go, enter, over, leave, drop};
    WinDrop *d = calloc(1, sizeof(*d));
    if (!d) return NULL;
    *d = (WinDrop){.target = {&methods}, .references = 1, .window = w};
    if (SUCCEEDED(RegisterDragDrop(w->hwnd, &d->target))) return d;
    free(d);
    return NULL;
}

void win_drop_close(WinDrop *d, HWND hwnd) {
    if (!d) return;
    if (hwnd) RevokeDragDrop(hwnd);
    d->window = NULL;
    IDropTarget_Release(&d->target);
}
#else
typedef int vivid_drop_unused;
#endif

#if defined(_WIN32)
#include <initguid.h>
#include "webview.h"

#include <knownfolders.h>
#include <shlobj.h>

DEFINE_GUID(web_environment_made, 0x4e8a3389, 0xc9d8, 0x4bd2, 0xb6, 0xb5, 0x12, 0x4f, 0xee, 0x6c, 0xc1, 0x4d);
DEFINE_GUID(options_id, 0x2fde08a8, 0x1e9a, 0x4766, 0x8c, 0x05, 0x95, 0xa9, 0xce, 0xb9, 0xd1, 0xc5);
DEFINE_GUID(options4_id, 0xac52d13f, 0x0d38, 0x475a, 0x9d, 0xca, 0x87, 0x65, 0x80, 0xd6, 0x79, 0x3e);
DEFINE_GUID(scheme_id, 0xd60ac92c, 0x37a6, 0x4b26, 0xa3, 0x9e, 0x95, 0xcf, 0xe5, 0x90, 0x47, 0xbb);
static const GUID unknown_id = {0, 0, 0, {0xc0, 0, 0, 0, 0, 0, 0, 0x46}};

typedef struct { WebHandler handler; LONG refs; const GUID *id; WebOwner *owner; WebAnswer answer; } Handler;

void win_web_let(WebOwner *o) { if (o && !InterlockedDecrement(&o->refs)) free(o); }

static ULONG STDMETHODCALLTYPE handler_hold(WebHandler *self) {
    return (ULONG)InterlockedIncrement(&((Handler *)self)->refs);
}

static ULONG STDMETHODCALLTYPE handler_release(WebHandler *self) {
    Handler *h = (Handler *)self;
    const LONG left = InterlockedDecrement(&h->refs);
    if (!left) { win_web_let(h->owner); free(h); }
    return (ULONG)left;
}

static HRESULT STDMETHODCALLTYPE handler_query(WebHandler *self, const GUID *id, void **out) {
    if (!out) return E_POINTER;
    *out = IsEqualGUID(id, &unknown_id) || IsEqualGUID(id, ((Handler *)self)->id) ? self : NULL;
    if (!*out) return E_NOINTERFACE;
    handler_hold(self);
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE handler_invoke(WebHandler *self, void *first, void *second) {
    Handler *h = (Handler *)self;
    h->answer(h->owner, first, second);
    return S_OK;
}

WebHandler *win_web_handler(WebOwner *owner, const GUID *id, WebAnswer answer) {
    static const struct WebHandlerIs is = {handler_query, handler_hold, handler_release, handler_invoke};
    Handler *h = malloc(sizeof(*h));
    if (!h) return NULL;
    InterlockedIncrement(&owner->refs);
    *h = (Handler){.handler = {&is}, .refs = 1, .id = id, .owner = owner, .answer = answer};
    return &h->handler;
}

static HRESULT give(const WCHAR *text, WCHAR **out) {
    if (!out) return E_POINTER;
    const size_t n = text ? (wcslen(text) + 1) * sizeof(*text) : 0;
    *out = n ? CoTaskMemAlloc(n) : NULL;
    if (n && !*out) return E_OUTOFMEMORY;
    if (n) memcpy(*out, text, n);
    return S_OK;
}

static HRESULT say(BOOL value, BOOL *out) { if (!out) return E_POINTER; *out = value; return S_OK; }

static HRESULT STDMETHODCALLTYPE scheme_query(WebScheme *self, const GUID *id, void **out) {
    if (!out) return E_POINTER;
    *out = IsEqualGUID(id, &unknown_id) || IsEqualGUID(id, &scheme_id) ? self : NULL;
    return *out ? S_OK : E_NOINTERFACE;
}

static ULONG STDMETHODCALLTYPE scheme_hold(WebScheme *self) { (void)self; return 1; }

static HRESULT STDMETHODCALLTYPE scheme_name(WebScheme *self, WCHAR **out) {
    (void)self;
    return give(L"vivid", out);
}

static HRESULT STDMETHODCALLTYPE scheme_yes(WebScheme *self, BOOL *out) { (void)self; return say(TRUE, out); }

static HRESULT STDMETHODCALLTYPE scheme_set(WebScheme *self, BOOL on) {
    (void)self;
    (void)on;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE scheme_origins(WebScheme *self, UINT32 *count, WCHAR ***out) {
    (void)self;
    if (!count || !out) return E_POINTER;
    *count = 0;
    *out = CoTaskMemAlloc(sizeof(**out));
    if (!*out) return E_OUTOFMEMORY;
    const HRESULT hr = give(L"vivid://localhost", *out);
    if (SUCCEEDED(hr)) *count = 1;
    else { CoTaskMemFree(*out); *out = NULL; }
    return hr;
}

static HRESULT STDMETHODCALLTYPE scheme_set_origins(WebScheme *self, UINT32 count, const WCHAR **origins) {
    (void)self; (void)count; (void)origins;
    return E_NOTIMPL;
}

static const struct WebSchemeIs scheme_is = {
    scheme_query, scheme_hold, scheme_hold, scheme_name, scheme_yes, scheme_set, scheme_origins,
        scheme_set_origins, scheme_yes, scheme_set};
static WebScheme scheme = {&scheme_is};

static HRESULT options_find(const GUID *id, void **out);

static HRESULT STDMETHODCALLTYPE options_query(WebOptions *self, const GUID *id, void **out) {
    (void)self;
    return options_find(id, out);
}

static ULONG STDMETHODCALLTYPE options_hold(WebOptions *self) { (void)self; return 1; }

static HRESULT STDMETHODCALLTYPE options_none(WebOptions *self, WCHAR **out) {
    (void)self;
    return give(NULL, out);
}

static HRESULT STDMETHODCALLTYPE options_text(WebOptions *self, const WCHAR *text) {
    (void)self;
    (void)text;
    return E_NOTIMPL;
}

static HRESULT STDMETHODCALLTYPE options_version(WebOptions *self, WCHAR **out) {
    (void)self;
    return give(L"110.0.1587.40", out);
}

static HRESULT STDMETHODCALLTYPE options_no(WebOptions *self, BOOL *out) {
    (void)self;
    return say(FALSE, out);
}

static HRESULT STDMETHODCALLTYPE options_set(WebOptions *self, BOOL on) {
    (void)self;
    (void)on;
    return E_NOTIMPL;
}

static const struct WebOptionsIs options_is = {
    options_query, options_hold, options_hold, options_none, options_text, options_none, options_text,
    options_version, options_text, options_no, options_set};
static WebOptions options = {&options_is};

static HRESULT STDMETHODCALLTYPE options4_query(WebOptions4 *self, const GUID *id, void **out) {
    (void)self;
    return options_find(id, out);
}

static ULONG STDMETHODCALLTYPE options4_hold(WebOptions4 *self) { (void)self; return 1; }
static HRESULT STDMETHODCALLTYPE options4_schemes(WebOptions4 *self, UINT32 *count, WebScheme ***out) {
    (void)self;
    if (!count || !out) return E_POINTER;
    *out = CoTaskMemAlloc(sizeof(**out));
    *count = *out ? 1 : 0;
    if (!*out) return E_OUTOFMEMORY;
    **out = &scheme;
    return S_OK;
}

static HRESULT STDMETHODCALLTYPE options4_set(WebOptions4 *self, UINT32 count, const WebScheme **list) {
    (void)self; (void)count; (void)list;
    return E_NOTIMPL;
}

static const struct WebOptions4Is options4_is = {options4_query, options4_hold, options4_hold,
    options4_schemes, options4_set};
static WebOptions4 options4 = {&options4_is};

static HRESULT options_find(const GUID *id, void **out) {
    if (!out) return E_POINTER;
    *out = IsEqualGUID(id, &unknown_id) || IsEqualGUID(id, &options_id) ? (void *)&options :
           IsEqualGUID(id, &options4_id) ? (void *)&options4 : NULL;
    return *out ? S_OK : E_NOINTERFACE;
}

static HMODULE library(const WCHAR *path) {
    return GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES ? NULL :
           LoadLibraryExW(path, NULL, LOAD_LIBRARY_SEARCH_DLL_LOAD_DIR | LOAD_LIBRARY_SEARCH_SYSTEM32);
}

static bool value(HKEY root, const WCHAR *key, const WCHAR *name, WCHAR *out) {
    DWORD bytes = MAX_PATH * sizeof(*out);
    return RegGetValueW(root, key, name, RRF_RT_REG_SZ | RRF_SUBKEY_WOW6432KEY, NULL, out,
        &bytes) == ERROR_SUCCESS && *out;
}

static HMODULE installed(HKEY root) {
#if defined(__aarch64__) || defined(_M_ARM64)
#define MACHINE L"arm64"
#elif defined(__x86_64__) || defined(_M_X64)
#define MACHINE L"x64"
#else
#define MACHINE L"x86"
#endif
#define UPDATE L"Software\\Microsoft\\EdgeUpdate\\"
#define CLIENT L"\\{F3017226-FE2A-4295-8BDF-00C3A9A7E4C5}"
    WCHAR folder[MAX_PATH], version[MAX_PATH], path[MAX_PATH * 2 + 64];
    if (value(root, UPDATE L"ClientState" CLIENT, L"EBWebView", folder)) version[0] = 0;
    else if (!value(root, UPDATE L"Clients" CLIENT, L"location", folder) ||
            !value(root, UPDATE L"Clients" CLIENT, L"pv", version)) return NULL;
    if (folder[0] == '\\' || folder[1] != ':') return NULL;
    const int n = _snwprintf(path, MAX_PATH * 2 + 64,
        L"%ls%ls%ls\\EBWebView\\" MACHINE L"\\EmbeddedBrowserWebView.dll", folder,
        version[0] ? L"\\" : L"", version);
    return n > 0 && n < MAX_PATH * 2 + 64 ? library(path) : NULL;
}

static WCHAR *storage(const WinApp *app) {
    WCHAR *base = NULL, file[MAX_PATH] = L"", *id = win_wide(app->main->app.id), *out = NULL;
    const DWORD n = GetModuleFileNameW(NULL, file, MAX_PATH);
    const WCHAR *slash = wcsrchr(file, '\\');
    const WCHAR *name = id && *id ? id : n && n < MAX_PATH && slash ? slash + 1 : L"Vivid";
    if (SUCCEEDED(SHGetKnownFolderPath(&FOLDERID_LocalAppData, KF_FLAG_CREATE, NULL, &base))) {
        const size_t a = wcslen(base), room = a + wcslen(name) + 12;
        out = malloc(room * sizeof(*out));
        if (out) {
            _snwprintf(out, room, L"%ls\\%ls\\WebView2", base, name);
            for (WCHAR *p = out + a + 1; p < out + a + 1 + wcslen(name); ++p)
                if (*p < ' ' || wcschr(L"\\/:*?\"<>|", *p) || (p == out + a + 1 && *p == '.')) *p = '_';
            SHCreateDirectoryExW(NULL, out, NULL);
        }
    }
    CoTaskMemFree(base);
    free(id);
    return out;
}

static void made(void *owner, void *result, void *environment) {
    WinEngine *e = owner;
    WinApp *app = e->app;
    e->pending = false;
    if (!app) return;
    if (SUCCEEDED((HRESULT)(intptr_t)result) && environment) {
        e->environment = environment;
        COM0(e->environment, hold);
    }
    for (unsigned i = 0; i < app->count; ++i)
        for (VividWeb *w = app->windows[i]->ui->webs; w; w = w->next) {
            if (!w->native) continue;
            if (e->environment) win_page_start(w->native);
            else win_page_fail(w->native, "The web engine didn't start");
        }
}

typedef HRESULT (STDAPICALLTYPE *Create)(const WCHAR *browser, const WCHAR *data, WebOptions *, WebHandler *);
typedef HRESULT (STDAPICALLTYPE *Embedded)(bool, int, const WCHAR *data, WebOptions *, WebHandler *);

static HRESULT create(const WCHAR *data, WebHandler *handler) {
    WCHAR path[MAX_PATH + 24];
    const DWORD n = GetModuleFileNameW(NULL, path, MAX_PATH);
    WCHAR *slash = n && n < MAX_PATH ? wcsrchr(path, '\\') : NULL;
    if (slash) wcscpy(slash + 1, L"WebView2Loader.dll");
    HMODULE module = slash ? library(path) : NULL;
    const Create loader = module ? (Create)(void (*)(void))GetProcAddress(module,
        "CreateCoreWebView2EnvironmentWithOptions") : NULL;
    if (loader) return loader(NULL, data, &options, handler);
    module = installed(HKEY_LOCAL_MACHINE);
    /* Any program may write the user's own part, so one with more rights doesn't trust it. */
    if (!module && !IsUserAnAdmin()) module = installed(HKEY_CURRENT_USER);
    const Embedded embedded = module ? (Embedded)(void (*)(void))GetProcAddress(module,
        "CreateWebViewEnvironmentWithOptionsInternal") : NULL;
    return embedded ? embedded(true, 0, data, &options, handler) : E_FAIL;
}

bool win_engine_start(WinApp *app) {
    WinEngine *e = app->engine;
    if (!e) {
        e = app->engine = calloc(1, sizeof(*e));
        if (!e) return false;
        e->owner.refs = 1;
        e->app = app;
    }
    if (e->pending || e->environment) return true;
    WCHAR *data = storage(app);
    WebHandler *handler = data ? win_web_handler(&e->owner, &web_environment_made, made) : NULL;
    e->pending = true;
    const bool ok = handler && SUCCEEDED(create(data, handler));
    if (!ok) e->pending = false;
    DROP(handler);
    free(data);
    return ok;
}

void win_engine_lost(WinApp *app) { if (app->engine) DROP(app->engine->environment); }

void win_engine_close(WinApp *app) {
    win_engine_lost(app);
    if (app->engine) { app->engine->app = NULL; win_web_let(&app->engine->owner); }
    app->engine = NULL;
}
#else
typedef int vivid_engine_unused;
#endif

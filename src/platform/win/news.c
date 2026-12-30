#if defined(_WIN32)
#include <initguid.h>
#include "webview.h"

DEFINE_GUID(on_starting, 0x9adbe429, 0xf36d, 0x432b, 0x9d, 0xdc, 0xf8, 0x88, 0x1f, 0xbd, 0x76, 0xe3);
DEFINE_GUID(on_source, 0x3c067f9f, 0x5388, 0x4772, 0x8b, 0x48, 0x79, 0xf7, 0xef, 0x1a, 0xb3, 0x7c);
DEFINE_GUID(on_history, 0xc79a420c, 0xefd9, 0x4058, 0x92, 0x95, 0x3e, 0x8b, 0x4b, 0xca, 0xb6, 0x45);
DEFINE_GUID(on_completed, 0xd33a35bf, 0x1c49, 0x4f98, 0x93, 0xab, 0x00, 0x6e, 0x05, 0x33, 0xfe, 0x1c);
DEFINE_GUID(on_failure, 0x79e0aea4, 0x990b, 0x42d9, 0xaa, 0x1d, 0x0f, 0xcc, 0x2e, 0x5b, 0xc7, 0xf1);
DEFINE_GUID(on_message, 0x57213f19, 0x00e6, 0x49fa, 0x8e, 0x07, 0x89, 0x8e, 0xa0, 0x1e, 0xcb, 0xd2);
DEFINE_GUID(on_window, 0xd4c185fe, 0xc81c, 0x4989, 0x97, 0xaf, 0x2d, 0x3f, 0xa7, 0xab, 0x56, 0x51);
DEFINE_GUID(on_title, 0xf5f2b923, 0x953e, 0x4042, 0x9f, 0x95, 0xf3, 0xa1, 0x18, 0xe1, 0xaf, 0xd4);
DEFINE_GUID(on_request, 0xab00b74c, 0x15f1, 0x4646, 0x80, 0xe8, 0xe7, 0x63, 0x41, 0xd2, 0x5d, 0x71);
DEFINE_GUID(completed2_id, 0xfdf8b738, 0xee1e, 0x4db2, 0xa3, 0x29, 0x8d, 0x7d, 0x7b, 0x74, 0xd7, 0x92);

static char *take(HRESULT hr, WCHAR *text) {
    char *out = SUCCEEDED(hr) ? win_utf8(text, -1) : NULL;
    if (SUCCEEDED(hr)) CoTaskMemFree(text);
    return out;
}
#define TEXT_OF(name, object, method) \
    WCHAR *name##_wide = NULL; \
    char *name = take(COM((object), method, &name##_wide), name##_wide)

static bool memory(const VividWeb *w, const char *url) {
    return w->html && (!strncmp(url, "data:", 5) || !strcmp(url, "about:blank"));
}

static void refresh(WinPage *p) {
    BOOL back = FALSE, forward = FALSE;
    if (!p->view) return;
    COM(p->view, can_back, &back);
    COM(p->view, can_forward, &forward);
    p->web->back = back;
    p->web->forward = forward;
}

static void starting(void *owner, void *view, void *args) {
    WinPage *p = owner;
    (void)view;
    if (!p->web) return;
    TEXT_OF(url, (WebStarting *)args, url);
    if (url && vv_web_allowed(p->web, url)) {
        COM((WebStarting *)args, id, &p->navigation);
        vv_web_news(p->web, VV_WEB_STARTED, memory(p->web, url) ? "about:blank" : url);
    } else {
        COM((WebStarting *)args, set_cancel, TRUE);
        if (url) vv_web_news(p->web, VV_WEB_LINK, url);
    }
    free(url);
}

static void framed(void *owner, void *view, void *args) {
    WinPage *p = owner;
    (void)view;
    TEXT_OF(url, (WebStarting *)args, url);
    if (!p->web || !url || !vv_web_allowed(p->web, url)) COM((WebStarting *)args, set_cancel, TRUE);
    free(url);
}

static void sourced(void *owner, void *view, void *args) {
    WinPage *p = owner;
    (void)view; (void)args;
    if (!p->web || !p->view) return;
    TEXT_OF(url, p->view, source);
    refresh(p);
    if (url && !memory(p->web, url)) vv_web_news(p->web, VV_WEB_URL, url);
    free(url);
}

static void traveled(void *owner, void *view, void *args) {
    WinPage *p = owner;
    (void)view; (void)args;
    if (!p->web) return;
    refresh(p);
    if (p->web->ui) vivid_wake(p->web->ui);
}

static const char *reason(int status) {
    switch (status) {
        case 1: case 2: case 3: case 4: case 5: return "The certificate isn't valid";
        case 6: case 12: return "The server can't be reached";
        case 7: return "The server took too long";
        case 9: case 10: case 11: return "The connection was lost";
        case 13: return "The server wasn't found";
        default: return "The page didn't load";
    }
}

static void run_waiting(WinPage *p) {
    p->loaded = true;
    for (unsigned i = 0; i < p->count; ++i) {
        if (p->view) COM(p->view, run, p->scripts[i], NULL);
        free(p->scripts[i]);
    }
    p->count = 0;
}

static void completed(void *owner, void *view, void *args) {
    enum { CANCELED = 14 };
    WinPage *p = owner;
    WebCompleted *done = args, *more = NULL;
    BOOL ok = FALSE;
    int status = 0, http = 0;
    UINT64 id = 0;
    (void)view;
    if (!p->web || !p->view) return;
    COM(done, success, &ok);
    COM(done, status, &status);
    COM(done, id, &id);
    if (!ok && SUCCEEDED(COM(done, query, &completed2_id, (void **)&more))) {
        if (SUCCEEDED(COM(more, http, &http)) && http >= 400) ok = TRUE;
        DROP(more);
    }
    refresh(p);
    if (!ok && status == CANCELED) {
        if (id == p->navigation) { p->web->loading = false; vivid_wake(p->web->ui); }
        return;
    }
    run_waiting(p);
    TEXT_OF(url, p->view, source);
    if (ok) vv_web_news(p->web, VV_WEB_FINISHED, url && memory(p->web, url) ? "about:blank" : url);
    else vv_web_news(p->web, VV_WEB_FAILED, reason(status));
    free(url);
}

static void failed(void *owner, void *view, void *args) {
    enum { BROWSER, PAGE };
    WinPage *p = owner;
    int kind = -1;
    (void)view;
    if (!p->web || FAILED(COM((WebFailure *)args, kind, &kind)) || (kind != BROWSER && kind != PAGE)) return;
    if (kind == BROWSER) { p->broken = true; win_engine_lost(p->app); }
    vv_web_news(p->web, VV_WEB_FAILED, "The page stopped working");
}

static void told(void *owner, void *view, void *args) {
    WinPage *p = owner;
    (void)view;
    if (!p->web) return;
    TEXT_OF(text, (WebMessage *)args, text);
    TEXT_OF(from, (WebMessage *)args, source);
    if (text) vv_web_message(p->web, from, text);
    free(from);
    free(text);
}

static void windowed(void *owner, void *view, void *args) {
    WinPage *p = owner;
    (void)view;
    COM((WebWindow *)args, set_handled, TRUE);
    if (!p->web) return;
    TEXT_OF(url, (WebWindow *)args, url);
    if (url) vv_web_news(p->web, VV_WEB_LINK, url);
    free(url);
}

static void titled(void *owner, void *view, void *args) {
    WinPage *p = owner;
    (void)view; (void)args;
    if (!p->web || !p->view) return;
    TEXT_OF(title, p->view, title);
    if (title && *title) vv_web_news(p->web, VV_WEB_TITLE, title);
    free(title);
}

static IStream *stream(const uint8_t *data, size_t bytes) {
    IStream *out = NULL;
    if (bytes > ULONG_MAX || FAILED(CreateStreamOnHGlobal(NULL, TRUE, &out))) return NULL;
    ULONG wrote = 0;
    const LARGE_INTEGER start = {0};
    if ((bytes && (FAILED(IStream_Write(out, data, (ULONG)bytes, &wrote)) || wrote != bytes)) ||
        FAILED(IStream_Seek(out, start, STREAM_SEEK_SET, NULL))) RELEASE(IStream, out);
    return out;
}

static void requested(void *owner, void *view, void *args) {
    WinPage *p = owner;
    WebRequest *request = NULL;
    IUnknown *answer = NULL;
    (void)view;
    WebEnvironment *engine = p->web && p->app->engine ? p->app->engine->environment : NULL;
    if (!engine || FAILED(COM((WebRequested *)args, request, &request)) || !request) return;
    TEXT_OF(url, request, url);
    const char *path = url ? strstr(url, "://") : NULL, *type = "text/plain";
    path = path ? strchr(path + 3, '/') : NULL;
    size_t bytes = 0;
    uint8_t *data = path ? vv_web_file(p->web, path, &bytes, &type) : NULL;
    const bool text = !strncmp(type, "text/", 5) || !strcmp(type, "application/json");
    char fields[256];
    snprintf(fields, sizeof(fields),
        "Content-Type: %s%s\r\nContent-Length: %llu\r\nCache-Control: no-cache\r\n"
             "X-Content-Type-Options: nosniff", type, text ? "; charset=utf-8" : "",
                 (unsigned long long)bytes);
    WCHAR *wide = win_wide(fields);
    IStream *body = stream(data, bytes);
    if (wide && body &&
        SUCCEEDED(COM(engine, response, body, data ? 200 : 404, data ? L"OK" : L"Not Found",
        wide, &answer)) && answer)
        COM((WebRequested *)args, answer, answer);
    RELEASE(IUnknown, answer);
    RELEASE(IStream, body);
    free(wide);
    free(data);
    free(url);
    DROP(request);
}

typedef HRESULT (STDMETHODCALLTYPE *Listen)(WebView *, WebHandler *, WebToken *);

bool win_page_listen(WinPage *p) {
    const struct WebViewIs *v = p->view->is;
    const struct { Listen listen; const GUID *id; WebAnswer answer; } events[] = {
        {v->on_starting, &on_starting, starting}, {v->on_frame, &on_starting, framed}, {v->on_source,
        &on_source, sourced}, {v->on_history, &on_history, traveled}, {v->on_completed, &on_completed,
        completed}, {v->on_failure, &on_failure, failed}, {v->on_message, &on_message, told}, {v->on_window,
        &on_window, windowed}, {v->on_title, &on_title, titled}, {v->on_request, &on_request, requested},
    };
    bool ok = true;
    for (size_t i = 0; i < sizeof(events) / sizeof(*events); ++i) {
        WebToken token;
        WebHandler *h = win_web_handler(&p->owner, events[i].id, events[i].answer);
        ok &= h && SUCCEEDED(events[i].listen(p->view, h, &token));
        DROP(h);
    }
    return ok && (!p->web->folder || SUCCEEDED(COM(p->view, filter, L"vivid://localhost/*", 0)));
}
#else
typedef int vivid_news_unused;
#endif

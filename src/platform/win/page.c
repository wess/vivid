#if defined(_WIN32)
#include <initguid.h>
#include "webview.h"

DEFINE_GUID(web_controller_made, 0x6c4819f3, 0xc9b7, 0x4260, 0x81, 0x27, 0xc9, 0xf5, 0xbd, 0xe7, 0xf6, 0x8c);
DEFINE_GUID(script_added, 0xb99369f3, 0x9b11, 0x47b5, 0xbc, 0x6f, 0x8e, 0x78, 0x95, 0xfc, 0xea, 0x17);
DEFINE_GUID(environment10_id, 0xee0eb9df, 0x6f12, 0x46ce, 0xb5, 0x3f, 0x3f, 0x47, 0xb9, 0xc9, 0x28, 0xe0);
DEFINE_GUID(controller2_id, 0xc979903e, 0xd4ca, 0x4228, 0x92, 0xeb, 0x47, 0xee, 0x3f, 0xa9, 0x6e, 0xab);

void win_page_fail(WinPage *p, const char *why) {
    p->broken = true;
    if (p->web) vv_web_news(p->web, VV_WEB_FAILED, why);
}

static void navigate(WinPage *p) {
    const VividWeb *w = p->web;
    WCHAR *text = win_wide(w->html ? w->html : w->url);
    const HRESULT hr = !text ? E_OUTOFMEMORY : w->html ? COM(p->view, show, text) : COM(p->view, go, text);
    free(text);
    if (FAILED(hr))
        vv_web_news(p->web, VV_WEB_FAILED, w->html ? "The page is too large" : "The address isn't valid");
}

static void prepared(void *owner, void *result, void *id) {
    WinPage *p = owner;
    (void)result; (void)id;
    if (!p->web || !p->view || p->ready) return;
    p->ready = true;
    navigate(p);
}

static void configure(WinPage *p) {
    WebSettings *s = NULL;
    WebController *two = NULL;
    if (SUCCEEDED(COM(p->view, settings, &s)) && s) {
        COM(s, set_status, FALSE);
        COM(s, set_tools, p->web->options.inspect);
        COM(s, set_objects, FALSE);
        COM(s, set_zoom, FALSE);
        COM(s, set_errors, FALSE);
    }
    DROP(s);
    if (p->web->options.transparent && SUCCEEDED(COM(p->controller, query, &controller2_id, (void **)&two))) {
        COM(two, set_color, (WebColor){0, 0, 0, 0});
        DROP(two);
    }
}

static bool prepare(WinPage *p) {
    char *script = vv_web_script(p->web, "window.chrome.webview.postMessage"), *whole = NULL;
    const size_t n = script ? strlen(script) + 40 : 0;
    if (n) whole = malloc(n);
    if (whole) snprintf(whole, n, "if(window===window.top){\n%s\n}", script);
    WCHAR *text = win_wide(whole);
    WebHandler *h = text ? win_web_handler(&p->owner, &script_added, prepared) : NULL;
    const bool ok = h && SUCCEEDED(COM(p->view, prepare, text, h));
    DROP(h);
    free(text);
    free(whole);
    free(script);
    return ok;
}

static void made(void *owner, void *result, void *controller) {
    WinPage *p = owner;
    WebController *c = SUCCEEDED((HRESULT)(intptr_t)result) ? controller : NULL;
    if (!p->web || p->controller) {
        if (c) COM0(c, close);
        return;
    }
    if (!c || FAILED(COM(c, view, &p->view)) || !p->view) {
        p->view = NULL;
        if (c) COM0(c, close);
        win_page_fail(p, "The web engine didn't start");
        return;
    }
    p->controller = c;
    COM0(c, hold);
    configure(p);
    if (!win_page_listen(p) || !prepare(p)) {
        win_page_shut(p);
        win_page_fail(p, "The web engine didn't start");
        return;
    }
    win_page_place(p);
}

void win_page_start(WinPage *p) {
    WebEnvironment *e = p->app->engine->environment, *ten = NULL;
    WebPrivacy *privacy = NULL;
    if (p->asked || !p->box) return;
    p->asked = true;
    WebHandler *h = win_web_handler(&p->owner, &web_controller_made, made);
    HRESULT hr = h ? S_OK : E_OUTOFMEMORY;
    if (h && p->web->options.forgetful) {
        /* Without this the page would leave traces, so then it doesn't open. */
        hr = COM(e, query, &environment10_id, (void **)&ten);
        if (SUCCEEDED(hr)) hr = COM(ten, privacy, &privacy);
        if (SUCCEEDED(hr)) hr = COM(privacy, set_private, TRUE);
        if (SUCCEEDED(hr)) hr = COM(ten, controller_with, p->box, privacy, h);
    } else if (h) hr = COM(e, controller, p->box, h);
    DROP(privacy);
    DROP(ten);
    DROP(h);
    if (FAILED(hr)) win_page_fail(p, "The web engine didn't start");
}

void win_page_shut(WinPage *p) {
    WebController *c = p->controller;
    p->controller = NULL;
    DROP(p->view);
    if (c) { COM0(c, close); DROP(c); }
    p->asked = p->ready = p->loaded = p->visible = false;
}

void win_page_load(WinPage *p) {
    if (p->broken) {
        p->broken = false;
        win_page_shut(p);
        if (!win_engine_start(p->app)) win_page_fail(p, "The web engine didn't start");
        else if (p->app->engine->environment) win_page_start(p);
    } else if (p->ready) navigate(p);
}
#else
typedef int vivid_page_unused;
#endif

#if defined(__APPLE__)
#include "host.h"
#include "../../web/web.h"

#include <dlfcn.h>

typedef struct {
    id view, box, agent;
    VvWebPlace place;
    char origin[VV_WEB_ORIGIN];
    bool shown;
} MacWeb;

typedef struct Block { void *isa; int flags, reserved; void (*invoke)(struct Block *, long); } Block;

static VividWeb *owner(id self) {
    void *web = NULL;
    object_getInstanceVariable(self, "vivid", &web);
    return web;
}

static const char *address(id url) { return url ? vv_objc_text(M0(id, url, "absoluteString")) : NULL; }

static void refresh(VividWeb *w, id view) {
    w->back = M0(BOOL, view, "canGoBack");
    w->forward = M0(BOOL, view, "canGoForward");
}

static void decide(id self, SEL command, id view, id action, Block *answer) {
    (void)command; (void)view;
    VividWeb *w = owner(self);
    const char *url = address(M0(id, M0(id, action, "request"), "URL"));
    const bool allowed = w && url && vv_web_allowed(w, url);
    id target = M0(id, action, "targetFrame");
    if (w && url && !allowed && (!target || M0(BOOL, target, "isMainFrame")))
        vv_web_news(w, VV_WEB_LINK, url);
    answer->invoke(answer, allowed);
}

static id window(id self, SEL command, id view, id configuration, id action, id features) {
    (void)command; (void)view; (void)configuration; (void)features;
    VividWeb *w = owner(self);
    const char *url = address(M0(id, M0(id, action, "request"), "URL"));
    if (w && url) vv_web_news(w, VV_WEB_LINK, url);
    return nil;
}

static void started(id self, SEL command, id view, id navigation) {
    (void)command; (void)navigation;
    VividWeb *w = owner(self);
    if (w) vv_web_news(w, VV_WEB_STARTED, address(M0(id, view, "URL")));
}

/* WebKit already gives the address of the next page while the old one still runs. */
static void tell(VividWeb *w, id view, bool there) {
    MacWeb *m = w->native;
    const char *url = address(M0(id, view, "URL"));
    char origin[VV_WEB_ORIGIN];
    if (!url) return;
    vv_web_origin(url, origin);
    if (!there && strcmp(origin, m->origin)) return;
    memcpy(m->origin, origin, sizeof(origin));
    if (!w->html || strcmp(url, "about:blank")) vv_web_news(w, VV_WEB_URL, url);
}

static void committed(id self, SEL command, id view, id navigation) {
    (void)command; (void)navigation;
    VividWeb *w = owner(self);
    if (w && w->native) tell(w, view, true);
}

static void finished(id self, SEL command, id view, id navigation) {
    (void)command; (void)navigation;
    VividWeb *w = owner(self);
    if (!w) return;
    refresh(w, view);
    vv_web_news(w, VV_WEB_FINISHED, address(M0(id, view, "URL")));
}

static void failed(id self, SEL command, id view, id navigation, id error) {
    (void)command; (void)navigation;
    VividWeb *w = owner(self);
    if (!w) return;
    refresh(w, view);
    const long code = M0(long, error, "code");
    if (code == -999 || code == 102) { w->loading = false; w->ui->dirty = true; return; }
    vv_web_news(w, VV_WEB_FAILED, vv_objc_text(M0(id, error, "localizedDescription")));
}

static void crashed(id self, SEL command, id view) {
    (void)command; (void)view;
    VividWeb *w = owner(self);
    if (w) vv_web_news(w, VV_WEB_FAILED, "The page stopped working");
}

static void observed(id self, SEL command, id path, id view, id change, void *context) {
    (void)command; (void)change; (void)context;
    VividWeb *w = owner(self);
    const char *name = w ? vv_objc_text(path) : NULL;
    if (!name) return;
    refresh(w, view);
    if (!strcmp(name, "title")) {
        const char *title = vv_objc_text(M0(id, view, "title"));
        if (title && *title) vv_web_news(w, VV_WEB_TITLE, title);
    } else if (w->native) tell(w, view, false);
}

static void message(id self, SEL command, id controller, id message_) {
    (void)command; (void)controller;
    VividWeb *w = owner(self);
    id body = M0(id, message_, "body");
    id frame = M0(id, message_, "frameInfo"), from = M0(id, frame, "securityOrigin");
    if (!w || !M0(BOOL, frame, "isMainFrame") || !M1(BOOL, body, "isKindOfClass:", id, CLASS("NSString")))
        return;
    const char *scheme = vv_objc_text(M0(id, from, "protocol")), *server = vv_objc_text(M0(id, from, "host"));
    const long port = M0(long, from, "port");
    char origin[VV_WEB_ORIGIN];
    const int n = !scheme || !*scheme ? 0 : port ? snprintf(origin, sizeof(origin), "%s://%s:%ld", scheme,
        server ? server : "", port) : snprintf(origin, sizeof(origin), "%s://%s",
        scheme, server ? server : "");
    vv_web_message(w, n > 0 && (size_t)n < sizeof(origin) ? origin : NULL, vv_objc_text(body));
}

static void serve(id self, SEL command, id view, id task) {
    (void)command; (void)view;
    VividWeb *w = owner(self);
    id url = M0(id, M0(id, task, "request"), "URL");
    const char *full = address(url), *path = full ? strstr(full, "://") : NULL, *type = "text/plain";
    path = path ? strchr(path + 3, '/') : NULL;
    size_t bytes = 0;
    uint8_t *data = w && path ? vv_web_file(w, path, &bytes, &type) : NULL;
    char length[32];
    snprintf(length, sizeof(length), "%zu", bytes);
    id headers = M0(id, CLASS("NSMutableDictionary"), "dictionary");
    const bool text = !strncmp(type, "text/", 5) || !strcmp(type, "application/json");
    char kind[96];
    snprintf(kind, sizeof(kind), "%s%s", type, text ? "; charset=utf-8" : "");
    const char *const fields[][2] = {{"Content-Type", kind}, {"Content-Length", length}, {"Cache-Control",
        "no-cache"}, {"X-Content-Type-Options", "nosniff"}};
    for (unsigned i = 0; i < 4; ++i)
        M2(void, headers, "setObject:forKey:", id, id, vv_objc_string(fields[i][1]),
            vv_objc_string(fields[i][0]));
    id response = M4(id, M0(id, CLASS("NSHTTPURLResponse"), "alloc"),
        "initWithURL:statusCode:HTTPVersion:headerFields:", id, long, id, id, url, data ? 200 : 404,
        vv_objc_string("HTTP/1.1"), headers);
    M1(void, task, "didReceiveResponse:", id, response);
    M1(void, task, "didReceiveData:", id, M2(id, CLASS("NSData"), "dataWithBytes:length:", const void *,
        Ulong, data ? data : (uint8_t *)"", bytes));
    M0(void, task, "didFinish");
    vv_objc_release(response);
    free(data);
}

static void unserve(id self, SEL command, id view, id task) {
    (void)self;
    (void)command;
    (void)view;
    (void)task;
}

static id hit(id self, SEL command, CGPoint point) {
    VividWeb *w = owner(self);
    const MacWeb *m = w ? w->native : NULL;
    bool inside = false;
    for (unsigned i = 0; m && i < m->place.count; ++i)
        inside |= vv_inside(m->place.parts[i], (float)point.x, (float)point.y);
    if (!inside) return nil;
    struct objc_super super = {self, objc_getClass("NSView")};
    return ((id (*)(struct objc_super *, SEL, CGPoint))objc_msgSendSuper)(&super, command, point);
}

static BOOL yes(id self, SEL command) { (void)self; (void)command; return YES; }

static bool registered(void) {
    if (objc_getClass("VividPage")) return true;
    if (!dlopen("/System/Library/Frameworks/WebKit.framework/WebKit", RTLD_LAZY | RTLD_LOCAL) ||
            !objc_getClass("WKWebView")) return false;
    Class agent = objc_allocateClassPair(objc_getClass("NSObject"), "VividPage", 0);
    Class box = objc_allocateClassPair(objc_getClass("NSView"), "VividPageBox", 0);
    if (!agent || !box) return false;
    static const char *const protocols[] = {"WKNavigationDelegate", "WKUIDelegate",
        "WKScriptMessageHandler", "WKURLSchemeHandler"};
    for (unsigned i = 0; i < 4; ++i) {
        Protocol *p = objc_getProtocol(protocols[i]);
        if (p) class_addProtocol(agent, p);
    }
    const struct { const char *name; void (*run)(void); const char *types; } methods[] = {
        {"webView:decidePolicyForNavigationAction:decisionHandler:", (void (*)(void))decide, "v@:@@@?"},
        {"webView:createWebViewWithConfiguration:forNavigationAction:windowFeatures:",
        (void (*)(void))window, "@@:@@@@"},
        {"webView:didStartProvisionalNavigation:", (void (*)(void))started, "v@:@@"},
        {"webView:didCommitNavigation:", (void (*)(void))committed, "v@:@@"},
        {"webView:didFinishNavigation:", (void (*)(void))finished, "v@:@@"},
        {"webView:didFailNavigation:withError:", (void (*)(void))failed, "v@:@@@"},
        {"webView:didFailProvisionalNavigation:withError:", (void (*)(void))failed, "v@:@@@"},
        {"webViewWebContentProcessDidTerminate:", (void (*)(void))crashed, "v@:@"},
        {"observeValueForKeyPath:ofObject:change:context:", (void (*)(void))observed, "v@:@@@^v"},
        {"userContentController:didReceiveScriptMessage:", (void (*)(void))message, "v@:@@"},
        {"webView:startURLSchemeTask:", (void (*)(void))serve, "v@:@@"},
        {"webView:stopURLSchemeTask:", (void (*)(void))unserve, "v@:@@"},
    };
    bool ok = class_addIvar(agent, "vivid", sizeof(void *), 3, "^v") &&
        class_addIvar(box, "vivid", sizeof(void *), 3, "^v");
    for (size_t i = 0; i < sizeof(methods) / sizeof(*methods); ++i)
        ok &= class_addMethod(agent, SEL(methods[i].name), (IMP)methods[i].run, methods[i].types);
    ok &= class_addMethod(box, SEL("hitTest:"), (IMP)(void (*)(void))hit, "@@:{CGPoint=dd}");
    ok &= class_addMethod(box, SEL("isFlipped"), (IMP)(void (*)(void))yes, "c@:");
    objc_registerClassPair(agent);
    objc_registerClassPair(box);
    return ok;
}

static void load(VividWeb *w) {
    id view = ((MacWeb *)w->native)->view;
    if (w->html) {
        M2(id, view, "loadHTMLString:baseURL:", id, id, vv_objc_string(w->html), nil);
        return;
    }
    id url = M1(id, CLASS("NSURL"), "URLWithString:", id, vv_objc_string(w->url));
    if (!url) { vv_web_news(w, VV_WEB_FAILED, "The address isn't valid"); return; }
    if (M0(BOOL, url, "isFileURL"))
        M2(id, view, "loadFileURL:allowingReadAccessToURL:", id, id, url,
            M0(id, url, "URLByDeletingLastPathComponent"));
    else M1(id, view, "loadRequest:", id, M1(id, CLASS("NSURLRequest"), "requestWithURL:", id, url));
}

static void configure(const VividWeb *w, id configuration, id agent) {
    id controller = M0(id, configuration, "userContentController");
    M2(void, controller, "addScriptMessageHandler:name:", id, id, agent, vv_objc_string("vivid"));
    char *text = vv_web_script(w,
        "window.webkit.messageHandlers.vivid.postMessage.bind(window.webkit.messageHandlers.vivid)");
    if (text) {
        id script = M3(id, M0(id, CLASS("WKUserScript"), "alloc"),
            "initWithSource:injectionTime:forMainFrameOnly:", id, long, BOOL, vv_objc_string(text), 0, YES);
        M1(void, controller, "addUserScript:", id, script);
        vv_objc_release(script);
        free(text);
    }
    if (w->folder)
        M2(void, configuration, "setURLSchemeHandler:forURLScheme:", id, id, agent, vv_objc_string("vivid"));
    if (w->options.forgetful)
        M1(void, configuration, "setWebsiteDataStore:", id,
            M0(id, CLASS("WKWebsiteDataStore"), "nonPersistentDataStore"));
}

static bool start(void *host, VividWeb *w) {
    (void)host;
    MacWeb *m = registered() ? calloc(1, sizeof(*m)) : NULL;
    if (!m) return false;
    id pool = vv_objc_pool(), configuration = NEW("WKWebViewConfiguration");
    m->agent = NEW("VividPage");
    object_setInstanceVariable(m->agent, "vivid", w);
    configure(w, configuration, m->agent);
    m->view = M2(id, M0(id, CLASS("WKWebView"), "alloc"), "initWithFrame:configuration:", CGRect, id,
        CGRectMake(0, 0, 100, 100), configuration);
    m->box = M0(id, M0(id, CLASS("VividPageBox"), "alloc"), "init");
    object_setInstanceVariable(m->box, "vivid", w);
    vv_objc_release(configuration);
    M1(void, m->box, "setWantsLayer:", BOOL, YES);
    M1(void, M0(id, m->box, "layer"), "setMasksToBounds:", BOOL, YES);
    M1(void, m->box, "addSubview:", id, m->view);
    M1(void, m->view, "setNavigationDelegate:", id, m->agent);
    M1(void, m->view, "setUIDelegate:", id, m->agent);
    if (w->options.transparent)
        M2(void, m->view, "setValue:forKey:", id, id, M1(id, CLASS("NSNumber"), "numberWithBool:", BOOL, NO),
            vv_objc_string("drawsBackground"));
    if (w->options.inspect && M1(BOOL, m->view, "respondsToSelector:", SEL, SEL("setInspectable:")))
        M1(void, m->view, "setInspectable:", BOOL, YES);
    static const char *const watched[] = {"title", "URL"};
    for (unsigned i = 0; i < 2; ++i)
        M4(void, m->view, "addObserver:forKeyPath:options:context:", id, id, Ulong, void *, m->agent,
            vv_objc_string(watched[i]), 1, NULL);
    w->native = m;
    load(w);
    vv_objc_drain(pool);
    return true;
}

static void shut(VividWeb *w) {
    MacWeb *m = w->native;
    id pool = vv_objc_pool();
    static const char *const watched[] = {"title", "URL"};
    for (unsigned i = 0; i < 2; ++i)
        M2(void, m->view, "removeObserver:forKeyPath:", id, id, m->agent, vv_objc_string(watched[i]));
    object_setInstanceVariable(m->agent, "vivid", NULL);
    object_setInstanceVariable(m->box, "vivid", NULL);
    M0(void, m->view, "stopLoading");
    M1(void, m->view, "setNavigationDelegate:", id, nil);
    M1(void, m->view, "setUIDelegate:", id, nil);
    id controller = M0(id, M0(id, m->view, "configuration"), "userContentController");
    M1(void, controller, "removeScriptMessageHandlerForName:", id, vv_objc_string("vivid"));
    M0(void, m->box, "removeFromSuperview");
    vv_objc_release(m->view);
    vv_objc_release(m->box);
    vv_objc_release(m->agent);
    vv_objc_drain(pool);
    free(m);
    w->native = NULL;
}

static void shape(MacWeb *m, const VvWebPlace *p) {
    id layer = M0(id, m->box, "layer");
    const VividRect v = p->visible;
    const bool whole = p->count == 1 && p->parts[0].w >= v.w && p->parts[0].h >= v.h;
    M1(void, layer, "setCornerRadius:", CGFloat, p->radius);
    if (whole) { M1(void, layer, "setMask:", id, nil); return; }
    CGMutablePathRef path = CGPathCreateMutable();
    for (unsigned i = 0; i < p->count; ++i) {
        const VividRect r = p->parts[i];
        const bool flipped = M0(BOOL, layer, "contentsAreFlipped") || M0(BOOL, layer, "isGeometryFlipped");
        CGPathAddRect(path, NULL, CGRectMake(r.x - v.x,
            flipped ? r.y - v.y : v.y + v.h - r.y - r.h, r.w, r.h));
    }
    id mask = M0(id, CLASS("CAShapeLayer"), "layer");
    M1(void, mask, "setFrame:", CGRect, CGRectMake(0, 0, v.w, v.h));
    M1(void, mask, "setPath:", CGPathRef, path);
    M1(void, layer, "setMask:", id, mask);
    CGPathRelease(path);
}

static void place(void *host, Vivid *ui, VividWeb *w, const VvWebPlace *p) {
    MacWeb *m = w->native;
    MacWindow *window_ = mac_find(host, ui);
    if (!p || !window_) {
        if (!m->shown) return;
        m->shown = false;
        id first = window_ ? M0(id, window_->window, "firstResponder") : nil;
        if (first && M1(BOOL, first, "isKindOfClass:", id, CLASS("NSView")) &&
            M1(BOOL, first, "isDescendantOf:", id, m->box))
            M1(void, window_->window, "makeFirstResponder:", id, window_->view);
        M1(void, m->box, "setHidden:", BOOL, YES);
        return;
    }
    if (M0(id, m->box, "superview") != window_->view) M1(void, window_->view, "addSubview:", id, m->box);
    if (m->shown && !memcmp(&m->place, p, sizeof(*p))) return;
    m->place = *p;
    M0(void, CLASS("CATransaction"), "begin");
    M1(void, CLASS("CATransaction"), "setDisableActions:", BOOL, YES);
    const VividRect v = p->visible, r = p->rect;
    M1(void, m->box, "setFrame:", CGRect, CGRectMake(v.x, v.y, v.w, v.h));
    M1(void, m->view, "setFrame:", CGRect, CGRectMake(r.x - v.x, r.y - v.y, r.w, r.h));
    shape(m, p);
    if (!m->shown) M1(void, m->box, "setHidden:", BOOL, NO);
    m->shown = true;
    M0(void, CLASS("CATransaction"), "commit");
}

static void run(VividWeb *w, const char *script) {
    id pool = vv_objc_pool();
    M2(void, ((MacWeb *)w->native)->view, "evaluateJavaScript:completionHandler:", id, void *,
        vv_objc_string(script), NULL);
    vv_objc_drain(pool);
}

static void step(VividWeb *w, VvWebStep s) {
    static const char *const names[] = {"goBack", "goForward", "reload", "stopLoading"};
    M0(id, ((MacWeb *)w->native)->view, names[s]);
}

const VvWebHost mac_web = {.open = start, .close = shut, .place = place, .load = load,
    .run = run, .step = step};
#else
typedef int vivid_web_mac_unused;
#endif

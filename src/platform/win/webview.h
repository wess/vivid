#ifndef VIVID_WIN_WEBVIEW_H
#define VIVID_WIN_WEBVIEW_H

#include "host.h"
#include "../../web/web.h"

#include <stddef.h>

#define COM(object, method, ...) ((object)->is->method((object), __VA_ARGS__))
#define COM0(object, method) ((object)->is->method(object))
#define DROP(object) do { if (object) { COM0((object), release); (object) = NULL; } } while (0)
#define AT(type, method, place) \
    _Static_assert(offsetof(struct type##Is, method) == (place) * sizeof(void *), #type " " #method)
#define TYPE(type) typedef struct type { const struct type##Is *is; } type
#define UNKNOWN(type) \
    HRESULT (STDMETHODCALLTYPE *query)(type *, const GUID *, void **); \
    ULONG (STDMETHODCALLTYPE *hold)(type *); \
    ULONG (STDMETHODCALLTYPE *release)(type *)
#define DO(name, ...) HRESULT (STDMETHODCALLTYPE *name)(__VA_ARGS__)
#define SKIP(name, count) void *name[count]

TYPE(WebHandler);
TYPE(WebOptions);
TYPE(WebOptions4);
TYPE(WebScheme);
TYPE(WebEnvironment);
TYPE(WebPrivacy);
TYPE(WebController);
TYPE(WebSettings);
TYPE(WebView);
TYPE(WebStarting);
TYPE(WebCompleted);
TYPE(WebMessage);
TYPE(WebWindow); TYPE(WebRequested); TYPE(WebRequest); TYPE(WebFailure);

struct WebHandlerIs { UNKNOWN(WebHandler); DO(invoke, WebHandler *, void *, void *); };

struct WebOptionsIs {
    UNKNOWN(WebOptions);
    DO(arguments, WebOptions *, WCHAR **); DO(set_arguments, WebOptions *, const WCHAR *);
    DO(language, WebOptions *, WCHAR **); DO(set_language, WebOptions *, const WCHAR *);
    DO(version, WebOptions *, WCHAR **); DO(set_version, WebOptions *, const WCHAR *);
    DO(sign_on, WebOptions *, BOOL *); DO(set_sign_on, WebOptions *, BOOL);
};
struct WebOptions4Is {
    UNKNOWN(WebOptions4);
    DO(schemes, WebOptions4 *, UINT32 *, WebScheme ***);
    DO(set_schemes, WebOptions4 *, UINT32, const WebScheme **);
};
struct WebSchemeIs {
    UNKNOWN(WebScheme);
    DO(name, WebScheme *, WCHAR **);
    DO(secure, WebScheme *, BOOL *); DO(set_secure, WebScheme *, BOOL);
    DO(origins, WebScheme *, UINT32 *, WCHAR ***); DO(set_origins, WebScheme *, UINT32, const WCHAR **);
    DO(host, WebScheme *, BOOL *); DO(set_host, WebScheme *, BOOL);
};

struct WebEnvironmentIs {
    UNKNOWN(WebEnvironment);
    DO(controller, WebEnvironment *, HWND, WebHandler *);
    DO(response, WebEnvironment *, IStream *, int, const WCHAR *, const WCHAR *, IUnknown **);
    SKIP(a, 15);
    DO(privacy, WebEnvironment *, WebPrivacy **);
    DO(controller_with, WebEnvironment *, HWND, WebPrivacy *, WebHandler *);
};
AT(WebEnvironment, controller, 3); AT(WebEnvironment, response, 4); AT(WebEnvironment, privacy, 20);
AT(WebEnvironment, controller_with, 21);

struct WebPrivacyIs { UNKNOWN(WebPrivacy); SKIP(a, 3); DO(set_private, WebPrivacy *, BOOL); };
AT(WebPrivacy, set_private, 6);

typedef struct { BYTE a, r, g, b; } WebColor;
struct WebControllerIs {
    UNKNOWN(WebController);
    SKIP(a, 1); DO(set_visible, WebController *, BOOL);
    SKIP(b, 1); DO(set_bounds, WebController *, RECT);
    SKIP(c, 5); DO(focus, WebController *, int);
    SKIP(d, 10); DO(moved, WebController *);
    DO(close, WebController *); DO(view, WebController *, WebView **);
    SKIP(e, 1); DO(set_color, WebController *, WebColor);
};
AT(WebController, set_visible, 4); AT(WebController, set_bounds, 6); AT(WebController, focus, 12);
AT(WebController, moved, 23);
AT(WebController, close, 24);
AT(WebController, view, 25);
AT(WebController, set_color, 27);

struct WebSettingsIs {
    UNKNOWN(WebSettings);
    SKIP(a, 7); DO(set_status, WebSettings *, BOOL);
    SKIP(b, 1); DO(set_tools, WebSettings *, BOOL);
    SKIP(c, 3); DO(set_objects, WebSettings *, BOOL);
    SKIP(d, 1); DO(set_zoom, WebSettings *, BOOL);
    SKIP(e, 1); DO(set_errors, WebSettings *, BOOL);
};
AT(WebSettings, set_status, 10); AT(WebSettings, set_tools, 12); AT(WebSettings, set_objects, 16);
AT(WebSettings, set_zoom, 18); AT(WebSettings, set_errors, 20);

typedef int64_t WebToken;
struct WebViewIs {
    UNKNOWN(WebView);
    DO(settings, WebView *, WebSettings **); DO(source, WebView *, WCHAR **);
    DO(go, WebView *, const WCHAR *); DO(show, WebView *, const WCHAR *);
    DO(on_starting, WebView *, WebHandler *, WebToken *); SKIP(a, 3);
    DO(on_source, WebView *, WebHandler *, WebToken *); SKIP(b, 1);
    DO(on_history, WebView *, WebHandler *, WebToken *); SKIP(c, 1);
    DO(on_completed, WebView *, WebHandler *, WebToken *); SKIP(d, 1);
    DO(on_frame, WebView *, WebHandler *, WebToken *); SKIP(e, 7);
    DO(on_failure, WebView *, WebHandler *, WebToken *); SKIP(f, 1);
    DO(prepare, WebView *, const WCHAR *, WebHandler *); SKIP(g, 1);
    DO(run, WebView *, const WCHAR *, WebHandler *); SKIP(h, 1);
    DO(reload, WebView *); SKIP(i, 2);
    DO(on_message, WebView *, WebHandler *, WebToken *); SKIP(j, 3);
    DO(can_back, WebView *, BOOL *); DO(can_forward, WebView *, BOOL *);
    DO(back, WebView *); DO(forward, WebView *); SKIP(k, 1);
    DO(stop, WebView *);
    DO(on_window, WebView *, WebHandler *, WebToken *); SKIP(l, 1);
    DO(on_title, WebView *, WebHandler *, WebToken *); SKIP(m, 1);
    DO(title, WebView *, WCHAR **); SKIP(n, 6);
    DO(on_request, WebView *, WebHandler *, WebToken *); SKIP(o, 1);
    DO(filter, WebView *, const WCHAR *, int);
};
AT(WebView, settings, 3);
AT(WebView, source, 4);
AT(WebView, go, 5);
AT(WebView, show, 6);
AT(WebView, on_starting, 7);
AT(WebView, on_source, 11);
AT(WebView, on_history, 13);
AT(WebView, on_completed, 15);
AT(WebView, on_frame, 17);
AT(WebView, on_failure, 25); AT(WebView, prepare, 27); AT(WebView, run, 29); AT(WebView, reload, 31);
AT(WebView, on_message, 34); AT(WebView, can_back, 38); AT(WebView, can_forward, 39); AT(WebView, back, 40);
AT(WebView, forward, 41); AT(WebView, stop, 43); AT(WebView, on_window, 44); AT(WebView, on_title, 46);
AT(WebView, title, 48); AT(WebView, on_request, 55); AT(WebView, filter, 57);

struct WebStartingIs {
    UNKNOWN(WebStarting);
    DO(url, WebStarting *, WCHAR **); SKIP(a, 4);
    DO(set_cancel, WebStarting *, BOOL); DO(id, WebStarting *, UINT64 *);
};
AT(WebStarting, set_cancel, 8); AT(WebStarting, id, 9);
struct WebCompletedIs {
    UNKNOWN(WebCompleted);
    DO(success, WebCompleted *, BOOL *); DO(status, WebCompleted *, int *); DO(id, WebCompleted *, UINT64 *);
    DO(http, WebCompleted *, int *);
};
AT(WebCompleted, success, 3); AT(WebCompleted, status, 4); AT(WebCompleted, id, 5); AT(WebCompleted, http, 6);
struct WebMessageIs { UNKNOWN(WebMessage); DO(source, WebMessage *, WCHAR **); SKIP(a, 1);
    DO(text, WebMessage *, WCHAR **); };
AT(WebMessage, source, 3); AT(WebMessage, text, 5);
struct WebWindowIs { UNKNOWN(WebWindow); DO(url, WebWindow *, WCHAR **); SKIP(a, 2);
    DO(set_handled, WebWindow *, BOOL); };
AT(WebWindow, url, 3); AT(WebWindow, set_handled, 6);
struct WebRequestedIs { UNKNOWN(WebRequested); DO(request, WebRequested *, WebRequest **); SKIP(a, 1);
    DO(answer, WebRequested *, IUnknown *); };
AT(WebRequested, request, 3); AT(WebRequested, answer, 5);
struct WebRequestIs { UNKNOWN(WebRequest); DO(url, WebRequest *, WCHAR **); };
AT(WebRequest, url, 3);
struct WebFailureIs { UNKNOWN(WebFailure); DO(kind, WebFailure *, int *); };
AT(WebFailure, kind, 3);

/* Handlers can outlive what they serve, so both of these count who holds them. */
typedef struct { LONG refs; } WebOwner;

struct WinEngine {
    WebOwner owner;
    WinApp *app; /* NULL once the application has finished. */
    WebEnvironment *environment;
    bool pending;
};

typedef struct {
    WebOwner owner;
    VividWeb *web; /* NULL once the application has freed it. */
    WinApp *app;
    HWND box;
    WebController *controller;
    WebView *view;
    UINT64 navigation;
    VvWebPlace place;
    unsigned dpi;
    WCHAR **scripts;
    unsigned count, capacity;
    bool asked, ready, loaded, broken, shown, visible, keyboard;
} WinPage;

typedef void (*WebAnswer)(void *owner, void *first, void *second);
extern const GUID web_environment_made, web_controller_made;

bool win_engine_start(WinApp *app); /* False without an engine. The answer comes later. */
WebHandler *win_web_handler(WebOwner *owner, const GUID *id, WebAnswer answer);
void win_web_let(WebOwner *owner);

bool win_page_listen(WinPage *page);

void win_page_start(WinPage *page);
void win_page_load(WinPage *page);
void win_page_fail(WinPage *page, const char *why);
void win_page_shut(WinPage *page);
void win_page_place(WinPage *page);

#endif

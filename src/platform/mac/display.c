#if defined(__APPLE__)
#define _DARWIN_C_SOURCE 1
#include "host.h"

#include <dlfcn.h>

static void identify(id screen, char out[40]) {
    CFUUIDRef (*find)(CGDirectDisplayID) = NULL;
    *(void **)&find = dlsym(RTLD_DEFAULT, "CGDisplayCreateUUIDFromDisplayID");
    id number = M1(id, M0(id, screen, "deviceDescription"), "objectForKey:", id,
        vv_objc_string("NSScreenNumber"));
    CFUUIDRef uuid = find && number ? find(M0(unsigned, number, "unsignedIntValue")) : NULL;
    CFStringRef text = uuid ? CFUUIDCreateString(NULL, uuid) : NULL;
    if (!text || !CFStringGetCString(text, out, 40, kCFStringEncodingUTF8)) *out = 0;
    if (text) CFRelease(text);
    if (uuid) CFRelease(uuid);
}

static VividDisplay describe(id screen, bool primary) {
    const char *name = vv_objc_text(M0(id, screen, "localizedName"));
    VividDisplay d = {.bounds = mac_flipped(vv_objc_rect(screen, "frame")),
        .work = mac_flipped(vv_objc_rect(screen, "visibleFrame")),
        .scale = (float)M0(CGFloat, screen, "backingScaleFactor"), .primary = primary};
    snprintf(d.name, sizeof(d.name), "%s", name ? name : "");
    identify(screen, d.id);
    return d;
}

size_t mac_displays(void *data, VividDisplay *out, size_t capacity) {
    (void)data;
    id pool = vv_objc_pool(), screens = M0(id, CLASS("NSScreen"), "screens");
    const Ulong count = screens ? M0(Ulong, screens, "count") : 0;
    for (Ulong i = 0; i < count && i < capacity && out; ++i)
        out[i] = describe(M1(id, screens, "objectAtIndex:", Ulong, i), i == 0);
    vv_objc_drain(pool);
    return count;
}

bool mac_window_display(void *data, const Vivid *ui, VividDisplay *out) {
    const MacWindow *w = mac_find(data, ui);
    id pool = vv_objc_pool(), screens = M0(id, CLASS("NSScreen"), "screens");
    id screen = w && !w->closed ? M0(id, w->window, "screen") : nil;
    if (screen)
        *out = describe(screen, M0(Ulong, screens, "count") &&
            M1(id, screens, "objectAtIndex:", Ulong, 0) == screen);
    vv_objc_drain(pool);
    return screen != nil;
}

bool mac_display_center(id window, const char *name) {
    id screens = name && *name ? M0(id, CLASS("NSScreen"), "screens") : nil;
    for (Ulong i = 0; screens && i < M0(Ulong, screens, "count"); ++i) {
        id screen = M1(id, screens, "objectAtIndex:", Ulong, i);
        char known[40];
        identify(screen, known);
        if (strcmp(known, name)) continue;
        const CGRect room = vv_objc_rect(screen, "visibleFrame"), own = vv_objc_rect(window, "frame");
        M1(void, window, "setFrameOrigin:", CGPoint,
            CGPointMake(round(CGRectGetMidX(room) - own.size.width / 2),
            round(CGRectGetMidY(room) - own.size.height / 2)));
        return true;
    }
    return false;
}
#else
typedef int vivid_display_mac_unused;
#endif

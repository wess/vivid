#if defined(__APPLE__)
#include "host.h"

static void place(MacWindow *w, bool blurred) {
    id content = M0(id, w->window, "contentView");
    if (blurred == (content != w->view)) return;
    const bool focused = M0(id, w->window, "firstResponder") == w->view;
    if (blurred) {
        const CGRect frame = vv_objc_rect(w->view, "frame");
        id effect = M1(id, M0(id, CLASS("NSVisualEffectView"), "alloc"), "initWithFrame:", CGRect, frame);
        if (!effect) return;
        M1(void, effect, "setMaterial:", long, 21);
        M1(void, effect, "setBlendingMode:", long, 0);
        M1(void, effect, "setState:", long, 1);
        M1(void, w->window, "setContentView:", id, effect);
        M1(void, w->view, "setFrame:", CGRect, vv_objc_rect(effect, "bounds"));
        M1(void, effect, "addSubview:", id, w->view);
        vv_objc_release(effect);
    } else {
        M0(void, w->view, "removeFromSuperview");
        M1(void, w->window, "setContentView:", id, w->view);
    }
    if (focused) M1(void, w->window, "makeFirstResponder:", id, w->view);
}

void mac_backdrop(MacWindow *w) {
    const VividApp *a = &w->ui->app;
    const bool opaque = a->backdrop == VV_BACKDROP_OPAQUE;
    place(w, a->backdrop == VV_BACKDROP_BLURRED);
    M1(void, w->surface.layer, "setOpaque:", BOOL, opaque);
    M1(void, w->window, "setOpaque:", BOOL, opaque);
    M1(void, w->window, "setBackgroundColor:", id, !opaque ? M0(id, CLASS("NSColor"), "clearColor") :
       M4(id, CLASS("NSColor"), "colorWithSRGBRed:green:blue:alpha:", CGFloat, CGFloat, CGFloat, CGFloat,
          a->clear.r, a->clear.g, a->clear.b, 1));
}

bool mac_window_backdrop(void *data, Vivid *ui) {
    MacWindow *w = mac_find(data, ui);
    if (!w || w->closed) return false;
    id pool = vv_objc_pool();
    mac_backdrop(w);
    M0(void, w->window, "invalidateShadow");
    vv_objc_drain(pool);
    mac_wake(data);
    return true;
}
#else
typedef int vivid_backdrop_mac_unused;
#endif

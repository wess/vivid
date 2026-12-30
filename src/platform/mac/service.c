#if defined(__APPLE__)
#include "host.h"

#include <ImageIO/ImageIO.h>
#include <dispatch/dispatch.h>
#include <mach-o/dyld.h>

static id pasteboard(void) { return M0(id, CLASS("NSPasteboard"), "generalPasteboard"); }

bool mac_clipboard_set(void *data, const char *text, bool primary) {
    (void)data;
    if (primary) return false;
    id pool = vv_objc_pool(), board = pasteboard();
    M0(long, board, "clearContents");
    const bool ok = M2(BOOL, board, "setString:forType:", id, id, vv_objc_string(text),
                       vv_objc_string("public.utf8-plain-text"));
    vv_objc_drain(pool);
    return ok;
}

bool mac_clipboard_set_secret(void *data, const char *text) {
    if (!mac_clipboard_set(data, text, false)) return false;
    id pool = vv_objc_pool();
    M2(BOOL, pasteboard(), "setString:forType:", id, id, vv_objc_string(""),
        vv_objc_string("org.nspasteboard.ConcealedType"));
    vv_objc_drain(pool);
    return true;
}

char *mac_clipboard(void *data, bool primary) {
    (void)data;
    if (primary) return NULL;
    id pool = vv_objc_pool();
    char *out =
        vv_strdup(vv_objc_text(M1(id, pasteboard(), "stringForType:", id,
        vv_objc_string("public.utf8-plain-text"))));
    vv_objc_drain(pool);
    return out;
}

static void premultiply(uint8_t *to, const uint8_t *from, size_t count) {
    for (; count--; to += 4, from += 4) {
        for (unsigned c = 0; c < 3; ++c) to[c] = (uint8_t)((from[c] * from[3] + 127) / 255);
        to[3] = from[3];
    }
}

static CGImageRef image(unsigned w, unsigned h, const uint8_t *rgba) {
    const size_t bytes = (size_t)w * h * 4;
    uint8_t *pixels = malloc(bytes);
    CFDataRef data = NULL;
    CGImageRef out = NULL;
    if (!pixels) return NULL;
    premultiply(pixels, rgba, (size_t)w * h);
    data = CFDataCreate(NULL, pixels, (CFIndex)bytes);
    free(pixels);
    CGDataProviderRef provider = data ? CGDataProviderCreateWithCFData(data) : NULL;
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    if (provider && space)
        out = CGImageCreate(w, h, 8, 32, (size_t)w * 4, space,
            kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big, provider, NULL, true,
            kCGRenderingIntentDefault);
    CGColorSpaceRelease(space);
    CGDataProviderRelease(provider);
    if (data) CFRelease(data);
    return out;
}

id mac_image(unsigned w, unsigned h, const uint8_t *rgba) {
    CGImageRef source = w && h && w <= 4096 && h <= 4096 ? image(w, h, rgba) : NULL;
    if (!source) return nil;
    id out = M2(id, M0(id, CLASS("NSImage"), "alloc"), "initWithCGImage:size:", CGImageRef, CGSize,
        source, CGSizeMake(w, h));
    CGImageRelease(source);
    return out;
}

bool mac_clipboard_set_image(void *data, unsigned w, unsigned h, const uint8_t *rgba) {
    (void)data;
    CGImageRef source = image(w, h, rgba);
    CFMutableDataRef png = CFDataCreateMutable(NULL, 0);
    CGImageDestinationRef to = source && png ? CGImageDestinationCreateWithData(png,
        CFSTR("public.png"), 1, NULL) : NULL;
    bool ok = false;
    if (to) {
        CGImageDestinationAddImage(to, source, NULL);
        if (CGImageDestinationFinalize(to)) {
            id board = pasteboard();
            M0(long, board, "clearContents");
            ok = M2(BOOL, board, "setData:forType:", CFDataRef, id, png, vv_objc_string("public.png"));
        }
        CFRelease(to);
    }
    if (png) CFRelease(png);
    CGImageRelease(source);
    return ok;
}

uint8_t *mac_clipboard_image(void *data, unsigned *w, unsigned *h) {
    (void)data;
    static const char *const kinds[] = {"public.png", "public.tiff", "public.jpeg", "org.webmproject.webp",
        "com.compuserve.gif", "com.microsoft.bmp"};
    id pool = vv_objc_pool();
    VvDecoded d = {0};
    for (unsigned i = 0; i < sizeof(kinds) / sizeof(*kinds) && !d.rgba; ++i) {
        id bytes = M1(id, pasteboard(), "dataForType:", id, vv_objc_string(kinds[i]));
        if (bytes) vv_decode(M0(const void *, bytes, "bytes"), M0(Ulong, bytes, "length"), 1, &d);
    }
    free(d.delays);
    *w = d.width;
    *h = d.height;
    vv_objc_drain(pool);
    return d.rgba;
}

static id file_url(const char *path) {
    id string = vv_objc_string(path);
    return M1(id, CLASS("NSURL"), "fileURLWithPath:", id, string);
}

bool mac_open(void *data, const char *target, int how) {
    (void)data;
    id pool = vv_objc_pool(), workspace = M0(id, CLASS("NSWorkspace"), "sharedWorkspace");
    id url = how ? file_url(target) : M1(id, CLASS("NSURL"), "URLWithString:", id, vv_objc_string(target));
    bool ok = url != nil;
    if (ok && how == 2)
        M1(void, workspace, "activateFileViewerSelectingURLs:", id,
            M1(id, CLASS("NSArray"), "arrayWithObject:", id, url));
    else if (ok) ok = M1(BOOL, workspace, "openURL:", id, url);
    vv_objc_drain(pool);
    return ok;
}

static Vivid *alive(const MacApp *app, const Vivid *ui) {
    MacWindow *w = mac_find(app, ui);
    return w && !w->closed ? w->ui : NULL;
}

void mac_line(char **list, const char *item) {
    const size_t used = *list ? strlen(*list) : 0, n = item ? strlen(item) : 0;
    char *grown = n && !strchr(item, '\n') ? realloc(*list, used + n + 2) : NULL;
    if (!grown) return;
    if (used) grown[used] = '\n';
    memcpy(grown + used + (used > 0), item, n + 1);
    *list = grown;
}

static void picked(MacApp *app, Vivid *ui, unsigned action, id panel, bool save, long answer) {
    ui = alive(app, ui);
    if (!ui) return;
    char *list = NULL;
    id urls = answer != 1 ? nil : save ? M1(id, CLASS("NSArray"), "arrayWithObject:", id,
        M0(id, panel, "URL")) : M0(id, panel, "URLs");
    for (Ulong i = 0; urls && i < M0(Ulong, urls, "count"); ++i)
        mac_line(&list, M0(const char *, M1(id, urls, "objectAtIndex:", Ulong, i),
            "fileSystemRepresentation"));
    vv_app_event(ui, (VividEvent){.kind = VV_FILES, .action = action, .text = list});
    free(list);
    mac_wake(app);
}

bool mac_pick(void *data, Vivid *ui, const VividPicker *p, unsigned action) {
    MacApp *app = data;
    MacWindow *w = mac_find(app, ui);
    if (!w || w->closed) return false;
    const bool save = p->save;
    id pool = vv_objc_pool();
    id panel = M0(id, CLASS(save ? "NSSavePanel" : "NSOpenPanel"), save ? "savePanel" : "openPanel");
    if (!panel) { vv_objc_drain(pool); return false; }
    if (!save) {
        M1(void, panel, "setCanChooseDirectories:", BOOL, p->folders || p->mixed);
        M1(void, panel, "setCanChooseFiles:", BOOL, !p->folders || p->mixed);
        M1(void, panel, "setAllowsMultipleSelection:", BOOL, p->multiple);
    }
    M1(void, panel, "setCanCreateDirectories:", BOOL, save || p->folders);
    if (p->title) M1(void, panel, "setMessage:", id, vv_objc_string(p->title));
    if (p->button) M1(void, panel, "setPrompt:", id, vv_objc_string(p->button));
    if (p->directory) M1(void, panel, "setDirectoryURL:", id, file_url(p->directory));
    if (save && p->name) M1(void, panel, "setNameFieldStringValue:", id, vv_objc_string(p->name));
    if (p->types && p->types[0] && !p->folders) {
        id types = M0(id, CLASS("NSMutableArray"), "array");
        for (size_t i = 0; p->types[i] && CLASS("UTType"); ++i) {
            id type = M1(id, CLASS("UTType"), "typeWithFilenameExtension:", id, vv_objc_string(p->types[i]));
            if (type) M1(void, types, "addObject:", id, type);
        }
        if (M0(Ulong, types, "count")) M1(void, panel, "setAllowedContentTypes:", id, types);
    }
    M0(id, panel, "retain");
    M2(void, panel, "beginSheetModalForWindow:completionHandler:", id, id, w->window, (id)^(long answer) {
        picked(app, ui, action, panel, save, answer);
        vv_objc_release(panel);
    });
    vv_objc_drain(pool);
    return true;
}

bool mac_prompt(void *data, Vivid *ui, const VividPrompt *p, unsigned action) {
    MacApp *app = data;
    MacWindow *w = mac_find(app, ui);
    if (!w || w->closed) return false;
    id pool = vv_objc_pool(), alert = NEW("NSAlert");
    M1(void, alert, "setMessageText:", id, vv_objc_string(p->title));
    if (p->detail) M1(void, alert, "setInformativeText:", id, vv_objc_string(p->detail));
    M1(void, alert, "setAlertStyle:", Ulong, p->level == VV_CRITICAL ? 2 : p->level == VV_WARNING ? 0 : 1);
    for (size_t i = 0; p->buttons && p->buttons[i] && i < 8; ++i)
        M1(id, alert, "addButtonWithTitle:", id, vv_objc_string(p->buttons[i]));
    M2(void, alert, "beginSheetModalForWindow:completionHandler:", id, id, w->window, (id)^(long answer) {
        Vivid *still = alive(app, ui);
        if (still)
            vv_app_event(still, (VividEvent){.kind = VV_REPLY, .action = action,
                .index = answer >= 1000 ? answer - 1000 : -1});
        vv_objc_release(alert);
        mac_wake(app);
    });
    vv_objc_drain(pool);
    return true;
}

bool mac_recent(void *data, const char *path) {
    (void)data;
    M1(void, M0(id, CLASS("NSDocumentController"), "sharedDocumentController"),
        "noteNewRecentDocumentURL:", id, file_url(path));
    return true;
}

bool mac_dock(void *data, bool visible) {
    (void)data;
    return M1(BOOL, M0(id, CLASS("NSApplication"), "sharedApplication"), "setActivationPolicy:",
        long, visible ? 0 : 1);
}

/* The answer comes on any thread, and perhaps after the application ended. */
bool mac_url_scheme(void *data, Vivid *ui, const char *scheme, unsigned action) {
    MacApp *app = data;
    const char set[] = "setDefaultApplicationAtURL:toOpenURLsWithScheme:completionHandler:";
    id pool = vv_objc_pool(), workspace = M0(id, CLASS("NSWorkspace"), "sharedWorkspace");
    id name = M0(id, M0(id, CLASS("NSBundle"), "mainBundle"), "bundleIdentifier");
    id bundle = name && M1(BOOL, workspace, "respondsToSelector:", SEL, SEL(set)) ? M1(id, workspace,
        "URLForApplicationWithBundleIdentifier:", id, name) : nil;
    if (bundle) M3(void, workspace, set, id, id, id, bundle, vv_objc_string(scheme), (id)^(id error) {
        const bool ok = error == nil;
        dispatch_async(dispatch_get_main_queue(), ^{
            Vivid *still = mac_current() == app ? alive(app, ui) : NULL;
            if (!still) return;
            vv_app_event(still, (VividEvent){.kind = VV_REPLY, .action = action, .index = ok ? 0 : -1});
            mac_wake(app);
        });
    });
    vv_objc_drain(pool);
    return bundle != nil;
}

char *mac_helper(void *data, const char *name) {
    (void)data;
    id pool = vv_objc_pool();
    id url = M1(id, M0(id, CLASS("NSBundle"), "mainBundle"), "URLForAuxiliaryExecutable:",
        id, vv_objc_string(name));
    char *out = url ? vv_strdup(M0(const char *, url, "fileSystemRepresentation")) : NULL;
    vv_objc_drain(pool);
    return out;
}

char *mac_app_path(void *data) {
    (void)data;
    id pool = vv_objc_pool();
    id bundle = M0(id, M0(id, CLASS("NSBundle"), "mainBundle"), "bundlePath");
    const char *path = vv_objc_text(bundle);
    const size_t n = path ? strlen(path) : 0;
    char *out = n > 4 && !strcmp(path + n - 4, ".app") ? vv_strdup(path) : NULL;
    vv_objc_drain(pool);
    if (out) return out;
    uint32_t size = 0;
    _NSGetExecutablePath(NULL, &size);
    out = malloc((size_t)size + 1);
    if (out && _NSGetExecutablePath(out, &size)) { free(out); return NULL; }
    return out;
}
#else
typedef int vivid_service_mac_unused;
#endif

#if defined(__APPLE__)
#include "host.h"
#include "../../capture/capture.h"

#include <dispatch/dispatch.h>
#include <dlfcn.h>

typedef struct { int64_t value; int32_t scale; uint32_t flags; int64_t epoch; } Time;
typedef struct { id stream, output; CGDirectDisplayID display; } MacCapture;

static struct {
    void *(*image)(void *);
    int (*lock)(void *, uint64_t), (*unlock)(void *, uint64_t);
    void *(*base)(void *);
    size_t (*stride)(void *), (*width)(void *), (*height)(void *);
} cv;

static void frame(id self, SEL command, id stream, void *sample, long kind) {
    (void)command; (void)stream;
    void *held = NULL;
    object_getInstanceVariable(self, "vivid", &held);
    VividCapture *c = held;
    void *pixels = c && !kind ? cv.image(sample) : NULL;
    if (!pixels || cv.lock(pixels, 1)) return;
    const VividFrameData data = {.format = VV_PIXELS_BGRA, .width = (unsigned)cv.width(pixels),
        .height = (unsigned)cv.height(pixels), .planes = {cv.base(pixels)},
        .strides = {cv.stride(pixels)}, .opaque = true};
    vv_capture_send(c, &data);
    cv.unlock(pixels, 1);
}

static void ended(id self, SEL command, id stream, id error) {
    (void)command; (void)stream;
    void *held = NULL;
    object_getInstanceVariable(self, "vivid", &held);
    if (held)
        vv_capture_stage(held, VV_CAPTURE_STOPPED,
            error && M0(long, error, "code") != -3817 ? vv_objc_text(M0(id, error, "localizedDescription")) :
            NULL);
}

static void gone(id self, SEL command) {
    void *held = NULL;
    object_getInstanceVariable(self, "vivid", &held);
    if (held) vv_capture_drop(held);
    struct objc_super super = {self, objc_getClass("NSObject")};
    ((void (*)(struct objc_super *, SEL))objc_msgSendSuper)(&super, command);
}

static bool loaded(void) {
    if (objc_getClass("VividScreen")) return true;
    void *media = dlopen("/System/Library/Frameworks/CoreMedia.framework/CoreMedia", RTLD_LAZY | RTLD_LOCAL);
    void *video = dlopen("/System/Library/Frameworks/CoreVideo.framework/CoreVideo", RTLD_LAZY | RTLD_LOCAL);
    if (!dlopen("/System/Library/Frameworks/ScreenCaptureKit.framework/ScreenCaptureKit",
            RTLD_LAZY | RTLD_LOCAL) || !media || !video) return false;
    const struct { void *from; const char *name; void **to; } functions[] = {
        {media, "CMSampleBufferGetImageBuffer", (void **)&cv.image}, {video, "CVPixelBufferLockBaseAddress",
        (void **)&cv.lock}, {video, "CVPixelBufferUnlockBaseAddress", (void **)&cv.unlock},
        {video, "CVPixelBufferGetBaseAddress", (void **)&cv.base}, {video, "CVPixelBufferGetBytesPerRow",
        (void **)&cv.stride}, {video, "CVPixelBufferGetWidth", (void **)&cv.width},
        {video, "CVPixelBufferGetHeight", (void **)&cv.height},
    };
    for (size_t i = 0; i < sizeof(functions) / sizeof(*functions); ++i)
        if (!(*functions[i].to = dlsym(functions[i].from, functions[i].name))) return false;
    Class k = objc_getClass("SCStream") ? objc_allocateClassPair(objc_getClass("NSObject"),
        "VividScreen", 0) : NULL;
    if (!k) return false;
    static const char *const protocols[] = {"SCStreamOutput", "SCStreamDelegate"};
    for (unsigned i = 0; i < 2; ++i) {
        Protocol *p = objc_getProtocol(protocols[i]);
        if (p) class_addProtocol(k, p);
    }
    const bool ok = class_addIvar(k, "vivid", sizeof(void *), 3, "^v") &&
        class_addMethod(k, SEL("stream:didOutputSampleBuffer:ofType:"), (IMP)(void (*)(void))frame,
        "v@:@^vq") && class_addMethod(k, SEL("stream:didStopWithError:"), (IMP)(void (*)(void))ended,
        "v@:@@") && class_addMethod(k, SEL("dealloc"), (IMP)(void (*)(void))gone, "v@:");
    objc_registerClassPair(k);
    return ok;
}

static void fail(VividCapture *c, id error) {
    const bool refused = error && M0(long, error, "code") == -3801;
    const char *why = error ? vv_objc_text(M0(id, error, "localizedDescription")) : NULL;
    vv_capture_stage(c, refused ? VV_CAPTURE_REFUSED : VV_CAPTURE_FAILED, why ? why : "The display is gone");
}

static id settings(const VividCapture *c, CGDirectDisplayID display) {
    CGDisplayModeRef mode = CGDisplayCopyDisplayMode(display);
    size_t w = mode ? CGDisplayModeGetPixelWidth(mode) : CGDisplayPixelsWide(display);
    size_t h = mode ? CGDisplayModeGetPixelHeight(mode) : CGDisplayPixelsHigh(display);
    if (mode) CGDisplayModeRelease(mode);
    const size_t most = c->options.width && c->options.width < w ? c->options.width : w;
    if (most < w) { h = h * most / w; w = most; }
    id s = NEW("SCStreamConfiguration");
    M1(void, s, "setWidth:", size_t, w);
    M1(void, s, "setHeight:", size_t, h ? h : 1);
    M1(void, s, "setPixelFormat:", unsigned, 0x42475241);
    M1(void, s, "setShowsCursor:", BOOL, !c->options.hide_cursor);
    M1(void, s, "setMinimumFrameInterval:", Time, ((Time){1, (int32_t)c->options.rate, 1, 0}));
    return s;
}

/* Runs on a thread of the system, and may come after the application has let go. */
static void begin(VividCapture *c, id content, id error) {
    MacCapture *m = c->native;
    id displays = content ? M0(id, content, "displays") : nil, display = nil;
    for (Ulong i = 0; displays && i < M0(Ulong, displays, "count"); ++i) {
        id one = M1(id, displays, "objectAtIndex:", Ulong, i);
        if (M0(unsigned, one, "displayID") == m->display) display = one;
    }
    if (!display) { fail(c, error); return; }
    id filter = M2(id, M0(id, CLASS("SCContentFilter"), "alloc"), "initWithDisplay:excludingWindows:", id, id,
        display, M0(id, CLASS("NSArray"), "array"));
    id configuration = settings(c, m->display), output = NEW("VividScreen"), why = nil;
    object_setInstanceVariable(output, "vivid", vv_capture_keep(c));
    id stream = M3(id, M0(id, CLASS("SCStream"), "alloc"), "initWithFilter:configuration:delegate:", id, id,
        id, filter, configuration, output);
    vv_objc_release(filter);
    vv_objc_release(configuration);
    dispatch_queue_t queue = dispatch_queue_create("vivid.capture", NULL);
    const bool ok = stream && M4(BOOL, stream, "addStreamOutput:type:sampleHandlerQueue:error:", id, long,
        dispatch_queue_t, id *, output, 0, queue, &why);
    dispatch_release(queue);
    vv_lock(&c->lock);
    const bool wanted = ok && !c->stopped;
    if (wanted) { m->stream = stream; m->output = output; }
    vv_unlock(&c->lock);
    if (!wanted) {
        if (!ok) fail(c, why);
        vv_objc_release(stream);
        vv_objc_release(output);
        return;
    }
    vv_capture_keep(c);
    M1(void, stream, "startCaptureWithCompletionHandler:", void (^)(id), ^(id problem) {
        if (problem) fail(c, problem);
        else vv_capture_stage(c, VV_CAPTURE_RUNNING, NULL);
        vv_capture_drop(c);
    });
}

static bool start(void *host, VividCapture *c) {
    (void)host;
    id screens = M0(id, CLASS("NSScreen"), "screens");
    if (!screens || c->options.display >= M0(Ulong, screens, "count") || !loaded()) return false;
    MacCapture *m = calloc(1, sizeof(*m));
    if (!m) return false;
    id about = M0(id, M1(id, screens, "objectAtIndex:", Ulong, c->options.display), "deviceDescription");
    m->display = M0(unsigned, M1(id, about, "objectForKey:", id, vv_objc_string("NSScreenNumber")),
        "unsignedIntValue");
    c->native = m;
    vv_capture_keep(c);
    M1(void, CLASS("SCShareableContent"), "getShareableContentWithCompletionHandler:", void (^)(id, id),
            ^(id content, id error) {
        id pool = vv_objc_pool();
        vv_lock(&c->lock);
        const bool stopped = c->stopped;
        vv_unlock(&c->lock);
        if (!stopped) begin(c, content, error);
        vv_objc_drain(pool);
        vv_capture_drop(c);
    });
    return true;
}

static void stop(VividCapture *c) {
    MacCapture *m = c->native;
    vv_lock(&c->lock);
    id stream = m->stream, output = m->output;
    m->stream = m->output = nil;
    vv_unlock(&c->lock);
    if (!stream) return;
    M1(void, stream, "stopCaptureWithCompletionHandler:", void (^)(id), ^(id error) {
        (void)error;
        vv_objc_release(stream);
        vv_objc_release(output);
    });
}

const VvCaptureHost mac_capture = {.start = start, .stop = stop};
#else
typedef int vivid_capture_mac_unused;
#endif

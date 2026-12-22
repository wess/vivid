#if defined(__APPLE__)
#include "../internal.h"
#include "../gpu/metal.h"

#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <objc/message.h>
#include <objc/runtime.h>

extern id MTLCreateSystemDefaultDevice(void);

#define SEL(s) sel_registerName(s)
#define M0(R, o, s) ((R (*)(id, SEL))objc_msgSend)((o), SEL(s))
#define M1(R, o, s, T, a) ((R (*)(id, SEL, T))objc_msgSend)((o), SEL(s), (a))
#define M2(R, o, s, T, U, a, b) ((R (*)(id, SEL, T, U))objc_msgSend)((o), SEL(s), (a), (b))
#define M3(R, o, s, T, U, V, a, b, c) \
    ((R (*)(id, SEL, T, U, V))objc_msgSend)((o), SEL(s), (a), (b), (c))
#define M4(R, o, s, T, U, V, W, a, b, c, d) \
    ((R (*)(id, SEL, T, U, V, W))objc_msgSend)((o), SEL(s), (a), (b), (c), (d))
#define CLASS(name) ((id)objc_getClass(name))

typedef unsigned long Ulong;
typedef struct { Ulong x, y, z, w, h, d; } Region;
typedef struct { double r, g, b, a; } Clear;
typedef struct {
    id device, queue, pipeline, texture, layer;
    id buffers[3], submitted[3];
    unsigned index;
    uint64_t revision;
} Metal;

enum {
    MT_BGRA8 = 80, MT_RGBA8 = 70, MT_STORE = 1, MT_CLEAR = 2, MT_TRIANGLE_STRIP = 4,
    MT_ADD = 0, MT_ONE = 1, MT_SOURCE_ALPHA = 4, MT_ONE_MINUS_SOURCE_ALPHA = 5,
    MT_READ = 1, NS_WINDOW_STYLE = 15, NS_BACKING_BUFFERED = 2
};

static CGRect bounds(id view) {
#if defined(__x86_64__)
    CGRect rect;
    ((void (*)(CGRect *, id, SEL))objc_msgSend_stret)(&rect, view, SEL("bounds"));
    return rect;
#else
    return M0(CGRect, view, "bounds");
#endif
}

static id string(const char *s) {
    return M1(id, CLASS("NSString"), "stringWithUTF8String:", const char *, s);
}

static void release(id object) { M0(void, object, "release"); }

static bool wait_frame(id *frame) {
    if (!*frame) return true;
    M0(void, *frame, "waitUntilCompleted");
    const bool ok = M0(Ulong, *frame, "status") == 4;
    if (!ok) {
        const char *message = M0(const char *, M0(id, M0(id, *frame, "error"),
                                      "localizedDescription"), "UTF8String");
        fprintf(stderr, "Metal command buffer: %s\n", message ? message : "incomplete");
    }
    release(*frame);
    *frame = nil;
    return ok;
}

static bool metal_close(Metal *m) {
    bool ok = true;
    for (unsigned i = 0; i < 3; ++i) {
        if (!wait_frame(&m->submitted[i])) ok = false;
        release(m->buffers[i]);
    }
    release(m->texture);
    release(m->pipeline);
    release(m->queue);
    release(m->device);
    return ok;
}

static bool metal_open(Metal *m, id view, unsigned capacity) {
    m->device = MTLCreateSystemDefaultDevice();
    if (!m->device) return false;
    m->queue = M0(id, m->device, "newCommandQueue");
    m->layer = M0(id, CLASS("CAMetalLayer"), "layer");
    M1(void, m->layer, "setDevice:", id, m->device);
    M1(void, m->layer, "setPixelFormat:", Ulong, MT_BGRA8);
    M1(void, m->layer, "setFramebufferOnly:", BOOL, YES);
    M1(void, m->layer, "setDisplaySyncEnabled:", BOOL, YES);
    M1(void, view, "setWantsLayer:", BOOL, YES);
    M1(void, view, "setLayer:", id, m->layer);
    id error = nil;
    id library = M3(id, m->device, "newLibraryWithSource:options:error:", id, id, id *,
                    string(vv_metal_source), nil, &error);
    if (!library) {
        const char *message = M0(const char *, M0(id, error, "localizedDescription"), "UTF8String");
        fprintf(stderr, "Metal shader: %s\n", message ? message : "compilation failed");
        return false;
    }
    id vertex = M1(id, library, "newFunctionWithName:", id, string("vividvertex"));
    id fragment = M1(id, library, "newFunctionWithName:", id, string("vividfragment"));
    id desc = M0(id, M0(id, CLASS("MTLRenderPipelineDescriptor"), "alloc"), "init");
    M1(void, desc, "setVertexFunction:", id, vertex);
    M1(void, desc, "setFragmentFunction:", id, fragment);
    id color = M1(id, M0(id, desc, "colorAttachments"), "objectAtIndexedSubscript:", Ulong, 0);
    M1(void, color, "setPixelFormat:", Ulong, MT_BGRA8);
    M1(void, color, "setBlendingEnabled:", BOOL, YES);
    M1(void, color, "setRgbBlendOperation:", Ulong, MT_ADD);
    M1(void, color, "setAlphaBlendOperation:", Ulong, MT_ADD);
    M1(void, color, "setSourceRGBBlendFactor:", Ulong, MT_SOURCE_ALPHA);
    M1(void, color, "setDestinationRGBBlendFactor:", Ulong, MT_ONE_MINUS_SOURCE_ALPHA);
    M1(void, color, "setSourceAlphaBlendFactor:", Ulong, MT_ONE);
    M1(void, color, "setDestinationAlphaBlendFactor:", Ulong, MT_ONE_MINUS_SOURCE_ALPHA);
    m->pipeline = M2(id, m->device, "newRenderPipelineStateWithDescriptor:error:", id, id *, desc, &error);
    if (!m->pipeline && error) {
        const char *message = M0(const char *, M0(id, error, "localizedDescription"), "UTF8String");
        fprintf(stderr, "Metal pipeline: %s\n", message ? message : "creation failed");
    }
    release(desc); release(fragment); release(vertex); release(library);
    id tex = M4(id, CLASS("MTLTextureDescriptor"),
                "texture2DDescriptorWithPixelFormat:width:height:mipmapped:",
                Ulong, Ulong, Ulong, BOOL, MT_RGBA8, VV_ATLAS, VV_ATLAS, NO);
    M1(void, tex, "setUsage:", Ulong, MT_READ);
    M1(void, tex, "setStorageMode:", Ulong, 0);
    m->texture = M1(id, m->device, "newTextureWithDescriptor:", id, tex);
    for (unsigned i = 0; i < 3; ++i)
        m->buffers[i] = M2(id, m->device, "newBufferWithLength:options:",
                            Ulong, Ulong, capacity * sizeof(VvInstance), 0);
    return m->queue && m->layer && m->pipeline && m->texture &&
           m->buffers[0] && m->buffers[1] && m->buffers[2];
}

static int metal_draw(Metal *m, const Vivid *ui) {
    if (m->revision != ui->atlas_revision) {
        for (unsigned i = 0; i < 3; ++i)
            if (!wait_frame(&m->submitted[i])) return -1;
        unsigned first;
        unsigned rows = vv_atlas_rows(ui, m->revision, &first);
        Region region = {0, first, 0, VV_ATLAS, rows, 1};
        if (rows) M4(void, m->texture, "replaceRegion:mipmapLevel:withBytes:bytesPerRow:",
                     Region, Ulong, const void *, Ulong, region, 0,
                     ui->atlas + first * VV_ATLAS * 4, VV_ATLAS * 4);
        m->revision = ui->atlas_revision;
    }
    const unsigned slot = m->index++ % 3;
    if (!wait_frame(&m->submitted[slot])) return -1;
    id drawable = M0(id, m->layer, "nextDrawable");
    if (!drawable) return 0;
    id buffer = m->buffers[slot];
    memcpy(M0(void *, buffer, "contents"), ui->instances, ui->instance_count * sizeof(VvInstance));
    id pass = M0(id, CLASS("MTLRenderPassDescriptor"), "renderPassDescriptor");
    id target = M1(id, M0(id, pass, "colorAttachments"), "objectAtIndexedSubscript:", Ulong, 0);
    M1(void, target, "setTexture:", id, M0(id, drawable, "texture"));
    M1(void, target, "setLoadAction:", Ulong, MT_CLEAR);
    M1(void, target, "setStoreAction:", Ulong, MT_STORE);
    const Clear clear = {ui->app.clear.r, ui->app.clear.g, ui->app.clear.b, 1};
    M1(void, target, "setClearColor:", Clear, clear);
    id command = M0(id, m->queue, "commandBuffer");
    id encoder = M1(id, command, "renderCommandEncoderWithDescriptor:", id, pass);
    if (!command || !encoder) return -1;
    M1(void, encoder, "setRenderPipelineState:", id, m->pipeline);
    M3(void, encoder, "setVertexBuffer:offset:atIndex:", id, Ulong, Ulong, buffer, 0, 0);
    const float size[2] = {ui->width, ui->height};
    M3(void, encoder, "setVertexBytes:length:atIndex:", const void *, Ulong, Ulong, size, sizeof(size), 1);
    M2(void, encoder, "setFragmentTexture:atIndex:", id, Ulong, m->texture, 0);
    M4(void, encoder, "drawPrimitives:vertexStart:vertexCount:instanceCount:",
       Ulong, Ulong, Ulong, Ulong, MT_TRIANGLE_STRIP, 0, 4, ui->instance_count);
    M0(void, encoder, "endEncoding");
    M1(void, command, "presentDrawable:", id, drawable);
    M0(void, command, "commit");
    m->submitted[slot] = M0(id, command, "retain");
    return 1;
}

static void event(Vivid *ui, id e, id view) {
    const Ulong type = M0(Ulong, e, "type");
    if (type == 10) {
        const unsigned code = M0(unsigned short, e, "keyCode");
        static const VividKeyboardKey keys[127] = {
            [36] = VV_ENTER, [48] = VV_TAB, [49] = VV_SPACE, [51] = VV_BACKSPACE, [53] = VV_ESCAPE,
            [76] = VV_ENTER, [115] = VV_HOME, [117] = VV_DELETE, [119] = VV_END, [123] = VV_LEFT,
            [124] = VV_RIGHT, [125] = VV_DOWN, [126] = VV_UP
        };
        const Ulong flags = M0(Ulong, e, "modifierFlags");
        const unsigned mods = (unsigned)((flags >> 17) & 15);
        if (flags & (1ul << 20)) return;
        bool handled = code < sizeof(keys) / sizeof(*keys) && keys[code] &&
                       vivid_keyboard(ui, keys[code], mods);
        if (!handled && !(flags & (1ul << 18))) {
            const char *s = M0(const char *, M0(id, e, "characters"), "UTF8String");
            if (s && (unsigned char)s[0] >= 32 && (unsigned char)s[0] != 127 &&
                !(code >= 115 && code <= 126)) vivid_text(ui, s);
        }
    } else if ((type >= 1 && type <= 7) || type == 22) {
        CGPoint p = M0(CGPoint, e, "locationInWindow");
        p = M2(CGPoint, view, "convertPoint:fromView:", CGPoint, id, p, nil);
        float y = (float)(bounds(view).size.height - p.y);
        if (type == 22) {
            const CGFloat delta = M0(CGFloat, e, "scrollingDeltaY");
            vivid_wheel(ui, (float)p.x, y, (float)-delta);
        } else if (type == 1 || type == 2 || type == 5 || type == 6)
            vivid_pointer(ui, (float)p.x, y, type == 1 ? 1 : type == 2 ? 0 : -1);
    }
}

const char *vivid_backend(void) { return "Metal"; }

int vv_native(Vivid *ui, unsigned limit) {
    id outer = M0(id, M0(id, CLASS("NSAutoreleasePool"), "alloc"), "init");
    id app = M0(id, CLASS("NSApplication"), "sharedApplication");
    M1(BOOL, app, "setActivationPolicy:", long, 0);
    M0(void, app, "finishLaunching");
    CGRect rect = CGRectMake(0, 0, ui->app.width ? ui->app.width : 1024, ui->app.height ? ui->app.height : 720);
    id window = M4(id, M0(id, CLASS("NSWindow"), "alloc"), "initWithContentRect:styleMask:backing:defer:",
                    CGRect, Ulong, Ulong, BOOL, rect, NS_WINDOW_STYLE, NS_BACKING_BUFFERED, NO);
    M1(void, window, "setReleasedWhenClosed:", BOOL, NO);
    M1(void, window, "setTitle:", id, string(ui->app.title ? ui->app.title : "Vivid"));
    M1(void, window, "setMinSize:", CGSize, CGSizeMake(480, 360));
    M1(void, window, "setAcceptsMouseMovedEvents:", BOOL, YES);
    M0(void, window, "center");
    id view = M0(id, window, "contentView");
    Metal m = {0};
    int result = 0;
    unsigned frames = 0;
    if (!window || !view || !metal_open(&m, view, ui->app.instances)) {
        fputs("Cannot initialize Metal window\n", stderr);
        result = 1;
        goto done;
    }
    M1(void, window, "makeKeyAndOrderFront:", id, nil);
    M1(void, app, "activateIgnoringOtherApps:", BOOL, YES);
    while (M0(BOOL, window, "isVisible") || M0(BOOL, window, "isMiniaturized")) {
        id pool = M0(id, M0(id, CLASS("NSAutoreleasePool"), "alloc"), "init");
        rect = bounds(view);
        const float scale = (float)M0(CGFloat, window, "backingScaleFactor");
        const bool visible = !M0(BOOL, window, "isMiniaturized");
        if (visible && rect.size.width >= 1 && rect.size.height >= 1 &&
            (limit || vivid_changed(ui) || rect.size.width != ui->width ||
             rect.size.height != ui->height || scale != ui->scale)) {
            M1(void, m.layer, "setContentsScale:", CGFloat, scale);
            const CGSize drawable = CGSizeMake(rect.size.width * scale, rect.size.height * scale);
            M1(void, m.layer, "setDrawableSize:", CGSize, drawable);
            vivid_frame(ui, (float)rect.size.width, (float)rect.size.height, scale, vv_now());
            const int drew = metal_draw(&m, ui);
            if (drew < 0) result = 1;
            if (drew == 0) ui->dirty = true;
            if (drew > 0) frames++;
        }
        if (result || (limit && frames >= limit)) { M0(void, pool, "drain"); break; }
        const bool busy = visible && (limit || vivid_changed(ui));
        id date = busy ? M1(id, CLASS("NSDate"), "dateWithTimeIntervalSinceNow:", double, 0.001)
                       : M0(id, CLASS("NSDate"), "distantFuture");
        for (unsigned i = 0; i < 128; ++i) {
            id e = M4(id, app, "nextEventMatchingMask:untilDate:inMode:dequeue:",
                      Ulong, id, id, BOOL, ~0ul, date, (id)kCFRunLoopDefaultMode, YES);
            if (!e) break;
            if (M0(id, e, "window") == window) event(ui, e, view);
            M1(void, app, "sendEvent:", id, e);
            if (M0(Ulong, e, "type") == 10 && M0(unsigned short, e, "keyCode") == 13 &&
                (M0(Ulong, e, "modifierFlags") & (1ul << 20)))
                M0(void, window, "close");
            date = M0(id, CLASS("NSDate"), "distantPast");
        }
        M0(void, app, "updateWindows");
        M0(void, pool, "drain");
    }
done:
    if (!metal_close(&m)) result = 1;
    M0(void, window, "close");
    release(window);
    M0(void, outer, "drain");
    if (limit && !result) {
        if (vivid_stats(ui).overflow) return 1;
        if (frames != limit) return 1;
        fprintf(stderr, "%s submitted %u frames\n", vivid_backend(), frames);
    }
    return result;
}
#else
typedef int vivid_mac_unused;
#endif

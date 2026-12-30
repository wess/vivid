#if defined(__APPLE__)
#include "host.h"
#include "../../gpu/metal.h"

extern id MTLCreateSystemDefaultDevice(void);

typedef struct { Ulong x, y, z, w, h, d; } Region;
typedef struct { double r, g, b, a; } Clear;

enum {
    MT_R8 = 10, MT_RGBA8 = 70, MT_BGRA8 = 80, MT_STORE = 1, MT_CLEAR = 2, MT_TRIANGLE_STRIP = 4,
    MT_ONE = 1, MT_ONE_MINUS_SOURCE_ALPHA = 5, MT_READ = 1
};

static const char *why(id error) {
    const char *text = error ? vv_objc_text(M0(id, error, "localizedDescription")) : NULL;
    return text ? text : "unknown error";
}

static bool wait_frame(id *frame) {
    if (!*frame) return true;
    M0(void, *frame, "waitUntilCompleted");
    const bool ok = M0(Ulong, *frame, "status") == 4;
    if (!ok) fprintf(stderr, "Metal command buffer: %s\n", why(M0(id, *frame, "error")));
    vv_objc_release(*frame);
    *frame = nil;
    return ok;
}

static bool wait_all(MacApp *app) {
    bool ok = true;
    for (unsigned w = 0; w < app->count; ++w)
        for (unsigned i = 0; i < MAC_FRAMES; ++i) ok &= wait_frame(&app->windows[w]->surface.submitted[i]);
    return ok;
}

bool mac_metal_open(MacMetal *m) {
    m->device = MTLCreateSystemDefaultDevice();
    if (!m->device) { fputs("Metal: this Mac has no supported GPU\n", stderr); return false; }
    m->queue = M0(id, m->device, "newCommandQueue");
    id error = nil;
    id library = M3(id, m->device, "newLibraryWithSource:options:error:", id, id, id *,
                    vv_objc_string(vv_metal_source), nil, &error);
    if (!library) { fprintf(stderr, "Metal shader: %s\n", why(error)); return false; }
    id vertex = M1(id, library, "newFunctionWithName:", id, vv_objc_string("vividvertex"));
    id fragment = M1(id, library, "newFunctionWithName:", id, vv_objc_string("vividfragment"));
    id desc = NEW("MTLRenderPipelineDescriptor");
    M1(void, desc, "setVertexFunction:", id, vertex);
    M1(void, desc, "setFragmentFunction:", id, fragment);
    id color = M1(id, M0(id, desc, "colorAttachments"), "objectAtIndexedSubscript:", Ulong, 0);
    M1(void, color, "setPixelFormat:", Ulong, MT_BGRA8);
    M1(void, color, "setBlendingEnabled:", BOOL, YES);
    M1(void, color, "setSourceRGBBlendFactor:", Ulong, MT_ONE);
    M1(void, color, "setDestinationRGBBlendFactor:", Ulong, MT_ONE_MINUS_SOURCE_ALPHA);
    M1(void, color, "setSourceAlphaBlendFactor:", Ulong, MT_ONE);
    M1(void, color, "setDestinationAlphaBlendFactor:", Ulong, MT_ONE_MINUS_SOURCE_ALPHA);
    m->pipeline = M2(id, m->device, "newRenderPipelineStateWithDescriptor:error:", id, id *, desc, &error);
    if (!m->pipeline) fprintf(stderr, "Metal pipeline: %s\n", why(error));
    vv_objc_release(desc);
    vv_objc_release(fragment);
    vv_objc_release(vertex);
    vv_objc_release(library);
    return m->queue && m->pipeline;
}

void mac_metal_close(MacApp *app) {
    MacMetal *m = &app->metal;
    for (unsigned i = 0; i < m->count; ++i) vv_objc_release(m->textures[i].texture);
    free(m->textures);
    vv_objc_release(m->pipeline);
    vv_objc_release(m->queue);
    vv_objc_release(m->device);
    *m = (MacMetal){0};
}

bool mac_surface_open(MacMetal *m, MacSurface *s, bool opaque) {
    s->layer = M0(id, NEW("CAMetalLayer"), "self");
    if (!s->layer) return false;
    M1(void, s->layer, "setDevice:", id, m->device);
    M1(void, s->layer, "setPixelFormat:", Ulong, MT_BGRA8);
    M1(void, s->layer, "setFramebufferOnly:", BOOL, YES);
    M1(void, s->layer, "setDisplaySyncEnabled:", BOOL, YES);
    M1(void, s->layer, "setAllowsNextDrawableTimeout:", BOOL, YES);
    M1(void, s->layer, "setOpaque:", BOOL, opaque);
    M1(void, s->layer, "setContentsGravity:", id, vv_objc_string("topLeft"));
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    M1(void, s->layer, "setColorspace:", CGColorSpaceRef, space);
    CGColorSpaceRelease(space);
    return true;
}

bool mac_surface_close(MacSurface *s) {
    bool ok = true;
    for (unsigned i = 0; i < MAC_FRAMES; ++i) {
        ok &= wait_frame(&s->submitted[i]);
        vv_objc_release(s->buffers[i]);
    }
    vv_objc_release(s->layer);
    *s = (MacSurface){0};
    return ok;
}

/* An eGPU can be unplugged, and a driver can reset. */
bool mac_metal_recover(MacApp *app) {
    enum { MOST = 8 };
    app->losses++;
    app->retry = vv_now() + 0.05 * (double)(1u << app->losses);
    for (unsigned i = 0; i < app->count; ++i) {
        MacSurface *s = &app->windows[i]->surface;
        for (unsigned k = 0; k < MAC_FRAMES; ++k) {
            wait_frame(&s->submitted[k]);
            vv_objc_release(s->buffers[k]);
            s->buffers[k] = nil;
            s->sizes[k] = 0;
        }
    }
    mac_metal_close(app);
    if (app->losses < MOST && !mac_metal_open(&app->metal)) mac_metal_close(app);
    for (unsigned i = 0; i < app->count && app->metal.device; ++i)
        if (app->windows[i]->surface.layer)
            M1(void, app->windows[i]->surface.layer, "setDevice:", id, app->metal.device);
    vv_images_lost(app->hub);
    vv_dirty_all(app->hub);
    if (app->losses < MOST) return true;
    fputs("Metal: the GPU doesn't come back\n", stderr);
    app->result = 1;
    mac_quit(app);
    mac_stop(app);
    return false;
}

void mac_surface_shrink(MacWindow *w) {
    MacSurface *s = &w->surface;
    /* A covered window keeps its picture, because the system can show it at any moment. */
    if (w->shrunk || w->closed || !w->drawn ||
            (M0(BOOL, w->window, "isVisible") && !M0(BOOL, w->window, "isMiniaturized"))) return;
    w->shrunk = true;
    for (unsigned i = 0; i < MAC_FRAMES; ++i) {
        wait_frame(&s->submitted[i]);
        vv_objc_release(s->buffers[i]);
        s->buffers[i] = nil;
        s->sizes[i] = 0;
    }
    M1(void, s->layer, "setDrawableSize:", CGSize, CGSizeMake(1, 1));
    w->ui->dirty = true;
}

static bool upload(MacApp *app, unsigned slot) {
    MacMetal *m = &app->metal;
    const VvTexture *source = &app->hub->textures[slot];
    MacTexture *t = &m->textures[slot];
    if (!source->width) {
        vv_objc_release(t->texture);
        *t = (MacTexture){0};
        return true;
    }
    if (!source->pixels || (t->version == source->version && t->revision == source->revision)) return true;
    if (t->version != source->version || !t->texture) {
        id desc = M4(id, CLASS("MTLTextureDescriptor"),
            "texture2DDescriptorWithPixelFormat:width:height:mipmapped:", Ulong, Ulong, Ulong, BOOL,
            source->channels == 1 ? MT_R8 : MT_RGBA8, source->width, source->height, NO);
        M1(void, desc, "setUsage:", Ulong, MT_READ);
        id texture = M1(id, m->device, "newTextureWithDescriptor:", id, desc);
        vv_objc_release(t->texture);
        *t = (MacTexture){texture, source->version, texture ? 0 : source->revision};
        /* Without memory for an image its place stays empty, which beats losing the window. */
        if (!texture) return slot != VV_MASKS;
    } else if (slot >= VV_FIRST_IMAGE && !wait_all(app)) {
        return false;
    }
    unsigned first;
    const unsigned rows = vv_texture_rows(source, t->revision, &first);
    const size_t stride = (size_t)source->width * source->channels;
    if (rows) M4(void, t->texture, "replaceRegion:mipmapLevel:withBytes:bytesPerRow:", Region, Ulong,
                 const void *, Ulong, ((Region){0, first, 0, source->width, rows, 1}), 0,
                 source->pixels + first * stride, stride);
    t->revision = source->revision;
    vv_texture_sent(app->hub, slot);
    return true;
}

static bool upload_all(MacApp *app) {
    MacMetal *m = &app->metal;
    const VvHub *hub = app->hub;
    const unsigned before = m->capacity;
    if (!vv_reserve((void **)&m->textures, &m->capacity, hub->texture_count, sizeof(*m->textures), 65536))
        return false;
    if (m->capacity > before) memset(m->textures + before, 0, (m->capacity - before) * sizeof(*m->textures));
    m->count = hub->texture_count;
    /* A reset atlas writes over glyphs that earlier frames may still read. */
    if (m->generation != hub->generation && !wait_all(app)) return false;
    m->generation = hub->generation;
    for (unsigned i = 0; i < m->count; ++i) if (!upload(app, i)) return false;
    return true;
}

static bool fill(MacMetal *m, MacSurface *s, unsigned slot, const Vivid *ui) {
    const size_t bytes = ui->instance_count * sizeof(VvInstance);
    if (!s->buffers[slot] || bytes > s->sizes[slot] || bytes * 8 < s->sizes[slot]) {
        size_t size = 64 * 1024;
        while (size < bytes) size *= 2;
        if (size != s->sizes[slot]) {
            vv_objc_release(s->buffers[slot]);
            s->buffers[slot] = M2(id, m->device, "newBufferWithLength:options:", Ulong, Ulong, size, 0);
            s->sizes[slot] = s->buffers[slot] ? size : 0;
        }
    }
    if (!s->buffers[slot]) return false;
    if (bytes) memcpy(M0(void *, s->buffers[slot], "contents"), ui->instances, bytes);
    return true;
}

static void encode(MacMetal *m, id encoder, id buffer, const Vivid *ui) {
    M1(void, encoder, "setRenderPipelineState:", id, m->pipeline);
    M3(void, encoder, "setVertexBuffer:offset:atIndex:", id, Ulong, Ulong, buffer, 0, 0);
    const float size[2] = {ui->width, ui->height};
    M3(void, encoder, "setVertexBytes:length:atIndex:", const void *, Ulong, Ulong, size, sizeof(size), 1);
    M2(void, encoder, "setFragmentTexture:atIndex:", id, Ulong, m->textures[VV_MASKS].texture, 0);
    for (unsigned i = 0; i < ui->batch_count; ++i) {
        const VvBatch b = ui->batches[i];
        const unsigned slot = b.texture && b.texture < m->count &&
            m->textures[b.texture].texture ? b.texture : VV_MASKS;
        M2(void, encoder, "setFragmentTexture:atIndex:", id, Ulong, m->textures[slot].texture, 1);
        ((void (*)(id, SEL, Ulong, Ulong, Ulong, Ulong, Ulong))objc_msgSend)(encoder,
            SEL("drawPrimitives:vertexStart:vertexCount:instanceCount:baseInstance:"),
            MT_TRIANGLE_STRIP, 0, 4, b.count, b.first);
    }
}

int mac_metal_draw(MacApp *app, MacWindow *w, bool resizing) {
    MacMetal *m = &app->metal;
    MacSurface *s = &w->surface;
    const Vivid *ui = w->ui;
    if (!upload_all(app)) return -1;
    const unsigned slot = s->index % MAC_FRAMES;
    if (!wait_frame(&s->submitted[slot])) return -1;
    M1(void, s->layer, "setPresentsWithTransaction:", BOOL, resizing);
    id drawable = M0(id, s->layer, "nextDrawable");
    if (!drawable) return 0;
    if (!fill(m, s, slot, ui)) return -1;
    s->index++;
    id pass = M0(id, CLASS("MTLRenderPassDescriptor"), "renderPassDescriptor");
    id target = M1(id, M0(id, pass, "colorAttachments"), "objectAtIndexedSubscript:", Ulong, 0);
    const float a = ui->app.backdrop == VV_BACKDROP_OPAQUE ? 1 : ui->app.clear.a;
    M1(void, target, "setTexture:", id, M0(id, drawable, "texture"));
    M1(void, target, "setLoadAction:", Ulong, MT_CLEAR);
    M1(void, target, "setStoreAction:", Ulong, MT_STORE);
    M1(void, target, "setClearColor:", Clear,
        ((Clear){ui->app.clear.r * a, ui->app.clear.g * a, ui->app.clear.b * a, a}));
    id command = M0(id, m->queue, "commandBuffer");
    id encoder = command ? M1(id, command, "renderCommandEncoderWithDescriptor:", id, pass) : nil;
    if (!encoder) return -1;
    encode(m, encoder, s->buffers[slot], ui);
    M0(void, encoder, "endEncoding");
    if (!resizing) M1(void, command, "presentDrawable:", id, drawable);
    M0(void, command, "commit");
    if (resizing) {
        M0(void, command, "waitUntilScheduled");
        M0(void, drawable, "present");
    }
    s->submitted[slot] = M0(id, command, "retain");
    return 1;
}
#else
typedef int vivid_metal_unused;
#endif

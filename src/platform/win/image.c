#if defined(_WIN32)
#include "base.h"

#include <objbase.h>
#include <propidl.h>
#include <wincodec.h>

typedef struct { unsigned x, y, w, h, disposal; float delay; } Part;

static unsigned number(IWICMetadataQueryReader *from, const WCHAR *name) {
    PROPVARIANT v;
    unsigned out = 0;
    PropVariantInit(&v);
    if (from && SUCCEEDED(IWICMetadataQueryReader_GetMetadataByName(from, name, &v)))
        out = v.vt == VT_UI1 ? v.bVal : v.vt == VT_UI2 ? v.uiVal : v.vt == VT_UI4 ? v.ulVal : 0;
    PropVariantClear(&v);
    return out;
}

static bool copy(IWICImagingFactory *factory, IWICBitmapSource *source, unsigned w,
                 unsigned h, uint8_t *out) {
    IWICFormatConverter *converter = NULL;
    HRESULT hr = IWICImagingFactory_CreateFormatConverter(factory, &converter);
    if (SUCCEEDED(hr))
        hr = IWICFormatConverter_Initialize(converter, source, &GUID_WICPixelFormat32bppBGRA,
            WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom);
    if (SUCCEEDED(hr)) hr = IWICFormatConverter_CopyPixels(converter, NULL, w * 4, w * h * 4, out);
    RELEASE(IWICFormatConverter, converter);
    for (size_t i = 0; SUCCEEDED(hr) && i < (size_t)w * h; ++i) {
        const uint8_t blue = out[i * 4];
        out[i * 4] = out[i * 4 + 2];
        out[i * 4 + 2] = blue;
    }
    return SUCCEEDED(hr);
}

static IWICBitmapSource *managed(IWICImagingFactory *factory, IWICBitmapFrameDecode *frame) {
    IWICColorContext *own = NULL, *srgb = NULL;
    IWICColorTransform *out = NULL;
    WICColorContextType kind = WICColorContextUninitialized;
    UINT count = 0;
    const bool ok = SUCCEEDED(IWICImagingFactory_CreateColorContext(factory, &own)) &&
        SUCCEEDED(IWICImagingFactory_CreateColorContext(factory, &srgb)) &&
        SUCCEEDED(IWICBitmapFrameDecode_GetColorContexts(frame, 1, &own, &count)) && count &&
        SUCCEEDED(IWICColorContext_GetType(own, &kind)) && kind == WICColorContextProfile &&
        SUCCEEDED(IWICColorContext_InitializeFromExifColorSpace(srgb, 1)) &&
        SUCCEEDED(IWICImagingFactory_CreateColorTransformer(factory, &out)) &&
        SUCCEEDED(IWICColorTransform_Initialize(out, (IWICBitmapSource *)frame, own, srgb,
        &GUID_WICPixelFormat32bppBGRA));
    if (!ok) RELEASE(IWICColorTransform, out);
    RELEASE(IWICColorContext, own);
    RELEASE(IWICColorContext, srgb);
    return (IWICBitmapSource *)out;
}

static bool read(IWICImagingFactory *factory, IWICBitmapFrameDecode *frame, unsigned w,
                 unsigned h, uint8_t *out) {
    IWICBitmapSource *better = managed(factory, frame);
    const bool done = better && copy(factory, better, w, h, out);
    RELEASE(IWICBitmapSource, better);
    return done || copy(factory, (IWICBitmapSource *)frame, w, h, out);
}

static Part describe(IWICBitmapFrameDecode *frame) {
    Part p = {0};
    IWICMetadataQueryReader *info = NULL;
    IWICBitmapFrameDecode_GetSize(frame, &p.w, &p.h);
    if (SUCCEEDED(IWICBitmapFrameDecode_GetMetadataQueryReader(frame, &info))) {
        p.x = number(info, L"/imgdesc/Left");
        p.y = number(info, L"/imgdesc/Top");
        p.disposal = number(info, L"/grctlext/Disposal");
        p.delay = (float)number(info, L"/grctlext/Delay") / 100;
        RELEASE(IWICMetadataQueryReader, info);
    }
    if (p.delay < 0.02f) p.delay = 0.1f; /* Browsers slow very short delays too. */
    return p;
}

static void place(uint8_t *canvas, unsigned width, unsigned height, const uint8_t *from, Part p, bool erase) {
    for (unsigned y = 0; y < p.h && p.y + y < height; ++y)
        for (unsigned x = 0; x < p.w && p.x + x < width; ++x) {
            uint8_t *to = canvas + ((size_t)(p.y + y) * width + p.x + x) * 4;
            const uint8_t *pixel = from + ((size_t)y * p.w + x) * 4;
            if (erase) memset(to, 0, 4);
            else if (pixel[3]) memcpy(to, pixel, 4);
        }
}

static bool usable(unsigned w, unsigned h) { return w && h && w <= VV_IMAGE_SIDE && h <= VV_IMAGE_SIDE; }

static bool reserve(VvDecoded *out, unsigned w, unsigned h, unsigned *frames) {
    enum { BUDGET = 512 * 1024 * 1024 };
    if (!usable(w, h)) return false;
    const size_t most = BUDGET / ((size_t)w * h * 4);
    if (*frames > most) *frames = (unsigned)most;
    out->width = w;
    out->height = h;
    out->rgba = *frames ? calloc(*frames, (size_t)w * h * 4) : NULL;
    out->delays = calloc((size_t)*frames + 1, sizeof(float));
    return out->rgba && out->delays;
}

static void animate(IWICImagingFactory *factory, IWICBitmapDecoder *decoder,
                    unsigned frames, VvDecoded *out) {
    IWICMetadataQueryReader *info = NULL;
    unsigned w = 0, h = 0;
    if (SUCCEEDED(IWICBitmapDecoder_GetMetadataQueryReader(decoder, &info))) {
        w = number(info, L"/logscrdesc/Width");
        h = number(info, L"/logscrdesc/Height");
        RELEASE(IWICMetadataQueryReader, info);
    }
    uint8_t *part = NULL;
    for (unsigned i = 0; i < frames; ++i) {
        IWICBitmapFrameDecode *frame = NULL;
        if (FAILED(IWICBitmapDecoder_GetFrame(decoder, i, &frame))) break;
        const Part p = describe(frame);
        bool ok = usable(p.w, p.h) && (i || reserve(out, w ? w : p.w, h ? h : p.h, &frames));
        uint8_t *grown = ok ? realloc(part, (size_t)p.w * p.h * 4) : NULL;
        if (grown) part = grown;
        ok = grown && copy(factory, (IWICBitmapSource *)frame, p.w, p.h, part);
        RELEASE(IWICBitmapFrameDecode, frame);
        if (!ok) break;
        const size_t size = (size_t)out->width * out->height * 4;
        uint8_t *now = out->rgba + i * size, *next = i + 1 < frames ? now + size : NULL;
        if (next && p.disposal == 3) memcpy(next, now, size);
        place(now, out->width, out->height, part, p, false);
        if (next && p.disposal != 3) memcpy(next, now, size);
        if (next && p.disposal == 2) place(next, out->width, out->height, part, p, true);
        out->delays[i] = p.delay;
        out->frames++;
    }
    free(part);
    if (out->frames == 1) out->delays[0] = 0;
}

static unsigned largest(IWICBitmapDecoder *decoder, unsigned count) {
    unsigned best = 0;
    uint64_t area = 0;
    for (unsigned i = 0; i < count && i < 64; ++i) {
        IWICBitmapFrameDecode *frame = NULL;
        UINT w = 0, h = 0;
        if (FAILED(IWICBitmapDecoder_GetFrame(decoder, i, &frame))) continue;
        IWICBitmapFrameDecode_GetSize(frame, &w, &h);
        IWICBitmapFrameDecode_Release(frame);
        if ((uint64_t)w * h > area) { area = (uint64_t)w * h; best = i; }
    }
    return best;
}

static void still(IWICImagingFactory *factory, IWICBitmapDecoder *decoder, unsigned index, VvDecoded *out) {
    IWICBitmapFrameDecode *frame = NULL;
    UINT w = 0, h = 0;
    unsigned one = 1;
    if (FAILED(IWICBitmapDecoder_GetFrame(decoder, index, &frame))) return;
    if (SUCCEEDED(IWICBitmapFrameDecode_GetSize(frame, &w, &h)) && reserve(out, w, h, &one) &&
        read(factory, frame, w, h, out->rgba)) out->frames = 1;
    /* HEIF has its own place for the direction. */
    IWICMetadataQueryReader *info = NULL;
    if (SUCCEEDED(IWICBitmapFrameDecode_GetMetadataQueryReader(frame, &info)))
        out->turn = number(info, L"/heifProps/Orientation");
    RELEASE(IWICMetadataQueryReader, info);
    IWICBitmapFrameDecode_Release(frame);
}

bool vv_decode(const void *data, size_t bytes, unsigned max_frames, VvDecoded *out) {
    *out = (VvDecoded){0};
    if (!data || !bytes || bytes > UINT32_MAX || !max_frames) return false;
    const HRESULT com = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    IWICImagingFactory *factory = NULL;
    IWICStream *stream = NULL;
    IWICBitmapDecoder *decoder = NULL;
    HRESULT hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
        &IID_IWICImagingFactory, (void **)&factory);
    if (SUCCEEDED(hr)) hr = IWICImagingFactory_CreateStream(factory, &stream);
    if (SUCCEEDED(hr)) hr = IWICStream_InitializeFromMemory(stream, (BYTE *)(uintptr_t)data, (DWORD)bytes);
    if (SUCCEEDED(hr))
        hr = IWICImagingFactory_CreateDecoderFromStream(factory, (IStream *)stream, NULL,
            WICDecodeMetadataCacheOnDemand, &decoder);
    GUID kind;
    UINT count = 0;
    if (SUCCEEDED(hr) && SUCCEEDED(IWICBitmapDecoder_GetFrameCount(decoder, &count)) && count &&
        SUCCEEDED(IWICBitmapDecoder_GetContainerFormat(decoder, &kind))) {
        if (IsEqualGUID(&kind, &GUID_ContainerFormatGif))
            animate(factory, decoder, count < max_frames ? count : max_frames, out);
        else
            still(factory, decoder, IsEqualGUID(&kind, &GUID_ContainerFormatIco) ? largest(decoder, count) :
                0, out);
    }
    RELEASE(IWICBitmapDecoder, decoder);
    RELEASE(IWICStream, stream);
    RELEASE(IWICImagingFactory, factory);
    if (SUCCEEDED(com)) CoUninitialize();
    if (out->frames) return true;
    free(out->rgba);
    free(out->delays);
    *out = (VvDecoded){0};
    return false;
}
#else
typedef int vivid_image_win_unused;
#endif

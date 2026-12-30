#if defined(_WIN32)
#include "host.h"

#include <objbase.h>
#include <wincodec.h>

static bool write(IWICImagingFactory *factory, IStream *to, unsigned w, unsigned h, const uint8_t *bgra) {
    IWICBitmapEncoder *encoder = NULL;
    IWICBitmapFrameEncode *frame = NULL;
    WICPixelFormatGUID format = GUID_WICPixelFormat32bppBGRA;
    HRESULT hr = IWICImagingFactory_CreateEncoder(factory, &GUID_ContainerFormatPng, NULL, &encoder);
    if (SUCCEEDED(hr)) hr = IWICBitmapEncoder_Initialize(encoder, to, WICBitmapEncoderNoCache);
    if (SUCCEEDED(hr)) hr = IWICBitmapEncoder_CreateNewFrame(encoder, &frame, NULL);
    if (SUCCEEDED(hr)) hr = IWICBitmapFrameEncode_Initialize(frame, NULL);
    if (SUCCEEDED(hr)) hr = IWICBitmapFrameEncode_SetSize(frame, w, h);
    if (SUCCEEDED(hr)) hr = IWICBitmapFrameEncode_SetPixelFormat(frame, &format);
    if (SUCCEEDED(hr) && !IsEqualGUID(&format, &GUID_WICPixelFormat32bppBGRA)) hr = E_FAIL;
    if (SUCCEEDED(hr))
        hr = IWICBitmapFrameEncode_WritePixels(frame, h, w * 4, w * h * 4, (BYTE *)(uintptr_t)bgra);
    if (SUCCEEDED(hr)) hr = IWICBitmapFrameEncode_Commit(frame);
    if (SUCCEEDED(hr)) hr = IWICBitmapEncoder_Commit(encoder);
    RELEASE(IWICBitmapFrameEncode, frame);
    RELEASE(IWICBitmapEncoder, encoder);
    return SUCCEEDED(hr);
}

/* Browsers and editors take the transparency from this one. */
static bool put_png(unsigned w, unsigned h, const uint8_t *bgra) {
    IWICImagingFactory *factory = NULL;
    IStream *stream = NULL;
    HGLOBAL memory = NULL;
    STATSTG size = {0};
    bool ok = false;
    if (SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER,
            &IID_IWICImagingFactory, (void **)&factory)) &&
            SUCCEEDED(CreateStreamOnHGlobal(NULL, TRUE, &stream)) && write(factory, stream, w, h, bgra) &&
            SUCCEEDED(IStream_Stat(stream, &size, STATFLAG_NONAME)) &&
            SUCCEEDED(GetHGlobalFromStream(stream, &memory))) {
        const void *bytes = GlobalLock(memory);
        ok = bytes && win_clipboard_put(RegisterClipboardFormatW(L"PNG"), bytes,
            (size_t)size.cbSize.QuadPart);
        if (bytes) GlobalUnlock(memory);
    }
    RELEASE(IStream, stream);
    RELEASE(IWICImagingFactory, factory);
    return ok;
}

bool win_clipboard_set_image(void *data, unsigned w, unsigned h, const uint8_t *rgba) {
    const size_t bytes = (size_t)w * h * 4;
    uint8_t *all = bytes <= INT_MAX ? malloc(sizeof(BITMAPV5HEADER) + bytes) : NULL;
    if (!all) return false;
    const BITMAPV5HEADER head = {.bV5Size = sizeof(head), .bV5Width = (LONG)w, .bV5Height = (LONG)h,
        .bV5Planes = 1, .bV5BitCount = 32, .bV5Compression = BI_BITFIELDS, .bV5SizeImage = (DWORD)bytes,
        .bV5RedMask = 0xff0000, .bV5GreenMask = 0xff00, .bV5BlueMask = 0xff, .bV5AlphaMask = 0xff000000,
        .bV5CSType = LCS_sRGB, .bV5Intent = LCS_GM_IMAGES};
    uint8_t *pixels = all + sizeof(head);
    for (size_t i = 0; i < bytes; i += 4) {
        pixels[i] = rgba[i + 2];
        pixels[i + 1] = rgba[i + 1];
        pixels[i + 2] = rgba[i];
        pixels[i + 3] = rgba[i + 3];
    }
    bool ok = false;
    if (win_clipboard_open(data)) {
        if (EmptyClipboard()) {
            ok = put_png(w, h, pixels);
            const size_t stride = (size_t)w * 4;
            for (unsigned y = 0; y < h / 2; ++y)
                for (size_t x = 0; x < stride; ++x) {
                    uint8_t *a = pixels + y * stride + x, *b = pixels + (h - 1 - y) * stride + x, keep = *a;
                    *a = *b;
                    *b = keep;
                }
            memcpy(all, &head, sizeof(head));
            ok |= win_clipboard_put(CF_DIBV5, all, sizeof(head) + bytes);
        }
        CloseClipboard();
    }
    free(all);
    return ok;
}

size_t win_bitmap_start(const uint8_t *dib, size_t bytes) {
    BITMAPINFOHEADER head;
    if (bytes < sizeof(head) || bytes > INT_MAX) return 0;
    memcpy(&head, dib, sizeof(head));
    const size_t colors = head.biBitCount > 8 ? head.biClrUsed : head.biClrUsed ? head.biClrUsed :
        (size_t)1 << head.biBitCount;
    const size_t masks = head.biSize == sizeof(head) && head.biCompression == BI_BITFIELDS ? 12 : 0;
    if (colors > 256 || head.biSize < sizeof(head) || (size_t)head.biSize + masks + colors * 4 > bytes)
        return 0;
    return head.biSize + masks + colors * 4;
}

uint8_t *win_bitmap_file(const uint8_t *dib, size_t bytes) {
    const size_t start = win_bitmap_start(dib, bytes);
    if (!start) return NULL;
    const BITMAPFILEHEADER lead = {.bfType = 0x4d42, .bfSize = (DWORD)(sizeof(lead) + bytes),
        .bfOffBits = (DWORD)(sizeof(lead) + start)};
    uint8_t *out = malloc(sizeof(lead) + bytes);
    if (!out) return NULL;
    memcpy(out, &lead, sizeof(lead));
    memcpy(out + sizeof(lead), dib, bytes);
    return out;
}

uint8_t *win_clipboard_image(void *data, unsigned *w, unsigned *h) {
    const UINT formats[] = {RegisterClipboardFormatW(L"PNG"), CF_DIB};
    VvDecoded d = {0};
    if (!win_clipboard_open(data)) return NULL;
    for (unsigned i = 0; i < 2 && !d.rgba; ++i) {
        const HGLOBAL memory = formats[i] &&
            IsClipboardFormatAvailable(formats[i]) ? GetClipboardData(formats[i]) : NULL;
        const uint8_t *bytes = memory ? GlobalLock(memory) : NULL;
        if (!bytes) continue;
        const size_t n = GlobalSize(memory);
        uint8_t *bitmap = i ? win_bitmap_file(bytes, n) : NULL;
        if (i ? bitmap != NULL : true)
            vv_decode(i ? bitmap : bytes, i ? n + sizeof(BITMAPFILEHEADER) : n, 1, &d);
        free(bitmap);
        GlobalUnlock(memory);
    }
    CloseClipboard();
    free(d.delays);
    *w = d.width;
    *h = d.height;
    return d.rgba;
}
#else
typedef int vivid_picture_unused;
#endif

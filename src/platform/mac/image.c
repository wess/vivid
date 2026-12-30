#if defined(__APPLE__)
#include "../../internal.h"

#include <ImageIO/ImageIO.h>

static float delay(CGImageSourceRef source, size_t frame) {
    double seconds = 0;
    CFDictionaryRef all = CGImageSourceCopyPropertiesAtIndex(source, frame, NULL);
    const CFStringRef groups[][3] = {
        {kCGImagePropertyGIFDictionary, kCGImagePropertyGIFUnclampedDelayTime, kCGImagePropertyGIFDelayTime},
        {kCGImagePropertyPNGDictionary, kCGImagePropertyAPNGUnclampedDelayTime,
        kCGImagePropertyAPNGDelayTime}, {kCGImagePropertyWebPDictionary,
        kCGImagePropertyWebPUnclampedDelayTime, kCGImagePropertyWebPDelayTime},
    };
    for (unsigned i = 0; all && i < 3 && seconds <= 0; ++i) {
        CFDictionaryRef group = CFDictionaryGetValue(all, groups[i][0]);
        for (unsigned k = 1; group && k < 3 && seconds <= 0; ++k) {
            CFNumberRef number = CFDictionaryGetValue(group, groups[i][k]);
            if (number) CFNumberGetValue(number, kCFNumberDoubleType, &seconds);
        }
    }
    if (all) CFRelease(all);
    return seconds < 0.02 ? 0.1f : (float)seconds; /* Browsers slow very short delays too. */
}

static unsigned orientation(CGImageSourceRef source) {
    int turn = 0;
    CFDictionaryRef all = CGImageSourceCopyPropertiesAtIndex(source, 0, NULL);
    CFNumberRef number = all ? CFDictionaryGetValue(all, kCGImagePropertyOrientation) : NULL;
    if (number) CFNumberGetValue(number, kCFNumberIntType, &turn);
    if (all) CFRelease(all);
    return turn > 0 && turn <= 8 ? (unsigned)turn : 0;
}

static void straight(uint8_t *p, size_t count) {
    for (; count--; p += 4) {
        const unsigned a = p[3];
        for (unsigned c = 0; a && a < 255 && c < 3; ++c) {
            const unsigned v = (p[c] * 255u + a / 2) / a;
            p[c] = (uint8_t)(v > 255 ? 255 : v);
        }
    }
}

bool vv_decode(const void *data, size_t bytes, unsigned max_frames, VvDecoded *out) {
    enum { BUDGET = 512 * 1024 * 1024 };
    *out = (VvDecoded){0};
    CFDataRef source_data = CFDataCreateWithBytesNoCopy(NULL, data, (CFIndex)bytes, kCFAllocatorNull);
    CGImageSourceRef source = source_data ? CGImageSourceCreateWithData(source_data, NULL) : NULL;
    size_t frames = source ? CGImageSourceGetCount(source) : 0;
    if (frames > max_frames) frames = max_frames;
    CGColorSpaceRef space = CGColorSpaceCreateWithName(kCGColorSpaceSRGB);
    for (size_t i = 0; i < frames && space; ++i) {
        CGImageRef image = CGImageSourceCreateImageAtIndex(source, i, NULL);
        if (!image) break;
        if (!i) {
            const size_t w = CGImageGetWidth(image), h = CGImageGetHeight(image);
            if (w && h && w <= VV_IMAGE_SIDE && h <= VV_IMAGE_SIDE) {
                const size_t most = BUDGET / (w * h * 4);
                if (frames > most) frames = most;
                out->width = (unsigned)w;
                out->height = (unsigned)h;
                out->rgba = frames ? calloc(frames, w * h * 4) : NULL;
                out->delays = calloc(frames + 1, sizeof(float));
            }
            if (!out->rgba || !out->delays) { CGImageRelease(image); break; }
        }
        const size_t size = (size_t)out->width * out->height * 4;
        uint8_t *to = out->rgba + i * size;
        CGContextRef ctx = CGBitmapContextCreate(to, out->width, out->height, 8, (size_t)out->width * 4,
            space, kCGImageAlphaPremultipliedLast | kCGBitmapByteOrder32Big);
        if (ctx) {
            CGContextDrawImage(ctx, CGRectMake(0, 0, out->width, out->height), image);
            CGContextRelease(ctx);
            straight(to, (size_t)out->width * out->height);
            out->delays[i] = frames > 1 ? delay(source, i) : 0;
            out->frames++;
            if (!i) out->turn = orientation(source);
        }
        CGImageRelease(image);
        if (!ctx) break;
    }
    if (space) CGColorSpaceRelease(space);
    if (source) CFRelease(source);
    if (source_data) CFRelease(source_data);
    if (out->frames) return true;
    free(out->rgba);
    free(out->delays);
    *out = (VvDecoded){0};
    return false;
}
#else
typedef int vivid_image_mac_unused;
#endif

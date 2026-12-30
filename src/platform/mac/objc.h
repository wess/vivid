#ifndef VIVID_OBJC_H
#define VIVID_OBJC_H

#include <CoreFoundation/CoreFoundation.h>
#include <CoreGraphics/CoreGraphics.h>
#include <objc/message.h>
#include <objc/runtime.h>

#define SEL(s) sel_registerName(s)
#define M0(R, o, s) ((R (*)(id, SEL))objc_msgSend)((o), SEL(s))
#define M1(R, o, s, T, a) ((R (*)(id, SEL, T))objc_msgSend)((o), SEL(s), (a))
#define M2(R, o, s, T, U, a, b) ((R (*)(id, SEL, T, U))objc_msgSend)((o), SEL(s), (a), (b))
#define M3(R, o, s, T, U, V, a, b, c) \
    ((R (*)(id, SEL, T, U, V))objc_msgSend)((o), SEL(s), (a), (b), (c))
#define M4(R, o, s, T, U, V, W, a, b, c, d) \
    ((R (*)(id, SEL, T, U, V, W))objc_msgSend)((o), SEL(s), (a), (b), (c), (d))
#define CLASS(name) ((id)objc_getClass(name))
#define NEW(name) M0(id, M0(id, CLASS(name), "alloc"), "init")

typedef unsigned long Ulong;
typedef struct { Ulong location, length; } Range;

static inline CGRect vv_objc_rect(id object, const char *selector) {
#if defined(__x86_64__)
    CGRect rect;
    ((void (*)(CGRect *, id, SEL))objc_msgSend_stret)(&rect, object, SEL(selector));
    return rect;
#else
    return M0(CGRect, object, selector);
#endif
}

static inline CGRect vv_objc_rect1(id object, const char *selector, CGRect a) {
#if defined(__x86_64__)
    CGRect rect;
    ((void (*)(CGRect *, id, SEL, CGRect))objc_msgSend_stret)(&rect, object, SEL(selector), a);
    return rect;
#else
    return M1(CGRect, object, selector, CGRect, a);
#endif
}

/* Autoreleased. Text that isn't UTF-8 gives an empty string. */
static inline id vv_objc_string(const char *text) {
    id string = M1(id, CLASS("NSString"), "stringWithUTF8String:", const char *, text ? text : "");
    return string ? string : M0(id, CLASS("NSString"), "string");
}

static inline const char *vv_objc_text(id string) {
    return string ? M0(const char *, string, "UTF8String") : NULL;
}

static inline void vv_objc_release(id object) { M0(void, object, "release"); }
static inline id vv_objc_pool(void) { return NEW("NSAutoreleasePool"); }
static inline void vv_objc_drain(id pool) { M0(void, pool, "drain"); }

#endif

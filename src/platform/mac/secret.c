#if defined(__APPLE__)
#include "host.h"

#include <Security/Security.h>

static CFMutableDictionaryRef query(const char *service, const char *account) {
    CFMutableDictionaryRef q = CFDictionaryCreateMutable(NULL, 0, &kCFTypeDictionaryKeyCallBacks,
                                                         &kCFTypeDictionaryValueCallBacks);
    CFStringRef s = CFStringCreateWithCString(NULL, service, kCFStringEncodingUTF8);
    CFStringRef a = CFStringCreateWithCString(NULL, account, kCFStringEncodingUTF8);
    if (q && s && a) {
        CFDictionarySetValue(q, kSecClass, kSecClassGenericPassword);
        CFDictionarySetValue(q, kSecAttrService, s);
        CFDictionarySetValue(q, kSecAttrAccount, a);
    } else if (q) {
        CFRelease(q);
        q = NULL;
    }
    if (s) CFRelease(s);
    if (a) CFRelease(a);
    return q;
}

bool mac_secret_set(void *data, const char *service, const char *account, const void *bytes, size_t n) {
    (void)data;
    CFMutableDictionaryRef q = query(service, account);
    CFDataRef value = CFDataCreateWithBytesNoCopy(NULL, bytes, (CFIndex)n, kCFAllocatorNull);
    OSStatus status = errSecParam;
    if (q && value) {
        const void *key = kSecValueData, *item = value;
        CFDictionaryRef change = CFDictionaryCreate(NULL, &key, &item, 1, &kCFTypeDictionaryKeyCallBacks,
                                                    &kCFTypeDictionaryValueCallBacks);
        status = SecItemUpdate(q, change);
        if (status == errSecItemNotFound) {
            CFDictionarySetValue(q, kSecValueData, value);
            status = SecItemAdd(q, NULL);
        }
        CFRelease(change);
    }
    if (value) CFRelease(value);
    if (q) CFRelease(q);
    return status == errSecSuccess;
}

void *mac_secret(void *data, const char *service, const char *account, size_t *n) {
    (void)data;
    CFMutableDictionaryRef q = query(service, account);
    CFTypeRef found = NULL;
    void *out = NULL;
    if (q) {
        CFDictionarySetValue(q, kSecReturnData, kCFBooleanTrue);
        if (SecItemCopyMatching(q, &found) == errSecSuccess && found) {
            const CFIndex size = CFDataGetLength(found);
            out = malloc((size_t)size + 1);
            if (out) { CFDataGetBytes(found, CFRangeMake(0, size), out); *n = (size_t)size; }
        }
        if (found) CFRelease(found);
        CFRelease(q);
    }
    return out;
}

bool mac_secret_delete(void *data, const char *service, const char *account) {
    (void)data;
    CFMutableDictionaryRef q = query(service, account);
    const bool ok = q && SecItemDelete(q) == errSecSuccess;
    if (q) CFRelease(q);
    return ok;
}
#else
typedef int vivid_secret_mac_unused;
#endif

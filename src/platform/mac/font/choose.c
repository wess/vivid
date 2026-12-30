#if defined(__APPLE__)
#include "font.h"

static double trait(unsigned weight) {
    static const double steps[] = {-0.8, -0.8, -0.6, -0.4, 0, 0.23, 0.3, 0.4, 0.56, 0.62, 0.62};
    const unsigned i = weight >= 1000 ? 9 : weight / 100;
    return steps[i] + (steps[i + 1] - steps[i]) * (weight % 100) / 100.0;
}

static CTFontDescriptorRef styled(CTFontDescriptorRef base, unsigned weight, bool italic) {
    const double heavy = trait(weight), slant = italic ? 0.07 : 0;
    const uint32_t bits = italic ? kCTFontTraitItalic : 0;
    CFNumberRef numbers[] = {CFNumberCreate(NULL, kCFNumberDoubleType, &heavy),
                             CFNumberCreate(NULL, kCFNumberDoubleType, &slant),
                             CFNumberCreate(NULL, kCFNumberSInt32Type, &bits)};
    const void *keys[] = {kCTFontWeightTrait, kCTFontSlantTrait, kCTFontSymbolicTrait};
    CFDictionaryRef traits = CFDictionaryCreate(NULL, keys, (const void **)numbers, italic ? 3 : 1,
        &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    const void *key = kCTFontTraitsAttribute, *value = traits;
    CFDictionaryRef attributes = CFDictionaryCreate(NULL, &key, &value, 1, &kCFTypeDictionaryKeyCallBacks,
                                                    &kCFTypeDictionaryValueCallBacks);
    CTFontDescriptorRef out = CTFontDescriptorCreateCopyWithAttributes(base, attributes);
    CFRelease(attributes);
    CFRelease(traits);
    for (unsigned i = 0; i < 3; ++i) CFRelease(numbers[i]);
    return out;
}

static CTFontDescriptorRef with(CTFontDescriptorRef base, const void *key, CFTypeRef value) {
    CFDictionaryRef attributes = CFDictionaryCreate(NULL, &key, &value, 1, &kCFTypeDictionaryKeyCallBacks,
                                                    &kCFTypeDictionaryValueCallBacks);
    CTFontDescriptorRef out = attributes ? CTFontDescriptorCreateCopyWithAttributes(base, attributes) : NULL;
    if (attributes) CFRelease(attributes);
    return out ? out : CFRetain(base);
}

static double number(CFDictionaryRef from, CFStringRef key) {
    double v = 0;
    CFNumberRef value = from ? CFDictionaryGetValue(from, key) : NULL;
    if (value) CFNumberGetValue(value, kCFNumberDoubleType, &v);
    return v;
}

static CTFontDescriptorRef varied(CTFontDescriptorRef base, unsigned weight) {
    CTFontRef font = CTFontCreateWithFontDescriptor(base, 12, NULL);
    CFArrayRef axes = font ? CTFontCopyVariationAxes(font) : NULL;
    CTFontDescriptorRef out = NULL;
    for (CFIndex i = 0; axes && i < CFArrayGetCount(axes) && !out; ++i) {
        CFDictionaryRef axis = CFArrayGetValueAtIndex(axes, i);
        CFNumberRef tag = CFDictionaryGetValue(axis, kCTFontVariationAxisIdentifierKey);
        if (!tag || number(axis, kCTFontVariationAxisIdentifierKey) != (double)'wght') continue;
        const double v = fmin(fmax(weight, number(axis, kCTFontVariationAxisMinimumValueKey)),
                              number(axis, kCTFontVariationAxisMaximumValueKey));
        CFNumberRef value = CFNumberCreate(NULL, kCFNumberDoubleType, &v);
        CFDictionaryRef at = CFDictionaryCreate(NULL, (const void **)&tag, (const void **)&value, 1,
            &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        out = with(base, kCTFontVariationAttribute, at);
        CFRelease(at);
        CFRelease(value);
    }
    if (axes) CFRelease(axes);
    if (font) CFRelease(font);
    return out ? out : CFRetain(base);
}

static CTFontDescriptorRef registered(const VvFonts *f, CFStringRef family, unsigned weight, bool italic) {
    CTFontDescriptorRef best = NULL;
    double distance = 0;
    for (CFIndex i = 0; i < CFArrayGetCount(f->added); ++i) {
        CTFontDescriptorRef d = CFArrayGetValueAtIndex(f->added, i);
        CFStringRef name = CTFontDescriptorCopyAttribute(d, kCTFontFamilyNameAttribute);
        const bool same = name && CFStringCompare(name, family,
            kCFCompareCaseInsensitive) == kCFCompareEqualTo;
        if (name) CFRelease(name);
        if (!same) continue;
        CFDictionaryRef traits = CTFontDescriptorCopyAttribute(d, kCTFontTraitsAttribute);
        const bool slanted = ((uint32_t)number(traits, kCTFontSymbolicTrait) & kCTFontTraitItalic) != 0;
        const double off = fabs(number(traits, kCTFontWeightTrait) - trait(weight)) +
            (slanted != italic ? 4 : 0);
        if (traits) CFRelease(traits);
        if (!best || off < distance) { best = d; distance = off; }
    }
    return best ? varied(best, weight) : NULL;
}

static bool condensed(CTFontDescriptorRef d) {
    CTFontRef font = CTFontCreateWithFontDescriptor(d, 12, NULL);
    const bool narrow = font && (CTFontGetSymbolicTraits(font) & kCTFontTraitCondensed);
    if (font) CFRelease(font);
    return narrow;
}

static CTFontDescriptorRef heavy(CTFontDescriptorRef base, unsigned weight, bool italic) {
    CTFontDescriptorRef out = styled(base, weight, italic);
    if (weight <= 700 || !condensed(out)) return out;
    CTFontDescriptorRef bold = styled(base, 700, italic);
    const bool better = !condensed(bold);
    CFRelease(better ? out : bold);
    return better ? bold : out;
}

static CTFontDescriptorRef family(const VvFonts *f, const char *name, unsigned weight, bool italic) {
    static const struct { const char *generic, *name; } known[] = {{VV_MONO, "Menlo"},
        {VV_SERIF, "Times New Roman"}};
    for (unsigned i = 0; i < 2; ++i) if (!strcmp(name, known[i].generic)) name = known[i].name;
    CFStringRef string = CFStringCreateWithCString(NULL, name, kCFStringEncodingUTF8);
    if (!string) return NULL;
    CTFontDescriptorRef out = registered(f, string, weight, italic);
    if (!out) {
        const void *key = kCTFontFamilyNameAttribute, *value = string;
        CFDictionaryRef attributes = CFDictionaryCreate(NULL, &key, &value, 1, &kCFTypeDictionaryKeyCallBacks,
                                                        &kCFTypeDictionaryValueCallBacks);
        CFSetRef needed = CFSetCreate(NULL, &key, 1, &kCFTypeSetCallBacks);
        CTFontDescriptorRef base = CTFontDescriptorCreateWithAttributes(attributes);
        CTFontDescriptorRef found = CTFontDescriptorCreateMatchingFontDescriptor(base, needed);
        if (found) { out = heavy(base, weight, italic); CFRelease(found); }
        CFRelease(base);
        CFRelease(needed);
        CFRelease(attributes);
    }
    CFRelease(string);
    return out;
}

static CTFontDescriptorRef standard(unsigned weight, bool italic, double px) {
    CTFontRef ui = CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, px, NULL);
    CTFontDescriptorRef base = ui ? CTFontCopyFontDescriptor(ui) : NULL,
        out = base ? styled(base, weight, italic) : NULL;
    if (base) CFRelease(base);
    if (ui) CFRelease(ui);
    return out;
}

bool vv_font_known(VvFonts *f, const char *name) {
    void *drain = vv_drain_open();
    CTFontDescriptorRef found = family(f, name, 400, false);
    if (found) CFRelease(found);
    vv_drain_close(drain);
    return found != NULL;
}

static CFArrayRef settings(const VvFeature *features, unsigned count) {
    CFMutableArrayRef all = CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks);
    for (unsigned i = 0; all && i < count; ++i) {
        const uint32_t t = features[i].tag;
        const UInt8 bytes[4] = {(UInt8)(t >> 24), (UInt8)(t >> 16), (UInt8)(t >> 8), (UInt8)t};
        const int32_t value = (int32_t)features[i].value;
        const void *keys[] = {kCTFontOpenTypeFeatureTag, kCTFontOpenTypeFeatureValue};
        CFStringRef tag = CFStringCreateWithBytes(NULL, bytes, 4, kCFStringEncodingASCII, false);
        CFNumberRef number = CFNumberCreate(NULL, kCFNumberSInt32Type, &value);
        const void *values[] = {tag, number};
        CFDictionaryRef pair = tag && number ? CFDictionaryCreate(NULL, keys, values, 2,
            &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks) : NULL;
        if (pair) CFArrayAppendValue(all, pair);
        if (pair) CFRelease(pair);
        if (number) CFRelease(number);
        if (tag) CFRelease(tag);
    }
    return all;
}

static CTFontDescriptorRef add(CTFontDescriptorRef base, CFStringRef key, CFArrayRef value) {
    CTFontDescriptorRef out = base;
    if (value && CFArrayGetCount(value)) { out = with(base, key, value); CFRelease(base); }
    if (value) CFRelease(value);
    return out;
}

CTFontRef font_choose(const VvFonts *f, const VvWish *w) {
    const double px = vv_font_pixels(w);
    VvFamily names[VV_FAMILIES];
    VvFeature features[VV_FEATURES];
    const unsigned count = vv_font_families(w->family, names),
        feature_count = vv_font_features(w->features, features);
    if ((!count || (count == 1 && vv_font_system(names[0].name))) && !feature_count && !w->italic &&
        (w->weight == 400 || w->weight == 700)) {
        CTFontRef plain = CTFontCreateUIFontForLanguage(w->weight == 700 ? kCTFontUIFontEmphasizedSystem :
                                                                          kCTFontUIFontSystem, px, NULL);
        if (plain) return plain;
    }
    CTFontDescriptorRef first = NULL;
    CFMutableArrayRef others = count > 1 ? CFArrayCreateMutable(NULL, 0, &kCFTypeArrayCallBacks) : NULL;
    for (unsigned i = 0; i < count; ++i) {
        CTFontDescriptorRef d = vv_font_system(names[i].name) ? standard(w->weight, w->italic, px) : family(f,
            names[i].name, w->weight, w->italic);
        if (d && !first) { first = d; continue; }
        if (d && others) CFArrayAppendValue(others, d);
        if (d) CFRelease(d);
    }
    if (!first) first = standard(w->weight, w->italic, px);
    if (!first) { if (others) CFRelease(others); return NULL; }
    first = add(first, kCTFontCascadeListAttribute, others);
    if (feature_count) first = add(first, kCTFontFeatureSettingsAttribute, settings(features, feature_count));
    CTFontRef font = CTFontCreateWithFontDescriptor(first, px, NULL);
    CFRelease(first);
    return font ? font : CTFontCreateUIFontForLanguage(kCTFontUIFontSystem, px, NULL);
}

#else
typedef int vivid_choose_mac_unused;
#endif

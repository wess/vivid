#ifndef VV_KIT_SURFACE_H
#define VV_KIT_SURFACE_H

#include "../kit.h"
#include <vivid/kit/surface.h>
#include <vivid/task.h>

static inline VividAlign vv_aligned(VividSelf want, VividAlign fallback) {
    return want == VV_SELF_BASELINE ? VV_BASELINE : want >= VV_SELF_START &&
        want <= VV_SELF_STRETCH ? (VividAlign)(want - 1) : fallback;
}

void vv_raise(const VividTheme *theme, VividNode *node, VividScale step);

typedef struct {
    float low;
    bool open;
    float *shown;
    bool *more;
} VvOpening;
VividId vv_opening(Vivid *ui, VividId parent, VividKey key, VvOpening fold, VividNode inner);

VividId vv_slot(const Vivid *ui, VividId from, const char *name);

VividId vv_disc(Vivid *ui, VividId parent, VividKey key, const char *icon, const char *label, float side);

void vv_bone(Vivid *ui, VividNode *node);

/* Pixels and frames are premultiplied. */
typedef struct {
    uint8_t *pixels;
    VvDecoded film;
    char *svg;
    size_t svg_bytes;
    VividSize size;
    bool refused;
} VvLoaded;
/* The application may free its data while a thread still reads it. */
typedef struct VvParcel { struct VvParcel *next; uint64_t ticket; size_t bytes; } VvParcel;
uint64_t vv_parcel_send(const void *data, size_t bytes);
VvParcel *vv_parcel_take(uint64_t ticket);
void vv_parcel_drop(void *ticket);

/* No gaps, since vivid_asset compares its bytes. */
typedef struct {
    VividFetcher fetch;
    void *context;
    uint64_t ticket, still;
} VvSource;
void *vv_picture_load(void *source);
void vv_picture_free(void *loaded);
VividSize vv_svg_size(const char *svg, size_t bytes);

bool vv_film_open(VvLoaded *loaded, const void *data, size_t bytes);
typedef struct {
    uint64_t source;
    double next;
    unsigned at, uploaded;
    bool seen;
} VvReel;
VividImage vv_film_image(Vivid *ui, const VvDecoded *film, VvReel *reel, VividKey key);
typedef struct { const VvDecoded *film; VvReel *reel; } VvShow;
void vv_film_watch(Vivid *ui, VividRect bounds, void *show);

typedef struct {
    VividImage image;
    VividSize size;
    bool loading, drawn;
    double waited;
    VvShow show;
} VvShot;
VvShot vv_picture_shot(Vivid *ui, const VividPicture *picture, VividKey key);

#endif

#if defined(_WIN32)
#include "../../gpu/d3d.h"

enum { SMALLEST = 64 * 1024, LARGE = 16 * 1024 * 1024 };

D3D12_RESOURCE_BARRIER vv_d3d_barrier(ID3D12Resource *r, D3D12_RESOURCE_STATES from,
                                      D3D12_RESOURCE_STATES to) {
    return (D3D12_RESOURCE_BARRIER){.Type = D3D12_RESOURCE_BARRIER_TYPE_TRANSITION,
        .Transition = {r, D3D12_RESOURCE_BARRIER_ALL_SUBRESOURCES, from, to}};
}

static ID3D12Resource *resource(D3d *d, D3D12_HEAP_TYPE heap, const D3D12_RESOURCE_DESC *desc,
                                D3D12_RESOURCE_STATES state) {
    const D3D12_HEAP_PROPERTIES where = {.Type = heap, .CreationNodeMask = 1, .VisibleNodeMask = 1};
    ID3D12Resource *out = NULL;
    vv_d3d_check(ID3D12Device_CreateCommittedResource(d->device, &where, D3D12_HEAP_FLAG_NONE, desc, state,
        NULL, &IID_ID3D12Resource, (void **)&out), "memory");
    return out;
}

bool vv_d3d_buffer(D3d *d, D3dFrame *f, size_t bytes) {
    if (bytes <= f->size && bytes * 8 >= f->size) return true;
    size_t size = SMALLEST;
    while (size < bytes) size += size < LARGE ? size : LARGE;
    if (size == f->size) return true;
    RELEASE(ID3D12Resource, f->upload);
    f->size = 0;
    f->mapped = NULL;
    const D3D12_RESOURCE_DESC desc = {.Dimension = D3D12_RESOURCE_DIMENSION_BUFFER, .Width = size,
        .Height = 1, .DepthOrArraySize = 1, .MipLevels = 1, .SampleDesc.Count = 1,
        .Layout = D3D12_TEXTURE_LAYOUT_ROW_MAJOR};
    const D3D12_RANGE none = {0, 0};
    f->upload = resource(d, D3D12_HEAP_TYPE_UPLOAD, &desc, D3D12_RESOURCE_STATE_GENERIC_READ);
    if (!f->upload || !vv_d3d_check(ID3D12Resource_Map(f->upload, 0, &none, (void **)&f->mapped), "map"))
        return false;
    f->size = size;
    return true;
}

static DXGI_FORMAT format(const VvTexture *t) {
    return t->channels == 1 ? DXGI_FORMAT_R8_UNORM : DXGI_FORMAT_R8G8B8A8_UNORM;
}

static void view(D3d *d, const VvHub *hub, unsigned slot) {
    const D3D12_SHADER_RESOURCE_VIEW_DESC desc = {.Format = format(&hub->textures[slot]),
        .ViewDimension = D3D12_SRV_DIMENSION_TEXTURE2D,
        .Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING, .Texture2D.MipLevels = 1};
    D3D12_CPU_DESCRIPTOR_HANDLE at = ID3D12DescriptorHeap_GetCPUDescriptorHandleForHeapStart(d->views);
    at.ptr += (size_t)slot * d->view_step;
    ID3D12Device_CreateShaderResourceView(d->device, d->textures[slot].texture, &desc, at);
}

static bool views(D3d *d, const VvHub *hub) {
    if (d->views && d->view_count >= hub->texture_count) return true;
    unsigned count = 64;
    while (count < hub->texture_count) count *= 2;
    const D3D12_DESCRIPTOR_HEAP_DESC desc = {.Type = D3D12_DESCRIPTOR_HEAP_TYPE_CBV_SRV_UAV,
        .NumDescriptors = count, .Flags = D3D12_DESCRIPTOR_HEAP_FLAG_SHADER_VISIBLE};
    ID3D12DescriptorHeap *next = NULL;
    if (!vv_d3d_idle(d) ||
            !vv_d3d_check(ID3D12Device_CreateDescriptorHeap(d->device, &desc, &IID_ID3D12DescriptorHeap,
            (void **)&next), "views")) return false;
    RELEASE(ID3D12DescriptorHeap, d->views);
    d->views = next;
    d->view_count = count;
    for (unsigned i = 0; i < hub->texture_count; ++i) view(d, hub, i);
    return true;
}

static bool create(D3d *d, const VvHub *hub, unsigned slot) {
    const VvTexture *source = &hub->textures[slot];
    D3dTexture *t = &d->textures[slot];
    /* Frames in flight still read the old texture through this slot's view. */
    if (t->texture && !vv_d3d_idle(d)) return false;
    RELEASE(ID3D12Resource, t->texture);
    *t = (D3dTexture){0};
    if (source->width) {
        const D3D12_RESOURCE_DESC desc = {.Dimension = D3D12_RESOURCE_DIMENSION_TEXTURE2D,
            .Width = source->width, .Height = source->height, .DepthOrArraySize = 1, .MipLevels = 1,
            .Format = format(source), .SampleDesc.Count = 1};
        t->texture = resource(d, D3D12_HEAP_TYPE_DEFAULT, &desc, D3D12_RESOURCE_STATE_COPY_DEST);
        /* Without memory for an image its place stays empty, which beats losing the window. */
        if (!t->texture && slot == VV_MASKS) return false;
        if (!t->texture) t->revision = source->revision;
        t->version = source->version;
    }
    view(d, hub, slot);
    return true;
}

static size_t pitch(const VvTexture *t) {
    const size_t align = D3D12_TEXTURE_DATA_PITCH_ALIGNMENT;
    return ((size_t)t->width * t->channels + align - 1) / align * align;
}

static size_t placed(size_t at) {
    const size_t align = D3D12_TEXTURE_DATA_PLACEMENT_ALIGNMENT;
    return (at + align - 1) / align * align;
}

bool vv_d3d_prepare(D3d *d, const VvHub *hub, size_t *bytes) {
    const unsigned before = d->capacity;
    if (!vv_reserve((void **)&d->textures, &d->capacity, hub->texture_count, sizeof(*d->textures), 65536))
        return false;
    if (d->capacity > before) memset(d->textures + before, 0, (d->capacity - before) * sizeof(*d->textures));
    d->count = hub->texture_count;
    if (!views(d, hub)) return false;
    *bytes = 0;
    for (unsigned i = 0; i < d->count; ++i) {
        const VvTexture *source = &hub->textures[i];
        const D3dTexture *t = &d->textures[i];
        const bool gone = !source->width && t->texture, stale = source->pixels &&
            t->version != source->version;
        if ((gone || stale) && !create(d, hub, i)) return false;
        unsigned first;
        *bytes = placed(*bytes + pitch(source) * vv_texture_rows(source, t->revision, &first));
    }
    return true;
}

/* The copies run in the queue's order, after every earlier frame that reads the texture. */
void vv_d3d_upload(D3d *d, VvHub *hub, D3dFrame *f, size_t at, ID3D12GraphicsCommandList *list) {
    for (unsigned i = 0; i < d->count; ++i) {
        const VvTexture *source = &hub->textures[i];
        D3dTexture *t = &d->textures[i];
        unsigned first;
        const unsigned rows = t->texture ? vv_texture_rows(source, t->revision, &first) : 0;
        const D3D12_RESOURCE_BARRIER read = vv_d3d_barrier(t->texture, D3D12_RESOURCE_STATE_COPY_DEST,
                                                           D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE);
        if (!rows) {
            if (t->texture && !t->shown) ID3D12GraphicsCommandList_ResourceBarrier(list, 1, &read);
            t->shown = t->texture != NULL;
            continue;
        }
        const size_t stride = (size_t)source->width * source->channels, step = pitch(source);
        at = placed(at);
        for (unsigned y = 0; y < rows; ++y)
            memcpy(f->mapped + at + y * step, source->pixels + (first + y) * stride, stride);
        if (t->shown) {
            const D3D12_RESOURCE_BARRIER write = vv_d3d_barrier(t->texture,
                D3D12_RESOURCE_STATE_PIXEL_SHADER_RESOURCE, D3D12_RESOURCE_STATE_COPY_DEST);
            ID3D12GraphicsCommandList_ResourceBarrier(list, 1, &write);
        }
        const D3D12_TEXTURE_COPY_LOCATION to = {.pResource = t->texture,
            .Type = D3D12_TEXTURE_COPY_TYPE_SUBRESOURCE_INDEX};
        const D3D12_TEXTURE_COPY_LOCATION from = {.pResource = f->upload,
            .Type = D3D12_TEXTURE_COPY_TYPE_PLACED_FOOTPRINT, .PlacedFootprint = {at, {format(source),
            source->width, rows, 1, (UINT)step}}};
        ID3D12GraphicsCommandList_CopyTextureRegion(list, &to, 0, first, 0, &from, NULL);
        ID3D12GraphicsCommandList_ResourceBarrier(list, 1, &read);
        t->shown = true;
        t->revision = source->revision;
        at += rows * step;
        vv_texture_sent(hub, i);
    }
}
#else
typedef int vivid_texture_unused;
#endif

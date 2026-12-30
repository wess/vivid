#if defined(__linux__)
#include "parts.h"

static VkFormat format(const VvTexture *t) {
    return t->channels == 1 ? VK_FORMAT_R8_UNORM : VK_FORMAT_R8G8B8A8_UNORM;
}

bool gpu_view(VvVk *v, VkImage image, VkFormat kind, VkImageView *view) {
    const VkImageViewCreateInfo info = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = image, .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = kind,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    GPU(vkCreateImageView(v->device, &info, NULL, view));
    return true;
}

static void discard(VvVk *v, GpuTexture *t) {
    if (t->image) vkQueueWaitIdle(v->queue); /* Frames in flight may still read it. */
    vkDestroyImageView(v->device, t->view, NULL);
    vkDestroyImage(v->device, t->image, NULL);
    vkFreeMemory(v->device, t->memory, NULL);
    *t = (GpuTexture){.set = t->set};
}

static bool create(VvVk *v, const VvTexture *source, GpuTexture *t) {
    discard(v, t);
    t->version = source->version;
    if (source->width > v->side || source->height > v->side) return false;
    const VkImageCreateInfo info = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D, .format = format(source), .extent = {source->width, source->height, 1},
        .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT,
        .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT};
    VkMemoryRequirements need;
    if (vkCreateImage(v->device, &info, NULL, &t->image) != VK_SUCCESS) return false;
    vkGetImageMemoryRequirements(v->device, t->image, &need);
    return gpu_allocate(v, need, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &t->memory) &&
           vkBindImageMemory(v->device, t->image, t->memory, 0) == VK_SUCCESS &&
           gpu_view(v, t->image, format(source), &t->view);
}

/* An image that can't be created stays empty, which beats losing the window. */
static bool prepare(VvVk *v, const VvHub *hub) {
    const unsigned before = v->texture_capacity;
    if (!vv_reserve((void **)&v->textures, &v->texture_capacity, hub->texture_count,
            sizeof(GpuTexture), 65536)) return false;
    if (v->texture_capacity > before)
        memset(v->textures + before, 0, (v->texture_capacity - before) * sizeof(GpuTexture));
    v->texture_count = hub->texture_count;
    for (unsigned i = 0; i < hub->texture_count; ++i) {
        const VvTexture *source = &hub->textures[i];
        GpuTexture *t = &v->textures[i];
        if (!source->width) { if (t->image) discard(v, t); continue; }
        if (!source->pixels || t->version == source->version) continue;
        if (!create(v, source, t)) {
            discard(v, t);
            t->version = source->version;
            t->revision = source->revision;
            if (i == VV_MASKS) return false;
        }
    }
    return true;
}

static VkDeviceSize padded(VkDeviceSize bytes) { return (bytes + 15) & ~(VkDeviceSize)15; }

static VkImageMemoryBarrier barrier(VkImage image, VkImageLayout from, VkImageLayout to) {
    return (VkImageMemoryBarrier){.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER, .oldLayout = from,
        .newLayout = to, .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .image = image,
        .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
}

static void copy(VkCommandBuffer command, VkBuffer from, VkDeviceSize offset, const VvTexture *source,
                 const GpuTexture *t, unsigned first, unsigned rows) {
    const bool fresh = !t->revision;
    VkImageMemoryBarrier b = barrier(t->image,
        fresh ? VK_IMAGE_LAYOUT_UNDEFINED : VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL);
    b.srcAccessMask = fresh ? 0 : VK_ACCESS_SHADER_READ_BIT;
    b.dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    vkCmdPipelineBarrier(command, fresh ? VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT :
        VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &b);
    const VkBufferImageCopy region = {.bufferOffset = offset, .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT,
        0, 0, 1}, .imageOffset = {0, (int32_t)first, 0}, .imageExtent = {source->width, rows, 1}};
    vkCmdCopyBufferToImage(command, from, t->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &region);
    b = barrier(t->image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    b.srcAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT;
    b.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    vkCmdPipelineBarrier(command, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                         0, 0, NULL, 0, NULL, 1, &b);
}

bool gpu_upload(VvVk *v, VvHub *hub, GpuFrame *frame) {
    if (!prepare(v, hub)) return false;
    VkDeviceSize bytes = 0, at = 0;
    unsigned first;
    for (unsigned i = 0; i < hub->texture_count; ++i) {
        const VvTexture *source = &hub->textures[i];
        if (v->textures[i].image)
            bytes += padded((VkDeviceSize)vv_texture_rows(source, v->textures[i].revision, &first) *
                source->width * source->channels);
    }
    if (!gpu_fit(v, &frame->staging, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, bytes)) return false;
    for (unsigned i = 0; i < hub->texture_count; ++i) {
        const VvTexture *source = &hub->textures[i];
        GpuTexture *t = &v->textures[i];
        const unsigned rows = t->image ? vv_texture_rows(source, t->revision, &first) : 0;
        const size_t stride = (size_t)source->width * source->channels;
        if (rows) {
            memcpy(frame->staging.mapped + at, source->pixels + first * stride, rows * stride);
            copy(frame->command, frame->staging.buffer, at, source, t, first, rows);
            at += padded(rows * stride);
            t->revision = source->revision;
        }
        if (source->pixels) vv_texture_sent(hub, i);
    }
    return true;
}

static bool allocate(VvVk *v, VkDescriptorSet *set) {
    if (v->sets == v->pool_count * GPU_SETS) {
        const VkDescriptorPoolSize size = {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 2 * GPU_SETS};
        const VkDescriptorPoolCreateInfo info = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
            .maxSets = GPU_SETS, .poolSizeCount = 1, .pPoolSizes = &size};
        if (!vv_reserve((void **)&v->pools, &v->pool_capacity, (size_t)v->pool_count + 1,
                sizeof(*v->pools), 1024)) return false;
        GPU(vkCreateDescriptorPool(v->device, &info, NULL, &v->pools[v->pool_count]));
        v->pool_count++;
    }
    const VkDescriptorSetAllocateInfo info = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = v->pools[v->pool_count - 1], .descriptorSetCount = 1, .pSetLayouts = &v->binding};
    GPU(vkAllocateDescriptorSets(v->device, &info, set));
    v->sets++;
    return true;
}

VkDescriptorSet gpu_set(VvVk *v, unsigned slot) {
    if (slot >= v->texture_count || !v->textures[slot].view) slot = VV_MASKS;
    const GpuTexture *masks = &v->textures[VV_MASKS];
    GpuTexture *t = &v->textures[slot];
    if (!masks->view || (!t->set && !allocate(v, &t->set))) return VK_NULL_HANDLE;
    if (t->bound == masks->version) return t->set;
    const VkDescriptorImageInfo images[2] = {
        {v->sampler, masks->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
        {v->sampler, t->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL}};
    const VkWriteDescriptorSet write = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = t->set,
        .descriptorCount = 2, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .pImageInfo = images};
    vkUpdateDescriptorSets(v->device, 1, &write, 0, NULL);
    t->bound = masks->version;
    return t->set;
}

void gpu_textures_free(VvVk *v) {
    for (unsigned i = 0; i < v->texture_count; ++i) discard(v, &v->textures[i]);
    for (unsigned i = 0; i < v->pool_count; ++i) vkDestroyDescriptorPool(v->device, v->pools[i], NULL);
    free(v->textures);
    free(v->pools);
    v->textures = NULL;
    v->pools = NULL;
    v->texture_count = v->texture_capacity = v->pool_count = v->pool_capacity = v->sets = 0;
}
#else
typedef int vivid_vulkan_texture_unused;
#endif

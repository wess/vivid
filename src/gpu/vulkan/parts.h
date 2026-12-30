#ifndef VIVID_VULKAN_PARTS_H
#define VIVID_VULKAN_PARTS_H
#include "../vulkan.h"

enum { GPU_FRAMES = 2, GPU_SETS = 64, GPU_TARGETS = 4 };

#define GPU(call) do { const VkResult status = (call); if (status != VK_SUCCESS) { \
    fprintf(stderr, "%s failed (%d)\n", #call, (int)status); return false; } } while (0)

typedef struct {
    VkImage image;
    VkDeviceMemory memory;
    VkImageView view;
    VkDescriptorSet set;
    uint64_t version, revision;
    uint64_t bound;
} GpuTexture;

typedef struct { VkBuffer buffer; VkDeviceMemory memory; VkDeviceSize size; uint8_t *mapped; } GpuBuffer;

typedef struct { VkFormat format; VkRenderPass render; VkPipeline pipeline; } GpuTarget;

struct VvVk {
    VkInstance instance;
    VkPhysicalDevice physical;
    VkPhysicalDeviceMemoryProperties memory;
    VkDevice device;
    VkQueue queue;
    uint32_t family, side;
    bool describes;
    VkSampler sampler;
    VkDescriptorSetLayout binding;
    VkPipelineLayout layout;
    GpuTarget targets[GPU_TARGETS];
    unsigned target_count;
    GpuTexture *textures;
    unsigned texture_count, texture_capacity;
    VkDescriptorPool *pools;
    unsigned pool_count, pool_capacity, sets;
};

typedef struct { VkImageView view; VkFramebuffer frame; VkSemaphore done; } GpuImage;

typedef struct {
    VkCommandPool pool;
    VkCommandBuffer command;
    VkFence fence;
    VkSemaphore ready;
    GpuBuffer instances, staging;
} GpuFrame;

struct VvVkWindow {
    VkSurfaceKHR surface;
    VkSwapchainKHR swapchain;
    const GpuTarget *target;
    GpuImage *images;
    uint32_t image_count;
    VkExtent2D extent;
    unsigned width, height, index;
    GpuFrame frames[GPU_FRAMES];
    VvVkOptions options;
    bool blended, rebuild;
};

bool gpu_describes(void);

bool gpu_device(VvVk *v, VkSurfaceKHR surface);
bool gpu_allocate(VvVk *v, VkMemoryRequirements need, VkMemoryPropertyFlags flags, VkDeviceMemory *memory);
bool gpu_fit(VvVk *v, GpuBuffer *buffer, VkBufferUsageFlags usage, size_t bytes);
void gpu_buffer_free(VvVk *v, GpuBuffer *buffer);

bool gpu_layout(VvVk *v);
const GpuTarget *gpu_target(VvVk *v, VkFormat format);

bool gpu_view(VvVk *v, VkImage image, VkFormat format, VkImageView *view);
bool gpu_upload(VvVk *v, VvHub *hub, GpuFrame *frame);
VkDescriptorSet gpu_set(VvVk *v, unsigned slot);
void gpu_textures_free(VvVk *v);

bool gpu_swap(VvVk *v, VvVkWindow *w, unsigned width, unsigned height);
void gpu_swap_free(VvVk *v, VvVkWindow *w);

#endif

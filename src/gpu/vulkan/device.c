#if defined(__linux__)
#include "parts.h"

static bool swaps(VkPhysicalDevice device) {
    uint32_t count = 0;
    bool found = false;
    if (vkEnumerateDeviceExtensionProperties(device, NULL, &count, NULL) != VK_SUCCESS || !count)
        return false;
    VkExtensionProperties *all = calloc(count, sizeof(*all));
    if (all && vkEnumerateDeviceExtensionProperties(device, NULL, &count, all) == VK_SUCCESS)
        for (uint32_t i = 0; i < count; ++i)
            found |= !strcmp(all[i].extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    free(all);
    return found;
}

static bool family(VkPhysicalDevice device, VkSurfaceKHR surface, uint32_t *out) {
    uint32_t count = 0;
    bool found = false;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &count, NULL);
    VkQueueFamilyProperties *all = count ? calloc(count, sizeof(*all)) : NULL;
    if (!all) return false;
    vkGetPhysicalDeviceQueueFamilyProperties(device, &count, all);
    for (uint32_t i = 0; i < count && !found; ++i) {
        VkBool32 shows = VK_FALSE;
        found = (all[i].queueFlags & VK_QUEUE_GRAPHICS_BIT) &&
                vkGetPhysicalDeviceSurfaceSupportKHR(device, i, surface, &shows) == VK_SUCCESS && shows;
        if (found) *out = i;
    }
    free(all);
    return found;
}

static int rank(const VkPhysicalDeviceProperties *info) {
    return info->deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 3 :
           info->deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 2 : 1;
}

static bool choose(VvVk *v, VkSurfaceKHR surface) {
    uint32_t count = 0;
    GPU(vkEnumeratePhysicalDevices(v->instance, &count, NULL));
    VkPhysicalDevice *all = count ? calloc(count, sizeof(*all)) : NULL;
    int best = 0;
    if (all && vkEnumeratePhysicalDevices(v->instance, &count, all) == VK_SUCCESS)
        for (uint32_t i = 0; i < count; ++i) {
            VkPhysicalDeviceProperties info;
            uint32_t queue;
            vkGetPhysicalDeviceProperties(all[i], &info);
            if (rank(&info) <= best || !swaps(all[i]) || !family(all[i], surface, &queue)) continue;
            best = rank(&info);
            v->physical = all[i];
            v->family = queue;
            v->side = info.limits.maxImageDimension2D;
        }
    free(all);
    if (!best) fputs("Vulkan: no device can draw to this window\n", stderr);
    return best > 0;
}

bool gpu_device(VvVk *v, VkSurfaceKHR surface) {
    if (v->device) {
        VkBool32 shows = VK_FALSE;
        GPU(vkGetPhysicalDeviceSurfaceSupportKHR(v->physical, v->family, surface, &shows));
        return shows;
    }
    if (!choose(v, surface)) return false;
    vkGetPhysicalDeviceMemoryProperties(v->physical, &v->memory);
    const float priority = 1;
    const char *swapchain = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    const VkDeviceQueueCreateInfo queue = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
        .queueFamilyIndex = v->family, .queueCount = 1, .pQueuePriorities = &priority};
    const VkDeviceCreateInfo info = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &queue, .enabledExtensionCount = 1, .ppEnabledExtensionNames = &swapchain};
    GPU(vkCreateDevice(v->physical, &info, NULL, &v->device));
    vkGetDeviceQueue(v->device, v->family, 0, &v->queue);
    return gpu_layout(v);
}

bool gpu_allocate(VvVk *v, VkMemoryRequirements need, VkMemoryPropertyFlags flags, VkDeviceMemory *memory) {
    for (uint32_t i = 0; i < v->memory.memoryTypeCount; ++i) {
        if (!(need.memoryTypeBits & (1u << i)) || (v->memory.memoryTypes[i].propertyFlags & flags) != flags)
            continue;
        const VkMemoryAllocateInfo info = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                                           .allocationSize = need.size, .memoryTypeIndex = i};
        if (vkAllocateMemory(v->device, &info, NULL, memory) == VK_SUCCESS) return true;
    }
    return false;
}

void gpu_buffer_free(VvVk *v, GpuBuffer *b) {
    vkDestroyBuffer(v->device, b->buffer, NULL);
    vkFreeMemory(v->device, b->memory, NULL);
    *b = (GpuBuffer){0};
}

bool gpu_fit(VvVk *v, GpuBuffer *b, VkBufferUsageFlags usage, size_t bytes) {
    if (b->buffer && bytes <= b->size && (bytes * 8 >= b->size || b->size == 64 * 1024)) return true;
    VkDeviceSize size = 64 * 1024;
    while (size < bytes) size *= 2;
    gpu_buffer_free(v, b);
    const VkBufferCreateInfo info = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = size, .usage = usage};
    VkMemoryRequirements need;
    void *mapped = NULL;
    GPU(vkCreateBuffer(v->device, &info, NULL, &b->buffer));
    vkGetBufferMemoryRequirements(v->device, b->buffer, &need);
    if (!gpu_allocate(v, need, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
        &b->memory))
        return false;
    GPU(vkBindBufferMemory(v->device, b->buffer, b->memory, 0));
    GPU(vkMapMemory(v->device, b->memory, 0, VK_WHOLE_SIZE, 0, &mapped));
    b->mapped = mapped;
    b->size = size;
    return true;
}
#else
typedef int vivid_vulkan_device_unused;
#endif

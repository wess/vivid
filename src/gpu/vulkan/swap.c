#if defined(__linux__)
#include "parts.h"

static void images_free(VvVk *v, VvVkWindow *w) {
    for (uint32_t i = 0; i < w->image_count; ++i) {
        vkDestroyFramebuffer(v->device, w->images[i].frame, NULL);
        vkDestroyImageView(v->device, w->images[i].view, NULL);
        vkDestroySemaphore(v->device, w->images[i].done, NULL);
    }
    free(w->images);
    w->images = NULL;
    w->image_count = 0;
}

void gpu_swap_free(VvVk *v, VvVkWindow *w) {
    images_free(v, w);
    vkDestroySwapchainKHR(v->device, w->swapchain, NULL);
    w->swapchain = VK_NULL_HANDLE;
}

static bool format(VvVk *v, VkSurfaceKHR surface, VkSurfaceFormatKHR *out) {
    uint32_t count = 0;
    GPU(vkGetPhysicalDeviceSurfaceFormatsKHR(v->physical, surface, &count, NULL));
    VkSurfaceFormatKHR *all = count ? calloc(count, sizeof(*all)) : NULL;
    if (!all) return false;
    const VkResult result = vkGetPhysicalDeviceSurfaceFormatsKHR(v->physical, surface, &count, all);
    *out = all[0];
    for (uint32_t i = 0; result == VK_SUCCESS && i < count; ++i)
        if (all[i].colorSpace == VK_COLOR_SPACE_SRGB_NONLINEAR_KHR &&
                (all[i].format == VK_FORMAT_B8G8R8A8_UNORM || all[i].format == VK_FORMAT_R8G8B8A8_UNORM)) {
            *out = all[i];
            break;
        }
    free(all);
    if (out->format == VK_FORMAT_UNDEFINED) out->format = VK_FORMAT_B8G8R8A8_UNORM;
    return result == VK_SUCCESS;
}

static VkPresentModeKHR mode(VvVk *v, const VvVkWindow *w) {
    uint32_t count = 16;
    VkPresentModeKHR all[16];
    const VkResult result = vkGetPhysicalDeviceSurfacePresentModesKHR(v->physical, w->surface, &count, all);
    for (uint32_t i = 0; w->options.paced && (result == VK_SUCCESS || result == VK_INCOMPLETE) && i < count;
        ++i)
        if (all[i] == VK_PRESENT_MODE_MAILBOX_KHR) return all[i];
    return VK_PRESENT_MODE_FIFO_KHR;
}

static VkCompositeAlphaFlagBitsKHR alpha(VvVkWindow *w, VkCompositeAlphaFlagsKHR able) {
    w->blended = w->options.transparent &&
        (able & (VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR | VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR));
    if (w->blended)
        return able & VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR ? VK_COMPOSITE_ALPHA_PRE_MULTIPLIED_BIT_KHR :
            VK_COMPOSITE_ALPHA_INHERIT_BIT_KHR;
    if (able & VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR) return VK_COMPOSITE_ALPHA_OPAQUE_BIT_KHR;
    return (VkCompositeAlphaFlagBitsKHR)(able & (0u - able));
}

static uint32_t limit(uint32_t value, uint32_t low, uint32_t high) {
    return value < low ? low : value > high ? high : value;
}

static bool images(VvVk *v, VvVkWindow *w, VkFormat kind) {
    uint32_t count = 0;
    GPU(vkGetSwapchainImagesKHR(v->device, w->swapchain, &count, NULL));
    VkImage *handles = count ? calloc(count, sizeof(*handles)) : NULL;
    w->images = handles ? calloc(count, sizeof(*w->images)) : NULL;
    bool ok = w->images && vkGetSwapchainImagesKHR(v->device, w->swapchain, &count, handles) == VK_SUCCESS;
    if (ok) w->image_count = count;
    for (uint32_t i = 0; ok && i < count; ++i) {
        GpuImage *image = &w->images[i];
        const VkSemaphoreCreateInfo semaphore = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        ok = gpu_view(v, handles[i], kind, &image->view);
        const VkFramebufferCreateInfo frame = {.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
            .renderPass = w->target->render, .attachmentCount = 1, .pAttachments = &image->view,
            .width = w->extent.width, .height = w->extent.height, .layers = 1};
        ok = ok && vkCreateFramebuffer(v->device, &frame, NULL, &image->frame) == VK_SUCCESS &&
             vkCreateSemaphore(v->device, &semaphore, NULL, &image->done) == VK_SUCCESS;
    }
    free(handles);
    return ok;
}

bool gpu_swap(VvVk *v, VvVkWindow *w, unsigned width, unsigned height) {
    VkSurfaceCapabilitiesKHR able;
    VkSurfaceFormatKHR kind;
    GPU(vkQueueWaitIdle(v->queue));
    images_free(v, w);
    GPU(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(v->physical, w->surface, &able));
    w->extent = able.currentExtent;
    if (w->extent.width == UINT32_MAX) w->extent = (VkExtent2D){
        limit(width, able.minImageExtent.width, able.maxImageExtent.width),
        limit(height, able.minImageExtent.height, able.maxImageExtent.height)};
    if (!w->extent.width || !w->extent.height) { gpu_swap_free(v, w); return true; }
    if (!format(v, w->surface, &kind) || !(w->target = gpu_target(v, kind.format))) return false;
    const uint32_t wanted = able.minImageCount < 3 ? 3 : able.minImageCount;
    const VkSwapchainKHR old = w->swapchain;
    const VkSwapchainCreateInfoKHR info = {.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = w->surface, .minImageCount = able.maxImageCount &&
        wanted > able.maxImageCount ? able.maxImageCount : wanted, .imageFormat = kind.format,
        .imageColorSpace = kind.colorSpace, .imageExtent = w->extent, .imageArrayLayers = 1,
        .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, .preTransform = able.currentTransform,
        .compositeAlpha = alpha(w, able.supportedCompositeAlpha), .presentMode = mode(v, w),
        .clipped = VK_TRUE, .oldSwapchain = old};
    w->swapchain = VK_NULL_HANDLE;
    const VkResult result = vkCreateSwapchainKHR(v->device, &info, NULL, &w->swapchain);
    vkDestroySwapchainKHR(v->device, old, NULL);
    GPU(result);
    w->width = width;
    w->height = height;
    w->rebuild = false;
    return images(v, w, kind.format);
}
#else
typedef int vivid_vulkan_swap_unused;
#endif

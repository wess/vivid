#ifndef VIVID_VULKAN_H
#define VIVID_VULKAN_H
#include "../internal.h"
#include <vulkan/vulkan.h>

typedef struct VvVk VvVk;
typedef struct VvVkWindow VvVkWindow;
typedef VkResult (*VvVkSurface)(VkInstance instance, void *window, VkSurfaceKHR *surface);

VvVk *vv_vk_open(const char *extension);
void vv_vk_close(VvVk *vk);
bool vv_vk_about(const VvVk *vk, VividGpu *out);
typedef struct {
    bool transparent;
    bool paced; /* The host waits for the compositor, so presenting never needs to. */
} VvVkOptions;
VvVkWindow *vv_vk_window(VvVk *vk, VvVkSurface create, void *window, VvVkOptions options);
void vv_vk_window_close(VvVk *vk, VvVkWindow *window);
bool vv_vk_shrink(VvVk *vk, VvVkWindow *window);
/* One when a frame was submitted, zero when the window was not ready, below zero on failure. */
int vv_vk_draw(VvVk *vk, VvVkWindow *window, Vivid *ui, unsigned width, unsigned height);
#endif

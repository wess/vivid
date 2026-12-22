#ifndef VIVID_VULKAN_H
#define VIVID_VULKAN_H
#include "../internal.h"
#include <vulkan/vulkan.h>

typedef struct VvVk VvVk;
typedef VkResult (*VvSurface)(VkInstance, void *, VkSurfaceKHR *);
VvVk *vv_vk_open(const char *extension, VvSurface create_surface, void *window, unsigned capacity);
void vv_vk_close(VvVk *vk);
int vv_vk_draw(VvVk *vk, Vivid *ui, unsigned w, unsigned h);
#endif

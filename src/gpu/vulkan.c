#if defined(__linux__)
#include "vulkan/parts.h"

VvVk *vv_vk_open(const char *extension) {
    VvVk *v = calloc(1, sizeof(*v));
    if (!v) return NULL;
    const char *extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, extension,
        VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME};
    v->describes = gpu_describes();
    const VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pApplicationName = "Vivid",
                                   .apiVersion = VK_API_VERSION_1_0};
    const VkInstanceCreateInfo info = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &app, .enabledExtensionCount = v->describes ? 3 : 2,
        .ppEnabledExtensionNames = extensions};
    const VkResult result = vkCreateInstance(&info, NULL, &v->instance);
    if (result == VK_SUCCESS) return v;
    fprintf(stderr, "Vulkan is not available (%d)\n", (int)result);
    free(v);
    return NULL;
}

void vv_vk_close(VvVk *v) {
    if (!v) return;
    if (v->device) {
        vkDeviceWaitIdle(v->device);
        gpu_textures_free(v);
        for (unsigned i = 0; i < v->target_count; ++i) {
            vkDestroyPipeline(v->device, v->targets[i].pipeline, NULL);
            vkDestroyRenderPass(v->device, v->targets[i].render, NULL);
        }
        vkDestroyPipelineLayout(v->device, v->layout, NULL);
        vkDestroyDescriptorSetLayout(v->device, v->binding, NULL);
        vkDestroySampler(v->device, v->sampler, NULL);
        vkDestroyDevice(v->device, NULL);
    }
    vkDestroyInstance(v->instance, NULL);
    free(v);
}

static bool frame_open(VvVk *v, GpuFrame *f) {
    const VkCommandPoolCreateInfo pool = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
        .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT, .queueFamilyIndex = v->family};
    const VkFenceCreateInfo fence = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
        .flags = VK_FENCE_CREATE_SIGNALED_BIT};
    const VkSemaphoreCreateInfo semaphore = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    GPU(vkCreateCommandPool(v->device, &pool, NULL, &f->pool));
    const VkCommandBufferAllocateInfo command = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
                                                 .commandPool = f->pool, .commandBufferCount = 1};
    GPU(vkAllocateCommandBuffers(v->device, &command, &f->command));
    GPU(vkCreateFence(v->device, &fence, NULL, &f->fence));
    GPU(vkCreateSemaphore(v->device, &semaphore, NULL, &f->ready));
    return true;
}

VvVkWindow *vv_vk_window(VvVk *v, VvVkSurface create, void *window, VvVkOptions options) {
    VvVkWindow *w = calloc(1, sizeof(*w));
    if (!w) return NULL;
    w->options = options;
    bool ok = create(v->instance, window, &w->surface) == VK_SUCCESS && gpu_device(v, w->surface);
    for (unsigned i = 0; ok && i < GPU_FRAMES; ++i) ok = frame_open(v, &w->frames[i]);
    if (ok) return w;
    vv_vk_window_close(v, w);
    return NULL;
}

void vv_vk_window_close(VvVk *v, VvVkWindow *w) {
    if (!w) return;
    if (v->device) {
        vkDeviceWaitIdle(v->device);
        gpu_swap_free(v, w);
        for (unsigned i = 0; i < GPU_FRAMES; ++i) {
            GpuFrame *f = &w->frames[i];
            gpu_buffer_free(v, &f->instances);
            gpu_buffer_free(v, &f->staging);
            vkDestroySemaphore(v->device, f->ready, NULL);
            vkDestroyFence(v->device, f->fence, NULL);
            vkDestroyCommandPool(v->device, f->pool, NULL);
        }
    }
    vkDestroySurfaceKHR(v->instance, w->surface, NULL);
    free(w);
}

bool vv_vk_shrink(VvVk *v, VvVkWindow *w) {
    if (!w || !w->swapchain) return false;
    vkDeviceWaitIdle(v->device);
    gpu_swap_free(v, w);
    for (unsigned i = 0; i < GPU_FRAMES; ++i) {
        gpu_buffer_free(v, &w->frames[i].instances);
        gpu_buffer_free(v, &w->frames[i].staging);
    }
    return true;
}

static void record(VvVk *v, const VvVkWindow *w, const GpuFrame *f, const Vivid *ui, uint32_t image) {
    const VividColor c = ui->app.clear;
    const float a = w->blended ? c.a : 1;
    const VkClearValue clear = {.color.float32 = {c.r * a, c.g * a, c.b * a, a}};
    const VkRect2D all = {{0, 0}, w->extent};
    const VkViewport viewport = {0, 0, (float)w->extent.width, (float)w->extent.height, 0, 1};
    const VkRenderPassBeginInfo pass = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = w->target->render, .framebuffer = w->images[image].frame, .renderArea = all,
        .clearValueCount = 1, .pClearValues = &clear};
    const VkDeviceSize start = 0;
    const float size[2] = {ui->width, ui->height};
    vkCmdBeginRenderPass(f->command, &pass, VK_SUBPASS_CONTENTS_INLINE);
    vkCmdSetViewport(f->command, 0, 1, &viewport);
    vkCmdSetScissor(f->command, 0, 1, &all);
    vkCmdBindPipeline(f->command, VK_PIPELINE_BIND_POINT_GRAPHICS, w->target->pipeline);
    vkCmdBindVertexBuffers(f->command, 0, 1, &f->instances.buffer, &start);
    vkCmdPushConstants(f->command, v->layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(size), size);
    for (unsigned i = 0; i < ui->batch_count; ++i) {
        const VkDescriptorSet set = gpu_set(v, ui->batches[i].texture);
        if (!set || !ui->batches[i].count) continue;
        vkCmdBindDescriptorSets(f->command, VK_PIPELINE_BIND_POINT_GRAPHICS, v->layout, 0, 1, &set, 0, NULL);
        vkCmdDraw(f->command, 4, ui->batches[i].count, 0, ui->batches[i].first);
    }
    vkCmdEndRenderPass(f->command);
}

static bool submit(VvVk *v, const VvVkWindow *w, GpuFrame *f, Vivid *ui, uint32_t image) {
    const VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                                            .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    const VkPipelineStageFlags stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    const size_t bytes = ui->instance_count * sizeof(VvInstance);
    const VkSubmitInfo info = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .waitSemaphoreCount = 1,
        .pWaitSemaphores = &f->ready, .pWaitDstStageMask = &stage, .commandBufferCount = 1,
        .pCommandBuffers = &f->command, .signalSemaphoreCount = 1,
        .pSignalSemaphores = &w->images[image].done};
    GPU(vkResetCommandPool(v->device, f->pool, 0));
    GPU(vkBeginCommandBuffer(f->command, &begin));
    if (!gpu_upload(v, ui->hub, f) || !gpu_fit(v, &f->instances, VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, bytes))
        return false;
    if (bytes) memcpy(f->instances.mapped, ui->instances, bytes);
    record(v, w, f, ui, image);
    GPU(vkEndCommandBuffer(f->command));
    GPU(vkResetFences(v->device, 1, &f->fence));
    GPU(vkQueueSubmit(v->queue, 1, &info, f->fence));
    return true;
}

int vv_vk_draw(VvVk *v, VvVkWindow *w, Vivid *ui, unsigned width, unsigned height) {
    const uint64_t patience = 1000000000; /* A hidden window may never get an image back. */
    if ((!w->swapchain || w->rebuild || w->width != width || w->height != height) &&
            !gpu_swap(v, w, width, height)) return -1;
    if (!w->swapchain) return 0;
    GpuFrame *f = &w->frames[w->index % GPU_FRAMES];
    uint32_t image;
    if (vkWaitForFences(v->device, 1, &f->fence, VK_TRUE, UINT64_MAX) != VK_SUCCESS) return -1;
    VkResult status = vkAcquireNextImageKHR(v->device, w->swapchain, patience, f->ready,
        VK_NULL_HANDLE, &image);
    if (status == VK_TIMEOUT || status == VK_NOT_READY) return 0;
    if (status == VK_ERROR_OUT_OF_DATE_KHR) { w->rebuild = true; return 0; }
    if (status != VK_SUCCESS && status != VK_SUBOPTIMAL_KHR) return -1;
    w->rebuild = status == VK_SUBOPTIMAL_KHR;
    if (!submit(v, w, f, ui, image)) return -1;
    w->index++;
    const VkPresentInfoKHR present = {.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, .waitSemaphoreCount = 1,
        .pWaitSemaphores = &w->images[image].done, .swapchainCount = 1, .pSwapchains = &w->swapchain,
        .pImageIndices = &image};
    status = vkQueuePresentKHR(v->queue, &present);
    if (status == VK_ERROR_OUT_OF_DATE_KHR || status == VK_SUBOPTIMAL_KHR) w->rebuild = true;
    else if (status != VK_SUCCESS) return -1;
    return status == VK_ERROR_OUT_OF_DATE_KHR ? 0 : 1;
}
#else
typedef int vivid_vulkan_unused;
#endif

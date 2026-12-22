#if defined(__linux__)
#include "vulkan.h"
#include "spirv.h"

typedef struct {
    VkImage image;
    VkImageView view;
    VkFramebuffer framebuffer;
    VkSemaphore done;
} SwapImage;

struct VvVk {
    VkInstance instance;
    VkSurfaceKHR surface;
    VkPhysicalDevice physical;
    VkDevice device;
    VkQueue queue;
    uint32_t family;
    VkSwapchainKHR swapchain;
    VkRenderPass render;
    VkPipeline pipeline;
    SwapImage *images;
    uint32_t image_count;
    VkExtent2D extent;
    unsigned width, height;
    VkCommandPool pool;
    VkCommandBuffer command;
    VkFence fence;
    VkSemaphore ready;
    VkBuffer upload;
    VkDeviceMemory upload_mem, texture_mem;
    VkDeviceSize texture_offset;
    uint8_t *mapped;
    VkImage texture;
    VkImageView view;
    VkSampler sampler;
    VkDescriptorPool descriptors;
    VkDescriptorSetLayout binding;
    VkDescriptorSet set;
    VkPipelineLayout layout;
    uint64_t revision;
    bool rebuild;
};

#define VV_VK(call) do { VkResult status = (call); if (status != VK_SUCCESS) { \
    fprintf(stderr, "%s failed (%d)\n", #call, (int)status); return false; } } while (0)

static bool device(VvVk *v, const char *extension, VvSurface surface, void *window) {
    const char *extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, extension};
    VkApplicationInfo app = {.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO,
                             .pApplicationName = "Vivid", .apiVersion = VK_API_VERSION_1_0};
    VkInstanceCreateInfo init = {.sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
                                 .pApplicationInfo = &app, .enabledExtensionCount = 2,
                                 .ppEnabledExtensionNames = extensions};
    VV_VK(vkCreateInstance(&init, NULL, &v->instance));
    VV_VK(surface(v->instance, window, &v->surface));
    uint32_t count = 0;
    VV_VK(vkEnumeratePhysicalDevices(v->instance, &count, NULL));
    if (!count) return false;
    VkPhysicalDevice *devices = calloc(count, sizeof(*devices));
    if (!devices) return false;
    VkResult result = vkEnumeratePhysicalDevices(v->instance, &count, devices);
    int best = -1;
    for (uint32_t i = 0; result == VK_SUCCESS && i < count; ++i) {
        VkPhysicalDeviceProperties info;
        vkGetPhysicalDeviceProperties(devices[i], &info);
        const int rank = info.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 3 :
                         info.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 4 : 1;
        if (rank <= best) continue;
        uint32_t families = 0, extension_count = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &families, NULL);
        if (vkEnumerateDeviceExtensionProperties(devices[i], NULL, &extension_count, NULL) != VK_SUCCESS ||
            !extension_count || !families) continue;
        VkExtensionProperties *available = calloc(extension_count, sizeof(*available));
        VkQueueFamilyProperties *props = calloc(families, sizeof(*props));
        bool swapchain = false;
        if (available && vkEnumerateDeviceExtensionProperties(devices[i], NULL, &extension_count,
                                                               available) == VK_SUCCESS)
            for (uint32_t j = 0; j < extension_count; ++j)
                if (!strcmp(available[j].extensionName, VK_KHR_SWAPCHAIN_EXTENSION_NAME)) swapchain = true;
        free(available);
        if (props && swapchain) {
            vkGetPhysicalDeviceQueueFamilyProperties(devices[i], &families, props);
            for (uint32_t j = 0; j < families; ++j) {
                VkBool32 supported = VK_FALSE;
                if ((props[j].queueFlags & VK_QUEUE_GRAPHICS_BIT) &&
                    vkGetPhysicalDeviceSurfaceSupportKHR(devices[i], j, v->surface, &supported) == VK_SUCCESS &&
                    supported) {
                    best = rank;
                    v->physical = devices[i];
                    v->family = j;
                    break;
                }
            }
        }
        free(props);
    }
    free(devices);
    if (!v->physical) return false;
    const float priority = 1;
    VkDeviceQueueCreateInfo queue = {.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO,
                                    .queueFamilyIndex = v->family, .queueCount = 1,
                                    .pQueuePriorities = &priority};
    const char *swap = VK_KHR_SWAPCHAIN_EXTENSION_NAME;
    VkDeviceCreateInfo info = {.sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO, .queueCreateInfoCount = 1,
                               .pQueueCreateInfos = &queue, .enabledExtensionCount = 1,
                               .ppEnabledExtensionNames = &swap};
    VV_VK(vkCreateDevice(v->physical, &info, NULL, &v->device));
    vkGetDeviceQueue(v->device, v->family, 0, &v->queue);
    return true;
}

static bool allocate(VvVk *v, VkMemoryRequirements req, VkMemoryPropertyFlags flags, VkDeviceMemory *mem) {
    VkPhysicalDeviceMemoryProperties props;
    vkGetPhysicalDeviceMemoryProperties(v->physical, &props);
    uint32_t i;
    for (i = 0; i < props.memoryTypeCount; ++i)
        if ((req.memoryTypeBits & (1u << i)) && (props.memoryTypes[i].propertyFlags & flags) == flags) break;
    if (i == props.memoryTypeCount) return false;
    VkMemoryAllocateInfo info = {.sType = VK_STRUCTURE_TYPE_MEMORY_ALLOCATE_INFO,
                                 .allocationSize = req.size, .memoryTypeIndex = i};
    VV_VK(vkAllocateMemory(v->device, &info, NULL, mem));
    return true;
}

static bool image_view(VvVk *v, VkImage image, VkFormat format, VkImageView *out) {
    VkImageViewCreateInfo info = {.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
                                 .image = image, .viewType = VK_IMAGE_VIEW_TYPE_2D, .format = format,
                                 .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    VV_VK(vkCreateImageView(v->device, &info, NULL, out));
    return true;
}

static bool resources(VvVk *v, unsigned capacity) {
    VkCommandPoolCreateInfo pool = {.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO,
                                    .queueFamilyIndex = v->family};
    VV_VK(vkCreateCommandPool(v->device, &pool, NULL, &v->pool));
    VkCommandBufferAllocateInfo command = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO,
                                            .commandPool = v->pool, .commandBufferCount = 1};
    VV_VK(vkAllocateCommandBuffers(v->device, &command, &v->command));
    VkFenceCreateInfo fence = {.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO,
                               .flags = VK_FENCE_CREATE_SIGNALED_BIT};
    VV_VK(vkCreateFence(v->device, &fence, NULL, &v->fence));
    VkSemaphoreCreateInfo semaphore = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
    VV_VK(vkCreateSemaphore(v->device, &semaphore, NULL, &v->ready));
    v->texture_offset = capacity * sizeof(VvInstance);
    VkBufferCreateInfo upload = {.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
                                  .size = v->texture_offset + VV_ATLAS_BYTES,
                                  .usage = VK_BUFFER_USAGE_VERTEX_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT};
    VV_VK(vkCreateBuffer(v->device, &upload, NULL, &v->upload));
    VkMemoryRequirements req;
    vkGetBufferMemoryRequirements(v->device, v->upload, &req);
    if (!allocate(v, req, VK_MEMORY_PROPERTY_HOST_VISIBLE_BIT | VK_MEMORY_PROPERTY_HOST_COHERENT_BIT,
                  &v->upload_mem)) return false;
    VV_VK(vkBindBufferMemory(v->device, v->upload, v->upload_mem, 0));
    void *mapped = NULL;
    VV_VK(vkMapMemory(v->device, v->upload_mem, 0, VK_WHOLE_SIZE, 0, &mapped));
    v->mapped = mapped;
    VkImageCreateInfo texture = {.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO, .imageType = VK_IMAGE_TYPE_2D,
                                  .format = VK_FORMAT_R8G8B8A8_UNORM, .extent = {VV_ATLAS, VV_ATLAS, 1},
                                  .mipLevels = 1, .arrayLayers = 1, .samples = VK_SAMPLE_COUNT_1_BIT,
                                  .usage = VK_IMAGE_USAGE_TRANSFER_DST_BIT | VK_IMAGE_USAGE_SAMPLED_BIT};
    VV_VK(vkCreateImage(v->device, &texture, NULL, &v->texture));
    vkGetImageMemoryRequirements(v->device, v->texture, &req);
    if (!allocate(v, req, VK_MEMORY_PROPERTY_DEVICE_LOCAL_BIT, &v->texture_mem)) return false;
    VV_VK(vkBindImageMemory(v->device, v->texture, v->texture_mem, 0));
    if (!image_view(v, v->texture, texture.format, &v->view)) return false;
    VkSamplerCreateInfo sampler = {.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_LINEAR, .minFilter = VK_FILTER_LINEAR,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE};
    VV_VK(vkCreateSampler(v->device, &sampler, NULL, &v->sampler));
    VkDescriptorSetLayoutBinding binding = {0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1,
                                            VK_SHADER_STAGE_FRAGMENT_BIT, NULL};
    VkDescriptorSetLayoutCreateInfo desc = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                                            .bindingCount = 1, .pBindings = &binding};
    VV_VK(vkCreateDescriptorSetLayout(v->device, &desc, NULL, &v->binding));
    VkDescriptorPoolSize size = {VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1};
    VkDescriptorPoolCreateInfo desc_pool = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO,
        .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &size};
    VV_VK(vkCreateDescriptorPool(v->device, &desc_pool, NULL, &v->descriptors));
    VkDescriptorSetAllocateInfo set = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO,
        .descriptorPool = v->descriptors, .descriptorSetCount = 1, .pSetLayouts = &v->binding};
    VV_VK(vkAllocateDescriptorSets(v->device, &set, &v->set));
    VkDescriptorImageInfo tex = {v->sampler, v->view, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL};
    VkWriteDescriptorSet write = {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = v->set,
        .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER,
        .pImageInfo = &tex};
    vkUpdateDescriptorSets(v->device, 1, &write, 0, NULL);
    const VkPushConstantRange viewport = {VK_SHADER_STAGE_VERTEX_BIT, 0, 2 * sizeof(float)};
    VkPipelineLayoutCreateInfo layout = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1, .pSetLayouts = &v->binding, .pushConstantRangeCount = 1,
        .pPushConstantRanges = &viewport};
    VV_VK(vkCreatePipelineLayout(v->device, &layout, NULL, &v->layout));
    return true;
}

static bool pipeline(VvVk *v, VkFormat format) {
    VkAttachmentDescription target = {.format = format, .samples = VK_SAMPLE_COUNT_1_BIT,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED, .finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR};
    VkAttachmentReference color = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    VkSubpassDescription pass = {.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
                                 .colorAttachmentCount = 1, .pColorAttachments = &color};
    VkSubpassDependency dep = {.srcSubpass = VK_SUBPASS_EXTERNAL, .dstSubpass = 0,
        .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT};
    VkRenderPassCreateInfo rp = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
        .attachmentCount = 1, .pAttachments = &target, .subpassCount = 1, .pSubpasses = &pass,
        .dependencyCount = 1, .pDependencies = &dep};
    VV_VK(vkCreateRenderPass(v->device, &rp, NULL, &v->render));
    VkShaderModuleCreateInfo shader = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
                                       .codeSize = sizeof(vv_spv_vertex), .pCode = vv_spv_vertex};
    VkShaderModule vs, fs;
    VV_VK(vkCreateShaderModule(v->device, &shader, NULL, &vs));
    shader.codeSize = sizeof(vv_spv_fragment); shader.pCode = vv_spv_fragment;
    if (vkCreateShaderModule(v->device, &shader, NULL, &fs) != VK_SUCCESS) {
        vkDestroyShaderModule(v->device, vs, NULL);
        return false;
    }
    VkPipelineShaderStageCreateInfo stages[] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
         .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = vs, .pName = "main"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
         .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = fs, .pName = "main"}};
    VkVertexInputBindingDescription input = {0, sizeof(VvInstance), VK_VERTEX_INPUT_RATE_INSTANCE};
#define VV_VK_ATTR(i, member) {i, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(VvInstance, member)},
    VkVertexInputAttributeDescription attrs[] = {VV_ATTRIBUTES(VV_VK_ATTR)};
#undef VV_VK_ATTR
    VkPipelineVertexInputStateCreateInfo vertex = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = 1, .pVertexBindingDescriptions = &input,
        .vertexAttributeDescriptionCount = sizeof(attrs) / sizeof(*attrs), .pVertexAttributeDescriptions = attrs};
    VkPipelineInputAssemblyStateCreateInfo assembly = {.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP};
    VkPipelineViewportStateCreateInfo viewport = {.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
                                                   .viewportCount = 1, .scissorCount = 1};
    VkPipelineRasterizationStateCreateInfo raster = {.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL, .lineWidth = 1};
    VkPipelineMultisampleStateCreateInfo samples = {.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
                                                    .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};
    VkPipelineColorBlendAttachmentState blend = {.blendEnable = VK_TRUE,
        .srcColorBlendFactor = VK_BLEND_FACTOR_SRC_ALPHA, .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE, .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT |
                          VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT};
    VkPipelineColorBlendStateCreateInfo colors = {.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO,
                                                   .attachmentCount = 1, .pAttachments = &blend};
    const VkDynamicState states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    VkPipelineDynamicStateCreateInfo dynamic = {.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO,
                                                 .dynamicStateCount = 2, .pDynamicStates = states};
    VkGraphicsPipelineCreateInfo info = {.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .stageCount = 2, .pStages = stages, .pVertexInputState = &vertex, .pInputAssemblyState = &assembly,
        .pViewportState = &viewport, .pRasterizationState = &raster, .pMultisampleState = &samples,
        .pColorBlendState = &colors, .pDynamicState = &dynamic, .layout = v->layout, .renderPass = v->render};
    VkResult result = vkCreateGraphicsPipelines(v->device, VK_NULL_HANDLE, 1, &info, NULL, &v->pipeline);
    vkDestroyShaderModule(v->device, fs, NULL);
    vkDestroyShaderModule(v->device, vs, NULL);
    return result == VK_SUCCESS;
}

static void swap_close(VvVk *v) {
    for (uint32_t i = 0; i < v->image_count; ++i) {
        vkDestroyFramebuffer(v->device, v->images[i].framebuffer, NULL);
        vkDestroyImageView(v->device, v->images[i].view, NULL);
        vkDestroySemaphore(v->device, v->images[i].done, NULL);
    }
    free(v->images); v->images = NULL; v->image_count = 0;
    vkDestroySwapchainKHR(v->device, v->swapchain, NULL); v->swapchain = VK_NULL_HANDLE;
    vkDestroyPipeline(v->device, v->pipeline, NULL); v->pipeline = VK_NULL_HANDLE;
    vkDestroyRenderPass(v->device, v->render, NULL); v->render = VK_NULL_HANDLE;
}

static uint32_t clamp_u32(uint32_t value, uint32_t lo, uint32_t hi) {
    return value < lo ? lo : value > hi ? hi : value;
}

static bool swap_open(VvVk *v, unsigned w, unsigned h) {
    VV_VK(vkDeviceWaitIdle(v->device));
    swap_close(v);
    VkSurfaceCapabilitiesKHR caps;
    VV_VK(vkGetPhysicalDeviceSurfaceCapabilitiesKHR(v->physical, v->surface, &caps));
    v->extent = caps.currentExtent;
    if (v->extent.width == UINT32_MAX) v->extent = (VkExtent2D){
        clamp_u32(w, caps.minImageExtent.width, caps.maxImageExtent.width),
        clamp_u32(h, caps.minImageExtent.height, caps.maxImageExtent.height)};
    if (!v->extent.width || !v->extent.height) return true;
    uint32_t count = 0;
    VV_VK(vkGetPhysicalDeviceSurfaceFormatsKHR(v->physical, v->surface, &count, NULL));
    if (!count) return false;
    VkSurfaceFormatKHR *formats = calloc(count, sizeof(*formats));
    if (!formats) return false;
    VkResult result = vkGetPhysicalDeviceSurfaceFormatsKHR(v->physical, v->surface, &count, formats);
    VkSurfaceFormatKHR format = formats[0];
    for (uint32_t i = 0; result == VK_SUCCESS && i < count; ++i)
        if (formats[i].format == VK_FORMAT_B8G8R8A8_UNORM ||
            formats[i].format == VK_FORMAT_R8G8B8A8_UNORM) { format = formats[i]; break; }
    free(formats);
    if (result != VK_SUCCESS) return false;
    if (format.format == VK_FORMAT_UNDEFINED) format.format = VK_FORMAT_B8G8R8A8_UNORM;
    const uint32_t alpha = caps.supportedCompositeAlpha & (0u - caps.supportedCompositeAlpha);
    const uint32_t wanted = caps.minImageCount < 2 ? 2 : caps.minImageCount;
    const uint32_t images = caps.maxImageCount && wanted > caps.maxImageCount ? caps.maxImageCount : wanted;
    VkSwapchainCreateInfoKHR swap = {.sType = VK_STRUCTURE_TYPE_SWAPCHAIN_CREATE_INFO_KHR,
        .surface = v->surface, .minImageCount = images, .imageFormat = format.format,
        .imageColorSpace = format.colorSpace, .imageExtent = v->extent, .imageArrayLayers = 1,
        .imageUsage = VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT, .preTransform = caps.currentTransform,
        .compositeAlpha = (VkCompositeAlphaFlagBitsKHR)alpha, .presentMode = VK_PRESENT_MODE_FIFO_KHR,
        .clipped = VK_TRUE};
    VV_VK(vkCreateSwapchainKHR(v->device, &swap, NULL, &v->swapchain));
    if (!pipeline(v, format.format)) return false;
    VV_VK(vkGetSwapchainImagesKHR(v->device, v->swapchain, &count, NULL));
    VkImage *handles = calloc(count, sizeof(*handles));
    if (!handles) return false;
    result = vkGetSwapchainImagesKHR(v->device, v->swapchain, &count, handles);
    v->images = result == VK_SUCCESS ? calloc(count, sizeof(*v->images)) : NULL;
    if (!v->images) { free(handles); return false; }
    v->image_count = count;
    for (uint32_t i = 0; i < count; ++i) v->images[i].image = handles[i];
    free(handles);
    for (uint32_t i = 0; i < count; ++i) {
        SwapImage *image = &v->images[i];
        if (!image_view(v, image->image, format.format, &image->view)) return false;
        VkFramebufferCreateInfo fb = {.sType = VK_STRUCTURE_TYPE_FRAMEBUFFER_CREATE_INFO,
            .renderPass = v->render, .attachmentCount = 1, .pAttachments = &image->view,
            .width = v->extent.width, .height = v->extent.height, .layers = 1};
        VV_VK(vkCreateFramebuffer(v->device, &fb, NULL, &image->framebuffer));
        VkSemaphoreCreateInfo semaphore = {.sType = VK_STRUCTURE_TYPE_SEMAPHORE_CREATE_INFO};
        VV_VK(vkCreateSemaphore(v->device, &semaphore, NULL, &image->done));
    }
    v->width = w; v->height = h;
    v->rebuild = false;
    return true;
}

VvVk *vv_vk_open(const char *extension, VvSurface surface, void *window, unsigned capacity) {
    VvVk *v = calloc(1, sizeof(*v));
    if (!v) return NULL;
    if (!device(v, extension, surface, window) || !resources(v, capacity)) {
        vv_vk_close(v);
        return NULL;
    }
    return v;
}

void vv_vk_close(VvVk *v) {
    if (!v) return;
    if (v->device) {
        vkDeviceWaitIdle(v->device);
        swap_close(v);
        vkDestroyPipelineLayout(v->device, v->layout, NULL);
        vkDestroyDescriptorPool(v->device, v->descriptors, NULL);
        vkDestroyDescriptorSetLayout(v->device, v->binding, NULL);
        vkDestroySampler(v->device, v->sampler, NULL);
        vkDestroyImageView(v->device, v->view, NULL);
        vkDestroyImage(v->device, v->texture, NULL);
        vkFreeMemory(v->device, v->texture_mem, NULL);
        if (v->mapped) vkUnmapMemory(v->device, v->upload_mem);
        vkDestroyBuffer(v->device, v->upload, NULL);
        vkFreeMemory(v->device, v->upload_mem, NULL);
        vkDestroySemaphore(v->device, v->ready, NULL);
        vkDestroyFence(v->device, v->fence, NULL);
        vkDestroyCommandPool(v->device, v->pool, NULL);
        vkDestroyDevice(v->device, NULL);
    }
    if (v->surface) vkDestroySurfaceKHR(v->instance, v->surface, NULL);
    if (v->instance) vkDestroyInstance(v->instance, NULL);
    free(v);
}

static void upload_atlas(VvVk *v, const Vivid *ui) {
    unsigned first;
    const unsigned rows = vv_atlas_rows(ui, v->revision, &first);
    if (!rows) return;
    VkImageMemoryBarrier barrier = {.sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER,
        .srcAccessMask = v->revision ? VK_ACCESS_SHADER_READ_BIT : 0, .dstAccessMask = VK_ACCESS_TRANSFER_WRITE_BIT,
        .oldLayout = v->revision ? VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL : VK_IMAGE_LAYOUT_UNDEFINED,
        .newLayout = VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED, .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = v->texture, .subresourceRange = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 1, 0, 1}};
    vkCmdPipelineBarrier(v->command, v->revision ? VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT :
        VK_PIPELINE_STAGE_TOP_OF_PIPE_BIT, VK_PIPELINE_STAGE_TRANSFER_BIT, 0, 0, NULL, 0, NULL, 1, &barrier);
    memcpy(v->mapped + v->texture_offset, ui->atlas + first * VV_ATLAS * 4, rows * VV_ATLAS * 4);
    VkBufferImageCopy copy = {.bufferOffset = v->texture_offset,
        .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1},
        .imageOffset = {0, (int32_t)first, 0}, .imageExtent = {VV_ATLAS, rows, 1}};
    vkCmdCopyBufferToImage(v->command, v->upload, v->texture, barrier.newLayout, 1, &copy);
    barrier.srcAccessMask = barrier.dstAccessMask;
    barrier.dstAccessMask = VK_ACCESS_SHADER_READ_BIT;
    barrier.oldLayout = barrier.newLayout;
    barrier.newLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    vkCmdPipelineBarrier(v->command, VK_PIPELINE_STAGE_TRANSFER_BIT, VK_PIPELINE_STAGE_FRAGMENT_SHADER_BIT,
                         0, 0, NULL, 0, NULL, 1, &barrier);
}

int vv_vk_draw(VvVk *v, Vivid *ui, unsigned w, unsigned h) {
    if ((!v->swapchain || v->rebuild || v->width != w || v->height != h) && !swap_open(v, w, h)) return -1;
    if (!v->swapchain) return 0;
    if (vkWaitForFences(v->device, 1, &v->fence, VK_TRUE, UINT64_MAX) != VK_SUCCESS) return -1;
    uint32_t index;
    VkResult status = vkAcquireNextImageKHR(v->device, v->swapchain, UINT64_MAX, v->ready, VK_NULL_HANDLE, &index);
    if (status == VK_ERROR_OUT_OF_DATE_KHR) { v->rebuild = true; return 0; }
    if (status != VK_SUCCESS && status != VK_SUBOPTIMAL_KHR) return -1;
    v->rebuild = status == VK_SUBOPTIMAL_KHR;
    if (vkResetCommandPool(v->device, v->pool, 0) != VK_SUCCESS) return -1;
    VkCommandBufferBeginInfo begin = {.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO,
                                      .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    if (vkBeginCommandBuffer(v->command, &begin) != VK_SUCCESS) return -1;
    if (v->revision != ui->atlas_revision) upload_atlas(v, ui);
    memcpy(v->mapped, ui->instances, ui->instance_count * sizeof(VvInstance));
    VkClearValue clear = {.color.float32 = {ui->app.clear.r, ui->app.clear.g, ui->app.clear.b, 1}};
    SwapImage *image = &v->images[index];
    VkRect2D scissor = {{0, 0}, v->extent};
    VkRenderPassBeginInfo pass = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_BEGIN_INFO,
        .renderPass = v->render, .framebuffer = image->framebuffer, .renderArea = scissor,
        .clearValueCount = 1, .pClearValues = &clear};
    vkCmdBeginRenderPass(v->command, &pass, VK_SUBPASS_CONTENTS_INLINE);
    VkViewport viewport = {0, 0, (float)v->extent.width, (float)v->extent.height, 0, 1};
    vkCmdSetViewport(v->command, 0, 1, &viewport);
    vkCmdSetScissor(v->command, 0, 1, &scissor);
    vkCmdBindPipeline(v->command, VK_PIPELINE_BIND_POINT_GRAPHICS, v->pipeline);
    VkDeviceSize offset = 0;
    vkCmdBindVertexBuffers(v->command, 0, 1, &v->upload, &offset);
    vkCmdBindDescriptorSets(v->command, VK_PIPELINE_BIND_POINT_GRAPHICS, v->layout, 0, 1, &v->set, 0, NULL);
    const float size[] = {ui->width, ui->height};
    vkCmdPushConstants(v->command, v->layout, VK_SHADER_STAGE_VERTEX_BIT, 0, sizeof(size), size);
    vkCmdDraw(v->command, 4, ui->instance_count, 0, 0);
    vkCmdEndRenderPass(v->command);
    if (vkEndCommandBuffer(v->command) != VK_SUCCESS ||
        vkResetFences(v->device, 1, &v->fence) != VK_SUCCESS) return -1;
    VkPipelineStageFlags stage = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT;
    VkSubmitInfo submit = {.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO, .waitSemaphoreCount = 1,
        .pWaitSemaphores = &v->ready, .pWaitDstStageMask = &stage, .commandBufferCount = 1,
        .pCommandBuffers = &v->command, .signalSemaphoreCount = 1, .pSignalSemaphores = &image->done};
    if (vkQueueSubmit(v->queue, 1, &submit, v->fence) != VK_SUCCESS) return -1;
    v->revision = ui->atlas_revision;
    VkPresentInfoKHR present = {.sType = VK_STRUCTURE_TYPE_PRESENT_INFO_KHR, .waitSemaphoreCount = 1,
        .pWaitSemaphores = &image->done, .swapchainCount = 1, .pSwapchains = &v->swapchain, .pImageIndices = &index};
    status = vkQueuePresentKHR(v->queue, &present);
    if (status == VK_ERROR_OUT_OF_DATE_KHR || status == VK_SUBOPTIMAL_KHR) v->rebuild = true;
    else if (status != VK_SUCCESS) return -1;
    return status == VK_ERROR_OUT_OF_DATE_KHR ? 0 : 1;
}
#else
typedef int vivid_vulkan_unused;
#endif

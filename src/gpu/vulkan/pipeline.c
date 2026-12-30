#if defined(__linux__)
#include "parts.h"
#include "../spirv.h"

bool gpu_layout(VvVk *v) {
    const VkSamplerCreateInfo sampler = {.sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_LINEAR, .minFilter = VK_FILTER_LINEAR,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE};
    GPU(vkCreateSampler(v->device, &sampler, NULL, &v->sampler));
    const VkDescriptorSetLayoutBinding bindings[2] = {
        {0, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL},
        {1, VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, 1, VK_SHADER_STAGE_FRAGMENT_BIT, NULL}};
    const VkDescriptorSetLayoutCreateInfo set = {.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
                                                 .bindingCount = 2, .pBindings = bindings};
    GPU(vkCreateDescriptorSetLayout(v->device, &set, NULL, &v->binding));
    const VkPushConstantRange view = {VK_SHADER_STAGE_VERTEX_BIT, 0, 2 * sizeof(float)};
    const VkPipelineLayoutCreateInfo layout = {.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO,
        .setLayoutCount = 1, .pSetLayouts = &v->binding, .pushConstantRangeCount = 1,
        .pPushConstantRanges = &view};
    GPU(vkCreatePipelineLayout(v->device, &layout, NULL, &v->layout));
    return true;
}

static bool render(VvVk *v, GpuTarget *t) {
    const VkAttachmentDescription target = {.format = t->format, .samples = VK_SAMPLE_COUNT_1_BIT,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR, .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .stencilLoadOp = VK_ATTACHMENT_LOAD_OP_DONT_CARE, .stencilStoreOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED, .finalLayout = VK_IMAGE_LAYOUT_PRESENT_SRC_KHR};
    const VkAttachmentReference color = {0, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL};
    const VkSubpassDescription pass = {.pipelineBindPoint = VK_PIPELINE_BIND_POINT_GRAPHICS,
                                       .colorAttachmentCount = 1, .pColorAttachments = &color};
    const VkSubpassDependency wait = {.srcSubpass = VK_SUBPASS_EXTERNAL, .dstSubpass = 0,
        .srcStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_COLOR_ATTACHMENT_OUTPUT_BIT,
        .dstAccessMask = VK_ACCESS_COLOR_ATTACHMENT_WRITE_BIT};
    const VkRenderPassCreateInfo info = {.sType = VK_STRUCTURE_TYPE_RENDER_PASS_CREATE_INFO,
        .attachmentCount = 1, .pAttachments = &target, .subpassCount = 1, .pSubpasses = &pass,
        .dependencyCount = 1, .pDependencies = &wait};
    GPU(vkCreateRenderPass(v->device, &info, NULL, &t->render));
    return true;
}

static bool shader(VvVk *v, const uint32_t *code, size_t bytes, VkShaderModule *module) {
    const VkShaderModuleCreateInfo info = {.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO,
                                           .codeSize = bytes, .pCode = code};
    GPU(vkCreateShaderModule(v->device, &info, NULL, module));
    return true;
}

static bool pipeline(VvVk *v, GpuTarget *t, VkShaderModule vertex, VkShaderModule fragment) {
    const VkPipelineShaderStageCreateInfo stages[] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
         .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = vertex, .pName = "main"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO,
         .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = fragment, .pName = "main"}};
    const VkVertexInputBindingDescription stream = {0, sizeof(VvInstance), VK_VERTEX_INPUT_RATE_INSTANCE};
#define VECTOR(i, member) {i, 0, VK_FORMAT_R32G32B32A32_SFLOAT, offsetof(VvInstance, member)},
#define PACKED(i, member) {i, 0, VK_FORMAT_R8G8B8A8_UNORM, offsetof(VvInstance, member)},
#define SINGLE(i, member) {i, 0, VK_FORMAT_R32_SFLOAT, offsetof(VvInstance, member)},
    const VkVertexInputAttributeDescription members[] =
        {VV_VECTORS(VECTOR) VV_PACKED(PACKED) VV_SINGLES(SINGLE)};
#undef SINGLE
#undef PACKED
#undef VECTOR
    const VkPipelineVertexInputStateCreateInfo input = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
            .vertexBindingDescriptionCount = 1, .pVertexBindingDescriptions = &stream,
            .vertexAttributeDescriptionCount = sizeof(members) / sizeof(*members),
            .pVertexAttributeDescriptions = members};
    const VkPipelineInputAssemblyStateCreateInfo assembly = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO,
        .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_STRIP};
    const VkPipelineViewportStateCreateInfo viewport =
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO,
        .viewportCount = 1, .scissorCount = 1};
    const VkPipelineRasterizationStateCreateInfo raster = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO,
        .polygonMode = VK_POLYGON_MODE_FILL, .lineWidth = 1};
    const VkPipelineMultisampleStateCreateInfo samples = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO,
            .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};
    const VkPipelineColorBlendAttachmentState blend = {.blendEnable = VK_TRUE,
        .srcColorBlendFactor = VK_BLEND_FACTOR_ONE,
        .dstColorBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE,
        .dstAlphaBlendFactor = VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA,
        .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT |
        VK_COLOR_COMPONENT_A_BIT};
    const VkPipelineColorBlendStateCreateInfo colors = {
        .sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = 1,
            .pAttachments = &blend};
    const VkDynamicState states[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    const VkPipelineDynamicStateCreateInfo dynamic =
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = 2,
        .pDynamicStates = states};
    const VkGraphicsPipelineCreateInfo info = {.sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .stageCount = 2, .pStages = stages, .pVertexInputState = &input, .pInputAssemblyState = &assembly,
        .pViewportState = &viewport, .pRasterizationState = &raster, .pMultisampleState = &samples,
        .pColorBlendState = &colors, .pDynamicState = &dynamic, .layout = v->layout, .renderPass = t->render};
    GPU(vkCreateGraphicsPipelines(v->device, VK_NULL_HANDLE, 1, &info, NULL, &t->pipeline));
    return true;
}

const GpuTarget *gpu_target(VvVk *v, VkFormat format) {
    for (unsigned i = 0; i < v->target_count; ++i) if (v->targets[i].format == format) return &v->targets[i];
    if (v->target_count == GPU_TARGETS) return NULL;
    GpuTarget *t = &v->targets[v->target_count];
    *t = (GpuTarget){.format = format};
    VkShaderModule vertex = VK_NULL_HANDLE, fragment = VK_NULL_HANDLE;
    const bool ok = render(v, t) && shader(v, vv_spv_vertex, sizeof(vv_spv_vertex), &vertex) &&
        shader(v, vv_spv_fragment, sizeof(vv_spv_fragment), &fragment) && pipeline(v, t, vertex, fragment);
    vkDestroyShaderModule(v->device, vertex, NULL);
    vkDestroyShaderModule(v->device, fragment, NULL);
    if (ok) v->target_count++;
    else {
        vkDestroyPipeline(v->device, t->pipeline, NULL);
        vkDestroyRenderPass(v->device, t->render, NULL);
        *t = (GpuTarget){0};
    }
    return ok ? t : NULL;
}
#else
typedef int vivid_vulkan_pipeline_unused;
#endif

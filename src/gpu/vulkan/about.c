#if defined(__linux__)
#include "parts.h"

static const char *maker(uint32_t vendor) {
    switch (vendor) {
        case 0x1002: return "AMD";
        case 0x10de: return "NVIDIA";
        case 0x8086: return "Intel";
        case 0x13b5: return "Arm";
        case 0x5143: return "Qualcomm";
        case 0x14e4: return "Broadcom";
        case 0x106b: return "Apple";
        case VK_VENDOR_ID_MESA: return "Mesa";
        default: return "";
    }
}

bool vv_vk_about(const VvVk *v, VividGpu *out) {
    if (!v->device) return false;
    VkPhysicalDeviceProperties p;
    vkGetPhysicalDeviceProperties(v->physical, &p);
    snprintf(out->name, sizeof(out->name), "%.127s", p.deviceName);
    snprintf(out->driver, sizeof(out->driver), "%s", maker(p.vendorID));
    snprintf(out->version, sizeof(out->version), "%u.%u.%u", VK_VERSION_MAJOR(p.driverVersion),
        VK_VERSION_MINOR(p.driverVersion), VK_VERSION_PATCH(p.driverVersion));
    out->software = p.deviceType == VK_PHYSICAL_DEVICE_TYPE_CPU;
#if defined(VK_KHR_driver_properties)
    PFN_vkGetPhysicalDeviceProperties2KHR ask =
        v->describes ? (PFN_vkGetPhysicalDeviceProperties2KHR)vkGetInstanceProcAddr(v->instance,
        "vkGetPhysicalDeviceProperties2KHR") : NULL;
    VkPhysicalDeviceDriverPropertiesKHR driver =
        {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_DRIVER_PROPERTIES_KHR};
    VkPhysicalDeviceProperties2KHR all = {.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_PROPERTIES_2_KHR,
        .pNext = &driver};
    if (ask) ask(v->physical, &all);
    if (driver.driverName[0]) snprintf(out->driver, sizeof(out->driver), "%.127s", driver.driverName);
    if (driver.driverInfo[0]) snprintf(out->version, sizeof(out->version), "%.63s", driver.driverInfo);
#endif
    return true;
}

bool gpu_describes(void) {
    uint32_t count = 0;
    bool found = false;
    if (vkEnumerateInstanceExtensionProperties(NULL, &count, NULL) != VK_SUCCESS || !count) return false;
    VkExtensionProperties *all = calloc(count, sizeof(*all));
    if (all && vkEnumerateInstanceExtensionProperties(NULL, &count, all) >= VK_SUCCESS)
        for (uint32_t i = 0; i < count; ++i)
            found |= !strcmp(all[i].extensionName, VK_KHR_GET_PHYSICAL_DEVICE_PROPERTIES_2_EXTENSION_NAME);
    free(all);
    return found;
}
#else
typedef int vivid_vulkan_about_unused;
#endif

// PS5 Vulkan glue for DXVK: the driver is RADV, linked into the title (no loader), and
// the swapchain is VK_KHR_display on the console's one display (no window system).
//
// DXVK's SDL3 window layer asks SDL for three things SDL cannot give here; the PS5
// build of DXVK takes them from this file instead (ps5-spike/patches/dxvk):
//   SDL_Vulkan_LoadLibrary            -> dirt2_ps5_vk_load_library
//   SDL_Vulkan_GetInstanceExtensions  -> dirt2_ps5_vk_instance_extensions
//   SDL_Vulkan_CreateSurface          -> dirt2_ps5_vk_create_surface
#define VK_NO_PROTOTYPES
#include <vulkan/vulkan.h>

#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <filesystem>
#include <string>

// The performance panel (L3+R3) is drawn over DXVK's swapchain by a hook around the present.
#define PERF_PANEL_IMPLEMENTATION
#include "perf_panel.h"

#include "recomp/host.h"

extern "C" {

// RADV's entry point, as a title that links the archive gets it.
VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vk_icdGetInstanceProcAddr(VkInstance instance, const char* name);

// What DXVK's loader-less build calls (the Switch port's vulkan_loader.cpp).
VKAPI_ATTR PFN_vkVoidFunction VKAPI_CALL vkGetInstanceProcAddr(VkInstance instance, const char* name) {
    static const bool hooked = [] {
        pp_hook_install(vk_icdGetInstanceProcAddr, 0);  // 0: the game's Present counts the frames
        pp_set_note("CPU game / GPU DXVK busy");
        return true;
    }();
    (void)hooked;
    return pp_hook_lookup(instance, name);
}

bool dirt2_ps5_vk_load_library(const char*) { return true; }

const char* const* dirt2_ps5_vk_instance_extensions(uint32_t* count) {
    static const char* const extensions[] = {VK_KHR_SURFACE_EXTENSION_NAME, VK_KHR_DISPLAY_EXTENSION_NAME};
    *count = 2;
    return extensions;
}

namespace {
uint32_t g_want_w = 0, g_want_h = 0;  // the game's back buffer, from dirt2_ps5_set_output
}

// The size of the picture the game is about to render (its swap chain), so that the console
// outputs that mode and the display does the one scaling: a 1440p picture stretched to 4K by
// the title and then shrunk or stretched again by the monitor looks soft.
extern "C" void dirt2_ps5_set_output(uint32_t width, uint32_t height) {
    g_want_w = width;
    g_want_h = height;
}

namespace {
// The display mode to output: the file "output" in the data folder can name a height (1080,
// 1440, 2160); otherwise the smallest mode that holds the game's picture, 4K if unknown.
uint32_t pick_mode(const VkDisplayModePropertiesKHR* modes, uint32_t count) {
    uint32_t forced = 0;
    const char* root = std::filesystem::exists("/app0/Dirt 2/dirt2_game.exe") ? "/app0/data" : "/data/dirt2";
    if (FILE* f = std::fopen((std::string(root) + "/output").c_str(), "r")) {
        unsigned v = 0;
        if (std::fscanf(f, "%u", &v) == 1) forced = v;
        std::fclose(f);
    }
    uint32_t best = 0, best_area = 0;
    bool have = false;
    for (uint32_t i = 0; i < count; ++i) {
        const auto& r = modes[i].parameters.visibleRegion;
        const uint32_t area = r.width * r.height;
        if (forced) {
            if (r.height == forced && (!have || modes[i].parameters.refreshRate > modes[best].parameters.refreshRate)) {
                best = i;
                have = true;
            }
        } else if (g_want_w && r.width >= g_want_w && r.height >= g_want_h && (!have || area < best_area)) {
            best = i;
            best_area = area;
            have = true;
        }
    }
    if (!have) {  // unknown or too big: the largest mode
        for (uint32_t i = 0; i < count; ++i) {
            const auto& r = modes[i].parameters.visibleRegion;
            if (r.width * r.height > best_area) {
                best = i;
                best_area = r.width * r.height;
            }
        }
    }
    rt::log("ps5 vulkan: game picture %ux%u%s -> display mode %u", g_want_w, g_want_h, forced ? " (output file)" : "", best);
    return best;
}
}  // namespace

// The window is not used: every surface is the display's one plane, in the mode pick_mode chose.
bool dirt2_ps5_vk_create_surface(void* window, VkInstance instance, const VkAllocationCallbacks* allocator, VkSurfaceKHR* surface) {
    (void)window;
#define LOAD(name) const auto name = reinterpret_cast<PFN_##name>(vk_icdGetInstanceProcAddr(instance, #name))
    LOAD(vkEnumeratePhysicalDevices);
    LOAD(vkGetPhysicalDeviceDisplayPropertiesKHR);
    LOAD(vkGetDisplayModePropertiesKHR);
    LOAD(vkCreateDisplayPlaneSurfaceKHR);
#undef LOAD
    if (!vkEnumeratePhysicalDevices || !vkGetPhysicalDeviceDisplayPropertiesKHR || !vkGetDisplayModePropertiesKHR ||
        !vkCreateDisplayPlaneSurfaceKHR) {
        rt::log("ps5 vulkan: the driver has no VK_KHR_display commands");
        return false;
    }
    VkPhysicalDevice physical = VK_NULL_HANDLE;
    uint32_t count = 1;
    VkResult r = vkEnumeratePhysicalDevices(instance, &count, &physical);
    if ((r != VK_SUCCESS && r != VK_INCOMPLETE) || count < 1) {
        rt::log("ps5 vulkan: no physical device (%d)", int(r));
        return false;
    }
    VkDisplayPropertiesKHR display{};
    count = 1;
    r = vkGetPhysicalDeviceDisplayPropertiesKHR(physical, &count, &display);
    if ((r != VK_SUCCESS && r != VK_INCOMPLETE) || count < 1) {
        rt::log("ps5 vulkan: no display (%d)", int(r));
        return false;
    }
    VkDisplayModePropertiesKHR modes[16];
    count = 16;
    r = vkGetDisplayModePropertiesKHR(physical, display.display, &count, modes);
    if ((r != VK_SUCCESS && r != VK_INCOMPLETE) || count < 1) {
        rt::log("ps5 vulkan: the display has no modes (%d)", int(r));
        return false;
    }
    for (uint32_t i = 0; i < count; ++i)
        rt::log("ps5 vulkan: display mode %u: %ux%u at %.3f Hz", i, modes[i].parameters.visibleRegion.width,
                modes[i].parameters.visibleRegion.height, modes[i].parameters.refreshRate / 1000.0);
    const uint32_t mode = pick_mode(modes, count);
    VkDisplaySurfaceCreateInfoKHR info{};
    info.sType = VK_STRUCTURE_TYPE_DISPLAY_SURFACE_CREATE_INFO_KHR;
    info.displayMode = modes[mode].displayMode;
    info.planeIndex = 0;
    info.planeStackIndex = 0;
    info.transform = VK_SURFACE_TRANSFORM_IDENTITY_BIT_KHR;
    info.globalAlpha = 1.0f;
    info.alphaMode = VK_DISPLAY_PLANE_ALPHA_OPAQUE_BIT_KHR;
    info.imageExtent = modes[mode].parameters.visibleRegion;
    r = vkCreateDisplayPlaneSurfaceKHR(instance, &info, allocator, surface);
    rt::log("ps5 vulkan: %s, surface %ux%u: %s (%d)", display.displayName ? display.displayName : "display",
            info.imageExtent.width, info.imageExtent.height, r == VK_SUCCESS ? "created" : "FAILED", int(r));
    return r == VK_SUCCESS;
}

}  // extern "C"

// Once per frame of the game, on the thread that presents it: the panel's CPU time and frame time.
extern "C" void dirt2_ps5_panel_frame() { pp_frame(); }

// From DXVK's swapchain blitter, once per present (patches/dxvk): the time its GPU queue has been idle so far,
// in microseconds, the picture the game rendered, the size it is shown at and the display's height.
extern "C" void dirt2_ps5_panel_present(uint64_t idle_us, uint32_t render_w, uint32_t render_h, uint32_t shown_w,
                                        uint32_t shown_h, uint32_t display_h) {
    static double last_ms = 0;
    static uint64_t last_idle = 0;
    const double now = pp_now_ms();
    if (last_ms > 0 && idle_us >= last_idle) {
        const double busy = (now - last_ms) - double(idle_us - last_idle) / 1000.0;
        pp_gpu_ms(busy > 0 ? busy : 0);  // the part of the frame in which the GPU had work
    }
    last_ms = now;
    last_idle = idle_us;
    if (pp_visible() && shown_h) {
        char video[64], shape[16];
        const double r = double(shown_w) / double(shown_h);
        if (r > 1.75 && r < 1.81) std::snprintf(shape, sizeof shape, "16:9");
        else std::snprintf(shape, sizeof shape, "%.2f:1", r);
        std::snprintf(video, sizeof video, "DXVK %ux%u %s on %up", render_w, render_h, shape, display_h);
        pp_set_video(video);
    }
}

// PS5 host services that are not SDL's: dialogs, save sync and upscaling.
// None of them exist yet on the console; each takes the default the game can run with.
#include <atomic>
#include <cstdint>
#include <cstring>
#include <string>

#include <unistd.h>

#include "../platform.h"
#include "ps5_console.h"
#include "perf_panel.h"
#include "recomp/host.h"

namespace platform {

std::atomic<bool> g_prompt_open{false};

// Name entry: the on-screen keyboard (ps5_console.cpp). One at a time: the game asks again for
// every press of its button while the keyboard is up. The console's own text dialog is not
// reachable from a title (its modules cannot be loaded), so the game draws one itself.
bool prompt_text(const std::string&, const std::string&, const std::string& initial, std::string& result) {
    if (g_prompt_open.exchange(true)) return false;
    result = initial;
    const bool confirmed = ps5::keyboard_run(initial, 14, result);
    rt::log("platform: name entry %s: \"%s\"", confirmed ? "confirmed" : "cancelled", confirmed ? result.c_str() : initial.c_str());
    g_prompt_open = false;
    return confirmed;
}

// No two-button dialog yet: the first option.
int choose(const std::string& title, const std::string& message, const std::string&, const std::string&) {
    rt::log("platform: %s: %s (first option taken)", title.c_str(), message.c_str());
    return 0;
}

bool choose_folder(const std::string&, std::string&) { return false; }
void set_app_icon(const std::string&) {}  // the title folder carries its icon

void cloud_saves_start(const std::string&) {}
void cloud_saves_flush() {}

// No MetalFX here, but the graphics menu's extra Off/On row (shims/frontend) is wanted: on the console it is the
// STATISTICS row, which switches the performance panel (perf_panel.h; L3+R3 does the same).
void metalfx_init() {}
bool metalfx_supported() { return true; }
bool metalfx_enabled() { return pp_visible() != 0; }
void set_metalfx_enabled(bool on) { pp_show(on); }

}  // namespace platform

// DXVK (the console build's swapchain blitter) asks this every frame: its own statistics are never shown, the
// performance panel took their place. Its overlay still draws the on-screen keyboard.
extern "C" bool dirt2_ps5_hud_enabled() { return false; }

// DXVK's overlay (the console build) draws the keyboard from these.
extern "C" bool dirt2_ps5_keyboard_active() { return ps5::keyboard_active(); }
extern "C" int dirt2_ps5_keyboard_state(char* out, int capacity, int* row, int* col) {
    return ps5::keyboard_state(out, capacity, row, col);
}

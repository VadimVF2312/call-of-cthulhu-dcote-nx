// The port's host, as app/main.cpp is on Windows: the SDL2 window and its event loop on Linux; on the Switch no window
// of SDL's, whose EGL surface would take the console's one window from Vulkan. The game runs on its own guest threads
// from kernel::Boot, this thread keeps the controllers and waits for the end.
#include <SDL.h>
#ifndef __SWITCH__
#include <SDL_vulkan.h>
#include <vulkan/vulkan.h>
#endif
#include <windows.h>

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cstdlib>
#include <mutex>
#include <string>
#include <thread>
#include <vector>

#include <imgui.h>
#include <backends/imgui_impl_win32.h>

#include "app/app.h"
#include "common/options.h"
#include "core/input.h"
#include "core/log.h"
#include "gpu/backend.h"
#include "image_symbols.h"
#include "kernel/kernel.h"
#include "pads.h"
#include "port.h"

namespace audio {
void LogState();  // sdl_audio.cpp
}

namespace dispatch {
bool Load(const std::filesystem::path& dll);
}

namespace {

SDL_Window* g_window = nullptr;
std::atomic<int> g_width{1280}, g_height{720};
Uint32 g_apply_event = 0;  // ApplyDisplay from another thread

std::string Narrow(const wchar_t* w) {
    std::string s;
    for (; *w; w++) s += *w < 0x80 ? char(*w) : '?';
    return s;
}

void ApplyNow() {
#ifdef __SWITCH__
    const app::Settings& s = app::Get();
    g_width = s.width && s.height ? int(s.width) : 1280;
    g_height = s.width && s.height ? int(s.height) : 720;
#else
    if (app::Get().display_mode == app::DisplayMode::Windowed) {
        app::Mode out = app::Output();
        SDL_SetWindowFullscreen(g_window, 0);
        SDL_SetWindowSize(g_window, int(out.width), int(out.height));
    } else {
        SDL_SetWindowFullscreen(g_window, SDL_WINDOW_FULLSCREEN_DESKTOP);
    }
    int w = 0, h = 0;
    SDL_Vulkan_GetDrawableSize(g_window, &w, &h);
    g_width = w;
    g_height = h;
#endif
    LOGI("window: %dx%d", g_width.load(), g_height.load());
}

void DumpThreads() {
    gpu::g_capture = true;
    for (auto& t : kernel::Threads()) {
        if (!t->ctx) continue;
        LOGI("thread %X", t->id);
        kernel::LogGuestStack(*t->ctx, 32);
    }
}

// false once the player closed the window
bool HandleEvent(const SDL_Event& e) {
    switch (e.type) {
        case SDL_QUIT: return false;
        case SDL_KEYDOWN:
            if (e.key.keysym.scancode == SDL_SCANCODE_F3 && !e.key.repeat) DumpThreads();
            break;
        case SDL_CONTROLLERDEVICEADDED: port::PadAdded(e.cdevice.which); break;
        case SDL_CONTROLLERDEVICEREMOVED: port::PadRemoved(e.cdevice.which); break;
#ifndef __SWITCH__
        case SDL_WINDOWEVENT:
            if (e.window.event == SDL_WINDOWEVENT_SIZE_CHANGED) {
                int w = 0, h = 0;
                SDL_Vulkan_GetDrawableSize(g_window, &w, &h);
                g_width = w;
                g_height = h;
            }
            break;
#endif
        default:
            if (e.type == g_apply_event) ApplyNow();
            break;
    }
    return true;
}

// COC_WATCHDOG=seconds: where each guest thread is, that often (a hang shows its waits)
void Watchdog() {
    static const int seconds = [] {
        const char* v = std::getenv("COC_WATCHDOG");
        return v ? std::atoi(v) : 0;
    }();
    if (seconds <= 0) return;
    static auto next = std::chrono::steady_clock::now() + std::chrono::seconds(seconds);
    if (std::chrono::steady_clock::now() < next) return;
    next += std::chrono::seconds(seconds);
    audio::LogState();
    for (auto& t : kernel::Threads()) {
        if (!t->ctx) continue;
        LOGR("watchdog: guest thread %X, last indirect call %08X", t->id, t->ctx->last_icall);
        kernel::LogGuestStack(*t->ctx, 48);
    }
    logx::Flush();
}

}  // namespace

void ImGui_ImplWin32_NewFrame() {
    static auto last = std::chrono::steady_clock::now();
    auto now = std::chrono::steady_clock::now();
    ImGuiIO& io = ImGui::GetIO();
    io.DisplaySize = ImVec2(float(g_width), float(g_height));
    io.DeltaTime = std::max(std::chrono::duration<float>(now - last).count(), 1e-4f);
    last = now;
}

namespace app {

std::filesystem::path ExeDir() { return port::HomeDir(); }

int Instance() {
    static const int n = [] {
        size_t at = port::CommandLine().find("--instance");
        return at == std::string::npos ? 0 : std::clamp(std::atoi(port::CommandLine().c_str() + at + 10), 0, 8);
    }();
    return n;
}

void* Window() { return g_window; }

std::recursive_mutex& UiLock() {
    static std::recursive_mutex m;
    return m;
}

void ApplyDisplay() {
    SDL_Event e{};
    e.type = g_apply_event;
    SDL_PushEvent(&e);
}

// the window is up from the start: no splash or handover holds it back
void OpenGameWindow(bool apply) {
    if (apply) ApplyDisplay();
}
bool OpenSplash() { return false; }
// called at every present
void SplashFirstFrame() {
    static std::atomic<bool> seen{false};
    if (!seen.exchange(true)) port::Breadcrumb("first frame");
}
void CloseSplash() {}
bool StartHandover() { return false; }
bool HandingOver() { return false; }
void FinishHandover() {}

// the code is linked in: nothing to build or load beyond its tables
bool PrepareGameCode(const GameFiles&) { return dispatch::Load({}); }

Renderer DefaultRenderer() { return Renderer::Vulkan; }

Mode Desktop() {
#ifndef __SWITCH__
    SDL_DisplayMode m{};
    if (SDL_GetDesktopDisplayMode(0, &m) == 0) return {uint32_t(m.w), uint32_t(m.h)};
#endif
    return {1280, 720};
}

void LogSystem() {
#ifdef __SWITCH__
    LOGR("System: Nintendo Switch");
#else
    LOGR("System: %s, %d cores, %d MB", SDL_GetPlatform(), SDL_GetCPUCount(), SDL_GetSystemRAM());
#endif
    LogSettings();
}

void Pace() {
#ifdef __SWITCH__
    port::KeepClocks(game::Opt().cpu_clock);
#endif
    using clock = std::chrono::steady_clock;
    static clock::time_point next = clock::now();
    uint32_t cap = Get().fps_cap;
    if (cap == kFpsCapRefresh) cap = port::RefreshRate();
    auto now = clock::now();
    if (!cap) {
        next = now;
        return;
    }
    auto period = std::chrono::nanoseconds(1000000000ull / cap);
    next += period;
    if (next < now - period) next = now;
    // one sleep to just before the frame's time, then a short spin
    constexpr auto kSpin = std::chrono::microseconds(300);
    if (clock::now() + kSpin < next) std::this_thread::sleep_for(next - kSpin - clock::now());
    while (clock::now() < next) std::this_thread::yield();
}

}  // namespace app

namespace port {

uint32_t RefreshRate() {
    SDL_DisplayMode m{};
    return SDL_GetCurrentDisplayMode(0, &m) == 0 && m.refresh_rate > 1 ? uint32_t(m.refresh_rate) : 0;
}

void DrawableSize(uint32_t& w, uint32_t& h) {
    w = uint32_t(std::max<int>(g_width, 0));
    h = uint32_t(std::max<int>(g_height, 0));
}

#ifndef __SWITCH__
std::vector<const char*> VulkanInstanceExtensions() {
    unsigned n = 0;
    SDL_Vulkan_GetInstanceExtensions(g_window, &n, nullptr);
    std::vector<const char*> out(n);
    SDL_Vulkan_GetInstanceExtensions(g_window, &n, out.data());
    return out;
}

bool CreateVulkanSurface(void* instance, uint64_t* surface) {
    VkSurfaceKHR s = VK_NULL_HANDLE;
    if (!SDL_Vulkan_CreateSurface(g_window, static_cast<VkInstance>(instance), &s)) {
        LOGE("vulkan: SDL made no surface: %s", SDL_GetError());
        return false;
    }
    *surface = uint64_t(s);
    return true;
}

void* VulkanLoader() { return SDL_Vulkan_GetVkGetInstanceProcAddr(); }

bool SurfaceSizeDiffers(uint32_t, uint32_t) { return false; }
void SetSurfaceSize(uint32_t, uint32_t) {}
#endif

}  // namespace port

int main(int argc, char** argv) {
    port::Init(argc, argv);
    std::string title = Narrow(app::kGame.short_title);
    logx::Init((app::ExeDir() / "logs").string(), app::kGame.log, port::Relaunched());
    port::Breadcrumb(("log open: " + logx::Path()).c_str());
    app::Load();
    if (app::kGame.init) app::kGame.init();
    if (port::Relaunched()) LOGR("Relaunched: %s", IMAGE_XBE);
    else app::LogSystem();

    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (SDL_Init(SDL_INIT_VIDEO | SDL_INIT_GAMECONTROLLER | SDL_INIT_EVENTS) != 0) {
        port::Fatal(title, std::string("SDL failed to start: ") + SDL_GetError());
        return 1;
    }
    g_apply_event = SDL_RegisterEvents(1);
    port::Breadcrumb("SDL up");

    app::GameFiles game;
    if (!app::FindGame(game) || !app::PrepareGameCode(game)) return 1;
    port::Breadcrumb("game found");

#ifndef __SWITCH__
    app::Mode out = app::Output();
    g_window = SDL_CreateWindow(Narrow(app::kGame.title).c_str(), SDL_WINDOWPOS_CENTERED, SDL_WINDOWPOS_CENTERED,
                                int(out.width), int(out.height),
                                SDL_WINDOW_RESIZABLE | SDL_WINDOW_ALLOW_HIGHDPI | SDL_WINDOW_VULKAN);
    if (!g_window) {
        port::Fatal(title, std::string("The window could not be opened: ") + SDL_GetError());
        return 1;
    }
#endif
    ApplyNow();

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::GetIO().IniFilename = nullptr;

    input::Init();
    std::string hdd = app::Instance() > 1 ? "hdd" + std::to_string(app::Instance()) : "hdd";
    port::Breadcrumb("boot");
    if (!kernel::Boot(std::move(game.xbe), IMAGE_XBE, game.dir.string(), (app::ExeDir() / hdd).string())) {
        port::Fatal(title, "The game failed to start, see the log in the logs folder.");
        return 1;
    }
    port::Breadcrumb("booted, event loop");
    logx::Flush();
    for (bool run = true; run;) {
        SDL_Event e;
        if (SDL_WaitEventTimeout(&e, 2)) {
            run = HandleEvent(e);
            while (run && SDL_PollEvent(&e)) run = HandleEvent(e);
        }
        port::UpdatePads();
        Watchdog();
#ifdef __SWITCH__
        port::ServiceRelaunch();
#endif
    }
    kernel::Shutdown(0);
}

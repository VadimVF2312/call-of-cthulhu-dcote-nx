#include "app/app.h"
#include "common/input_script.h"
#include "common/options.h"

namespace game {

Options& Opt() {
    static Options options;
    return options;
}

static bool g_settings_read = false;

static void Load(const void* table) {
    (void)table;
    g_settings_read = true;
}

static void Save(void* table) {
    (void)table;
}

static void Init() {
    (void)g_settings_read;

    // Default to 1280x720 (16:9 widescreen) for this port unless the user already configured a size.
    auto& s = app::Get();
    if (s.width == 0 && s.height == 0) {
        s.width = 1280;
        s.height = 720;
    }

    // Stable defaults for this title.
    if (s.fps_cap == 0) s.fps_cap = 60;
    s.vsync = true;
}

}  // namespace game

// what the runtime asks of the game; strings must be set, hooks may stay null
const app::GameInfo app::kGame = {
    .title = L"Call of Cthulhu: Dark Corners of the Earth - XBE Recomp",
    .short_title = L"Call of Cthulhu DCOTE",
    .name = L"CallOfCthulhuDCOTE",
    .log = "callofcthulhu",
    .settings = "callofcthulhu.toml",
    .splash = L"splash",
    .missing = L"Put the game in the assets folder: its disc image (.iso), or default.xbe with its folders beside it (Backgrounds, Engine, Fonts, IoTables, MainMenu, Resources, Scripts, Settings, Sound, ...).",
    .images = {{"default.xbe", "CallOfCthulhuDCOTE"}},
    .options = {
        {"skip_intros", &game::Opt().skip_intros, nullptr},
        {"hdr_output", &game::Opt().hdr_output, nullptr},
        {"fps_counter", &game::Opt().fps_counter, nullptr},
        {"fov", nullptr, &game::Opt().fov},
        {"msaa", nullptr, &game::Opt().msaa},
        {"draw_distance", nullptr, &game::Opt().draw_distance},
        {"pause_on_focus_loss", &game::Opt().pause_on_focus_loss, nullptr},
        {"fmv_scale", nullptr, &game::Opt().fmv_scale},
#ifndef _WIN32
        {"cpu_clock", nullptr, &game::Opt().cpu_clock},
        {"nintendo_buttons", &game::Opt().nintendo_buttons, nullptr},
#endif
    },
    .load = game::Load,
    .save = game::Save,
    .init = game::Init,
    .loaded = nullptr,
    .window = nullptr,
    .message = nullptr,
    .ui = nullptr,
    .pad = game::ScriptedPad,
    .rumble = nullptr,
};

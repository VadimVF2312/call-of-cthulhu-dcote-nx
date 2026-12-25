#pragma once
#include <cstdint>

namespace game {

struct Options {
    bool skip_intros = false;
    bool hdr_output = true;
    bool fps_counter = false;
    uint32_t fov = 70;
    uint32_t msaa = 0;
    uint32_t draw_distance = 1;
    bool pause_on_focus_loss = true;
#ifdef __SWITCH__
    uint32_t cpu_clock = 1020;     // MHz, the console's official game clock
    bool nintendo_buttons = true;  // A and B, X and Y by their letters, not by place
#else
    uint32_t cpu_clock = 0;
    bool nintendo_buttons = false;
#endif
    uint32_t fmv_scale = 0; // 0=fill, 1=4:3
};

Options& Opt();

}  // namespace game

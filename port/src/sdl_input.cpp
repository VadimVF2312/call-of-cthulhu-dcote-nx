// core/input.h through SDL2's game controller API, as core/input.cpp does it with SDL3 on Windows. The main thread
// reads the controllers (SDL2 wants its events and joystick updates there), the guest's threads take the last reading.
// A controller takes the lowest free port when it is plugged in and keeps it until it is unplugged. On the Switch SDL
// reports the docked or handheld Joy-Con pair, or each Pro Controller, as one controller.
#include <SDL.h>

#include <algorithm>
#include <iterator>
#include <mutex>
#include <utility>

#include "app/app.h"
#include "common/options.h"
#include "core/input.h"
#include "core/log.h"
#include "pads.h"

namespace {

struct Slot {
    SDL_GameController* pad = nullptr;
    SDL_JoystickID id = -1;
    input::Pad state;
    uint16_t face = 0;             // A B X Y as XINPUT_GAMEPAD masks
    uint16_t left = 0, right = 0;  // the motors as last asked
    bool motors_changed = false;
};

std::mutex g_lock;
Slot g_slots[4];

void Read(Slot& s) {
    auto held = [&](SDL_GameControllerButton b) { return SDL_GameControllerGetButton(s.pad, b) != 0; };
    auto axis = [&](SDL_GameControllerAxis a) { return int(SDL_GameControllerGetAxis(s.pad, a)); };
    input::Pad p;
    p.connected = true;
    constexpr SDL_GameControllerButton kButtons[] = {
        SDL_CONTROLLER_BUTTON_DPAD_UP,    SDL_CONTROLLER_BUTTON_DPAD_DOWN, SDL_CONTROLLER_BUTTON_DPAD_LEFT,
        SDL_CONTROLLER_BUTTON_DPAD_RIGHT, SDL_CONTROLLER_BUTTON_START,     SDL_CONTROLLER_BUTTON_BACK,
        SDL_CONTROLLER_BUTTON_LEFTSTICK,  SDL_CONTROLLER_BUTTON_RIGHTSTICK};
    for (int i = 0; i < 8; i++) p.buttons |= uint16_t(held(kButtons[i]) << i);
    // A B X Y black white, by place: SDL names the bottom button A
    SDL_GameControllerButton analog[] = {SDL_CONTROLLER_BUTTON_A, SDL_CONTROLLER_BUTTON_B,
                                         SDL_CONTROLLER_BUTTON_X, SDL_CONTROLLER_BUTTON_Y,
                                         SDL_CONTROLLER_BUTTON_RIGHTSHOULDER, SDL_CONTROLLER_BUTTON_LEFTSHOULDER};
    // the letters of a Nintendo controller instead: its A, on the right, is the console's A
    if (game::Opt().nintendo_buttons) {
        std::swap(analog[0], analog[1]);
        std::swap(analog[2], analog[3]);
    }
    s.face = 0;
    for (int i = 0; i < 6; i++) {
        bool down = held(analog[i]);
        p.analog[i] = down ? 0xFF : 0;
        if (down && i < 4) s.face |= uint16_t(0x1000 << i);
    }
    // 0 to 32767 into 0 to 255
    p.analog[6] = uint8_t(std::max(axis(SDL_CONTROLLER_AXIS_TRIGGERLEFT), 0) >> 7);
    p.analog[7] = uint8_t(std::max(axis(SDL_CONTROLLER_AXIS_TRIGGERRIGHT), 0) >> 7);
    // SDL's sticks have y down; not plain negation, -32768 has no positive
    p.lx = int16_t(axis(SDL_CONTROLLER_AXIS_LEFTX));
    p.ly = int16_t(-1 - axis(SDL_CONTROLLER_AXIS_LEFTY));
    p.rx = int16_t(axis(SDL_CONTROLLER_AXIS_RIGHTX));
    p.ry = int16_t(-1 - axis(SDL_CONTROLLER_AXIS_RIGHTY));
    s.state = p;
}

}  // namespace

namespace port {

void PadAdded(int device_index) {
    SDL_JoystickID id = SDL_JoystickGetDeviceInstanceID(device_index);
    std::lock_guard lock(g_lock);
    for (const Slot& s : g_slots)
        if (s.pad && s.id == id) return;
    Slot* slot = std::find_if(std::begin(g_slots), std::end(g_slots), [](const Slot& s) { return !s.pad; });
    if (slot == std::end(g_slots)) return;
    *slot = {};
    slot->pad = SDL_GameControllerOpen(device_index);
    slot->id = id;
    const char* name = slot->pad ? SDL_GameControllerName(slot->pad) : SDL_GetError();
    LOGR("input: controller %d %s: %s", int(slot - g_slots) + 1, slot->pad ? "plugged in" : "failed to open",
         name ? name : "");
}

void PadRemoved(int instance_id) {
    std::lock_guard lock(g_lock);
    for (Slot& s : g_slots) {
        if (!s.pad || s.id != instance_id) continue;
        SDL_GameControllerClose(s.pad);
        s = {};
        LOGR("input: controller %d unplugged", int(&s - g_slots) + 1);
    }
}

void UpdatePads() {
    std::lock_guard lock(g_lock);
    for (Slot& s : g_slots) {
        if (!s.pad) continue;
        Read(s);
        if (!s.motors_changed) continue;
        s.motors_changed = false;
        // the motors run until set again: SDL's rumble stops after its duration
        SDL_GameControllerRumble(s.pad, s.left, s.right, s.left || s.right ? 0xFFFFFFFFu : 0);
    }
}

}  // namespace port

namespace input {

void Init() {}  // the event loop opens the controllers SDL reports

Pad Poll(int port) {
    Pad p;
    {
        std::lock_guard lock(g_lock);
        if (port >= 0 && port < 4 && g_slots[port].pad) p = g_slots[port].state;
    }
    if (app::kGame.pad) app::kGame.pad(port, p);
    return p;
}

uint16_t HeldOnAnyController() {
    std::lock_guard lock(g_lock);
    uint16_t held = 0;
    for (const Slot& s : g_slots)
        if (s.pad) held |= s.face;
    return held;
}

void Rumble(int port, uint16_t left, uint16_t right) {
    if (app::kGame.rumble) app::kGame.rumble(port, left, right);
    std::lock_guard lock(g_lock);
    if (port < 0 || port > 3) return;
    Slot& s = g_slots[port];
    if (s.left == left && s.right == right) return;
    s.left = left;
    s.right = right;
    s.motors_changed = true;
}

}  // namespace input

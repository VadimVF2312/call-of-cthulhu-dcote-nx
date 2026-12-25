#pragma once
// Controllers kept by the main thread (sdl_input.cpp), whose event loop SDL2 wants them read on
namespace port {

void PadAdded(int device_index);
void PadRemoved(int instance_id);
void UpdatePads();  // each turn of the loop

}  // namespace port

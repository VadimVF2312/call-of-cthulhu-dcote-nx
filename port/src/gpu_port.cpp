// What the Windows build has beside the Vulkan renderer: texture packs (texturedumper.cpp decodes them with Windows'
// imaging component) and the display's HDR state (backend_common.cpp). The port has neither.
#include <cstdlib>
#include <cstring>

#include "core/log.h"
#include "gpu/backend_common.h"
#include "gpu/texturedumper.h"

namespace gpu {

app::Renderer Renderer(app::Renderer) { return app::Renderer::Vulkan; }

namespace {

// COC_GPU=null: draws nothing, at 60 frames a second. For an emulator whose GPU cannot run the driver: the rest of the
// game can be tested there
class NullBackend : public Backend {
public:
    bool Init(uint32_t w, uint32_t h) override {
        LOGR("gpu: null renderer, %ux%u, nothing is drawn", w, h);
        return true;
    }
    void Clear(const State&, uint32_t, const uint8_t*, uint32_t, uint32_t, float, uint32_t) override {}
    void Draw(const State&, uint32_t, uint32_t, uint32_t, const uint8_t*) override { draws_++; }
    void Copy(const Surface&, const Surface&, uint32_t, uint32_t, uint32_t, float, float) override {}
    void Present(const Surface&) override {
        app::Pace();
        if (++frames_ % 300 == 0) {
            LOGR("gpu: null renderer, %u frames, %.1f draws a frame", frames_, double(draws_) / 300);
            draws_ = 0;
        }
    }
    void Sync(uint32_t, uint32_t) override {}
    void SyncLate(uint32_t) override {}
    void Flush() override {}
    void SetGamma(const uint8_t*) override {}

private:
    uint32_t frames_ = 0;
    uint64_t draws_ = 0;
};

}  // namespace

std::unique_ptr<Backend> CreateRenderer(app::Renderer) {
    const char* gpu = std::getenv("COC_GPU");
    if (gpu && !std::strcmp(gpu, "null")) return std::make_unique<NullBackend>();
    return CreateVulkanBackend();
}
bool D3D12Supported() { return false; }
const HdrDisplay& HdrWatch::Update() { return display_; }
bool HdrOn() { return false; }

namespace texturedumper {

bool Update() { return false; }
uint32_t Generation() { return 0; }
bool Replacing() { return false; }
uint64_t Key(const TextureDesc&, const FormatInfo&, const uint8_t*, const uint32_t*) { return 0; }
void Dump(uint64_t, const TextureDesc&, const uint8_t*, const uint32_t*) {}
Lookup Take(uint64_t, Image&) { return Lookup::None; }

}  // namespace texturedumper

}  // namespace gpu

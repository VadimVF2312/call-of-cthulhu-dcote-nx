// Game-specific hooks for Call of Cthulhu: Dark Corners of the Earth.
#include <chrono>
#include <cstdlib>
#include <string>
#include <thread>

#include "common/options.h"
#include "core/log.h"
#include "xdk/hle.h"

// [[hook]] 0x183B0: the title skips its intro videos when Settings.xml has SkipVideos = 1 (the disc has 0). The
// skip_intros option decides instead, so they play unless the player turns them off.
bool SkipIntroVideos(X86Context&, uint8_t*) {
    bool skip = game::Opt().skip_intros;
    LOGI("intro videos: %s", skip ? "skipped" : "playing");
    return skip;
}
namespace {
const bool g_sound_log = std::getenv("XBE_SOUND_LOG") != nullptr;
thread_local std::string t_cue;
}  // namespace

// [[hook]] 0x22ABA5, IXACTSoundBank::PlayEx: eax the parameters (flags, cue index), [esp+4] the bank
void CueAsked(X86Context& ctx, uint8_t*) {
    if (!g_sound_log) return;
    using namespace kernel;
    uint32_t bank = R32(ctx.esp + 4), data = bank ? R32(bank + 4) : 0, index = R32(ctx.eax + 4);
    t_cue = "?";
    if (data && index < 0x10000) t_cue = ReadCString(data + R32(data + 0x38 + index * 20 + 4));
    t_cue += " of ";
    if (data) t_cue += ReadCString(data + 0x28);
    char flags[32];
    std::snprintf(flags, sizeof flags, " flags %X", R32(ctx.eax));
    t_cue += flags;
}

// [[hook]] 0x22ACA0: its return, eax the HRESULT
void CuePlayed(X86Context& ctx, uint8_t*) {
    if (g_sound_log) LOGR("sound: cue %s -> %08X", t_cue.c_str(), ctx.eax);
}

// [[hook]] 0x1200AC, 0x1200E2: a sound the title asked for by name and no loaded bank has
static void Missing(uint32_t name) {
    if (g_sound_log) LOGR("sound: no bank has \"%s\"", kernel::ReadCString(name, 64).c_str());
}
void CueMissingId(X86Context& ctx, uint8_t*) { Missing(ctx.ebp - 0x104); }
void CueMissingName(X86Context& ctx, uint8_t*) { Missing(kernel::R32(ctx.ebp + 8)); }

// [[hook]] 0x3DED2, the start of a periodic thread: esi its record, whose event [esi+0x10] the thread's creator
// (0x3DF28) stores after creating the thread. Run before that, the thread took it for a shutdown and ended, and every
// sound stream stopped after its first two packets.
void PeriodicThreadReady(X86Context& ctx, uint8_t*) {
    using namespace std::chrono;
    if (kernel::R32(ctx.esi + 0x10)) return;
    auto start = steady_clock::now();
    while (!kernel::R32(ctx.esi + 0x10)) {
        if (steady_clock::now() - start > seconds(5)) {
            LOGW("periodic thread %08X: its event never came", ctx.esi);
            return;
        }
        std::this_thread::sleep_for(milliseconds(1));
    }
    LOGI("periodic thread %08X: started before its event was made, waited for it", ctx.esi);
}

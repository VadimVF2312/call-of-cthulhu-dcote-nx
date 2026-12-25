// Mixer output, on Linux through SDL2, on the Switch through its audout service, as audio/xaudio2.cpp does it on Windows: a thread renders 10 ms buffers and queues them,
// queueing deeper when the device starves. The Switch and most Linux setups play stereo: the 5.1 mix folds down as the
// console's DOLBY image does, or to mono; the surround setting opens a 5.1 device where there is one.
#include <SDL.h>
#ifdef __SWITCH__
#include <switch.h>
#endif

#include <algorithm>
#include <atomic>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <future>
#include <string>
#include <thread>
#include <vector>

#include "app/app.h"
#include "audio/audio.h"
#include "core/log.h"
#include "port.h"

namespace audio {

namespace {

// the speaker bins of an interleaved frame (audio.h)
enum { FrontLeft, FrontRight, Centre, Sub, BackLeft, BackRight };
constexpr uint32_t kBlockFrames = kRate / 100;

constexpr float kCentreFold = 0.707f;
constexpr float kBackFold = 0.707f;
// the fold adds up to 2.4 times a channel's level, and loud passages of the game's own mix pass 1.0: scaled back,
// then a limiter (2 ms look-ahead, ~100 ms release) keeps the peaks under full scale. A plain clamp cut them off,
// which crackled on the bass.
constexpr float kFoldGain = 1.0f / (1.0f + kCentreFold);
constexpr float kCeiling = 0.97f;
constexpr uint32_t kLookAhead = 96;               // 2 ms at 48 kHz
constexpr float kAttack = 5.0f / kLookAhead;      // down within the look-ahead
constexpr float kRelease = 1.0f / (0.1f * 48000);  // up over ~100 ms
float g_limit = 1.0f;  // the limiter's gain, the pump thread's alone
// what the limiter did over the last 10 s, logged when it did anything
struct LimitStats {
    float peak = 0.0f;
    float low = 1.0f;
    uint32_t limited = 0;
    uint32_t frames = 0;
} g_stats;

std::atomic<bool> g_surround{false};
std::atomic<bool> g_mono{false};
std::atomic<uint32_t> g_mode{kOutputAuto};

// the 5.1 frames into the device's channels: 6 as they are, else the stereo (or mono) fold
void Fold(const float* in, float* out, uint32_t frames, int channels, bool mono) {
    if (channels == int(kChannels)) {
        std::copy(in, in + frames * kChannels, out);
    } else {
        float* o = out;
        for (uint32_t i = 0; i < frames; i++, in += kChannels) {
            float l = (in[FrontLeft] + kCentreFold * in[Centre] + kBackFold * in[BackLeft]) * kFoldGain;
            float r = (in[FrontRight] + kCentreFold * in[Centre] + kBackFold * in[BackRight]) * kFoldGain;
            if (mono || channels == 1) l = r = (l + r) * 0.5f;
            *o++ = l;
            if (channels > 1) *o++ = r;
        }
    }
    // A limiter with 2 ms of look-ahead: the gain slides down before a peak arrives and back up over ~100 ms. The
    // gain jumping once a 10 ms buffer clicked on loud ambience and rattled the bass.
    static std::vector<float> delay;
    static std::vector<float> need;
    static uint32_t at = 0;
    const uint32_t ch = uint32_t(channels);
    if (delay.size() != kLookAhead * ch) {
        delay.assign(kLookAhead * ch, 0.0f);
        need.assign(kLookAhead, 1.0f);
        at = 0;
    }
    // COC_AUDIO_DUMP=file: the fold before the limiter as raw float frames, to measure the mix
    static FILE* dump = [] {
        const char* p = std::getenv("COC_AUDIO_DUMP");
        return p && *p ? std::fopen(p, "wb") : nullptr;
    }();
    if (dump) std::fwrite(out, sizeof(float), size_t(frames) * channels, dump);
    for (uint32_t f = 0; f < frames; f++) {
        float* frame = out + f * ch;
        float peak = 0.0f;
        for (uint32_t c = 0; c < ch; c++) peak = std::max(peak, std::fabs(frame[c]));
        g_stats.peak = std::max(g_stats.peak, peak);
        g_stats.low = std::min(g_stats.low, g_limit);
        g_stats.limited += g_limit < 0.99f;
        g_stats.frames++;
        need[at] = peak > kCeiling ? kCeiling / peak : 1.0f;
        float low = 1.0f;
        for (float x : need) low = std::min(low, x);
        g_limit += (low - g_limit) * (low < g_limit ? kAttack : kRelease);
        for (uint32_t c = 0; c < ch; c++) {
            float x = delay[at * ch + c];
            delay[at * ch + c] = frame[c];
            frame[c] = std::clamp(x * g_limit, -1.0f, 1.0f);
        }
        at = (at + 1) % kLookAhead;
    }
    if (g_stats.frames >= 10 * kRate) {
        if (g_stats.limited) {
            LOGI("audio: the mix peaked at %.2f, the limiter held it %.0f%% of the time, down to %.2f", g_stats.peak,
                 100.0 * g_stats.limited / g_stats.frames, g_stats.low);
        }
        g_stats = {};
    }
}

// where the pump is, for LogState
std::atomic<const char*> g_at{"not started"};
std::atomic<uint64_t> g_blocks{0};
std::atomic<uint32_t> g_queued{0};

#ifdef __SWITCH__
// The system's plain output, 16 bit stereo. SDL's Switch driver went silent for good once its thread came late: it
// waits for a buffer to be seen playing, and one that had already ended never is. Here a gap is a gap, the next buffer
// plays on.
constexpr uint32_t kBuffers = 24;
constexpr size_t kBufferBytes = 0x1000;  // whole pages, as the service wants them
AudioOutBuffer g_buffers[kBuffers];
bool g_free[kBuffers];

bool OpenDevice(int& channels) {
    Result rc = audoutInitialize();
    if (R_SUCCEEDED(rc)) rc = audoutStartAudioOut();
    if (R_FAILED(rc) || audoutGetSampleRate() != kRate || audoutGetChannelCount() != 2) {
        LOGE("audio: audout failed to start (0x%X), no sound", rc);
        return false;
    }
    auto* memory = static_cast<uint8_t*>(std::aligned_alloc(0x1000, kBuffers * kBufferBytes));
    if (!memory) return false;
    for (uint32_t i = 0; i < kBuffers; i++) {
        g_buffers[i] = {};
        g_buffers[i].buffer = memory + i * kBufferBytes;
        g_buffers[i].buffer_size = kBufferBytes;
        g_buffers[i].data_size = kBlockFrames * 2 * sizeof(int16_t);
        g_free[i] = true;
    }
    channels = 2;
    LOGR("audio: audout, %u Hz stereo", kRate);
    return true;
}

// the blocks the device still holds
uint32_t Queued() {
    for (;;) {
        AudioOutBuffer* done = nullptr;
        u32 n = 0;
        if (R_FAILED(audoutGetReleasedAudioOutBuffer(&done, &n)) || !n || !done) break;
        if (done >= g_buffers && done < g_buffers + kBuffers) g_free[done - g_buffers] = true;
    }
    return kBuffers - uint32_t(std::count(g_free, g_free + kBuffers, true));
}

void Queue(const float* block, int) {
    for (uint32_t i = 0; i < kBuffers; i++) {
        if (!g_free[i]) continue;
        auto* out = static_cast<int16_t*>(g_buffers[i].buffer);
        for (uint32_t s = 0; s < kBlockFrames * 2; s++) out[s] = int16_t(std::lrintf(block[s] * 32767.0f));
        armDCacheFlush(out, kBufferBytes);
        Result rc = audoutAppendAudioOutBuffer(&g_buffers[i]);
        if (R_SUCCEEDED(rc)) g_free[i] = false;
        else LOG_FIRST(8, "audio: buffer refused, 0x%X", rc);
        return;
    }
}
// it takes one block at a time
constexpr uint32_t kPull = 1;
#else
SDL_AudioDeviceID g_dev = 0;

SDL_AudioDeviceID Open(int channels, SDL_AudioSpec& got) {
    SDL_AudioSpec want{};
    want.freq = int(kRate);
    want.format = AUDIO_F32SYS;
    want.channels = uint8_t(channels);
    want.samples = 512;
    return SDL_OpenAudioDevice(nullptr, 0, &want, &got, 0);
}

bool OpenDevice(int& channels) {
    if (!SDL_WasInit(SDL_INIT_AUDIO) && SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) {
        LOGE("audio: SDL audio failed to start, no sound: %s", SDL_GetError());
        return false;
    }
    // automatic is stereo here: SDL2 cannot tell a 5.1 default device from one that only takes 5.1 streams
    SDL_AudioSpec got{};
    if (g_mode == kOutputSurround) g_dev = Open(int(kChannels), got);
    if (!g_dev || got.channels != kChannels) {
        if (g_dev) SDL_CloseAudioDevice(g_dev);
        g_dev = Open(2, got);
    }
    if (!g_dev || got.format != AUDIO_F32SYS || got.freq != int(kRate)) {
        LOGE("audio: no %u Hz float output (%s), no sound", kRate, g_dev ? "other format" : SDL_GetError());
        if (g_dev) SDL_CloseAudioDevice(g_dev);
        return false;
    }
    channels = got.channels;
    LOGI("audio: SDL %s, %d channels", SDL_GetCurrentAudioDriver(), channels);
    SDL_PauseAudioDevice(g_dev, 0);
    return true;
}

uint32_t g_block_bytes = 1;
uint32_t Queued() { return SDL_GetQueuedAudioSize(g_dev) / g_block_bytes; }
void Queue(const float* block, int channels) {
    g_block_bytes = kBlockFrames * uint32_t(channels) * sizeof(float);
    SDL_QueueAudio(g_dev, block, g_block_bytes);
}
// SDL takes 512 frames at a time, more on some drivers
constexpr uint32_t kPull = 5;
#endif

void Pump(std::function<void(float*, uint32_t)> render, int channels) {
    port::NameThread("audio");
    // above the busy guest threads, which on the Switch kept it waiting at the default priority until they blocked
    // (voices played drawn out, crackles): time critical is 0x2B there (switch_platform.cpp)
    SDL_SetThreadPriority(SDL_THREAD_PRIORITY_TIME_CRITICAL);
    constexpr uint32_t kFrames = kBlockFrames;
    constexpr uint32_t kMinQueued = 5;
    constexpr uint32_t kMaxQueued = 10;
    std::vector<float> mix(kFrames * kChannels), out(kFrames * kChannels);
    uint32_t depth = kMinQueued;
    // The mixer moves on with the clock, a block every 10 ms, as the console's voices do, not in a burst each time the
    // device takes a buffer. The game streams its music through a 48 ms looping buffer it refills from the write
    // cursor: a burst of four blocks ran the play cursor past what it had written, and the music clicked. kPull blocks
    // more ahead cover the device's pulls.
    using Clock = std::chrono::steady_clock;
    constexpr auto kBlock = std::chrono::milliseconds(10);
    Clock::time_point start = Clock::now();
    uint64_t rendered = 0;
    // every 30 s in the log, a release's too: what a block of 10 ms cost, and how often the device ran dry
    uint32_t dry = 0, blocks = 0;
    double spent = 0, worst = 0;
    for (uint64_t n = 0;;) {
        g_at = "asking the device";
        uint32_t queued = Queued();
        g_queued = queued;
        dry += n && !queued;
        // a starved device crackles: queue one buffer more each time, up to kMaxQueued
        if (n && !queued && depth < kMaxQueued) {
            depth++;
            LOGI("audio: output starved, queueing %u ms", depth * 10);
        }
        auto since = Clock::now() - start;
        uint64_t due = uint64_t(since / kBlock) + depth + kPull;
        if (queued > depth + kPull + 2) {
            g_at = "waiting, the queue is full";
            start += kBlock;  // the device plays slower than the clock: the clock waits for it
            SDL_Delay(2);
            continue;
        }
        if (rendered >= due && queued) {
            // to the next block's time
            g_at = "waiting for the clock";
            auto wait = std::chrono::duration_cast<std::chrono::milliseconds>(kBlock - since % kBlock).count();
            SDL_Delay(uint32_t(std::max<int64_t>(wait, 1)));
            continue;
        }
        rendered++;
        auto before = Clock::now();
        g_at = "mixing";
        render(mix.data(), kFrames);
        g_mono = g_mode == kOutputMono;
        Fold(mix.data(), out.data(), kFrames, channels, g_mono);
        g_at = "queueing";
        Queue(out.data(), channels);
        n++;
        g_blocks = n;
        double ms = std::chrono::duration<double, std::milli>(Clock::now() - before).count();
        spent += ms;
        worst = std::max(worst, ms);
        if (++blocks == 3000) {
            LOGR("audio: a 10 ms block took %.2f ms, at worst %.1f; ran dry %u times, %u ms queued", spent / blocks,
                 worst, dry, depth * 10);
            dry = blocks = 0;
            spent = worst = 0;
        }
    }
}

}  // namespace

void LogState() {
    LOGR("audio: pump %s, %llu blocks, %u queued", g_at.load(), (unsigned long long)g_blocks.load(), g_queued.load());
}

bool IsSurround() { return g_surround; }
bool IsMono() { return g_mono; }
// the device opens once at boot with the setting then, the fold follows a change at once
void SetOutputMode(uint32_t mode) { g_mode = mode; }

void StartOutput(std::function<void(float*, uint32_t)> render) {
    int channels = 0;
    if (!OpenDevice(channels)) return;
    g_surround = channels == int(kChannels);
    g_mono = g_mode == kOutputMono;
    std::thread(Pump, std::move(render), channels).detach();
}

}  // namespace audio

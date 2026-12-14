#pragma once

#include <cmath>
#include <cstddef>
#include <cstdint>

namespace skellnative {

// Experimental Forge ABI v1. Function pointers and their owning module must
// remain valid until the graph is released. No dynamic loading in this class.
struct GeneratedGraphApi {
    using Create = void* (*)(double) noexcept;
    using Destroy = void (*)(void*) noexcept;
    using Process32 = int (*)(void*, const float* const*, float* const*, unsigned, std::size_t) noexcept;
    using Process64 = int (*)(void*, const double* const*, double* const*, unsigned, std::size_t) noexcept;
    std::uint32_t version = 1;
    Create create = nullptr;
    Destroy destroy = nullptr;
    Process32 process32 = nullptr;
    Process64 process64 = nullptr;
};

// prepare/release/destruction must run with processing stopped, off the audio
// thread. One processing thread per instance. No synchronization, hot-swap,
// latency compensation or host automation is promised by this v1 adapter.
class PreparedGraph final {
public:
    PreparedGraph() = default;
    PreparedGraph(const PreparedGraph&) = delete;
    PreparedGraph& operator=(const PreparedGraph&) = delete;
    ~PreparedGraph() { release(); }

    bool prepare(GeneratedGraphApi api, double rate, unsigned channels, std::size_t maxFrames,
                 bool extendedRate = false) noexcept {
        if (api.version != 1 || !api.create || !api.destroy || !api.process32 || !api.process64 ||
            !std::isfinite(rate) || rate < (extendedRate ? 1000.0 : 8000.0) ||
            rate > (extendedRate ? 2000000.0 : 384000.0) ||
            (channels != 1 && channels != 2) || !maxFrames || maxFrames > 1048576)
            return false;
        void* next = api.create(rate);
        if (!next) return false;
        // Check the generated graph's own channel contract without advancing state.
        if (api.process32(next, nullptr, nullptr, channels, 0) != 1 ||
            api.process64(next, nullptr, nullptr, channels, 0) != 1) {
            api.destroy(next);
            return false;
        }
        release();
        api_ = api;
        state_ = next;
        channels_ = channels;
        maxFrames_ = maxFrames;
        return true;
    }

    void release() noexcept {
        if (state_) api_.destroy(state_);
        state_ = nullptr;
        api_ = {};
        channels_ = 0;
        maxFrames_ = 0;
    }

    bool ready() const noexcept { return state_ != nullptr; }
    bool process(const float* const* in, float* const* out, unsigned channels, std::size_t frames) noexcept {
        if (!valid(in, out, channels, frames)) return false;
        return api_.process32(state_, in, out, channels, frames) == 1;
    }
    bool process(const double* const* in, double* const* out, unsigned channels, std::size_t frames) noexcept {
        if (!valid(in, out, channels, frames)) return false;
        return api_.process64(state_, in, out, channels, frames) == 1;
    }

private:
    template<class T>
    bool valid(const T* const* in, T* const* out, unsigned channels, std::size_t frames) const noexcept {
        if (!state_ || channels != channels_ || frames > maxFrames_) return false;
        if (!frames) return true;
        if (!in || !out) return false;
        for (unsigned c = 0; c < channels; ++c)
            if (!in[c] || !out[c]) return false;
        return true;
    }
    GeneratedGraphApi api_{};
    void* state_ = nullptr;
    unsigned channels_ = 0;
    std::size_t maxFrames_ = 0;
};

} // namespace skellnative

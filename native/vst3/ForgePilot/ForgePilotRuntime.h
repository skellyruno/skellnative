#pragma once
#include <SkellNative/PreparedGraph.h>
#include <algorithm>
#include <array>
#include <cstdint>
#include <vector>

extern "C" void* forge_create(double) noexcept;
extern "C" void forge_destroy(void*) noexcept;
extern "C" int forge_process_planar32(void*, const float* const*, float* const*, unsigned, std::size_t) noexcept;
extern "C" int forge_process_planar64(void*, const double* const*, double* const*, unsigned, std::size_t) noexcept;

namespace skellnative {
// Fixed stereo pilot. Host silence flags are not a license to skip stateful DSP.
// Setup/teardown run outside the audio thread. No cross-channel aliasing.
class ForgePilotRuntime final {
public:
    bool prepare(double rate, std::size_t frames) noexcept {
        if (!frames || frames > 1048576) return false;
        try {
            std::vector<float> zeros32(frames, 0.f);
            std::vector<double> zeros64(frames, 0.);
            if (!graph_.prepare({1, forge_create, forge_destroy, forge_process_planar32,
                                forge_process_planar64}, rate, 2, frames, true)) return false;
            zeros32_.swap(zeros32);
            zeros64_.swap(zeros64);
            return true;
        } catch (...) { return false; }
    }
    void release() noexcept { graph_.release(); }
    bool ready() const noexcept { return graph_.ready(); }
    bool process(const float* const* in, float* const* out, std::size_t frames,
                 std::uint64_t inputSilence, std::uint64_t& outputSilence) noexcept {
        return render(in, out, frames, inputSilence, outputSilence, zeros32_);
    }
    bool process(const double* const* in, double* const* out, std::size_t frames,
                 std::uint64_t inputSilence, std::uint64_t& outputSilence) noexcept {
        return render(in, out, frames, inputSilence, outputSilence, zeros64_);
    }
private:
    template<class T>
    bool render(const T* const* in, T* const* out, std::size_t frames,
                std::uint64_t inputSilence, std::uint64_t& outputSilence,
                const std::vector<T>& zero) noexcept {
        if (!ready() || frames > zero.size()) return false;
        if (!frames) { outputSilence = 3; return true; }
        if (!out || !out[0] || !out[1] || out[0] == out[1]) return false;
        std::array<const T*, 2> source{};
        for (unsigned c=0; c<2; ++c) {
            source[c] = (inputSilence & (std::uint64_t{1} << c)) ? zero.data() : (in ? in[c] : nullptr);
            if (!source[c]) return false;
            if (source[c] == out[1-c]) return false;
        }
        if (!graph_.process(source.data(), out, 2, frames)) return false;
        outputSilence = 0;
        for (unsigned c=0; c<2; ++c)
            if (std::all_of(out[c], out[c]+frames, [](T x){ return x == T(0); }))
                outputSilence |= std::uint64_t{1} << c;
        return true;
    }
    PreparedGraph graph_;
    std::vector<float> zeros32_;
    std::vector<double> zeros64_;
};
} // namespace skellnative

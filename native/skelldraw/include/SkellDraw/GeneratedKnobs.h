#pragma once
#include <SkellDraw/Components.h>
#include <cstddef>
#include <cstdint>

namespace skelldraw {
// UI-thread model. Delegate owns host begin/edit/end and normalized parameter
// reads. No direct DSP mutation from the UI thread. Descriptor defaults win
// over the legacy generic knob's 0.5 reset. No rendering or host API here.
template<class Descriptor, std::size_t N, class Delegate>
class GeneratedKnobs final {
public:
    GeneratedKnobs(const Descriptor (&controls)[N], Delegate& host) noexcept
        : controls_(controls), host_(host) {}
    ~GeneratedKnobs() { finish(); }
    GeneratedKnobs(const GeneratedKnobs&) = delete;
    GeneratedKnobs& operator=(const GeneratedKnobs&) = delete;
    bool begin(std::size_t index) noexcept {
        if(index>=N||active_!=N) return false;
        const auto id=controls_[index].id;
        start_=unit(static_cast<float>(host_.get(id)),static_cast<float>(controls_[index].normalizedDefault));
        if(!host_.begin(id)) return false;
        active_=index;
        return true;
    }
    bool drag(int dy) noexcept {
        return active_!=N && host_.edit(controls_[active_].id,Knob::drag(start_,dy));
    }
    void finish() noexcept {
        if(active_!=N) { const auto index=active_; active_=N; host_.end(controls_[index].id); }
    }
    bool wheel(std::size_t index,float ticks) noexcept {
        if(!std::isfinite(ticks)||!begin(index)) return false;
        const auto ok=host_.edit(controls_[index].id,Knob::wheel(start_,ticks));
        finish(); return ok;
    }
    bool reset(std::size_t index) noexcept {
        if(!begin(index)) return false;
        const auto ok=host_.edit(controls_[index].id,controls_[index].normalizedDefault);
        finish(); return ok;
    }
private:
    const Descriptor (&controls_)[N];
    Delegate& host_;
    std::size_t active_=N;
    float start_=0.f;
};
} // namespace skelldraw

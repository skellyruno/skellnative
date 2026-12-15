#pragma once
#include <cmath>
// Extracted from the approved Smile processor aac30bb8; only the pi constant
// is replaced. This is the resonant voice filter, NOT the complete effect.
namespace skellnative::smile {
class ResonantBandPass
{
public:
    void prepare (double newSampleRate) noexcept { sampleRate = (float) newSampleRate; reset(); update(); }
    void reset() noexcept { s1 = s2 = 0.0f; }
    void setResonance (float q) noexcept { if (q < resonance || q > resonance) { resonance = q; update(); } }
    void setCutoffFrequency (float hz) noexcept { if (hz < cutoff || hz > cutoff) { cutoff = hz; update(); } }

    float process (float x) noexcept
    {
        const float highPass = h * (x - s1 * (g + r2) - s2);
        const float bandPass = highPass * g + s1;
        s1 = highPass * g + bandPass;
        const float lowPass = bandPass * g + s2;
        s2 = bandPass * g + lowPass;
        return bandPass * r2;
    }

private:
    void update() noexcept
    {
        const float fc = std::fmin (std::fmax (cutoff, 20.0f), 0.49f * sampleRate);
        g = std::tan (3.14159265358979323846f * fc / sampleRate);
        r2 = 1.0f / resonance;
        h = 1.0f / (1.0f + r2 * g + g * g);
    }

    float sampleRate = 44100.0f, cutoff = 1000.0f, resonance = 1.0f;
    float g = 0.0f, r2 = 1.0f, h = 1.0f, s1 = 0.0f, s2 = 0.0f;
};
inline float softCeiling(float x) noexcept {
    const float a = std::abs(x);
    if (a <= 0.9f) return x;
    return std::copysign(0.9f + 0.1f * std::tanh((a - 0.9f) / 0.1f), x);
}
inline constexpr const char* presetNames[] = {
    "Fist in the Air", "Helium Jumping", "No Limit", "Face Melting Joy",
    "Smack You in the Face", "Broken Teeth", "Dada Dynamite",
    "Midnight Howl", "Banshee Scream", "Ghost Whisper", "Rattling Bones",
    "Crypt Drone", "Wailing Wraith", "Zombie Groan", "Coffin Creak", "Haunted Bells"
};
} // namespace skellnative::smile

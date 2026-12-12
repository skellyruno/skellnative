#pragma once

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <string_view>

namespace Skelly::NativeSpacer {

enum Index { amount, smooth, link, attack, release, low, high, freeze, power, pan, ms, live, parameterCount };
enum class Mapping { linear, skewed, frequency, toggle };

struct ParameterSpec {
    const char* key;
    const wchar_t* title;
    const wchar_t* unit;
    float minimum, maximum, interval, initial, centre;
    Mapping mapping;

    // JUCE 8.0.12 hashes the string ID and clears the sign bit.
    constexpr std::uint32_t id() const {
        std::uint32_t hash = 0;
        for (auto* c = key; *c; ++c) hash = 31u * hash + static_cast<unsigned char>(*c);
        return hash & 0x7fffffffu;
    }

    float skew() const {
        return std::log(0.5f) / std::log((centre - minimum) / (maximum - minimum));
    }

    float plain(float normalized) const {
        normalized = std::clamp(normalized, 0.f, 1.f);
        if (mapping == Mapping::toggle) return normalized >= 0.5f ? 1.f : 0.f;
        if (mapping == Mapping::frequency) return minimum * std::pow(maximum / minimum, normalized);
        if (mapping == Mapping::skewed && normalized > 0.f)
            normalized = std::exp(std::log(normalized) / skew());
        const float value = minimum + (maximum - minimum) * normalized;
        return std::clamp(minimum + interval * std::floor((value - minimum) / interval + 0.5f),
                          minimum, maximum);
    }

    float normalized(float value) const {
        value = std::clamp(value, minimum, maximum);
        if (mapping == Mapping::frequency) return std::log(value / minimum) / std::log(maximum / minimum);
        const float position = (value - minimum) / (maximum - minimum);
        return mapping == Mapping::skewed ? std::pow(position, skew()) : position;
    }
};

// Keep the original arithmetic and host text conversions, source the contract
// from SkellLang. Physical interval is distinct from host-visible step count.
using LegacyMapping = Mapping;
enum class LegacyFlags { automate, bypass };
struct LegacyControl {
    const char* key;
    std::uint32_t id;
    const wchar_t* title;
    const wchar_t* unit;
    float minimum, maximum, interval, initial, centre;
    LegacyMapping mapping;
    int hostSteps;
    LegacyFlags flags;
};
#include "SpacerControls.inc"

constexpr ParameterSpec toSpec(const LegacyControl& c) {
    return {c.key, c.title, c.unit, c.minimum, c.maximum, c.interval,
            c.initial, c.centre, c.mapping};
}
static_assert(sizeof(legacyControls) / sizeof(legacyControls[0]) == parameterCount + 1);
inline constexpr auto specs = [] {
    std::array<ParameterSpec, parameterCount> result{};
    for (std::size_t i = 0; i < result.size(); ++i) result[i] = toSpec(legacyControls[i]);
    return result;
}();
inline constexpr std::uint32_t bypassId = legacyControls[parameterCount].id;
inline constexpr ParameterSpec bypassSpec = toSpec(legacyControls[parameterCount]);
inline constexpr bool legacyContractValid() {
    constexpr const char* keys[] = {"amount", "smooth", "link", "attack", "release",
        "lowcut", "highcut", "freeze", "power", "pan", "ms", "liveMode"};
    for (std::size_t i = 0; i < specs.size(); ++i) {
        const auto& entry = legacyControls[i];
        if (std::string_view(entry.key) != keys[i] || entry.id != specs[i].id()
            || entry.flags != LegacyFlags::automate
            || entry.hostSteps != (entry.mapping == Mapping::toggle ? 1 : 0)) return false;
    }
    const auto& bypass = legacyControls[parameterCount];
    return std::string_view(bypass.key) == "byps" && bypass.id == 0x62797073u
        && bypass.flags == LegacyFlags::bypass && bypass.mapping == Mapping::toggle
        && bypass.hostSteps == 1;
}
static_assert(legacyContractValid());
static_assert(bypassSpec.id() != bypassId); // Reserved VST3 ID, independent of JUCE hash.
inline constexpr char productId[] = "audio.skell.spacer.native.dev";
using Values = std::array<float, parameterCount + 1>;

inline Values defaults() {
    Values result{};
    for (std::size_t i = 0; i < specs.size(); ++i)
        result[i] = specs[i].normalized(specs[i].initial);
    return result;
}

} // namespace Skelly::NativeSpacer

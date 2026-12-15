#include "../Spacer/Parameters.h"
#include <iostream>
#include <cwchar>

using namespace Skelly::NativeSpacer;
namespace {
inline constexpr std::array<ParameterSpec, parameterCount> reference{{
    {"amount", L"Amount", L"%", 0, 100, .1f, 50, 0, Mapping::linear},
    {"smooth", L"Smooth", L"%", 0, 100, .1f, 30, 0, Mapping::linear},
    {"link", L"Stereo Link", L"%", 0, 100, .1f, 0, 0, Mapping::linear},
    {"attack", L"Attack", L"ms", 1, 200, .1f, 10, 20, Mapping::skewed},
    {"release", L"Release", L"ms", 10, 1000, 1, 150, 150, Mapping::skewed},
    {"lowcut", L"Low Cut", L"Hz", 20, 20000, 0, 20, 0, Mapping::frequency},
    {"highcut", L"High Cut", L"Hz", 20, 20000, 0, 20000, 0, Mapping::frequency},
    {"freeze", L"Freeze", L"", 0, 1, 1, 0, 0, Mapping::toggle},
    {"power", L"Power", L"", 0, 1, 1, 1, 0, Mapping::toggle},
    {"pan", L"Pan", L"%", -100, 100, .1f, 0, 0, Mapping::linear},
    {"ms", L"Mid/Side", L"", 0, 1, 1, 0, 0, Mapping::toggle},
    {"liveMode", L"Live Tracking", L"", 0, 1, 1, 1, 0, Mapping::toggle},
}};


constexpr ParameterSpec referenceBypass{"byps", L"Bypass", L"", 0, 1, 1, 0, 0, Mapping::toggle};
bool same(const ParameterSpec& a, const ParameterSpec& b) {
    if (std::string_view(a.key) != b.key || std::wcscmp(a.title,b.title) || std::wcscmp(a.unit,b.unit)
        || a.minimum != b.minimum || a.maximum != b.maximum || a.interval != b.interval
        || a.initial != b.initial || a.centre != b.centre || a.mapping != b.mapping
        || a.id() != b.id()) return false;
    for (int j = 0; j <= 10000; ++j) {
        const float n = static_cast<float>(j) / 10000.f;
        const float physical = a.minimum + n * (a.maximum - a.minimum);
        if (a.plain(n) != b.plain(n) || a.normalized(physical) != b.normalized(physical)) return false;
    }
    return a.normalized(a.initial) == b.normalized(b.initial);
}
}
int main() {
    for (std::size_t i = 0; i < specs.size(); ++i)
        if (!same(reference[i], specs[i])) { std::cerr << "Spacer mapping mismatch " << i << "\n"; return 1; }
    if (bypassId != 0x62797073u || !same(referenceBypass, bypassSpec)) return 2;
    std::cout << "13 controls, 260026 exact mapping comparisons passed\n";
}

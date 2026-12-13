#pragma once
// Optional, host-neutral narrative identity; not a plugin factory identity.
// Do not include in an audio callback or use to replace approved editor art.
#include <SkellCore/RelicIdentity.h>
namespace skellnative::relics {
enum class Product { gainDemo, spacer, mini, snap, smile };
constexpr const skellcore::relics::Identity* identity(Product product) noexcept {
    using skellcore::relics::find;
    switch(product) {
        case Product::gainDemo: return nullptr;
        case Product::spacer: return find("skell-spacer");
        case Product::mini: return find("skelltune-mini");
        case Product::snap: return find("skell-snap");
        case Product::smile: return find("skell-smile");
    }
    return nullptr;
}
constexpr int approvedRune(Product product) noexcept {
    const auto* x=identity(product);
    return x ? skellcore::relics::approvedRune(x->id) : -1;
}
} // namespace skellnative::relics

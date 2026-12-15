#include <SkellNative/RelicIdentity.h>
#include <array>
#include <iostream>
using namespace skellnative::relics;
static_assert(skellcore::relics::sourceRevision=="3172f7639cb75ca12dd4ace9ccdd347c62973b3e");
static_assert(identity(Product::gainDemo)==nullptr);
static_assert(approvedRune(Product::snap)==-1);
int main(){
    constexpr std::array<Product,4> products{Product::spacer,Product::mini,Product::snap,Product::smile};
    constexpr std::array<int,4> indices{47,40,52,42};
    for(std::size_t i=0;i<products.size();++i){
        const auto* x=identity(products[i]);
        if(!x || x->candidateAtlasIndex!=indices[i] || approvedRune(products[i])!=-1) return 1;
        for(std::size_t j=0;j<i;++j)
            if(x==identity(products[j])) return 2;
    }
    if(identity(static_cast<Product>(999))!=nullptr || approvedRune(Product::gainDemo)!=-1) return 3;
    std::cout<<"PASS: shared SkellCore metadata on four native migration targets; no approved artwork changes\n";
}

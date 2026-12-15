#include <SkellNative/Controls.h>
#include <cmath>
#include <cstdio>
#include <limits>
#include <string_view>
namespace smile_contract {
using skellnative::sdk::NativeControl;
using skellnative::sdk::NativeControlFlags;
#include "SmileControls.inc"
}
int main(){
    using namespace smile_contract;
    static_assert(controlCount==5);
    if(!skellnative::sdk::validControlTable(controls,controlCount))return 1;
    for(auto i:{control_intensity,control_mix,control_corruption}){
        const auto& c=controls[i];
        const float step=(c.high-c.low)/float(c.steps);
        for(int k=0;k<=c.steps;++k){
            const float expected=c.low+float(k)*step;
            const float n=c.normalized(expected);
            if(std::abs(c.plain(n)-expected)>step*.01f)return 2;
        }
        if(c.normalized(std::numeric_limits<float>::quiet_NaN())!=c.normalized(c.initial))return 3;
    }
    if(controls[control_preset].steps!=15||controls[control_sync].initial!=1.f)return 4;
    if(std::u16string_view(choices_preset[0])!=u"Fist in the Air"||
       std::u16string_view(choices_preset[15])!=u"Haunted Bells")return 5;
    std::puts("PASS: Smile 13003 discrete value roundtrips, 16 preset labels contract, defaults and invalid input");
}

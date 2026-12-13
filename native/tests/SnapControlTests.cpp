#include "../vst3/Snap/SnapParameters.h"
#include <iostream>
#include <limits>
using namespace Skelly::NativeSnap;
int main() {
    auto v=defaults();
    auto c=decode(v);
    if(c.latencyIndex!=2 || c.mode!=0 || c.notes!=0xfff || c.retuneMs!=25.f || c.amount!=100.f) return 1;
    for(int i=0;i<5;++i) {
        v[control_latency]=normalized(control_latency,float(i));
        if(decode(v).latencyIndex!=i || !choiceLabel(control_latency,i)) return 2;
    }
    if(std::u16string_view(choiceLabel(control_key,1))!=u"C#" ||
       std::u16string_view(choiceLabel(control_mode,1))!=u"Crystal") return 3;
    for(int i=0;i<=5000;++i) {
        float value=float(i)*0.1f;
        if(std::abs(plain(control_retune,normalized(control_retune,value))-value)>0.0001f) return 4;
    }
    const auto invalid=std::numeric_limits<float>::quiet_NaN();
    for(int i=0;i<controlCount;++i){
        const auto idx=static_cast<ControlIndex>(i);
        if(normalized(idx,invalid)!=normalized(idx,controls[i].initial))return 5;
    }
    if(choiceLabel(static_cast<ControlIndex>(controlCount),0)!=nullptr)return 6;
    DecodedControls cache;
    for(int i=0;i<2048;++i){
        if(i%4==0){v[control_retune]=normalized(control_retune,float(i%500));v[control_amount]=normalized(control_amount,float(i%101));}
        if(i%19==0)cache.invalidate();
        if(!skellnative::snap_pilot::sameControls(cache.get(v),decode(v)))return 7;
    }
    std::cout<<"PASS: Snap generated 21 controls, choice labels, five latency modes, retune quantization and invalid input fallback\n";
}

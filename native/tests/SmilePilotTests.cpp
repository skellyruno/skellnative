#include <SkellNative/SmilePilot.h>
#include "SmileReference.h"
#include <cmath>
#include <iostream>
#include <cstring>
int main() {
    int cases=0;
    for(double sr:{44100.,48000.,96000.,192000.}) {
        for(float q:{1.f,2.5f,3.5f,5.f,10.f,14.f})
            for(float fc:{20.f,800.f,3000.f,15000.f}) {
                skellnative::smile::ResonantBandPass native;
                reference_smile::ResonantBandPass original;
                native.prepare(sr); original.prepare(sr);
                native.setResonance(q); original.setResonance(q);
                native.setCutoffFrequency(fc); original.setCutoffFrequency(fc);
                for(int i=0;i<4096;++i) {
                    if(i==2048) { native.setCutoffFrequency(fc*0.5f); original.setCutoffFrequency(fc*0.5f); }
                    const float x=i==0?1.f:static_cast<float>(0.2*std::sin(0.031*i));
                    const float a=native.process(x), b=original.process(x);
                    if(!std::isfinite(a)||std::memcmp(&a,&b,sizeof(float))) return 1;
                }
                ++cases;
            }
    }
    for(int i=-2000;i<=2000;++i) {
        const float x=i/1000.f;
        const float a=skellnative::smile::softCeiling(x), b=reference_smile::softCeiling(x);
        if(std::memcmp(&a,&b,sizeof(float))) return 2;
    }
    static_assert(sizeof(skellnative::smile::presetNames)/sizeof(const char*)==16);
    std::cout << cases << " exact bandpass cases and 4001 ceiling values passed\n";
}

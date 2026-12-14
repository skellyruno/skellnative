"""Generate opt-in hybrid DSP ports from exact upstream reference source.

The reference repositories remain untouched. Only named arithmetic regions
are replaced by generated functions; all other original DSP remains C++.
"""
import argparse
import hashlib
from pathlib import Path
import subprocess
import sys
from tools.recover_snap_core import recover

SPACER_BLOB="73a7364fbd87d60858d658ecef5e300b6e637a95"
def replace(source,old,new):
    if source.count(old)!=1:
        raise ValueError("reference migration anchor changed: "+old[:100])
    return source.replace(old,new,1)

def spacer_port(source):
    s=source.decode("utf-8")
    s=replace(s,'#include "SpacerDSP.h"','#include "SpacerDSP.h"\n#include "SpacerKernelF32.hpp"')
    s=replace(s,"class ZeroLatencyEngine {","class ZeroLatencyEngineLang {")
    s=replace(s,"ZeroLatencyEngine() {","ZeroLatencyEngineLang() {")
    s=replace(s,"float v3 = x - c[1];","float v3 = skelly_kernel_f32::sk_sp_delta(x,c[1]);")
    s=replace(s,"float v1 = a1 * c[0] + a2 * v3;","float v1 = skelly_kernel_f32::sk_sp_v1(a1,a2,c[0],v3);")
    s=replace(s,"float v2 = c[1] + a2 * c[0] + a3 * v3;","float v2 = skelly_kernel_f32::sk_sp_v2(a2,a3,c[0],c[1],v3);")
    s=replace(s,"c[0] = 2.f * v1 - c[0]; c[1] = 2.f * v2 - c[1];","c[0] = skelly_kernel_f32::sk_sp_integrate(v1,c[0]); c[1] = skelly_kernel_f32::sk_sp_integrate(v2,c[1]);")
    s=replace(s,"const float y = v1 * (1.f / kAnaQ);","const float y = skelly_kernel_f32::sk_sp_scale(v1,1.f/kAnaQ);")
    s=replace(s,"v3 = y - c[3];","v3 = skelly_kernel_f32::sk_sp_delta(y,c[3]);")
    s=replace(s,"v1 = a1 * c[2] + a2 * v3;","v1 = skelly_kernel_f32::sk_sp_v1(a1,a2,c[2],v3);")
    s=replace(s,"v2 = c[3] + a2 * c[2] + a3 * v3;","v2 = skelly_kernel_f32::sk_sp_v2(a2,a3,c[2],c[3],v3);")
    s=replace(s,"c[2] = 2.f * v1 - c[2]; c[3] = 2.f * v2 - c[3];","c[2] = skelly_kernel_f32::sk_sp_integrate(v1,c[2]); c[3] = skelly_kernel_f32::sk_sp_integrate(v2,c[3]);")
    s=replace(s,"const float z = v1 * (1.f / kAnaQ);","const float z = skelly_kernel_f32::sk_sp_scale(v1,1.f/kAnaQ);")
    s=replace(s,"pw[i] += (z * z - pw[i]) * anaPowCoef[i] + 1.0e-30f;","pw[i] = skelly_kernel_f32::sk_sp_power(pw[i],z,anaPowCoef[i],1.0e-30f);")
    s=replace(s,"const float v3 = x - b.ic2;","const float v3 = skelly_kernel_f32::sk_sp_delta(x,b.ic2);")
    s=replace(s,"const float v1 = b.a1 * b.ic1 + b.a2 * v3;","const float v1 = skelly_kernel_f32::sk_sp_v1(b.a1,b.a2,b.ic1,v3);")
    s=replace(s,"const float v2 = b.ic2 + b.a2 * b.ic1 + b.a3 * v3;","const float v2 = skelly_kernel_f32::sk_sp_v2(b.a2,b.a3,b.ic1,b.ic2,v3);")
    s=replace(s,"b.ic1 = 2.f * v1 - b.ic1;","b.ic1 = skelly_kernel_f32::sk_sp_integrate(v1,b.ic1);")
    s=replace(s,"b.ic2 = 2.f * v2 - b.ic2;","b.ic2 = skelly_kernel_f32::sk_sp_integrate(v2,b.ic2);")
    s=replace(s,"x += b.m1 * v1;","x = skelly_kernel_f32::sk_sp_bell(x,b.m1,v1);")
    s=replace(s,"y0 = x0 + (y0 - x0) * mix; y1 = x1 + (y1 - x1) * mix;","y0 = skelly_kernel_f32::sk_sp_mix(x0,y0,mix); y1 = skelly_kernel_f32::sk_sp_mix(x1,y1,mix);")
    # Independent detector bands use SoA state and generated four-lane arithmetic.
    # The serial output bell chain remains scalar: its bands depend on each other.
    s=replace(s,'#include "SpacerKernelF32.hpp"','#include "SpacerKernelF32.hpp"\n#include "SpacerKernelF32x4.hpp"')
    s=replace(s,"float anaState[2][kBands * 4] = {}","float anaState[2][4][kBands] = {}")
    start=s.index("  void analyse(int d, float x) {")
    end=s.index("  float runChain",start)
    s=s[:start]+"""  void analyse(int d, float x) {
    namespace v = skelly_kernel_f32x4;
    namespace f = skelly_kernel_f32;
    x += 1.0e-25f;
    auto& st=anaState[d];
    float* pw=anaPow[d];
    int i=0;
    if constexpr (v::accelerated) {
      const auto input=v::splat(x), gain=v::splat(1.f/kAnaQ), tiny=v::splat(1.0e-30f);
      for(;i+4<=nb;i+=4) {
        const auto a1=v::load(anaA1+i),a2=v::load(anaA2+i),a3=v::load(anaA3+i);
        const auto s0=v::load(st[0]+i),s1=v::load(st[1]+i),s2=v::load(st[2]+i),s3=v::load(st[3]+i);
        const auto d1=v::sk_sp_delta(input,s1);
        const auto v1=v::sk_sp_v1(a1,a2,s0,d1),v2=v::sk_sp_v2(a2,a3,s0,s1,d1);
        v::store(st[0]+i,v::sk_sp_integrate(v1,s0));
        v::store(st[1]+i,v::sk_sp_integrate(v2,s1));
        const auto y=v::sk_sp_scale(v1,gain),d2=v::sk_sp_delta(y,s3);
        const auto w1=v::sk_sp_v1(a1,a2,s2,d2),w2=v::sk_sp_v2(a2,a3,s2,s3,d2);
        v::store(st[2]+i,v::sk_sp_integrate(w1,s2));
        v::store(st[3]+i,v::sk_sp_integrate(w2,s3));
        v::store(pw+i,v::sk_sp_power(v::load(pw+i),v::sk_sp_scale(w1,gain),v::load(anaPowCoef+i),tiny));
      }
    }
    for(;i<nb;++i) {
      const float a1=anaA1[i],a2=anaA2[i],a3=anaA3[i];
      const float s0=st[0][i],s1=st[1][i],s2=st[2][i],s3=st[3][i];
      const float d1=f::sk_sp_delta(x,s1),v1=f::sk_sp_v1(a1,a2,s0,d1),v2=f::sk_sp_v2(a2,a3,s0,s1,d1);
      st[0][i]=f::sk_sp_integrate(v1,s0);st[1][i]=f::sk_sp_integrate(v2,s1);
      const float d2=f::sk_sp_delta(f::sk_sp_scale(v1,1.f/kAnaQ),s3);
      const float w1=f::sk_sp_v1(a1,a2,s2,d2),w2=f::sk_sp_v2(a2,a3,s2,s3,d2);
      st[2][i]=f::sk_sp_integrate(w1,s2);st[3][i]=f::sk_sp_integrate(w2,s3);
      pw[i]=f::sk_sp_power(pw[i],f::sk_sp_scale(w1,1.f/kAnaQ),anaPowCoef[i],1.0e-30f);
    }
  }

"""+s[end:]
    # Update poles only on effective control/rate change, on the processing
    # thread with its usual FP environment, rather than every detector tick.
    s=replace(s,"stepSec = (float)(step / fs);","stepSec = (float)(step / fs);\n    poleStep=-1.f;")
    s=replace(s,"const float aCoef = std::exp(-stepSec / std::max(0.001f, params.attackMs * 0.001f));\n    const float rCoef = std::exp(-stepSec / std::max(0.005f, params.releaseMs * 0.001f));\n    const float peakDecay = std::exp(-stepSec / 2.0f);", """if (poleStep != stepSec) {
      poleStep=stepSec; poleAttack=-1.f; poleRelease=-1.f;
      cachedPeak=std::exp(-stepSec / 2.0f);
    }
    if (poleAttack != params.attackMs) {
      poleAttack=params.attackMs;
      cachedAttack=std::exp(-stepSec / std::max(0.001f, params.attackMs * 0.001f));
    }
    if (poleRelease != params.releaseMs) {
      poleRelease=params.releaseMs;
      cachedRelease=std::exp(-stepSec / std::max(0.005f, params.releaseMs * 0.001f));
    }
    const float aCoef=cachedAttack,rCoef=cachedRelease,peakDecay=cachedPeak;""")
    s=replace(s,"float stepSec = 0.f,","float poleStep=-1.f,poleAttack=-1.f,poleRelease=-1.f,cachedAttack=0.f,cachedRelease=0.f,cachedPeak=0.f;\n  float stepSec = 0.f,")
    # Cache repeated smoothing weights in their original summation order.
    s=replace(s,"float stepSec = 0.f,","float smoothWidth=-1.f; int smoothBands=-1; float smoothWeights[2*kSpan+1]={}, smoothSums[kBands]={};\n  float stepSec = 0.f,")
    s=replace(s,"const float h = params.smooth * 0.5f * (float)kBandsPerOct;   // spread (in bands) of the detected power (up to 1/2 octave)", """const float h = params.smooth * 0.5f * (float)kBandsPerOct;
    if (smoothWidth!=h || smoothBands!=nb) {
      smoothWidth=h;smoothBands=nb;
      for(int j=-kSpan;j<=kSpan;++j)smoothWeights[j+kSpan]=clamp01(h-(float)std::abs(j)+1.f);
      for(int i=0;i<nb;++i){
        float sum=0.f;
        for(int j=-kSpan;j<=kSpan;++j)if(i+j>=0 && i+j<nb)sum+=smoothWeights[j+kSpan];
        smoothSums[i]=sum;
      }
    }""")
    s=replace(s,"float sum = 0.f, wsum = 0.f;","float sum = 0.f;")
    s=replace(s,"const float w = clamp01(h - (float)std::abs(j) + 1.f);\n          sum += w * anaPow[d][q]; wsum += w;","sum += smoothWeights[j+kSpan] * anaPow[d][q];")
    s=replace(s,"ps[i] = 2.f * sum / wsum;","ps[i] = 2.f * sum / smoothSums[i];")
    s=replace(s,"float a1 = 0, a2 = 0, a3 = 0, m1 = 0, ic1 = 0, ic2 = 0;","float a1 = 0, a2 = 0, a3 = 0, m1 = 0, ic1 = 0, ic2 = 0, lastCut = 0;")
    s=replace(s,"const float A = std::exp(-cut * 0.05756463f);","if (b.on && b.lastCut==cut) { anyActive=true; continue; }\n        b.lastCut=cut;\n        const float A = std::exp(-cut * 0.05756463f);")
    # Compact active bell indexes once per control tick. Preserve the exact
    # serial dependency/order, but avoid scanning inactive bands per sample.
    s=replace(s,"    peak[0] = peak[1] = 0.f;","    activeCount[0]=activeCount[1]=0;\n    peak[0] = peak[1] = 0.f;")
    s=replace(s,"  Bell bell[kMaxCh][kBands];","  Bell bell[kMaxCh][kBands];\n  int activeCount[kMaxCh]={}, activeIndex[kMaxCh][kBands]={};")
    s=replace(s,"    for (int i = 0; i < nb; ++i) {\n      Bell& b = bell[c][i];\n      if (!b.on) continue;","    for (int j=0; j<activeCount[c]; ++j) {\n      Bell& b=bell[c][activeIndex[c][j]];")
    s=replace(s,"    anyActive = false;\n    for (int i = 0; i < nb; ++i) {","    anyActive = false;\n    for(int c=0;c<nCh;++c)activeCount[c]=0;\n    for (int i = 0; i < nb; ++i) {")
    s=replace(s,"if (b.on && b.lastCut==cut) { anyActive=true; continue; }","if (b.on && b.lastCut==cut) { activeIndex[c][activeCount[c]++]=i; anyActive=true; continue; }")
    s=replace(s,"b.on = true; anyActive = true;","b.on = true; anyActive = true; activeIndex[c][activeCount[c]++]=i;")
    # Freeze still updates detector peaks for exact release behavior, but
    # the logarithmic per-band envelope targets are unused until unfreezing.
    s=replace(s,"      const float peakDb = 10.f * std::log10(std::max(peak[d], 1e-20f));","      if(params.freeze)continue;\n      const float peakDb = 10.f * std::log10(std::max(peak[d], 1e-20f));")
    # Spectrum analysis is independent of the actual audio path. Spread the
    # snapshot copy, FFT and bin publication across subsequent samples.
    s=replace(s,'#include "SpacerKernelF32x4.hpp"','#include "SpacerKernelF32x4.hpp"\n#include <SkellNative/SlicedFft.h>')
    s=replace(s,"dispFft.init(kDispN);","dispFft.init(kPi);")
    s=replace(s,"dispPos = 0; dispCount = 0;","dispPos = 0; dispCount = 0; displayPhase=0; dispFft.cancel();")
    s=replace(s,"  FFT dispFft;","  skellnative::SlicedFft<kDispN> dispFft;\n  int displayPhase=0, snapshotPos=0, captureCursor=0, binCursor=0;\n  float displayCutSnapshot[kBands]={};")
    start=s.index("  void feedDisplay(float track, float side) {")
    end=s.index("    const float norm = 4.0f / (float)kDispN;",start)
    s=s[:start]+"""  void feedDisplay(float track, float side) {
    // Copy before the newest sample overwrites the oldest snapshot sample.
    // At 64 snapshot samples per input sample the reader always stays ahead.
    advanceDisplay();
    dispTrack[(size_t)dispPos] = track;
    dispSc[(size_t)dispPos] = side;
    dispPos = (dispPos + 1) & (kDispN - 1);
    if (++dispCount >= kDispN / 2) {
      dispCount=0; snapshotPos=dispPos; captureCursor=0; binCursor=0;
      std::copy_n(cutDb,kBands,displayCutSnapshot);
      displayPhase=1;
    }
  }

  void advanceDisplay() {
    if(displayPhase==1){
      const int end=std::min(kDispN,captureCursor+64);
      for(int n=captureCursor;n<end;++n){
        const int idx=(snapshotPos+n)&(kDispN-1);
        const int out=dispFft.reversedIndex(n);
        dispRe[(size_t)out]=dispTrack[(size_t)idx]*dispWin[(size_t)n];
        dispIm[(size_t)out]=dispSc[(size_t)idx]*dispWin[(size_t)n];
      }
      captureCursor=end;
      if(captureCursor==kDispN){dispFft.beginPermuted();displayPhase=2;}
      return;
    }
    if(displayPhase==2){
      if(dispFft.advance(dispRe.data(),dispIm.data(),64))displayPhase=3;
      return;
    }
    if(displayPhase!=3)return;
    const int end=std::min(kDisp,binCursor+8);
"""+s[end:]
    # Change only the display-bin loop, not prepare/getDisplay.
    start=s.index("    const float norm = 4.0f / (float)kDispN;")
    end=s.index("\n  double fs",start)
    display=s[start:end]
    display=replace(display,"for (int i = 0; i < kDisp; ++i)","for (int i = binCursor; i < end; ++i)")
    display=replace(display,"cutDb[lo] + (cutDb[hi] - cutDb[lo])","displayCutSnapshot[lo] + (displayCutSnapshot[hi] - displayCutSnapshot[lo])")
    display=replace(display,"    }\n  }\n","    }\n    binCursor=end;if(binCursor==kDisp)displayPhase=0;\n  }\n")
    s=s[:start]+display+s[end:]
    return s

def snap_port(source):
    s=source.decode("utf-8")
    s=replace(s,"namespace snap {",'#include "SnapKernelF32.hpp"\n#include "SnapKernelF64.hpp"\nnamespace snap_lang {')
    s=s.replace("snap::","snap_lang::").replace("// namespace snap","// namespace snap_lang")
    for name,terms in (
        ("w0",("B","C","D","E","F","(-1.f / 120.f)")),
        ("w1",("A","C","D","E","F","(1.f / 24.f)")),
        ("w2",("A","B","D","E","F","(-1.f / 12.f)")),
        ("w3",("A","B","C","E","F","(1.f / 12.f)")),
        ("w4",("A","B","C","D","F","(-1.f / 24.f)")),
        ("w5",("A","B","C","D","E","(1.f / 120.f)"))):
        s=replace(s,"const float "+name+" = "+" * ".join(terms)+";",
                     "const float "+name+" = skelly_kernel_f32::sk_sn_weight("+",".join(terms)+");")
    s=replace(s,"return w0 * r[(u - 2) & mask_] + w1 * r[(u - 1) & mask_] + w2 * r[u & mask_] +\n               w3 * r[(u + 1) & mask_] + w4 * r[(u + 2) & mask_] + w5 * r[(u + 3) & mask_];",
        "const float first = skelly_kernel_f32::sk_sn_sum3(w0,r[(u - 2) & mask_],w1,r[(u - 1) & mask_],w2,r[u & mask_]);\n        return skelly_kernel_f32::sk_sn_sum_more(first,w3,r[(u + 1) & mask_],w4,r[(u + 2) & mask_],w5,r[(u + 3) & mask_]);")
    s=replace(s,"y = a + (b - a) * float(g);","y = skelly_kernel_f32::sk_sn_fade(a,b,float(g));")
    s=replace(s,"const double x = mono_[wi], y = hb0_ * x + hs1_;","const double x = mono_[wi], y = skelly_kernel_f64::sk_sn_biquad_out(hb0_,x,hs1_);")
    s=replace(s,"hs1_ = hb1_ * x - ha1_ * y + hs2_; hs2_ = hb2_ * x - ha2_ * y;","hs1_ = skelly_kernel_f64::sk_sn_biquad_s1(hb1_,x,ha1_,y,hs2_); hs2_ = skelly_kernel_f64::sk_sn_biquad_s2(hb2_,x,ha2_,y);")
    s=replace(s,"slope_ += 0.35 * (sl - slope_);","slope_ = skelly_kernel_f64::sk_sn_advance(slope_,sl,0.35);")
    s=replace(s,"sm_ = (lg + e) + crystalAlpha_ * (sm_ - (lg + e));","sm_ = skelly_kernel_f64::sk_sn_pole(lg+e,sm_,crystalAlpha_);")
    s=replace(s,"eSm_ += alpha_ * (e - eSm_);","eSm_ = skelly_kernel_f64::sk_sn_advance(eSm_,e,alpha_);")
    s=replace(s,"eSm_ += unvAlpha_ * (0.0 - eSm_);","eSm_ = skelly_kernel_f64::sk_sn_advance(eSm_,0.0,unvAlpha_);")
    s=replace(s,"r_ += rCoef_ * (rTarget_ - r_);","r_ = skelly_kernel_f64::sk_sn_advance(r_,rTarget_,rCoef_);")
    return s

def generate(lang,spacer,snap,output):
    root=Path(__file__).resolve().parents[1]
    original=(spacer/"Source/ZeroLatencyEngine.h").read_bytes().replace(b"\r\n",b"\n")
    if hashlib.sha1(b"blob "+str(len(original)).encode()+b"\0"+original).hexdigest()!=SPACER_BLOB:
        raise ValueError("Spacer Live reference does not match pinned source blob")
    sp=spacer_port(original)
    sn=snap_port(recover(snap,"baseline"))
    output.mkdir(parents=True,exist_ok=True)
    for source,target,precision in (
        ("SpacerLive.rune.skell","SpacerKernelF32.hpp","f32"),
        ("SpacerLive.rune.skell","SpacerKernelF32x4.hpp","f32x4"),
        ("SnapAudio.rune.skell","SnapKernelF32.hpp","f32"),
        ("SnapControl.rune.skell","SnapKernelF64.hpp","f64")):
        target=output/target
        if target.exists():target.unlink()
        subprocess.run([sys.executable,"-B","-m","skelllang.rune",
            str(root/"native/migration"/source),str(target),"--target","kernel-"+precision],
            cwd=lang,check=True,timeout=30)
    for name,data in (("ZeroLatencyEngineLang.h",sp),("SnapCoreLang.h",sn)):
        (output/name).write_text(data,encoding="utf-8",newline="\n")
    print("PASS: exact pinned source anchors; three SkellLang DSP modules compiled to four headers")

if __name__=="__main__":
    p=argparse.ArgumentParser(description=__doc__)
    for name in ("lang","spacer","snap","output"):p.add_argument(name,type=Path)
    a=p.parse_args()
    generate(*(getattr(a,k).resolve() for k in ("lang","spacer","snap","output")))

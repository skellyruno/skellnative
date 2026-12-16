#pragma once
// Portable, fixed-capacity layout decoder shared by native loader and tests.
// This format is UI only; it must never enter the audio processing path.
#include <array>
#include <cstddef>
#include <cstdint>
#include <cstring>

namespace forge_visual {
constexpr std::size_t headerSize=64,recordSize=208,maxComponents=64,themeSize=16,maxBytes=headerSize+recordSize*maxComponents+themeSize+4;
enum class Kind : unsigned char { knob=1, fader=2, label=3 };
struct Component {
    Kind kind{}; std::uint32_t param{};
    int x{},y{},w{},h{};
    std::array<char16_t,97> text{};
    bool hit(int px,int py)const noexcept{return px>=x&&py>=y&&px<x+w&&py<y+h;}
};
struct Appearance {
    bool enabled=false;
    std::array<std::array<unsigned char,3>,4> colours{}; // background, accent, ink, surface
    unsigned font{},finish{}; // fixed system font / procedural finish selectors
};
struct Layout {
    bool enabled=false;int width{},height{};unsigned count{};
    std::array<Component,maxComponents> items{};
    Appearance appearance{};
};
inline std::uint16_t u16(const unsigned char* p)noexcept{return std::uint16_t(p[0])|std::uint16_t(std::uint16_t(p[1])<<8);}
inline std::uint32_t u32(const unsigned char* p)noexcept{return std::uint32_t(p[0])|(std::uint32_t(p[1])<<8)|(std::uint32_t(p[2])<<16)|(std::uint32_t(p[3])<<24);}
inline std::uint32_t crc32(const unsigned char* p,std::size_t n)noexcept{
    std::uint32_t c=0xffffffffu;for(std::size_t i=0;i<n;++i){c^=p[i];for(unsigned k=0;k<8;++k)c=(c>>1)^(0xedb88320u&(0u-(c&1u)));}return c^0xffffffffu;
}
inline bool decode(const unsigned char* p,std::size_t size,const unsigned char* fingerprint,const unsigned char* product,const std::uint32_t* ids,std::size_t n,Layout& out)noexcept{
    if(!p||!fingerprint||!product||(!ids&&n)||size<headerSize+4||size>maxBytes)return false;
    const bool styled=std::memcmp(p,"SKFGUI02",8)==0;
    if(!styled&&std::memcmp(p,"SKFGUI01",8)!=0)return false;
    const unsigned w=u16(p+8),h=u16(p+10),count=u16(p+12);
    if(w<240||w>2048||h<160||h>2048||count>maxComponents||u16(p+14)||size!=headerSize+recordSize*count+(styled?themeSize:0)+4||
       std::memcmp(p+16,fingerprint,32)||std::memcmp(p+48,product,16)||crc32(p,size-4)!=u32(p+size-4))return false;
    Layout candidate{};candidate.enabled=true;candidate.width=static_cast<int>(w);candidate.height=static_cast<int>(h);candidate.count=count;
    for(unsigned i=0;i<count;++i){
        const auto* q=p+headerSize+i*recordSize;auto& c=candidate.items[i];
        if(q[0]<1||q[0]>3||q[1])return false;
        c.kind=static_cast<Kind>(q[0]);const unsigned len=u16(q+2);c.param=u32(q+4);
        c.x=u16(q+8);c.y=u16(q+10);c.w=u16(q+12);c.h=u16(q+14);
        if(len>96||c.w<24||c.h<24||unsigned(c.x+c.w)>w||unsigned(c.y+c.h)>h)return false;
        if(c.kind==Kind::label){if(c.param)return false;}
        else{bool found=false;for(std::size_t j=0;j<n;++j)if(ids[j]==c.param){found=true;break;}if(!found)return false;}
        unsigned scalars=0;
        for(unsigned j=0;j<96;++j){
            const auto t=u16(q+16+2*j);
            if(j>=len){if(t)return false;continue;}
            if(t<32)return false;
            if(t>=0xd800&&t<=0xdbff){if(j+1>=len)return false;const auto next=u16(q+16+2*(j+1));if(next<0xdc00||next>0xdfff)return false;}
            else if(t>=0xdc00&&t<=0xdfff){if(!j)return false;const auto prev=u16(q+16+2*(j-1));if(prev<0xd800||prev>0xdbff)return false;}
            if(t<0xdc00||t>0xdfff)++scalars;
            c.text[j]=static_cast<char16_t>(t);
        }
        if(scalars>48)return false;
    }
    if(styled){
        const auto* q=p+headerSize+recordSize*count;
        if(q[12]>2||q[13]>2||q[14]||q[15])return false;
        auto& a=candidate.appearance;a.enabled=true;a.font=q[12];a.finish=q[13];
        for(unsigned i=0;i<4;++i)for(unsigned j=0;j<3;++j)a.colours[i][j]=q[i*3+j];
    }
    out=candidate;return true;
}
inline unsigned parameterIndex(const std::uint32_t* ids,unsigned n,std::uint32_t id)noexcept{for(unsigned i=0;i<n;++i)if(ids[i]==id)return i;return n;}
inline unsigned hit(const Layout& layout,const std::uint32_t* ids,unsigned n,int x,int y)noexcept{
    for(unsigned i=layout.count;i>0;--i){const auto& c=layout.items[i-1];if(c.kind!=Kind::label&&c.hit(x,y))return parameterIndex(ids,n,c.param);}return n;
}
inline unsigned next(const Layout& layout,const std::uint32_t* ids,unsigned n,unsigned focus,bool forward)noexcept{
    std::array<unsigned,maxComponents> order{};unsigned count=0;
    for(unsigned i=0;i<layout.count;++i){const auto& c=layout.items[i];if(c.kind==Kind::label)continue;const auto slot=parameterIndex(ids,n,c.param);if(slot==n)continue;bool duplicate=false;for(unsigned j=0;j<count;++j)if(order[j]==slot)duplicate=true;if(!duplicate)order[count++]=slot;}
    if(!count)return n;
    for(unsigned i=0;i<count;++i)if(order[i]==focus)return order[(i+(forward?1:count-1))%count];
    return order[forward?0:count-1];
}
}

#pragma once
#include "RefineLag.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <utility>
namespace skellnative::spatial {
// Calibrated noncoplanar array, far-field plane waves. Positive pair lag
// means the second mic is later. Worker only; not a multi-source separator.
struct DirectionPoint { double x{},y{},z{}; };
struct PairDelay { double samples{};bool valid{}; };
struct RobustDirection { DirectionPoint unit{}; double azimuth{},elevation{},rms{}; unsigned inliers{};bool valid{}; };
using DirectionArray=std::array<DirectionPoint,4>;
using DirectionPairs=std::array<PairDelay,6>;
inline constexpr std::array<std::array<std::size_t,2>,6> directionPairs{{{{0,1}},{{0,2}},{{0,3}},{{1,2}},{{1,3}},{{2,3}}}};
namespace direction_detail {
inline DirectionPoint subtract(DirectionPoint a,DirectionPoint b) noexcept {return {a.x-b.x,a.y-b.y,a.z-b.z};}
inline DirectionPoint scale(DirectionPoint a,double s) noexcept {return {a.x*s,a.y*s,a.z*s};}
inline double dot(DirectionPoint a,DirectionPoint b) noexcept {return a.x*b.x+a.y*b.y+a.z*b.z;}
inline DirectionPoint cross(DirectionPoint a,DirectionPoint b) noexcept {return {a.y*b.z-a.z*b.y,a.z*b.x-a.x*b.z,a.x*b.y-a.y*b.x};}
inline double norm(DirectionPoint a) noexcept {return std::sqrt(dot(a,a));}
inline bool solve(const std::array<DirectionPoint,3>& a,const std::array<double,3>& b,DirectionPoint& out) noexcept {
    const auto x=cross(a[1],a[2]),y=cross(a[2],a[0]),z=cross(a[0],a[1]);
    const double d=dot(a[0],x),s=norm(a[0])*norm(a[1])*norm(a[2]);
    if(!(s>1e-15)||std::abs(d)<1e-5*s)return false;
    out={(b[0]*x.x+b[1]*y.x+b[2]*z.x)/d,(b[0]*x.y+b[1]*y.y+b[2]*z.y)/d,(b[0]*x.z+b[1]*y.z+b[2]*z.z)/d};return std::isfinite(norm(out));
}
}
inline RobustDirection robustDirection(const DirectionArray& p,const DirectionPairs& delays,double rate,double tolerance=.35) noexcept {
    using namespace direction_detail;
    if(!std::isfinite(rate)||rate<8000||rate>192000||!std::isfinite(tolerance)||tolerance<.1||tolerance>1.)return {};
    std::array<DirectionPoint,6> rows{};unsigned available=0;
    for(std::size_t k=0;k<6;++k){const auto ids=directionPairs[k];rows[k]=scale(subtract(p[ids[0]],p[ids[1]]),rate/343.);
        const double length=norm(rows[k]);if(!std::isfinite(length)||length<.05||length>62.)return {};
        if(delays[k].valid&&std::isfinite(delays[k].samples)&&std::abs(delays[k].samples)<=length+tolerance)++available;}
    const auto usable=[&](std::size_t k){return delays[k].valid&&std::isfinite(delays[k].samples)&&std::abs(delays[k].samples)<=norm(rows[k])+tolerance;};
    if(available<4)return {};
    const unsigned required=std::max(4u,available-1);
    const auto assess=[&](DirectionPoint u){unsigned count=0;double err=0;for(std::size_t k=0;k<6;++k)if(usable(k)){const double r=dot(rows[k],u)-delays[k].samples;if(std::abs(r)<=tolerance){++count;err+=r*r;}}return std::pair<unsigned,double>{count,err};};
    DirectionPoint best{};unsigned count=0;double err=0;
    for(std::size_t i=0;i<4;++i)for(std::size_t j=i+1;j<5;++j)for(std::size_t k=j+1;k<6;++k){
        if(!usable(i)||!usable(j)||!usable(k))continue;
        DirectionPoint u{};if(!solve({rows[i],rows[j],rows[k]},{delays[i].samples,delays[j].samples,delays[k].samples},u))continue;
        const double len=norm(u);if(len<.75||len>1.25)continue;u=scale(u,1./len);const auto q=assess(u);
        if(q.first>count||(q.first==count&&q.second<err)){best=u;count=q.first;err=q.second;}
    }
    if(count<required)return {};
    // Least squares using only the consensus observations, then enforce unit norm.
    std::array<DirectionPoint,3> normal{};DirectionPoint rhs{};
    for(std::size_t k=0;k<6;++k)if(usable(k)&&std::abs(dot(rows[k],best)-delays[k].samples)<=tolerance){
        const auto a=rows[k];const double b=delays[k].samples;
        normal[0].x+=a.x*a.x;normal[0].y+=a.x*a.y;normal[0].z+=a.x*a.z;
        normal[1].x+=a.y*a.x;normal[1].y+=a.y*a.y;normal[1].z+=a.y*a.z;
        normal[2].x+=a.z*a.x;normal[2].y+=a.z*a.y;normal[2].z+=a.z*a.z;
        rhs.x+=a.x*b;rhs.y+=a.y*b;rhs.z+=a.z*b;
    }
    DirectionPoint u{};if(solve(normal,{rhs.x,rhs.y,rhs.z},u)){const double len=norm(u);if(len>.75&&len<1.25){u=scale(u,1./len);const auto q=assess(u);if(q.first>count||(q.first==count&&q.second<=err)){best=u;count=q.first;err=q.second;}}}
    return {best,std::atan2(best.y,best.x),std::asin(std::clamp(best.z,-1.,1.)),std::sqrt(err/static_cast<double>(count)),count,true};
}
inline RobustDirection locateDirection(const DirectionArray& p,const std::array<const float*,4>& pcm,std::size_t n,double rate,double tolerance=.35) noexcept {
    using namespace direction_detail;
    if(!std::isfinite(rate)||rate<8000||rate>192000)return {};
    DirectionPairs delays{};for(std::size_t k=0;k<6;++k){const auto ids=directionPairs[k];const double span=norm(subtract(p[ids[0]],p[ids[1]]))*rate/343.;
        if(!std::isfinite(span)||span<.05||span>62.)return {};
        const auto d=refineLag(pcm[ids[0]],pcm[ids[1]],n,static_cast<int>(std::ceil(span))+2);delays[k]={d.samples,d.valid};}
    return robustDirection(p,delays,rate,tolerance);
}
} // namespace skellnative::spatial

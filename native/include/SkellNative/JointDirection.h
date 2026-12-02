#pragma once
#include "RobustDirection.h"
namespace skellnative::spatial {
// Worker-side single dominant-source search: score physically consistent
// fractional delays jointly, rather than requiring every pair to have a unique peak.
struct JointDirectionEstimate { DirectionPoint unit{}; double azimuth{},elevation{},similarity{},margin{}; bool valid{}; };
inline JointDirectionEstimate jointDirection(const DirectionArray& geometry,
    const std::array<const float*,4>& pcm,std::size_t n,double rate) noexcept {
    using namespace direction_detail;
    if(n<256||n>4096||!std::isfinite(rate)||rate<8000||rate>192000)return {};
    std::array<DirectionPoint,6> rows{};std::array<int,6> radius{};int edge=0;
    for(std::size_t k=0;k<6;++k){const auto ids=directionPairs[k];rows[k]=scale(subtract(geometry[ids[0]],geometry[ids[1]]),rate/343.);
        const double span=norm(rows[k]);if(!std::isfinite(span)||span<.05||span>62.)return {};
        radius[k]=static_cast<int>(std::ceil(span))+2;edge=std::max(edge,radius[k]+2);}
    DirectionPoint test{};if(!solve({rows[0],rows[1],rows[2]},{1.,1.,1.},test))return {};
    const auto begin=static_cast<std::size_t>(edge),end=n-begin;
    if(n<2*begin+64)return {};
    std::array<std::array<double,4096>,4> x{};
    for(std::size_t c=0;c<4;++c){if(!pcm[c])return {};for(std::size_t i=0;i<n;++i){if(!std::isfinite(pcm[c][i]))return {};x[c][i]=pcm[c][i];}
        for(std::size_t i=n-1;i>0;--i)x[c][i]-=.95*x[c][i-1];}
    const double count=static_cast<double>(end-begin);
    std::array<std::array<double,129>,6> curves{};
    for(std::size_t k=0;k<6;++k){const auto ids=directionPairs[k];const auto& a=x[ids[0]];const auto& b=x[ids[1]];
        double sx=0,xx=0;for(std::size_t i=begin;i<end;++i){sx+=a[i];xx+=a[i]*a[i];}xx-=sx*sx/count;if(xx<1e-16)return {};
        for(int lag=-radius[k];lag<=radius[k];++lag){double sy=0,yy=0,xy=0;for(std::size_t i=begin;i<end;++i){const double y=b[static_cast<std::size_t>(static_cast<int>(i)+lag)];sy+=y;yy+=y*y;xy+=a[i]*y;}yy-=sy*sy/count;xy-=sx*sy/count;if(yy<1e-16)return {};
            curves[k][static_cast<std::size_t>(lag+64)]=std::clamp(xy/std::sqrt(xx*yy),-1.,1.);}}
    const auto score=[&](DirectionPoint u){std::array<double,6> q{};
        for(std::size_t k=0;k<6;++k){const double lag=dot(rows[k],u);const int j=static_cast<int>(std::floor(lag));const double t=lag-j;const auto& v=curves[k];const auto i=static_cast<std::size_t>(j+64);
            q[k]=std::clamp(-t*(t-1)*(t-2)*v[i-1]/6+(t+1)*(t-1)*(t-2)*v[i]/2-(t+1)*t*(t-2)*v[i+1]/2+(t+1)*t*(t-1)*v[i+2]/6,-1.,1.);}
        std::sort(q.begin(),q.end());return (q[0]*.25+q[1]+q[2]+q[3]+q[4]+q[5])/5.25;};
    constexpr double rad=3.14159265358979323846/180.;
    const auto unit=[](double a,double e){return DirectionPoint{std::cos(e)*std::cos(a),std::cos(e)*std::sin(a),std::sin(e)};};
    DirectionPoint best{};double peak=-2.;
    const int grid=rate>96000.?5:10;
    for(int e=-90;e<=90;e+=grid)for(int a=-180;a<180;a+=grid){const auto u=unit(a*rad,e*rad);const double q=score(u);if(q>peak){peak=q;best=u;}}

    const auto search=[&](int width,int step){const double az=std::atan2(best.y,best.x),el=std::asin(std::clamp(best.z,-1.,1.));for(int e=-width;e<=width;e+=step)for(int a=-width;a<=width;a+=step){const auto u=unit(az+a*rad,std::clamp(el+e*rad,-90*rad,90*rad));const double q=score(u);if(q>peak){peak=q;best=u;}}};
    search(12,2);search(3,1);
    if(peak<.65)return {};
    double rival=-2.;for(int e=-90;e<=90;e+=grid)for(int a=-180;a<180;a+=grid){const auto u=unit(a*rad,e*rad);if(dot(best,u)<std::cos(25*rad))rival=std::max(rival,score(u));}
    if(peak-rival<.01)return {};
    return {best,std::atan2(best.y,best.x),std::asin(std::clamp(best.z,-1.,1.)),peak,peak-rival,true};
}
} // namespace skellnative::spatial

#pragma once
#include "RobustDirection.h"
#include <cstdint>
namespace skellnative::spatial {
// At most three simultaneous directions. IDs describe continuous trajectories,
// not speaker identity. Worker-side association, fixed storage, no allocation.
struct DirectionObservation { DirectionPoint unit{};bool valid{}; };
inline DirectionObservation directionObservation(double az,double el) noexcept {
    if(!std::isfinite(az)||!std::isfinite(el)||std::abs(el)>1.5707963267948966)return {};
    return {{std::cos(el)*std::cos(az),std::cos(el)*std::sin(az),std::sin(el)},true};
}
struct MultiDirectionTrack { DirectionPoint unit{};std::uint64_t id{};double age{};bool valid{},observed{}; };
class MultiDirectionTracker {
    using Point=DirectionPoint;
    static constexpr double rad=3.14159265358979323846/180.;
    static Point add(Point a,Point b) noexcept {return {a.x+b.x,a.y+b.y,a.z+b.z};}
    static Point normalize(Point a) noexcept {using namespace direction_detail;const double n=norm(a);return n>1e-12?scale(a,1./n):Point{};}
    static double distance(Point a,Point b) noexcept {return std::acos(std::clamp(direction_detail::dot(a,b),-1.,1.));}
    struct State {Point unit{},velocity{};double age{};unsigned hits{};std::uint64_t id{};bool observed{};};
public:
    void reset() noexcept {states_={};nextId_=1;}
    std::array<MultiDirectionTrack,3> update(const std::array<DirectionObservation,3>& input,double dt) noexcept {
        using namespace direction_detail;
        if(!std::isfinite(dt)||dt<=0||dt>.25){states_={};return {};}
        std::array<DirectionObservation,3> obs{};
        for(std::size_t j=0;j<3;++j){const double length=norm(input[j].unit);if(input[j].valid&&std::isfinite(length)&&length>.9&&length<1.1)obs[j]={normalize(input[j].unit),true};}
        // Suppress coincident peaks before association, without using score rank
        // to identify an existing trajectory.
        for(std::size_t j=0;j<3;++j)if(obs[j].valid)for(std::size_t k=j+1;k<3;++k)if(obs[k].valid&&distance(obs[j].unit,obs[k].unit)<2*rad)obs[k].valid=false;
        for(auto& s:states_)if(s.hits){s.observed=false;s.age+=dt;s.unit=normalize(add(s.unit,scale(s.velocity,dt)));s.velocity=subtract(s.velocity,scale(s.unit,dot(s.velocity,s.unit)));if(s.age>.30)s={};}
        // Exact global assignment over three slots and three observations. A
        // missing detection is preferable to a geometrically implausible match.
        std::array<int,3> best{{-1,-1,-1}};double bestCost=1e9;
        for(int a=-1;a<3;++a)for(int b=-1;b<3;++b)for(int c=-1;c<3;++c){
            if((a>=0&&(a==b||a==c))||(b>=0&&b==c))continue;
            const std::array<int,3> ix{{a,b,c}};double cost=0;bool ok=true;
            for(std::size_t i=0;i<3;++i){const auto& s=states_[i];const int j=ix[i];
                if(!s.hits){if(j>=0)ok=false;continue;}
                const double gate=std::min(28.,7.+140.*dt+35.*s.age)*rad;
                if(j<0){cost+=gate;continue;}
                const auto& q=obs[static_cast<std::size_t>(j)];if(!q.valid){ok=false;break;}
                const double d=distance(s.unit,q.unit);if(d>=gate){ok=false;break;}
                cost+=d;
            }
            if(ok&&cost<bestCost){bestCost=cost;best=ix;}
        }
        std::array<bool,3> used{};
        for(std::size_t i=0;i<3;++i){auto& s=states_[i];if(!s.hits)continue;
            if(best[i]<0){if(!s.id)s={};else s.velocity=scale(s.velocity,std::exp(-dt/.35));continue;}
            const auto j=static_cast<std::size_t>(best[i]);used[j]=true;const auto q=obs[j].unit;
            const auto innovation=subtract(q,scale(s.unit,dot(s.unit,q)));
            const double alpha=1.-std::exp(-dt/.045);
            s.unit=normalize(add(s.unit,scale(innovation,alpha)));
            // Alpha-beta correction retains motion through crossings and short gaps.
            s.velocity=add(scale(s.velocity,std::exp(-dt/.65)),scale(innovation,.35*alpha/std::max(dt,s.age)));
            s.velocity=subtract(s.velocity,scale(s.unit,dot(s.velocity,s.unit)));
            const double speed=norm(s.velocity);if(speed>3.)s.velocity=scale(s.velocity,3./speed);
            s.age=0;s.observed=true;if(s.hits<3)++s.hits;if(s.hits==3&&!s.id)s.id=nextId_++;
        }
        // Birth requires three consecutive observations; never replace a live
        // track with an isolated remote peak. Don't birth near an existing track.
        for(std::size_t j=0;j<3;++j)if(obs[j].valid&&!used[j]){
            bool close=false;for(const auto& s:states_)if(s.hits&&distance(s.unit,obs[j].unit)<9*rad)close=true;
            if(close)continue;
            for(auto& s:states_)if(!s.hits){s.unit=obs[j].unit;s.hits=1;s.observed=true;break;}
        }
        std::array<MultiDirectionTrack,3> out{};
        for(std::size_t i=0;i<3;++i){const auto& s=states_[i];if(s.id)out[i]={s.unit,s.id,s.age,true,s.observed};}
        return out;
    }
private:
    std::array<State,3> states_{};std::uint64_t nextId_=1;
};
} // namespace skellnative::spatial

#pragma once
#include "JointDirection.h"
namespace skellnative::spatial {
// Causal single-source spherical tracker. Call at measurement cadence, on the
// analysis worker. Reject isolated jumps; never claim a prediction is observed.
struct DirectionTrack { DirectionPoint unit{}; double azimuth{},elevation{},age{}; bool valid{},observed{}; };
class DirectionTracker {
public:
    void reset() noexcept {*this=DirectionTracker{};}
    DirectionTrack update(const JointDirectionEstimate& measurement,double dt) noexcept {
        using namespace direction_detail;
        if(!std::isfinite(dt)||dt<=0||dt>.5){reset();return {};}
        constexpr double radians=3.14159265358979323846/180.;
        const auto add=[](DirectionPoint a,DirectionPoint b){return DirectionPoint{a.x+b.x,a.y+b.y,a.z+b.z};};
        const auto normalized=[](DirectionPoint a){const double length=norm(a);return length>1e-12?scale(a,1./length):DirectionPoint{};};
        const double length=norm(measurement.unit);
        const bool usable=measurement.valid&&std::isfinite(length)&&length>.9&&length<1.1&&
            std::isfinite(measurement.similarity)&&measurement.similarity>=.65&&std::isfinite(measurement.margin)&&measurement.margin>=.01;
        const auto candidate=usable?normalized(measurement.unit):DirectionPoint{};
        if(active_){
            // Tangent-vector prediction, then projection back to the sphere.
            unit_=normalized(add(unit_,scale(velocity_,dt)));
            velocity_=subtract(velocity_,scale(unit_,dot(velocity_,unit_)));
            age_+=dt;
            const double gate=std::min(32.,9.+160.*dt+40.*age_)*radians;
            if(usable&&dot(unit_,candidate)>=std::cos(gate)){
                const auto innovation=subtract(candidate,scale(unit_,dot(candidate,unit_)));
                const double alpha=1.-std::exp(-dt/.075);
                unit_=normalized(add(unit_,scale(innovation,alpha)));
                velocity_=add(scale(velocity_,std::exp(-dt/.3)),scale(innovation,.12*alpha/dt));
                velocity_=subtract(velocity_,scale(unit_,dot(velocity_,unit_)));
                const double speed=norm(velocity_);if(speed>2.5)velocity_=scale(velocity_,2.5/speed);
                age_=0.;pendingCount_=0;return result(true);
            }
            // A rejected observation is not fed into velocity or position.
            velocity_=scale(velocity_,std::exp(-dt/.10));
            if(age_>.25){active_=false;velocity_={};}
        }
        if(usable){
            if(!pendingCount_||dot(pending_,candidate)<std::cos(12.*radians)){pending_=candidate;pendingCount_=1;}
            else{pending_=normalized(add(scale(pending_,static_cast<double>(pendingCount_)),candidate));++pendingCount_;}
            if(pendingCount_>=3){unit_=pending_;velocity_={};active_=true;age_=0.;pendingCount_=0;return result(true);}
        }else pendingCount_=0;
        return active_?result(false):DirectionTrack{};
    }
private:
    DirectionTrack result(bool observed) const noexcept {return {unit_,std::atan2(unit_.y,unit_.x),std::asin(std::clamp(unit_.z,-1.,1.)),age_,active_,observed};}
    DirectionPoint unit_{},velocity_{},pending_{};double age_{};unsigned pendingCount_{};bool active_{};
};
} // namespace skellnative::spatial

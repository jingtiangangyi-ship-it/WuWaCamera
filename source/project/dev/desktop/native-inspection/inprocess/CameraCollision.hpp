#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>

namespace wuwa_collision {
using Vec = std::array<float,3>;
inline bool finite(const Vec& v) {
    return std::all_of(v.begin(),v.end(),[](float f){return std::isfinite(f) && std::abs(f)<1.0e8f;});
}
inline float distance(const Vec& a,const Vec& b) {
    const float x=a[0]-b[0],y=a[1]-b[1],z=a[2]-b[2];
    return std::sqrt(x*x+y*y+z*z);
}
struct Request {
    Vec stock{},target{};
    float radius{12},skin{2};
    uint64_t actor{},generation{};
    uintptr_t water_actor{};
    float recovery_delay{},recovery_rate{10};
    uintptr_t ignore_actor{},target_actor{};
};
struct Hit {
    bool valid{},blocking{},initial_overlap{};
    float time{1};
};
enum class Status {clear,retracted,recovering,stock_query_failed,stock_initial_overlap,stock_invalid};
struct Result {Vec position{};Status status{Status::stock_invalid};float fraction{};bool custom{};};
using Query = Hit(*)(void*,const Request&);

// Store progress along this frame's freshly queried segment, never an old world position.
class Solver {
    uint64_t actor_{},generation_{};
    float fraction_{1},clear_time_{};
    bool tracked_{};
public:
    void reset(){tracked_=false;fraction_=1;clear_time_=0;actor_=generation_=0;}
    Result solve(const Request& q,float dt,Query query,void* context) {
        Result out{q.stock};
        if(!finite(q.stock)||!finite(q.target)||!std::isfinite(q.radius)||q.radius<=0||q.radius>100||
           !std::isfinite(q.skin)||q.skin<0||q.skin>20||!std::isfinite(dt)||dt<0||!q.actor||
           !std::isfinite(q.recovery_delay)||q.recovery_delay<0||q.recovery_delay>2||!std::isfinite(q.recovery_rate)||q.recovery_rate<=0||q.recovery_rate>50) {
            reset();return out;
        }
        const float length=distance(q.stock,q.target);
        if(!std::isfinite(length)||length<0.001f||length>2000) {reset();return out;}
        if(!tracked_||actor_!=q.actor||generation_!=q.generation) {
            fraction_=1;clear_time_=0;actor_=q.actor;generation_=q.generation;tracked_=true;
        }
        const Hit hit=query?query(context,q):Hit{};
        if(!hit.valid||!std::isfinite(hit.time)||hit.time<0||hit.time>1||(!hit.blocking&&hit.time!=1)) {
            reset();out.status=Status::stock_query_failed;return out;
        }
        if(hit.initial_overlap) {reset();out.status=Status::stock_initial_overlap;return out;}
        const float limit=hit.blocking?std::max(0.0f,hit.time-q.skin/length):1.0f;
        if(limit<=fraction_) {fraction_=limit;clear_time_=0;}
        else {clear_time_+=std::min(dt,.1f);if(clear_time_>=q.recovery_delay)fraction_+= (limit-fraction_)*(-std::expm1(-q.recovery_rate*std::min(dt,0.1f)));}
        fraction_=std::clamp(fraction_,0.0f,limit);
        out.fraction=fraction_;out.custom=fraction_>0;
        out.status=hit.blocking?Status::retracted:(fraction_<0.999f?Status::recovering:Status::clear);
        for(size_t i=0;i<3;++i)out.position[i]=q.stock[i]+(q.target[i]-q.stock[i])*fraction_;
        return out;
    }
};
}

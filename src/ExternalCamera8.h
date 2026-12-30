#pragma once
#include <cstdint>
// Protected by the frame publication lock. Lifecycle invalidation keeps
// the serial increasing so a delayed return cannot affect a later client.
namespace wof {
struct CameraYield8 {
    std::uint64_t serial{},pending{},confirmed{};
    double expires{};
    void invalidate(){pending=confirmed=0;expires=0;}
    std::uint64_t request(double time,unsigned milliseconds){
        if(!milliseconds||milliseconds>5000||(pending&&expires>time))return 0;
        confirmed=0;expires=time+milliseconds*.001;
        return pending=++serial;
    }
    std::uint64_t sample(double time){
        if(time>=expires)invalidate();
        return pending;
    }
    void publish(std::uint64_t token,bool owned){
        confirmed=(!owned&&token==pending)?token:0;
    }
    bool release(std::uint64_t token,double time){
        if(!token||sample(time)!=token)return false;
        invalidate();return true;
    }
};
}

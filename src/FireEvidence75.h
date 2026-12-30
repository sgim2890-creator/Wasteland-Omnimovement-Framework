#pragma once
#include <cmath>
#include <cstdint>

namespace wof::camera7 {
// Opaque equality values only. No saved pointer is dereferenced on a later tick.
struct Magazine75 {
    std::uint64_t frame{},player{},cell{},loaded{},stack{};
    unsigned epoch{},weapon{},ammo{};
    int rounds=-1;
    double time{};
    int observe(Magazine75 sample,bool discharge){
        const auto dt=sample.time-time;
        const bool valid=sample.player&&sample.cell&&sample.loaded&&sample.weapon&&
            sample.stack&&sample.ammo&&sample.rounds>=0&&std::isfinite(sample.time);
        const bool adjacent=valid&&frame&&frame+1==sample.frame&&epoch==sample.epoch&&
            player==sample.player&&cell==sample.cell&&loaded==sample.loaded&&stack==sample.stack&&
            weapon==sample.weapon&&ammo==sample.ammo&&dt>0.&&dt<=.10;
        const auto spent=adjacent&&discharge&&rounds>sample.rounds?rounds-sample.rounds:0;
        *this=valid?sample:Magazine75{};
        // A large magazine replacement is not a burst. No delayed queue.
        return spent<=8?spent:0;
    }
};
}

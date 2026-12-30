#pragma once
#include "Core.h"
#include <cmath>
#include <cstdio>
#include <cstring>

namespace wof {
// Value-only recovery telemetry. The caller supplies the current owner and
// monotonic time of loss. Never infer a successful write from authorization.
struct SlideHud75 {
    struct View {
        const char* reason="none";
        double lostAt=-1; // Same real-time seconds as Snapshot::time.
        unsigned attempts=0,ok=0;
        bool pending=false;
        double remainingMs=0,elapsedMs=-1;
        bool watchdog=false;
        std::uint64_t session=0;
        const char* owner=nullptr;
    };
    static void append(char (&msg)[480],const Snapshot& s,U generation,bool korean,bool rich,const View& v){
        const auto& x=s.slide;
        const auto id=x.id?x.id:x.cleanupID?x.cleanupID:v.session;
        const auto owner=v.owner&&*v.owner?v.owner:x.owner?x.owner:"?";
        const auto why=v.reason&&*v.reason?v.reason:"none";
        const auto watch=v.watchdog||x.watchdog?"ON":"OFF";
        char lost[24]="--",remaining[20]="--",elapsed[20]="--";
        if(std::isfinite(v.lostAt)&&v.lostAt>=0&&v.lostAt<=s.time)
            std::snprintf(lost,sizeof(lost),"%.3fs",v.lostAt);
        if(v.pending&&std::isfinite(v.remainingMs)&&v.remainingMs>=0)
            std::snprintf(remaining,sizeof(remaining),"%.0fms",v.remainingMs);
        if(std::isfinite(v.elapsedMs)&&v.elapsedMs>=0)
            std::snprintf(elapsed,sizeof(elapsed),"%.0fms",v.elapsedMs);
        // Motion Lab splits each " | " into a new line. Preserve its
        // existing phase, current owner and actual propulsion receipt.
        if(rich){
            char extra[352]{};
            const auto n=std::snprintf(extra,sizeof(extra),
                korean?" | 이동 %.24s · 세대 %u · 세션 %llu | 상실 %.42s @%s | 복구 성공/시도 %u/%u · %s | 입력 대기 %s %s · 감시 %s":
                       " | Move %.24s · Gen %u · Session %llu | Loss %.42s @%s | Recovered/attempts %u/%u · %s | Pending %s %s · Watch %s",
                owner,generation,id,why,lost,v.ok,v.attempts,elapsed,v.pending?"ON":"OFF",remaining,watch);
            auto used=std::strlen(msg);
            if(used>=3&&!std::memcmp(msg+used-3," | ",3))used-=3;
            if(n>0&&size_t(n)<sizeof(extra)&&used+size_t(n)<sizeof(msg)){
                std::memcpy(msg+used,extra,size_t(n)+1);
                return;
            }
        }
        // A compact one-line fallback for native notifications and unusually
        // long status labels. READY refers only to the verified clip gate.
        const auto phase=x.cleanupID?"CLEANUP":x.id?x.state:x.proof?"READY":x.gate;
        std::snprintf(msg,sizeof(msg),
            korean?"활주 %.24s %.24s | 상실 %.42s @%s | 성공/시도 %u/%u %s | 대기 %s %s 감시 %s G%u S%llu":
                   "Slide %.24s %.24s | Loss %.42s @%s | OK/tries %u/%u %s | Pending %s %s Watch %s G%u S%llu",
            phase?phase:"?",owner,why,lost,v.ok,v.attempts,elapsed,v.pending?"ON":"OFF",remaining,watch,generation,id);
    }
};
}

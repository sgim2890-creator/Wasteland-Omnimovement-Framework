#pragma once
#include "Runtime.h"
#include "PrismaUI_F4_API.h"
#include <atomic>
#include <cstdio>

namespace wof {
// Only the game update thread touches the view. DOM-ready publishes an ID,
// never dereferences a game object. No focus, keyboard capture, or new hooks.
struct LabHud66 {
    inline static PRISMA_UI_API::IVPrismaUI6* api=nullptr;
    inline static PrismaView view=0;
    inline static std::atomic<PrismaView> ready{};
    inline static bool tried=false,visible=false;
    static void leave(){
        if(visible&&api&&view&&ready.load()==view&&api->IsValid(view))
            api->InteropCall(view,"wofStatus","0~100~1~");
        visible=false;
    }
    static void send(const MotionOptions& o,const char* text){
        if(!tried){
            tried=true;
            api=PRISMA_UI_API::RequestPluginAPI<PRISMA_UI_API::IVPrismaUI6>();
            if(api)view=api->CreateView("WOF66/index.html",[](PrismaView id){ready.store(id);});
        }
        if(!api||!view||ready.load()!=view||!api->IsValid(view)){showHUD(text);return;}
        char msg[640];
        std::snprintf(msg,sizeof(msg),"%d~%d~%d~%s",o.labCorner,o.labSize,o.labDuration,text);
        api->InteropCall(view,"wofStatus",msg);
        visible=true;
    }
    static void proof(const MotionOptions& o,const char* status,const char* text,const char* why,
                      const motion::ComparePulse& p){
        if(o.labLanguage){send(o,text);return;}
        char msg[300]{};
        const auto is=[&](const char* k){return std::strcmp(status,k)==0;};
        if(is("cancel"))std::snprintf(msg,sizeof(msg),"시험 취소 | %s | 설정 복원",why);
        else if(is("complete"))std::snprintf(msg,sizeof(msg),"관절 시험 완료 | 설정 복원");
        else if(is("incomplete"))std::snprintf(msg,sizeof(msg),"시험 불완전 | Graph 응답 누락 | 설정 복원");
        else if(is("rearm"))std::snprintf(msg,sizeof(msg),"시험 준비 중 | %s",why);
        else if(is("countdown"))std::snprintf(msg,sizeof(msg),"잠시 정지해 주세요 | %d초 후 시작",std::atoi(text+std::strlen("VISUAL PROOF | STARTING IN ")));
        else if(!p.trial)std::snprintf(msg,sizeof(msg),"실험 준비 | 이동키를 놓고 정지하세요");
        else {
            const char* label=p.cue;
            constexpr const char* cuesKo[][2]={{"BASELINE","기준 자세"},{"POSITIVE","양수 회전"},{"RETURN","영점 복귀"},
                {"NEGATIVE","음수 회전"},{"RESTORED","원래 자세"},{"FORWARD LEAN","전방 숙이기"},{"LEFT LEAN","좌측 기울기"},
                {"RIGHT LEAN","우측 기울기"},{"TWIST LEFT","좌측 비틀기"},{"TWIST RIGHT","우측 비틀기"},
                {"LEFT SHOULDER","왼쪽 어깨"},{"RIGHT SHOULDER","오른쪽 어깨"},{"NECK","목"},{"PELVIS / SPINE","골반과 척추"}};
            for(const auto& item:cuesKo)if(!std::strcmp(label,item[0]))label=item[1];
            if(p.isolated())std::snprintf(msg,sizeof(msg),"축 시험 %d/%d · %s %c | %s %d/5",p.trial,p.trials(),
                PoseProbe::names[p.joint],'X'+p.axis,label,p.step);
            else std::snprintf(msg,sizeof(msg),"시험 %d/%d · 요청 %.0f%% | %s %d/%d | Stage E · 대상 6관절 18채널",
                p.trial,p.trials(),p.gain*100.,label,p.step,p.steps());
        }
        send(o,msg);
    }
};
}

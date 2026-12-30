// Re-evaluate sampled E0/E1/E2/E2.5 decisions only. There is no engine simulation,
// game memory, generated telemetry, inferred calibration or position feedback.
#include "Inertia.h"
#include <array>
#include <cstdio>
#include <filesystem>
#include <fstream>
#include <map>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

namespace {
using namespace wof;

// Recorder emits unquoted, comma-free labels and numbers.
std::vector<std::string> split(std::string line){
    if(!line.empty() && line.back()=='\r')line.pop_back();
    std::istringstream in(line);
    std::vector<std::string> fields;
    for(std::string field;std::getline(in,field,',');)fields.push_back(field);
    return fields;
}
template<size_t N>
size_t label(const std::string& text,const char* const (&values)[N]){
    for(size_t i=0;i<N;++i)if(text==values[i])return i;
    throw std::runtime_error("Unexpected CSV label "+text);
}
struct Sample {
    Decision d;
    Result r;
    float speed,angle;
};
Sample evaluate(Controller& ctrl,const Settings& cfg,const Snapshot& s,
                float raw,float before,float local){
    Sample v{ctrl.update(s,cfg,false),{},before,local};
    if(cfg.mode==Backend::E2)observeE2Request(s,v.d,v.r,raw,cfg);
    else observeRequest(s,v.d,v.r,raw,cfg.mode==Backend::E1);
    adjust(s,v.d,v.r,v.speed,v.angle,cfg.mode);
    return v;
}
struct Stats {
    unsigned held=0,old=0,computed=0,capped=0,increased=0,pending=0;
};
bool closeSpeed(float a,float b){return std::abs(a-b)<.001f;}
}

int wmain(int argc,wchar_t** argv){
    using namespace wof;
    if(argc!=2){std::fprintf(stderr,"Usage: WofE2Replay <archived E0/E1/E2 evidence.csv>\n");return 2;}
    unsigned row=0;
    try {
        std::ifstream file{std::filesystem::path(argv[1])};
        std::string line;
        if(!std::getline(file,line))throw std::runtime_error("Cannot read CSV header");
        const auto header=split(line);
        std::map<std::string,size_t> columns;
        for(size_t i=0;i<header.size();++i)
            if(!columns.emplace(header[i],i).second)throw std::runtime_error("Duplicate column");
        Settings oldCfg,cfg;
        cfg.mode=Backend::E2;cfg.forwardDiagonals=true;
        Controller oldCtrl,ctrl,arcade;
        Snapshot prev;Result last;
        Inertia motion;TraversalGuard guard;
        Settings legacy=cfg;legacy.dynamics.preset=Preset::Legacy;
        U legacyMatches=0,travSkip=0,stepTotal=0,stepBlocked=0,stepRemaining=0;
        bool e25=false,e3=false;
        std::array<Stats,9> byDir{};
        std::map<std::string,unsigned> failures;
        unsigned callbacks=0,matched=0,excluded=0,suspended=0,vanilla=0,released=0;
        std::string session;
        uint64_t previous=0;
        while(std::getline(file,line)){
            if(file.eof()&&line.starts_with(session+",")&&split(line).size()<header.size()){
                std::puts("Skipped an unfinished tail. Checking exact complete row and write counts.");
                break;
            }
            ++row;
            const auto fields=split(line);
            auto check=[&](bool ok,const char* reason){
                if(!ok)throw std::runtime_error(reason);
            };
            check(fields.size()==header.size(),"Malformed row");
            auto col=[&](const char* key)->const std::string&{return fields.at(columns.at(key));};
            auto number=[&](const char* key){
                size_t n=0;const auto& text=col(key);
                float value=std::stof(text,&n);
                check(n==text.size(),"Malformed float");
                return value;
            };
            auto flag=[&](const char* key){
                check(col(key)=="0"||col(key)=="1","Malformed boolean");
                return col(key)=="1";
            };
            if(row==1){
                session=col("session");
                if(session=="20261229-041505-015-30484"){e3=true;oldCfg.mode=Backend::E2;}
                else if(session=="20261229-024640-534-21540")oldCfg.mode=Backend::E1;
                else if(session=="20261229-034252-670-31668"){e25=true;oldCfg.mode=Backend::E2;}
                else if(session=="20261229-031058-262-13888")oldCfg.mode=Backend::E2;
                else if(session=="20261229-022809-433-33568")oldCfg.mode=Backend::BackProbe;
                else throw std::runtime_error("Unrecognized evidence session");
            }
            const bool e1=oldCfg.mode==Backend::E1;
            const bool e2=oldCfg.mode==Backend::E2;
            check(col("session")==session && col("runtimeVersion")=="1.11.240.0" &&
                  col("pluginVersion")== (e3?"0.2.0":e25?"0.1.6":e2?"0.1.5":e1?"0.1.4":"0.1.3") &&
                  col("backend")==names[int(oldCfg.mode)],"Mixed or incompatible evidence");
            Snapshot s;
            s.frame=std::stoull(col("frame"));s.time=std::stod(col("ms"))*.001;
            check(s.frame>previous,"Duplicate or out-of-order sample");previous=s.frame;
            s.stop=Stop(label(col("reason"),stops));s.guard=col("guard").c_str();
            s.external=Yield(label(col("yield"),yields));
            s.camera=std::stoi(col("cameraId"));s.ground=std::stoi(col("ground"));
            s.weapon=std::stoi(col("weapon"));s.gun=std::stoi(col("gunState"));
            s.form=U(std::stoul(col("weaponForm"),nullptr,16));
            s.flags=U(std::stoul(col("flags")));s.actions=U(std::stoul(col("actions")));
            s.buttons=U(std::stoul(col("buttons")));s.inCombat=flag("inCombat");
            s.sprint=flag("sprint");s.vanilla=flag("vanilla");s.run=flag("run");
            s.right=number("right");s.forward=number("forward");
            s.actor=number("actorYaw");s.yaw=number("yaw");
            s.move=resolve(s.right,s.forward,s.yaw);
            s.referenceCap=number("referenceCap");s.backReference=number("backReference");
            s.ap=number("ap");s.debit=number("debit");s.charge=number("APcharge");
            check(col("dir")==labels[s.move.dir] && s.sprint==bool(s.buttons&16) &&
                  s.vanilla==bool(s.flags&0x100),"Direction, input or state mismatch");
            check(!flag("virtualSprint") && s.charge==0 && s.debit==0,"Unexpected virtual/AP evidence");
            const float saved=number("appliedSpeed");
            const bool recorded=std::isfinite(saved);
            if(e3){
                // Replay each captured filter write against its recorded curve inputs.
                // Missing intermediate ticks preclude simulating the full state machine.
                check(!recorded||(!s.vanilla&&s.move.dir!=F&&s.ap>0&&flag("callback")),"E3 overlap");
                if(!recorded)continue;
                s.zk=flag("zk");s.motion.enabled=true;
                s.motion.phase=Phase(label(col("inertiaState"),phaseNames));
                s.motion.amount=number("boostFraction");
                if(s.motion.tail()){
                    s.motion.priorBase=number("controllerSpeed");s.motion.priorFull=number("requestedSpeed");
                    s.motion.priorOutput=s.motion.priorFull;
                }
                const auto v=evaluate(ctrl,cfg,s,number("controllerSpeed"),number("filterSpeed"),number("localRad"));
                check(v.r.applied&&closeSpeed(v.speed,saved)&&closeSpeed(v.d.target,number("requestedSpeed")),
                      "E3 conditional output mismatch");
                ++legacyMatches;
                continue;
            }
            if(e25){
                s.zk=flag("zk");s.sneakEdge=flag("sneakEdge");s.jumpEdge=flag("jumpEdge");
                // Use same-epoch continuity for the sampled decision replay only.
                s.player=1;s.cell=std::stoull(col("epochId"));
                const bool same=std::stoull(col("prevFrame"))==prev.frame&&s.cell==prev.cell&&
                    s.form==prev.form&&s.time>prev.time&&s.time-prev.time<.12;
                const auto raw=number("controllerSpeed"),before=number("filterSpeed"),local=number("localRad");
                if(flag("callback")){
                    ++callbacks;
                    auto frozen=s;
                    Inertia off;off.update(frozen,prev,last,same,legacy);
                    const auto v=evaluate(ctrl,legacy,frozen,raw,before,local);
                    check(v.r.applied==recorded&&(!recorded||closeSpeed(v.speed,saved)),
                          "E2.5 Legacy output diverged");
                    if(recorded)++legacyMatches;
                }else check(!recorded,"Output without filter");
                guard.update(s,prev,last,same,true);
                motion.update(s,prev,last,same,cfg);
                prev=s;last={};
                if(!flag("callback"))continue;
                const auto v=evaluate(arcade,cfg,s,raw,before,local);
                last=v.r;
                if(v.r.applied){
                    check(v.angle==local&&!s.vanilla&&(s.sprint||s.motion.tail())&&s.ap>0&&s.camera==8&&
                         s.external==Yield::none&&v.speed>raw&&v.speed<=v.d.target,"Illegal E3 write");
                    ++byDir[s.move.dir].computed;
                }
                if(recorded&&s.external==Yield::traversal)++travSkip;
                // Only the actual overlap interval from the independently timestamped ZK log.
                if(col("timestamp")>="2026-12-29T03:46:47.020"&&col("timestamp")<="2026-12-29T03:46:47.471"){
                    ++stepTotal;if(!last.applied)++stepBlocked;else ++stepRemaining;
                    std::printf("Step frame=%llu applied=%d guard=%s\n",s.frame,last.applied,s.guard);
                }
                continue;
            }
            if(e2){
                if(!flag("callback")){
                    check(!recorded,"No callback with recorded output");continue;
                }
                ++callbacks;
                s.zk=flag("zk");
                const auto raw=number("controllerSpeed"),before=number("filterSpeed"),local=number("localRad");
                if(s.stop==Stop::ok&&apBlocked(s,cfg.mode))s.stop=Stop::exhausted;
                const auto result=evaluate(ctrl,cfg,s,raw,before,local);
                check(!result.r.virt&&!result.r.gate&&
                      (result.angle==local||(std::isnan(result.angle)&&std::isnan(local))),"Angle or state changed");
                if(recorded){
                    ++matched;
                    if(result.r.applied){
                        check(closeSpeed(result.speed,saved),"E2 speed mismatch");++byDir[s.move.dir].computed;
                    }else if(s.stop==Stop::exhausted)++failures["apEmpty"];
                    else if(std::string_view(result.r.failure)=="lowFilterOutput")++failures["lowFilterOutput"];
                    else throw std::runtime_error("Unexpected missing E2 output");
                }else check(!result.r.applied,"Unexpected new E2 output");
                continue;
            }
            if(!flag("callback")){
                check(!recorded && s.stop!=Stop::ok,"Missing callback on active sample");
                continue;
            }
            ++callbacks;
            const float raw=number("controllerSpeed"),before=number("filterSpeed"),local=number("localRad");
            check(std::isfinite(raw)&&std::isfinite(before)&&std::isfinite(local),"Missing filter input");
            // Verify the source decision with its own backend before comparing E2.
            const auto old=evaluate(oldCtrl,oldCfg,s,raw,before,local);
            check(old.r.applied==recorded && old.angle==local && !old.r.virt &&
                  (recorded?closeSpeed(old.speed,saved):old.speed==before) &&
                  col("failure")==old.r.failure,"Recorded E0/E1 result not reproduced");
            auto& stats=byDir[s.move.dir];
            if(recorded){++matched;++stats.old;}
            const auto v=evaluate(ctrl,cfg,s,raw,before,local);
            check(v.angle==local && v.r.local==local && !v.r.virt && !v.d.virt &&
                  !v.r.gate && ctrl.budget==0,"Angle, native gate or virtual/AP state changed");
            if(!v.r.applied)check(v.speed==before,"Hidden speed change");
            const bool safe=s.stop==Stop::ok && s.camera==8 && col("camera")=="3P" &&
                s.ground==1 && col("guard")=="none" && !flag("external") &&
                s.external==Yield::none && actorGate(s.flags,s.actions).stop==Stop::ok &&
                !(s.buttons&(64|128|256));
            if(!safe)++suspended;
            if(s.vanilla)++vanilla;
            if(!s.sprint)++released;
            const Dir dir=s.move.dir;
            const bool candidate=safe && s.sprint && s.run && !s.vanilla && dir!=F && dir!=None;
            if(!candidate){
                ++excluded;
                check(!v.r.applied&&!v.d.extend&&!recorded,"Unsafe extension or write");
                continue;
            }
            ++stats.held;
            const bool calibrated=s.referenceCap>0 && std::isfinite(s.referenceCap);
            const bool rearDiag=dir==BR||dir==BL;
            const float factor=dir==B?1.5f:(rearDiag?1.4f:1.25f);
            const float expected=calibrated?std::min(s.referenceCap,raw*(dir==B?1.8f:1.5f)):raw*factor;
            const float error=std::abs(wrap(s.actor+local-s.move.angle));
            if(!v.r.applied){
                ++failures[v.r.failure];++stats.pending;
                const bool diagonal=rearDiag||dir==FL||dir==FR;
                const bool pending=error>(diagonal?pi/8:pi/4);
                check(!recorded && (raw<=0||before<=0||expected<=raw||
                      (pending&&std::string_view(v.r.failure)=="directionPending")),
                      "Valid sample lost or unexplained exclusion");
                continue;
            }
            check(raw>0 && before>0 && expected>raw && error<=pi/4 &&
                  closeSpeed(v.d.target,expected) && closeSpeed(v.speed,expected) &&
                  closeSpeed(v.r.after,expected),"E2 direction or target mismatch");
            if(recorded){
                check(v.speed+.001f>=saved,"Previously active boost reduced");
                if(v.speed>saved+.001f){
                    check(dir==B && calibrated,"Unexpected increase outside calibrated rear");
                    ++stats.increased;
                }
            }
            ++stats.computed;
            if(calibrated)++stats.capped;
        }
        const bool e1=oldCfg.mode==Backend::E1;
        if(e3){
            std::printf("E3.5 Legacy: rows=%u recorded curve and filter writes matched=%u. No live calls.\n",row,legacyMatches);
            return file.bad()||!legacyMatches||(row==1587&&legacyMatches!=463);
        }
        if(e25){
            std::printf("E3 offline rows=%u callback rows=%u Legacy matches=%u guarded prior writes=%u "
                "StepHighLeft samples=%u blocked=%u remaining=%u\n",row,callbacks,legacyMatches,travSkip,
                stepTotal,stepBlocked,stepRemaining);
            for(Dir dir:{F,FR,R,BR,B,BL,L,FL})std::printf("%s=%u ",labels[dir],byDir[dir].computed);
            std::puts("\nSparse replay only. No engine, AP or trajectory simulation.");
            return file.bad()||row<2073||(row==2073&&legacyMatches!=871)||stepRemaining>1||stepTotal!=8;
        }
        if(oldCfg.mode==Backend::E2){
            if(file.bad()||row<3774||(row==3774&&matched!=762)||(row==9167&&matched!=1450))
                throw std::runtime_error("Incomplete E2 evidence");
            std::printf("E2.5 offline rows=%u callbacks=%u prior outputs=%u suppressed AP=%u lowFilter=%u\n",
                row,callbacks,matched,failures["apEmpty"],failures["lowFilterOutput"]);
            for(Dir dir:{F,FR,R,BR,B,BL,L,FL})std::printf("%s=%u ",labels[dir],byDir[dir].computed);
            std::puts("\nFilter decisions only, no engine invocation or reconstructed positions.");
            return 0;
        }
        const bool complete=e1?((row==2897&&matched==863)||(row==5884&&matched==1153)):
                               (row==10887&&matched==807);
        if(file.bad()||!complete)
            throw std::runtime_error("Incomplete evidence or wrong recording");
        std::printf("Offline %s rows=%u callbacks=%u recorded boosts reproduced=%u\n",
                    session.c_str(),row,callbacks,matched);
        std::printf("Excluded callbacks=%u (overlap: blocked=%u vanilla=%u released=%u)\n",
                    excluded,suspended,vanilla,released);
        for(Dir dir:{B,L,R,BL,BR,FL,FR}){
            const auto& s=byDir[dir];
            if(!s.computed)throw std::runtime_error("Direction missing from replay");
            std::printf("%s held=%u recorded=%u E2=%u calibrated=%u increased=%u skipped=%u\n",
                        labels[dir],s.held,s.old,s.computed,s.capped,s.increased,s.pending);
        }
        for(const auto& [why,count]:failures)std::printf("  %s=%u\n",why.c_str(),count);
        std::puts("Decision comparison only. No live writes, position, AP drain or ZK validation.");
        return 0;
    } catch(const std::exception& e){
        std::fprintf(stderr,"E2 replay failed at sample %u: %s\n",row,e.what());
        return 1;
    }
}

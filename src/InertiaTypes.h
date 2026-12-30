#pragma once
#include <array>
#include <limits>

namespace wof {
enum class Preset { Legacy, Arcade, Tactical, Heavy, Custom };
inline constexpr const char* presetNames[]{"Legacy","Arcade","Tactical","Heavy","Custom"};
struct Curve {
    float entry=.12f,release=.15f,memory=.08f;
    std::array<float,4> retention{.98f,.92f,.85f,.78f};
    std::array<float,4> recovery{.05f,.09f,.12f,.16f};
};
constexpr Curve presetCurve(Preset p) {
    switch(p){
    case Preset::Legacy:return {0,0,0,{1,1,1,1},{0,0,0,0}};
    case Preset::Heavy:return {.30f,.35f,.08f,{.92f,.78f,.65f,.55f},{.10f,.18f,.24f,.32f}};
    case Preset::Tactical:return {.20f,.22f,.08f,{.96f,.86f,.76f,.65f},{.07f,.13f,.18f,.24f}};
    default:return {};
    }
}
struct DynamicsConfig {
    Preset preset=Preset::Arcade;
    Curve curve{};
    bool enabled=true,acceleration=true,deceleration=true,turns=true;
    bool active()const{return enabled&&preset!=Preset::Legacy;}
};
enum class Phase { Legacy,Idle,Entry,Cruise,Turn,Release,Cancelled,Vanilla };
inline constexpr const char* phaseNames[]{"Legacy","Idle","Entry","Cruise","Turn","Release","Cancelled","Vanilla"};
struct DynamicsFrame {
    static constexpr double unknown=std::numeric_limits<double>::quiet_NaN();
    Phase phase=Phase::Legacy;
    const char* cancel="none";
    double changed=unknown,released=unknown;
    float angle=0,entry=0,release=0,recovery=1,retention=1,limit=1,amount=1,seconds=0;
    float priorBase=0,priorFull=0,priorOutput=0;
    bool enabled=false,edge=false;
    bool tail()const{return enabled&&phase==Phase::Release;}
};
}

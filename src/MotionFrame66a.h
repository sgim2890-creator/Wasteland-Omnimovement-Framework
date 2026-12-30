#pragma once
#include "ProceduralMotion.h"
#include <type_traits>

namespace wof {
// Value-only observation at the tail of an accepted publication. No engine
// pointers, camera writes, extra graph reads or history across generations.
struct MotionFrame66a {
    uint64_t lease=0;
    unsigned action=0;
    double actionSince=0;
    uint64_t frame=0,slide=0,massGeneration=0;
    U generation=0,rig=0,revision=0,weapon=0;
    double wall=0,sim=0,gameDt=0;
    bool valid=false,velocityValid=false,accelerationValid=false,massValid=false;
    bool ads=false,fire=false,reloading=false,actorSprint=false,virtualSprint=false,tactical=false;
    bool mask=false,rising=false,propelled=false,bodyAccepted=false;
    float actorYaw=nanf32,cameraYaw=nanf32,cameraPitch=nanf32;
    float weaponMass=nanf32,pelvisZ=nanf32,slideProgress=nanf32,slideYaw=nanf32;
    double compression=0,speed=0,headingRate=0,yawRate=0,brake=0,commandGain=0;
    motion::V velocity{},acceleration{};
    enum class Phase { Idle, Entry, Glide, Rise, Cleanup } phase=Phase::Idle;

    static MotionFrame66a sample(const Snapshot& s,U gen,const motion::BodyMotion& body,
        const motion::Output& response,float z,bool virt,bool accepted,double gain){
        MotionFrame66a v;
        if(!gen||!s.frame||!s.player||s.camera!=8||s.frame!=body.frame||!body.rigSerial||
           gen!=body.epoch||s.revision!=body.rev||!std::isfinite(s.time)||
           !std::isfinite(s.yaw)||!std::isfinite(s.actor)||!std::isfinite(s.clock.simTime))return v;
        v.frame=s.frame;v.generation=gen;v.rig=body.rigSerial;v.revision=s.revision;
        v.wall=s.time;v.sim=s.clock.simTime;v.gameDt=s.gameDt;v.valid=true;
        v.actorYaw=s.actor;v.cameraYaw=s.yaw;v.cameraPitch=s.pitch;v.pelvisZ=z;
        v.weapon=s.form;v.massGeneration=s.dynamicsMass.massGeneration;
        v.massValid=s.dynamicsMass.massValid&&std::isfinite(s.dynamicsMass.weaponMass);
        if(v.massValid)v.weaponMass=s.dynamicsMass.weaponMass;
        v.ads=s.secondaryHeld||s.gun==6||s.gun==8;v.fire=s.e4.primary||s.gun==7||s.gun==8;
        v.reloading=s.gun==4;v.actorSprint=s.vanilla;v.virtualSprint=virt;v.tactical=s.tactical.active;
        v.slide=s.slide.id;v.mask=s.slide.mask==1;v.rising=s.slide.rising;v.propelled=s.slide.write;
        if(s.slide.cleanupID||(s.slide.lower&&s.slide.reserve&&
           (s.slide.off||std::strcmp(s.slide.exit,"none")||std::strcmp(s.slide.cancel,"none"))))
            v.phase=Phase::Cleanup;
        else if(v.slide&&s.slide.lower&&s.slide.reserve){
            v.slideYaw=s.slide.world;v.slideProgress=s.slide.progress;
            v.phase=v.rising?Phase::Rise:s.slide.contact?Phase::Glide:Phase::Entry;
        }
        v.velocityValid=body.haveSpeed&&body.lastV.ok()&&std::isfinite(response.speed);
        if(v.velocityValid){
            v.velocity=body.lastV;v.speed=response.speed;v.headingRate=response.headingRate;
            v.compression=response.compression;v.yawRate=response.turn;v.brake=response.brake;
            v.accelerationValid=response.accelerationValid&&response.worldAccel.ok();
            if(v.accelerationValid)v.acceleration=response.worldAccel;
        }
        v.bodyAccepted=accepted;
        if(accepted&&std::isfinite(gain))v.commandGain=gain;
        return v;
    }
    bool current(U gen,U serial,uint64_t published,double now)const{
        return valid&&generation==gen&&rig==serial&&published==frame&&now>=wall&&now-wall<.075;
    }
};
static_assert(std::is_trivially_copyable_v<MotionFrame66a>);
}


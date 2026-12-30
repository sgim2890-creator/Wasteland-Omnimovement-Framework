#pragma once
#include <algorithm>
#include <bit>
#include <cmath>
#include <cstdint>
#include <limits>

namespace wof {
// Frame-local receipts. The two mass fields use WEAP weight units, not kg.
// Multipliers are visual response scales (recovery scales duration, not rate).
struct WeaponDynamics {
    float weaponMass=std::numeric_limits<float>::quiet_NaN();
    float baseWeaponMass=std::numeric_limits<float>::quiet_NaN();
    float normalizedMass=1.f;
    float bodyInertiaMultiplier=1.f, shoulderLagMultiplier=1.f, weaponLagMultiplier=1.f;
    float cameraLagMultiplier=1.f, recoveryMultiplier=1.f, anticipationMultiplier=1.f;
    const char* massSource="Unknown";
    const char* massReason="notSampled";
    bool massValid=false, massCached=false;
    std::uint64_t massGeneration=0;
    int cameraClass=0; // Optional visual profile only. Zero keeps mass-only behavior.
    // Instance-specific visual inertia for the full-body route. Keep the
    // original coefficients intact for camera research and stages A/B.
    double bodyResponse()const noexcept {
        if(!massValid||!(weaponMass>=.1f&&weaponMass<=200.f))return 1.;
        return std::clamp(std::sqrt(std::sqrt(double(weaponMass)/12.)),.75,1.35);
    }
};

namespace weapon_dynamics {
// Shared FO4 keyword IDs from WMC equipped() and WSP StackInfo::kind().
// A specific subtype can accompany the generic rifle tag. Contradictory
// subtypes and unsupported weapons remain neutral. Automatic is not an LMG.
struct CameraKeywords {
    unsigned mask=0;
    void add(std::uint32_t id) noexcept {
        switch(id){
        case 0x04a0a0: mask|=1u<<1;break; // pistol
        case 0x1a6aef: case 0x188a5a: mask|=1u<<2;break; // SMG
        case 0x226455: case 0x04a0a1: mask|=1u<<3;break; // rifle
        case 0x226454: mask|=1u<<4;break; // shotgun
        case 0x1e325d: mask|=1u<<5;break; // sniper
        // 6 reserved pending independent LMG evidence.
        case 0x04a0a3: case 0x22575d: mask|=1u<<7;break; // heavy
        default:break;
        }
    }
    int category()const noexcept {
        const unsigned specific=mask&~(1u<<3);
        if(!specific)return mask?3:0;
        if(!std::has_single_bit(specific)||mask==((1u<<1)|(1u<<3)))return 0;
        return std::countr_zero(specific);
    }
};

// Base-only results deliberately remain neutral. A WEAP form alone cannot
// distinguish two owned weapons with different attachments.
inline WeaponDynamics evaluate(float baseMass,float weight,bool separate) noexcept {
    WeaponDynamics out;
    if(std::isfinite(baseMass)&&baseMass>=0.f)out.baseWeaponMass=baseMass;
    out.massSource=separate?"EquippedInstance":"BaseOnly";
    if(!separate){out.massReason="noSeparateInstance";return out;}
    if(!std::isfinite(weight)){out.massReason="nonFinite";return out;}
    if(weight<.1f||weight>200.f){
        out.massReason=weight<.1f?"tooLight":"tooHeavy";
        return out;
    }
    out.weaponMass=weight;
    out.massValid=true;
    out.massReason="ok";
    // A fourth root preserves variation below 3.63 units, where the old
    // square-root proposal would already saturate. Never modify movement.
    out.normalizedMass=std::clamp(std::sqrt(std::sqrt(weight/12.f)),.55f,1.65f);
    const float delta=out.normalizedMass-1.f;
    out.bodyInertiaMultiplier=1.f+.35f*delta;
    out.shoulderLagMultiplier=1.f+.65f*delta;
    out.weaponLagMultiplier=out.normalizedMass;
    out.cameraLagMultiplier=1.f+.25f*delta;
    out.recoveryMultiplier=1.f+.60f*delta;
    out.anticipationMultiplier=1.f+.45f*delta;
    return out;
}
}
}

#pragma once
#include <cstdint>
#include <limits>
#include "CameraComposition73.h"
#include "Gunplay75.h"

namespace wof::camera7 {
// Game units in the CURRENT native boom basis. Positive X right, Y closer, Z up.
// The player address is an identity, never an owner or retained engine reference.
struct Command {
    std::uint64_t frame{};
    std::uintptr_t player{};
    float x{},y{},z{};
    bool enabled{},ads{},collisionGuard=true;
    std::uintptr_t expectedCell{},expectedLoaded{};
    std::uint64_t generation{},proof{};
    unsigned phase{};
    float fovDelta{};
    bool allowAim{},studio{};
    composition::Goal goal{};
    composition::Landmarks joints{};
    bool watchHead{},watchShoulder{},calibrate{};
    gun75::Pulse gun{};
    int stableShoulder{}; // selected, non-switching Studio shoulder only
    std::uint32_t weaponForm{};
};

// Unknown observations must be distinguishable from a valid zero vector.
struct Point {
    static constexpr float unknown=std::numeric_limits<float>::quiet_NaN();
    float x=unknown,y=unknown,z=unknown;
};
struct Receipt {
    std::uint64_t frame{};
    int level{};
    const char* reason="notObserved";
    float x{},y{},z{};      // accepted placement input, not a screen measurement
    float bx{},by{},bz{};   // original shoulder
    float fx{},fy{},fz{};   // measured post-collision camera world position
    float distance{},fov{},collision{},costUs{};
    bool external{};
    bool separated{},restored{},limited{},observed{};
    float px{},py{},pz{};   // native pre-collision position with the additive input
    float rx{},ry{},rz{};   // position observed at camera root after state update
    std::uint64_t generation{},proof{},update{},hooks{},placements{},nextFrame{},nextUpdate{};
    unsigned phase{};
    bool called{},accepted{},preValid{},postValid{},nextValid{},forwardValid{},fault{};
    int state=-1;
    unsigned providerMask{},stable{};
    const char* providerState="unobserved";
    char owners[4][80]{};
    // nextFrame/nextUpdate identify the preceding sample. nextWorld is its
    // independently read position on entering this update, before our write.
    Point preWorld{},postWorld{},nextWorld{},forward{},delta{},immediate{},requestedWorld{},
          localBefore{},localAfter{},lensWorld{},lensForward{},targetShoulder{},rootOffset{},sideBlend{};
    float targetZoom=Point::unknown,currentZoom=Point::unknown,cameraHeight=Point::unknown,
          savedZoom=Point::unknown,pitchZoom=Point::unknown;
    bool hasLens{},worldMatched{},hasCameraObject{},fieldValid{};
    float fovApplied{};
    float tanX=Point::unknown,tanY=Point::unknown; // certified perspective basis or unknown
    std::uint64_t fovCalls{},fovUpdate{};
    const char* fovStatus="unknown";
    composition::Observation projection{};
    composition::Goal goal{};
    float gunX{},gunY{},gunZ{},gunLift{},gunWorldZ{},sinPitch{};
    int nextLevel{};  // previous command's evidence at nextUpdate, never this command
    float beforeGap=Point::unknown,fadeGain=Point::unknown,pivotX=Point::unknown,
          legacyX=Point::unknown,eyeX=Point::unknown;
    bool pairedShoulder{},translatedRay{};
};

// Load-time trampoline allocation only. Install once at F4SE PostPostLoad.
void reserve(void* pool,std::uint32_t handle) noexcept;
const char* install() noexcept;
void submit(const Command& command) noexcept;
Receipt latest() noexcept;

#ifdef WOF_CAMERA_OUTPUT_TEST
bool runFixture(std::uintptr_t image,std::uintptr_t native,const wchar_t* path) noexcept;
bool runFixture() noexcept;
bool verifyVehicles(const wchar_t* file) noexcept;
#endif
}

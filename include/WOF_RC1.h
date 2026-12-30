#pragma once
#include <cstdint>
// x64 C ABI. Optional GetProcAddress on WastelandOmnimovement.dll.
// Point-in-time observations only. No engine references in the SDK.
struct WOF_StateV1 {
    std::uint32_t size, version;
    std::uint64_t frame, slideSession;
    std::uint32_t active, sprint, virtualSprint, slideReserved;
    std::uint32_t slideWrite, bodyEnabled, cameraOwned, velocityValid;
    float directionX,directionY,velocityX,velocityY,slideProgress;
};
static_assert(sizeof(WOF_StateV1)==80);
#ifndef WOF_PLUGIN_BUILD
extern "C" {
    std::uint32_t WOF_GetAPIVersion();
    bool WOF_ReadState(WOF_StateV1* state,std::uint32_t bytes);
    // 0 = request denied. Poll before assuming WOF has relinquished its camera.
    std::uint64_t WOF_RequestCameraYield(std::uint32_t wallMilliseconds);
    bool WOF_CameraYielded(std::uint64_t token);
    bool WOF_ReturnCamera(std::uint64_t token);
}
#endif

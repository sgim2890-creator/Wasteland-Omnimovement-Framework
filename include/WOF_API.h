#pragma once
// Optional exports of WastelandOmnimovement.dll. Resolve via GetProcAddress.
// No engine access from getters. A false vector result means unavailable.
// World XY, unit direction or position-delta units per real second.
extern "C" {
    bool IsVirtualSprinting();
    // Includes held E2/E3.5 scalar writes, excludes release tails.
    // IsVirtualSprinting remains reserved for the AP-debit Hybrid backend.
    bool IsEffectiveSprinting();
    bool GetSprintDirection(float* x,float* y);
    float GetSprintDuration(); // continuous effective seconds
    bool GetCurrentHorizontalVelocity(float* x,float* y);
}

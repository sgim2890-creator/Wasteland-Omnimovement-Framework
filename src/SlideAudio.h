#pragma once
#include <cstdint>

namespace wof {
// Bit order: ground, motion, user equipment, user exit. No audio callbacks
// run on the game thread. Start/stop this service outside the loader lock.
struct SlideAudioStatus {
    unsigned started=0, active=0, created=0, released=0, failed=0, suppressed=0;
};
const char* initSlideAudio() noexcept;
void shutdownSlideAudio() noexcept;
unsigned slideAudioAvailable() noexcept;
SlideAudioStatus slideAudioStatus(std::uint64_t session) noexcept;

// Maintain gains while playing, zero to release. Returns requested AND
// available bits, not a playback receipt. Zero session silences everything.
unsigned applySlideAudio(std::uint64_t session, float master, float hit,
                         float moving, float equipment, float exit) noexcept;
}

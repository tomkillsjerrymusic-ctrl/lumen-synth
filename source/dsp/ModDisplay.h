#pragma once

#include "Parameters.h"
#include <array>
#include <atomic>

namespace lumen
{
    // Lock-free bridge from the audio thread to the UI: the most recently
    // started voice publishes its live modulation so knobs and displays can
    // animate. Written by one voice at a time, read by the UI timer.
    struct ModDisplay
    {
        std::array<std::atomic<float>, param::tgt::count> offsets {};
        std::array<std::atomic<float>, param::numLfos> lfoPhase {};
        std::array<std::atomic<float>, param::numOscs> resynthPos {};   // playhead 0..1 per oscillator
        std::atomic<float> loopPos { 0.0f };    // looper playhead 0..1
        std::atomic<int> loopState { 0 };       // 0 = empty, 1 = recording its first pass, 2 = has a loop
        std::atomic<int> owner { -1 };          // voice id, -1 = nothing playing
        std::atomic<float> modWheel { 0.0f };   // 0..1, written by the processor
        std::atomic<float> bpm { 120.0f };      // host tempo, written by the processor every block

        float offset (int target) const noexcept
        {
            return owner.load (std::memory_order_relaxed) >= 0 ? offsets[(size_t) target].load (std::memory_order_relaxed) : 0.0f;
        }
    };
}

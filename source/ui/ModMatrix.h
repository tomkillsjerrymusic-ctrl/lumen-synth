#pragma once

#include <juce_audio_processors/juce_audio_processors.h>
#include "Parameters.h"

namespace lumen
{
    // UI-side helper for reading and editing the mod matrix parameters.
    // All edits go through the host parameters (undo, automation, state).
    class ModMatrix
    {
    public:
        explicit ModMatrix (juce::AudioProcessorValueTreeState& state);

        struct Assignment { int slot; int source; float amount; };

        int sourceOf (int slot) const;
        int targetOf (int slot) const;      // tgt:: index, -1 = none
        float amountOf (int slot) const;

        std::vector<Assignment> forTarget (int target) const;

        // Returns the slot used, or -1 if the matrix is full.
        int assign (int source, int target, float defaultAmount = 0.3f);
        void clear (int slot);

        void beginAmountGesture (int slot);
        void setAmount (int slot, float amount);   // during a gesture
        void endAmountGesture (int slot);

    private:
        struct Slot { juce::RangedAudioParameter* src; juce::RangedAudioParameter* tgt; juce::RangedAudioParameter* amt; };

        static float get (const juce::RangedAudioParameter* p) { return p->convertFrom0to1 (p->getValue()); }
        static void set (juce::RangedAudioParameter* p, float value);

        std::array<Slot, param::numModSlots> slots;
    };
}

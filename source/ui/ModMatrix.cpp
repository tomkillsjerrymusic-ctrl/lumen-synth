#include "ModMatrix.h"

namespace lumen
{
    ModMatrix::ModMatrix (juce::AudioProcessorValueTreeState& state)
    {
        for (int i = 0; i < param::numModSlots; ++i)
        {
            slots[(size_t) i] = { state.getParameter (param::mod (i, "src")),
                                  state.getParameter (param::mod (i, "tgt")),
                                  state.getParameter (param::mod (i, "amt")) };
            jassert (slots[(size_t) i].src && slots[(size_t) i].tgt && slots[(size_t) i].amt);
        }
    }

    void ModMatrix::set (juce::RangedAudioParameter* p, float value)
    {
        p->beginChangeGesture();
        p->setValueNotifyingHost (p->convertTo0to1 (value));
        p->endChangeGesture();
    }

    int ModMatrix::sourceOf (int slot) const   { return juce::roundToInt (get (slots[(size_t) slot].src)); }
    int ModMatrix::targetOf (int slot) const   { return juce::roundToInt (get (slots[(size_t) slot].tgt)) - 1; }
    float ModMatrix::amountOf (int slot) const { return get (slots[(size_t) slot].amt); }

    std::vector<ModMatrix::Assignment> ModMatrix::forTarget (int target) const
    {
        std::vector<Assignment> result;
        for (int i = 0; i < param::numModSlots; ++i)
            if (targetOf (i) == target && sourceOf (i) != param::srcNone)
                result.push_back ({ i, sourceOf (i), amountOf (i) });
        return result;
    }

    int ModMatrix::assign (int source, int target, float defaultAmount)
    {
        for (int i = 0; i < param::numModSlots; ++i)
            if (sourceOf (i) == source && targetOf (i) == target)
                return i;   // already assigned: keep its depth

        for (int i = 0; i < param::numModSlots; ++i)
        {
            if (sourceOf (i) == param::srcNone || targetOf (i) < 0)
            {
                set (slots[(size_t) i].src, (float) source);
                set (slots[(size_t) i].tgt, (float) (target + 1));
                set (slots[(size_t) i].amt, defaultAmount);
                return i;
            }
        }
        return -1;
    }

    void ModMatrix::clear (int slot)
    {
        set (slots[(size_t) slot].src, 0.0f);
        set (slots[(size_t) slot].tgt, 0.0f);
        set (slots[(size_t) slot].amt, 0.0f);
    }

    void ModMatrix::beginAmountGesture (int slot) { slots[(size_t) slot].amt->beginChangeGesture(); }
    void ModMatrix::endAmountGesture (int slot)   { slots[(size_t) slot].amt->endChangeGesture(); }

    void ModMatrix::setAmount (int slot, float amount)
    {
        auto* p = slots[(size_t) slot].amt;
        p->setValueNotifyingHost (p->convertTo0to1 (juce::jlimit (-1.0f, 1.0f, amount)));
    }
}

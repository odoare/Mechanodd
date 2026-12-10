/*
  ==============================================================================

    EffectSlot.h

    One effect slot in a chain. Pre-instantiates every registered effect and
    selects the active one by a "_type" choice ("Off" + effect names). Only the
    active effect processes; Off bypasses.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "Effect.h"

class EffectSlot
{
public:
    EffectSlot();

    void prepare (double sampleRate, int numChannels, int blockSize);
    void assignParameters (juce::AudioProcessorValueTreeState& apvts, const juce::String& slotPrefix);
    void checkParameters();
    void process (juce::AudioBuffer<float>& buffer);
    void setTransport (double bpm, double ppqPosition, bool isPlaying);   // to the active effect

    // Completes the deferred setup of the effect the slot is set to (see
    // Effect::ensureLoaded): an IR effect loads its IR the first time its
    // slot is set to it. Never on the audio thread.
    void loadActiveEffect();

    // The slot's instance of effect type `type` (index in EffectFactory::types()),
    // for its panel to bind to, as an FxmeFX plugin's editor binds to its
    // processor's effect: the effects are written for that (their GUI calls
    // lock what they touch).
    Effect& getEffect (int type) { return *effects[(size_t) type]; }

    static void addParameters (std::vector<std::unique_ptr<juce::RangedAudioParameter>>& params, const juce::String& slotPrefix);

    static juce::String typeParamId (const juce::String& slotPrefix) { return slotPrefix + "_type"; }
    static juce::String perTypePrefix (const juce::String& slotPrefix, const juce::String& typeName) { return slotPrefix + "_" + typeName; }

private:
    std::vector<std::unique_ptr<Effect>> effects;   // aligned with EffectFactory::types()
    std::atomic<float>* typeParam { nullptr };
    int activeType { 0 };   // 0 == Off
};

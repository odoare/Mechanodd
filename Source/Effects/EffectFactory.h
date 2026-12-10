/*
  ==============================================================================

    EffectFactory.h

    Registry of available effects. One entry per effect; slots, parameters and
    GUI derive from this list.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include <FxmeTools/net/TelemetryRegistry.h>
#include "Effect.h"

struct EffectTypeInfo
{
    using ParameterList = std::vector<std::unique_ptr<juce::RangedAudioParameter>>;

    juce::String name;          // part of the parameter IDs: never change it

    // The FxmeFX effect's module presets (FxmeFX Source/Common/EffectPresets.h):
    // the module is the effect's class name ("Compressor"), shared with the
    // effect's own plugin and every other host; the tag is the one the effect
    // puts after its prefix in its parameter IDs ("Comp").
    juce::String moduleName;
    juce::String paramTag;

    std::function<std::unique_ptr<Effect>()> create;

    // Adds the effect's parameters under `prefix`, without making an instance
    // (Cab and ConvolReverb load an IR as soon as they exist).
    std::function<void (ParameterList&, const juce::String&)> addParameters;

    std::function<std::unique_ptr<juce::Component> (Effect&, juce::AudioProcessorValueTreeState&, const juce::String&)> createComponent;
    int preferredWidth  = 600;
    int preferredHeight = 400;

    // Shown in the slot's type box (and to the host) when not empty, in place
    // of the name.
    juce::String label;

    // Optional: what the effect keeps in its module presets beyond its
    // parameters (ModulePresetTarget's onWriteExtra / onReadExtra), for one
    // instance and its target. Set for ConvolReverb (its external IR).
    std::function<void (Effect&, fxme::ModulePresetTarget&)> bindPresetExtras;

    // Under FxmeNet: registers what the effect's panel reads from the effect
    // besides its parameters (a meter, an analyser, a read-out), as the
    // effect's own FxmeFX plugin does, the names starting with the prefix of
    // the effect in its slot. Empty for an effect that shows nothing of the
    // kind (its IR, for Cab and Conv Reverb, is state).
    std::function<void (Effect&, fxme::net::TelemetryRegistry&, const juce::String&)> registerTelemetry;
};

namespace EffectFactory
{
    const std::vector<EffectTypeInfo>& types();

    // "Off" followed by every registered effect name.
    juce::StringArray typeChoices();

    // The ID prefix of one effect's own parameters in a slot, given the
    // slot's per-type prefix (EffectSlot::perTypePrefix): the scope of its
    // module presets, "<perTypePrefix>_<Tag>_".
    inline juce::String presetPrefix (const juce::String& perTypePrefix, const EffectTypeInfo& info)
    {
        return perTypePrefix + "_" + info.paramTag + "_";
    }
}

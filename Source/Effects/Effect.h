/*
  ==============================================================================

    Effect.h

    Uniform wrapper over the reused FxmeFX effect classes. Those classes share
    process / assignParameters / checkParameters / static addParameters but
    not prepare(), whose arguments differ: (sampleRate), (sampleRate,
    numChannels), (sampleRate, samplesPerBlock) or (sampleRate,
    samplesPerBlock, numChannels). The two two-argument forms cannot be told
    apart by their signature, so each registry entry states which one its
    effect has (PrepareArgs) rather than letting overload resolution guess
    (as Camshaft's Effect.h). Guessing had StereoDelay receive the channel
    count as its block size, and would have swapped the block size and the
    channel count of the three-argument effects.

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>


class Effect
{
public:
    virtual ~Effect() = default;

    virtual void prepare (double sampleRate, int numChannels, int blockSize) = 0;
    virtual void process (juce::AudioBuffer<float>& buffer) = 0;
    virtual void assignParameters (juce::AudioProcessorValueTreeState& apvts, const juce::String& prefix) = 0;
    virtual void checkParameters() = 0;

    // For an effect that defers costly setup until it is actually used (Cab
    // and ConvolReverb: loading an IR): does it now, if not done yet. Never
    // on the audio thread. Effects with nothing to defer ignore it.
    virtual void ensureLoaded() {}

    // The host's tempo and position, each block before process(), for the
    // tempo-synced effects (StereoDelay's time, the modulation effects' LFO).
    // Audio thread. Effects with no tempo ignore it.
    virtual void setTransport (double bpm, double ppqPosition, bool isPlaying)
    {
        juce::ignoreUnused (bpm, ppqPosition, isPlaying);
    }
};

enum class PrepareArgs { rate, rateChannels, rateBlock, rateBlockChannels };

namespace effectdetail
{
    template <int N> struct prio : prio<N - 1> {};
    template <>      struct prio<0> {};

    // The richest tempo call the effect has: setTransport (bpm, ppq, playing),
    // else setBPM (bpm), else nothing.
    template <class T> auto callTransport (prio<2>, T& t, double bpm, double ppq, bool playing)
        -> decltype (t.setTransport (bpm, ppq, playing)) { return t.setTransport (bpm, ppq, playing); }

    template <class T> auto callTransport (prio<1>, T& t, double bpm, double ppq, bool playing)
        -> decltype (t.setBPM (bpm)) { juce::ignoreUnused (ppq, playing); return t.setBPM (bpm); }

    template <class T> void callTransport (prio<0>, T&, double, double, bool) {}
}

template <class T, PrepareArgs Args>
class EffectAdapter : public Effect
{
public:
    T& get() { return impl; }

    void prepare (double sampleRate, int numChannels, int blockSize) override
    {
        if constexpr (Args == PrepareArgs::rate)              impl.prepare (sampleRate);
        else if constexpr (Args == PrepareArgs::rateChannels) impl.prepare (sampleRate, numChannels);
        else if constexpr (Args == PrepareArgs::rateBlock)    impl.prepare (sampleRate, blockSize);
        else                                                  impl.prepare (sampleRate, blockSize, numChannels);
    }

    void process (juce::AudioBuffer<float>& buffer) override { impl.process (buffer); }

    void assignParameters (juce::AudioProcessorValueTreeState& apvts, const juce::String& prefix) override { impl.assignParameters (apvts, prefix); }
    void checkParameters() override { impl.checkParameters(); }

    void setTransport (double bpm, double ppqPosition, bool isPlaying) override
    {
        effectdetail::callTransport (effectdetail::prio<2>{}, impl, bpm, ppqPosition, isPlaying);
    }

private:
    T impl;
};

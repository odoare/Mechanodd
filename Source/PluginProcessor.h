/*
  ==============================================================================

    PluginProcessor.h

  ==============================================================================
*/

#pragma once

#include <JuceHeader.h>
#include "SynthVoice.h"
#include "SynthSound.h"
#include "PolySynth.h"
#include "ResonatorSlot.h"
#include "FeedbackMatrix.h"
#include "EffectChain.h"
#include "ModEngine.h"
#include <map>
#include <utility>
#include <FxmeTools/net/NetBridge.h>   // FxmeNet (not in the module's umbrella header)

class MechanOddAudioProcessor  : public juce::AudioProcessor
{
public:
    static constexpr int numVoices = 8;

    MechanOddAudioProcessor();
    ~MechanOddAudioProcessor() override;

    void prepareToPlay (double sampleRate, int samplesPerBlock) override;
    void releaseResources() override;

   #ifndef JucePlugin_PreferredChannelConfigurations
    bool isBusesLayoutSupported (const BusesLayout& layouts) const override;
   #endif

    void processBlock (juce::AudioBuffer<float>&, juce::MidiBuffer&) override;

    juce::AudioProcessorEditor* createEditor() override;
    bool hasEditor() const override;

    const juce::String getName() const override;

    bool acceptsMidi() const override;
    bool producesMidi() const override;
    bool isMidiEffect() const override;
    double getTailLengthSeconds() const override;

    int getNumPrograms() override;
    int getCurrentProgram() override;
    void setCurrentProgram (int index) override;
    const juce::String getProgramName (int index) override;
    void changeProgramName (int index, const juce::String& newName) override;

    void getStateInformation (juce::MemoryBlock& destData) override;
    void setStateInformation (const void* data, int sizeInBytes) override;

    juce::AudioProcessorValueTreeState apvts;

    // Factory (BinaryData) + user (XML files) preset banks; the editor's
    // top-bar preset bar (and its browser) and the host program list both drive this.
    fxme::PresetManager& getPresetManager() noexcept { return presetManager; }

    /** True the first time it is asked, for this plugin instance: the editor
        shows the splash once per instance, not each time it is reopened. */
    bool takeFirstSplash() noexcept { return ! std::exchange (splashShown, true); }

    /** How FxmeNet finds the bridge in the VST3 plugin. */
    juce::VST3ClientExtensions* getVST3ClientExtensions() override { return &net; }

    // The module presets of one effect in one slot (local presets, shared
    // with FxmeFX's own effect plugins: FX-Mechanics/Modules/<Effect>/Presets),
    // by the slot's per-type prefix (EffectSlot::perTypePrefix, e.g.
    // "master_fx0_Comp"). Null for an unknown prefix.
    // The effect chains: the send bus and the master. The effects tab binds each
    // effect's panel to the instance here (message thread).
    EffectChain& getBusChain() noexcept    { return busChain; }
    EffectChain& getMasterChain() noexcept { return masterChain; }

    fxme::ModulePresetTarget* getEffectPresets (const juce::String& perTypePrefix) const
    {
        const auto it = effectPresetTargets.find (perTypePrefix);
        return it != effectPresetTargets.end() ? it->second.get() : nullptr;
    }

    // Per-column "entering signal" level (linear peak), refreshed every block for
    // the matrix meters. Columns are the matrix feedback sources: source slots
    // first, then resonator slots. The level is summed over all voices (taken from
    // the voice-summed buffers), so it is a whole-synth aggregate, not per-voice.
    // The GUI scales it by each cell's knob gain to show the post-gain contribution.
    // Audio thread writes, GUI reads.
    float getColumnLevelLinear (int col) const
    {
        return columnLevel[(size_t) juce::jlimit (0, FeedbackMatrix::numColumns - 1, col)]
                   .load (std::memory_order_relaxed);
    }

    // Post-master output level for the output meter (tab row), in dB. Two
    // ballistics per channel: a fast peak (the moving bar) and a slow peak-hold
    // (the trailing marker). Audio thread writes, GUI reads.
    float getOutputLevelDb (int ch) const { return outLevel[(size_t) juce::jlimit (0, 1, ch)].load (std::memory_order_relaxed); }
    float getOutputHoldDb  (int ch) const { return outHold [(size_t) juce::jlimit (0, 1, ch)].load (std::memory_order_relaxed); }

    static constexpr const char* outputVolumeId  = "outputVolume";
    static constexpr const char* numVoicesId     = "numVoices";
    static constexpr const char* portamentoId    = "portamento";
    static constexpr const char* busPostMasterId = "bus_postMaster";
    static constexpr const char* busOutVolId     = "bus_outVol";

private:
    static juce::AudioProcessorValueTreeState::ParameterLayout createParameterLayout();

    fxme::PresetManager presetManager;   // must be declared after apvts

    bool splashShown = false;   // takeFirstSplash(); not saved

    // Effect module presets: one library per effect type (aligned with
    // EffectFactory::types()), shared by every slot, so a preset saved in one
    // slot is listed in all of them at once; one target per effect per slot
    // (every slot holds an instance of every effect). Made in the ctor body,
    // once the APVTS exists; the targets are declared after the libraries
    // (and both after the APVTS) so they go first.
    std::vector<std::unique_ptr<fxme::ModulePresetLibrary>> effectPresetLibraries;
    std::map<juce::String, std::unique_ptr<fxme::ModulePresetTarget>> effectPresetTargets;
    void createEffectPresets();

    // Modulation targets by parameter ID (see the comment on stateVersion in
    // the .cpp). Writes each modulator's target ID into `state`'s ModTargets
    // child, from the parameters.
    void writeModTargetIds (juce::ValueTree& state) const;
    // Sets each modulator's target index in `state` (its PARAM values) for
    // the current target list: from the IDs if `state` has them, else from
    // the indices of the list as it was at `savedVersion`.
    void restoreModTargets (juce::ValueTree& state, int savedVersion) const;

    PolySynth synth;

    // Global (not per-voice) resonators and their matrix role.
    std::array<ResonatorSlot, ResonatorSlot::numSlots> globalResonators;
    FeedbackMatrix globalMatrix;

    juce::AudioBuffer<float> inputCapture;  // host audio input, stereo (for Input L/R sources)
    juce::AudioBuffer<float> columnSum;     // FeedbackMatrix::numColumns channels
    juce::AudioBuffer<float> globalOutA, globalOutB;  // ping-pong: numResonators channels
    bool useAasPrev { true };

    std::array<std::atomic<float>, FeedbackMatrix::numColumns> columnLevel {};
    std::array<float, FeedbackMatrix::numColumns> columnEnv {};   // meter peak-hold state (audio thread)

    // Output section.
    std::atomic<float>* pOutputVolume  { nullptr };
    std::atomic<float>* pNumVoices     { nullptr };
    std::atomic<float>* pBusPostMaster { nullptr };
    std::atomic<float>* pBusOutVol     { nullptr };
    juce::LinearSmoothedValue<float> busOutputGain { 1.0f };
    juce::LinearSmoothedValue<float> outputGain { 1.0f };
    std::array<std::atomic<float>, 2> outLevel {};   // dB, fast peak (GUI reads)
    std::array<std::atomic<float>, 2> outHold  {};   // dB, slow peak-hold
    std::array<float, 2> outEnv {}, outHoldEnv {};   // linear envelope state (audio thread)

    // Effect chains: send bus and master.
    EffectChain busChain, masterChain;

    // Loads the IR of a Cab or Reverb slot once the slot is set to it (see
    // EffectSlot::loadActiveEffect), off the audio thread: a plain thread
    // polling the slot types, so it works with no editor open (automation,
    // a preset or a session load can change a slot). Declared after the
    // chains; stopped first thing in the destructor.
    class EffectLoader : public juce::Thread
    {
    public:
        explicit EffectLoader (MechanOddAudioProcessor& p)
            : juce::Thread ("MechanOdd effect loader"), owner (p) {}

        void run() override
        {
            while (! threadShouldExit())
            {
                owner.busChain.loadActiveEffects();
                owner.masterChain.loadActiveEffects();
                wait (20);
            }
        }

    private:
        MechanOddAudioProcessor& owner;
    };
    EffectLoader effectLoader { *this };
    juce::AudioBuffer<float> sendBus;           // stereo
    juce::AudioBuffer<float> prevSendBusOut;    // mono, previous block's bus-chain output for matrix column

    ModEngine modEngine;
    int       heldNoteCount { 0 };   // held MIDI notes, drives the global ADSR gate

    //==========================================================================
    // FxmeNet: the DSP on a LAN server (the "source"), the editor in the DAW
    // (the "mirror", which never processes). Parameters travel by themselves;
    // the rest is wired here (doc/architecture.md, "FxmeNet").
    //
    // The non-parameter state is the effects' embedded IRs (Cab's, Conv
    // Reverb's): in a mirror, any change to them is reported, so the server
    // gets the IR whichever way it came (the effect's panel, a global preset,
    // a reverb module preset). Not while a state handed over by the host is
    // being restored (Cab tidies a legacy entry then): the mirror would send
    // the server back the state it just gave.
    struct EmbeddedAudioWatcher : public juce::ValueTree::Listener
    {
        explicit EmbeddedAudioWatcher (MechanOddAudioProcessor& p) : owner (p) {}

        void valueTreeChildAdded (juce::ValueTree& parent, juce::ValueTree& child) override       { check (parent, child); }
        void valueTreeChildRemoved (juce::ValueTree& parent, juce::ValueTree& child, int) override { check (parent, child); }
        void valueTreePropertyChanged (juce::ValueTree& tree, const juce::Identifier&) override    { check (tree, tree); }

        void check (const juce::ValueTree& a, const juce::ValueTree& b);

        MechanOddAudioProcessor& owner;
        bool restoring = false;   // set by setStateInformation
    };
    EmbeddedAudioWatcher embeddedAudioWatcher { *this };

    void registerTelemetry();

    fxme::net::NetBridge net;   // FxmeNet: the LAST member (it holds references to what it registers)

    JUCE_DECLARE_NON_COPYABLE_WITH_LEAK_DETECTOR (MechanOddAudioProcessor)
};

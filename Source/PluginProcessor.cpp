/*
  ==============================================================================

    This file contains the basic framework code for a JUCE plugin processor.

  ==============================================================================
*/

#include "PluginProcessor.h"
#include "PluginEditor.h"
#include "ResonatorSlot.h"
#include "Modulation/ParamSource.h"
#include "EffectFactory.h"
#include "EffectChain.h"
#include "EffectSlot.h"
#include <BinaryData.h>
#if FXMEFX_HAS_MODULE_PRESETS
 #include <FxmeModulePresets.h>
#endif

namespace
{
    // The plugin state's format version, a property of the APVTS state's root
    // (so saved in sessions and in the global presets, which are dumps of that
    // state). Bump it, and convert in restoreModTargets / setStateInformation,
    // when a change would make an older state load wrong (a parameter renamed,
    // removed, rescaled, or an effect type moved in EffectFactory::types()).
    //
    //   0  no property: everything saved up to 0.3.1 (and the development
    //      builds of 2026-12-09/10 before version 1).
    //   1  FxmeFX 0.6.1's effects: four float parameters more per effect slot
    //      (Comp SC High-pass / Low-pass, Rev Low Cut / High Cut).
    //   2  six effect types more (Chorus ... Tape), and the modulation
    //      targets saved by parameter ID.
    //
    // Why the targets matter: a modulator's target is a choice parameter
    // whose items are every float parameter in layout order, so its saved
    // value is an index into that list, and any float parameter added before
    // the end of the list (an effect's, in any slot) moves every target after
    // it. From version 2 the targets are also saved by ID (a ModTargets child)
    // and found again by ID whatever the list has become; an older state's
    // indices are read against the list of its version, rebuilt as the
    // current one without the parameters added since.
    //
    // So addedInVersion must keep knowing every float parameter added after
    // version 1: new effect types are covered (every type from Chorus on),
    // but a float parameter that FxmeFX adds to an existing effect (Delay to
    // Conv Reverb) must be added to it, under a new version, or version 0
    // and 1 states would read their targets one place off again.
    constexpr int stateVersion = 2;
    const juce::Identifier stateVersionId { "stateVersion" };
    const juce::Identifier modTargetsType { "ModTargets" };

    // The parameters the target list gained at state version `version`.
    bool addedInVersion (const juce::String& paramId, int version)
    {
        if (version == 1)
            return paramId.endsWith ("_Comp_ScHighPass") || paramId.endsWith ("_Comp_ScLowPass")
                || paramId.endsWith ("_Rev_LowCut")      || paramId.endsWith ("_Rev_HighCut");

        if (version == 2)
        {
            // Every parameter of the effect types appended at version 2, in
            // every slot (made once, never instantiating an effect).
            static const juce::StringArray ids = []
            {
                constexpr size_t firstNewType = 9;   // Chorus, in EffectFactory::types()
                juce::StringArray result;
                const auto& types = EffectFactory::types();
                for (const auto* chain : { "bus", "master" })
                    for (int slot = 0; slot < EffectChain::numSlots; ++slot)
                        for (size_t t = firstNewType; t < types.size(); ++t)
                        {
                            EffectTypeInfo::ParameterList params;
                            types[t].addParameters (params, EffectSlot::perTypePrefix (EffectChain::slotPrefix (chain, slot), types[t].name));
                            for (auto& p : params)
                                result.add (p->getParameterID());
                        }
                return result;
            }();
            return ids.contains (paramId);
        }

        return false;
    }

    juce::StringArray modTargetChoices (juce::AudioProcessorValueTreeState& apvts)
    {
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (apvts.getParameter (ModEngine::targetId (0))))
            return p->choices;
        return {};
    }
}

//==============================================================================
MechanOddAudioProcessor::MechanOddAudioProcessor()
#ifndef JucePlugin_PreferredChannelConfigurations
     : AudioProcessor (BusesProperties()
                     #if ! JucePlugin_IsMidiEffect
                       // A stereo audio input bus is exposed even though this is a synth, so the
                       // "Input L/R" sources can feed the host's audio into the engine. Hosts with
                       // free channel routing (e.g. Reaper) can route any channels into it.
                       .withInput  ("Input",  juce::AudioChannelSet::stereo(), true)
                       .withOutput ("Output", juce::AudioChannelSet::stereo(), true)
                     #endif
                       ),
       apvts (*this, nullptr, "Parameters", createParameterLayout()),
#else
       apvts (*this, nullptr, "Parameters", createParameterLayout()),
#endif
       presetManager (apvts,
                      fxme::PresetManager::getVendorPresetDirectory ("MechanOdd"),
                      BinaryData::namedResourceList,
                      BinaryData::namedResourceListSize,
                      BinaryData::getNamedResource)
{
    // Presets lived in <user data>/MechanOdd/Presets before the FX-Mechanics
    // folder layout: copied over once (never moved; a marker stops it
    // happening again), so they are not lost.
    presetManager.importLegacyUserPresets (
        fxme::PresetManager::getDefaultUserPresetDirectory ("MechanOdd"));

    createEffectPresets();

    // The effects' parameter connections, made once here rather than in
    // prepareToPlay: an editor can open before the host prepares the plugin,
    // and the effects tab binds each panel to these instances (a reverb
    // embedding an external IR needs its connection to the state).
    busChain.assignParameters (apvts, "bus");
    masterChain.assignParameters (apvts, "master");

    synth.addSound (new SynthSound());
    for (int i = 0; i < numVoices; ++i)
        synth.addVoice (new SynthVoice());

    apvts.state.setProperty (stateVersionId, stateVersion, nullptr);

    // Global presets are dumps of apvts.state: the targets go in by ID, and a
    // preset from an older version is converted as a session is.
    presetManager.onBeforeSave = [this]
    {
        writeModTargetIds (apvts.state);
        apvts.state.setProperty (stateVersionId, stateVersion, nullptr);
    };
    presetManager.onAfterLoad = [this]
    {
        restoreModTargets (apvts.state, (int) apvts.state.getProperty (stateVersionId, 0));
        apvts.state.setProperty (stateVersionId, stateVersion, nullptr);

        // FxmeNet: a preset loaded in a mirror goes to the server. Its
        // parameters would travel by themselves, but not its effects' IRs nor
        // their module preset names.
        if (net.isMirror())
            net.notifyStateChanged();
    };

    registerTelemetry();
    apvts.state.addListener (&embeddedAudioWatcher);
}

void MechanOddAudioProcessor::registerTelemetry()
{
    // What the editor reads that is not a parameter. In a mirror, the values
    // received are written back into these same atomics, so the editor reads
    // them as it does locally.
    auto& t = net.telemetry();
    for (int ch = 0; ch < 2; ++ch)
    {
        t.addValue ("outLevel" + juce::String (ch), outLevel[(size_t) ch]);   // the output meter
        t.addValue ("outHold"  + juce::String (ch), outHold [(size_t) ch]);
    }
    for (int c = 0; c < FeedbackMatrix::numColumns; ++c)
        t.addValue ("column" + juce::String (c), columnLevel[(size_t) c]);    // the matrix's and resonators' meters

    // Each effect's own meters and displays, for every effect in every slot
    // (the panels are bound to these instances). Only the active effect of a
    // slot ever updates them, so the others cost nothing but their names.
    const auto& types = EffectFactory::types();
    for (const auto* chain : { "bus", "master" })
        for (int slot = 0; slot < EffectChain::numSlots; ++slot)
            for (size_t ti = 0; ti < types.size(); ++ti)
                if (types[ti].registerTelemetry)
                {
                    auto& effectChain = juce::String (chain) == "bus" ? busChain : masterChain;
                    types[ti].registerTelemetry (effectChain.getSlot (slot).getEffect ((int) ti), t,
                                                 EffectSlot::perTypePrefix (EffectChain::slotPrefix (chain, slot), types[ti].name));
                }
}

void MechanOddAudioProcessor::EmbeddedAudioWatcher::check (const juce::ValueTree& a, const juce::ValueTree& b)
{
    using EA = fxme::EmbeddedAudio;
    const auto isAudio = [] (const juce::ValueTree& v)
    {
        return v.hasType (EA::containerType) || v.hasType (EA::entryType);
    };

    if (! restoring && owner.net.isMirror() && (isAudio (a) || isAudio (b)))
        owner.net.notifyStateChanged();
}

void MechanOddAudioProcessor::writeModTargetIds (juce::ValueTree& state) const
{
    auto& params = const_cast<juce::AudioProcessorValueTreeState&> (apvts);
    auto node = state.getOrCreateChildWithName (modTargetsType, nullptr);
    for (int i = 0; i < ModEngine::numModulators; ++i)
        if (auto* p = dynamic_cast<juce::AudioParameterChoice*> (params.getParameter (ModEngine::targetId (i))))
            node.setProperty ("mod" + juce::String (i), p->getCurrentChoiceName(), nullptr);
}

void MechanOddAudioProcessor::restoreModTargets (juce::ValueTree& state, int savedVersion) const
{
    const auto current = modTargetChoices (const_cast<juce::AudioProcessorValueTreeState&> (apvts));
    if (current.isEmpty())
        return;

    const auto byId = state.getChildWithName (modTargetsType);

    // An older state's list: the current one without what came after it.
    juce::StringArray old;
    if (! byId.isValid())
        for (const auto& id : current)
        {
            bool later = false;
            for (int v = savedVersion + 1; v <= stateVersion && ! later; ++v)
                later = addedInVersion (id, v);
            if (! later)
                old.add (id);
        }

    for (int i = 0; i < ModEngine::numModulators; ++i)
    {
        auto param = state.getChildWithProperty ("id", ModEngine::targetId (i));
        if (! param.isValid())
            continue;

        const auto id = byId.isValid() ? byId.getProperty ("mod" + juce::String (i)).toString()
                                       : old[juce::roundToInt ((double) param.getProperty ("value", 0.0))];
        param.setProperty ("value", juce::jmax (0, current.indexOf (id)), nullptr);   // not found: None
    }
}

void MechanOddAudioProcessor::createEffectPresets()
{
    // Each FxmeFX effect's presets are its module's (FxmeFX Common/
    // EffectPresets.h): the same module name, format version and folder as
    // the effect's own plugin, and its factory presets embedded by
    // fxmefx_add_module_presets() in CMakeLists.txt.
    constexpr int effectPresetFormatVersion = 1;   // FxmeFX's EffectPresets::formatVersion

    const auto& types = EffectFactory::types();
    for (const auto& info : types)
        effectPresetLibraries.push_back (std::make_unique<fxme::ModulePresetLibrary> (
            info.moduleName, effectPresetFormatVersion,
            fxme::PresetManager::getModulePresetDirectory (info.moduleName)
           #if FXMEFX_HAS_MODULE_PRESETS
            , FxmeModulePresets::namedResourceList,
            FxmeModulePresets::namedResourceListSize,
            FxmeModulePresets::getNamedResource
           #endif
            ));

    for (const auto* chain : { "bus", "master" })
        for (int slot = 0; slot < EffectChain::numSlots; ++slot)
            for (size_t t = 0; t < types.size(); ++t)
            {
                const auto perTypePfx = EffectSlot::perTypePrefix (EffectChain::slotPrefix (chain, slot), types[t].name);
                auto target = std::make_unique<fxme::ModulePresetTarget> (
                    *effectPresetLibraries[t], apvts, EffectFactory::presetPrefix (perTypePfx, types[t]));

                // What the effect keeps beyond its parameters (the reverb's
                // external IR), bound to this slot's instance of it.
                if (types[t].bindPresetExtras)
                {
                    auto& effectChain = juce::String (chain) == "bus" ? busChain : masterChain;
                    types[t].bindPresetExtras (effectChain.getSlot (slot).getEffect ((int) t), *target);
                }

                effectPresetTargets[perTypePfx] = std::move (target);
            }
}

juce::AudioProcessorValueTreeState::ParameterLayout MechanOddAudioProcessor::createParameterLayout()
{
    std::vector<std::unique_ptr<juce::RangedAudioParameter>> params;

    for (int i = 0; i < SynthVoice::numSourceSlots; ++i)
        SourceSlot::addParameters (params, SynthVoice::sourceSlotPrefix (i));

    for (int i = 0; i < ResonatorSlot::numSlots; ++i)
        ResonatorSlot::addParameters (params, ResonatorSlot::slotPrefix (i));

    FeedbackMatrix::addParameters (params);

    EffectChain::addParameters (params, "bus");
    EffectChain::addParameters (params, "master");

    // Modulation targets = every float parameter created so far, plus the rate
    // and depth of each LFO (added below by ModEngine::addParameters — their IDs
    // are deterministic so we can list them now; the APVTS lookup happens later in
    // assignParameters(), after all parameters are registered).
    juce::StringArray modTargets;
    modTargets.add ("None");
    for (auto& p : params)
        if (auto* fp = dynamic_cast<juce::AudioParameterFloat*> (p.get()))
            modTargets.add (fp->paramID);
    for (int i = 0; i < ModEngine::numModulators; ++i)
    {
        modTargets.add (ModEngine::rateId  (i));
        modTargets.add (ModEngine::depthId (i));
    }

    ModEngine::addParameters (params, modTargets);

    // Global output controls. Added after the modulation-target snapshot so they
    // are not themselves modulation destinations.
    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        outputVolumeId, "Output Volume",
        juce::NormalisableRange<float> (-60.0f, 6.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")
            .withStringFromValueFunction ([] (float v, int) { return v <= -59.9f ? juce::String ("-inf") : juce::String (v, 1); })));

    params.push_back (std::make_unique<juce::AudioParameterInt> (
        numVoicesId, "Voices", 1, MechanOddAudioProcessor::numVoices, MechanOddAudioProcessor::numVoices));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        portamentoId, "Portamento",
        juce::NormalisableRange<float> (0.0f, 2000.0f, 1.0f, 0.4f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("ms")
            .withStringFromValueFunction ([] (float v, int) { return juce::String (juce::roundToInt (v)); })));

    params.push_back (std::make_unique<juce::AudioParameterBool> (
        busPostMasterId, "Bus Post Master", false));

    params.push_back (std::make_unique<juce::AudioParameterFloat> (
        busOutVolId, "Send Output Volume",
        juce::NormalisableRange<float> (-60.0f, 12.0f, 0.1f), 0.0f,
        juce::AudioParameterFloatAttributes().withLabel ("dB")
            .withStringFromValueFunction ([] (float v, int) { return v <= -59.9f ? juce::String ("-inf") : juce::String (v, 1); })));

    return { params.begin(), params.end() };
}

MechanOddAudioProcessor::~MechanOddAudioProcessor()
{
    // Before the chains it reads go away.
    effectLoader.stopThread (-1);   // waits for an IR load in progress (a timeout would kill it mid-load)
    apvts.state.removeListener (&embeddedAudioWatcher);
}

//==============================================================================
const juce::String MechanOddAudioProcessor::getName() const
{
    return JucePlugin_Name;
}

bool MechanOddAudioProcessor::acceptsMidi() const
{
   #if JucePlugin_WantsMidiInput
    return true;
   #else
    return false;
   #endif
}

bool MechanOddAudioProcessor::producesMidi() const
{
   #if JucePlugin_ProducesMidiOutput
    return true;
   #else
    return false;
   #endif
}

bool MechanOddAudioProcessor::isMidiEffect() const
{
   #if JucePlugin_IsMidiEffect
    return true;
   #else
    return false;
   #endif
}

double MechanOddAudioProcessor::getTailLengthSeconds() const
{
    return 0.0;
}

// Program layout: index 0 is always "Default" (current state, no load).
// Factory presets occupy indices 1..N.  This guarantees getNumPrograms() >= 2
// whenever at least one preset XML exists, which is required by the JUCE VST3
// wrapper to register the program-selection parameter with the host.
// Preset handling itself (factory + user banks) lives in fxme::PresetManager.

int MechanOddAudioProcessor::getNumPrograms()
{
    return 1 + (int) presetManager.getFactoryPresets().size();   // 0 = Default, 1..N = factory presets
}

int MechanOddAudioProcessor::getCurrentProgram()
{
    // -1 (not a factory preset) maps to program 0, "Default".
    return presetManager.getCurrentFactoryIndex() + 1;
}

void MechanOddAudioProcessor::setCurrentProgram (int index)
{
    if (index == 0)
        return;   // "Default" — no state change

    presetManager.loadFactoryPreset (index - 1);
}

const juce::String MechanOddAudioProcessor::getProgramName (int index)
{
    if (index == 0)
        return "Default";

    const auto& factory = presetManager.getFactoryPresets();
    if (index >= 1 && index <= (int) factory.size())
        return factory[(size_t) (index - 1)].name;
    return {};
}

void MechanOddAudioProcessor::changeProgramName (int index, const juce::String& newName)
{
    juce::ignoreUnused (index, newName);  // factory presets are read-only
}

//==============================================================================
void MechanOddAudioProcessor::prepareToPlay (double sampleRate, int samplesPerBlock)
{
    // The loader works on the slots this re-prepares; pause it (it waits for
    // an IR load in progress) and restart it at the end.
    effectLoader.stopThread (-1);

    synth.setCurrentPlaybackSampleRate (sampleRate);

    juce::dsp::ProcessSpec spec;
    spec.sampleRate = sampleRate;
    spec.maximumBlockSize = (juce::uint32) samplesPerBlock;
    spec.numChannels = 1;

    // Global modules read the shared APVTS atomics directly (no per-voice shadows).
    ParamSource globalSrc (apvts);

    for (auto& slot : globalResonators)
        slot.prepare (spec);
    globalMatrix.prepare (spec);
    globalMatrix.assignParameters (globalSrc);
    for (int i = 0; i < ResonatorSlot::numSlots; ++i)
        globalResonators[(size_t) i].assignParameters (globalSrc, ResonatorSlot::slotPrefix (i));

    inputCapture.setSize (2, samplesPerBlock, false, false, true);
    inputCapture.clear();

    columnSum.setSize (FeedbackMatrix::numColumns, samplesPerBlock, false, false, true);
    globalOutA.setSize (FeedbackMatrix::numResonators, samplesPerBlock, false, false, true);
    globalOutB.setSize (FeedbackMatrix::numResonators, samplesPerBlock, false, false, true);
    sendBus.setSize (2, samplesPerBlock, false, false, true);
    prevSendBusOut.setSize (1, samplesPerBlock, false, false, true);
    columnSum.clear();
    globalOutA.clear();
    globalOutB.clear();
    sendBus.clear();
    prevSendBusOut.clear();
    useAasPrev = true;

    for (auto& l : columnLevel)
        l.store (0.0f, std::memory_order_relaxed);
    columnEnv.fill (0.0f);

    pOutputVolume  = apvts.getRawParameterValue (outputVolumeId);
    pNumVoices     = apvts.getRawParameterValue (numVoicesId);
    pBusPostMaster = apvts.getRawParameterValue (busPostMasterId);
    pBusOutVol     = apvts.getRawParameterValue (busOutVolId);
    busOutputGain.reset (sampleRate, 0.02);
    busOutputGain.setCurrentAndTargetValue (
        juce::Decibels::decibelsToGain (pBusOutVol != nullptr ? pBusOutVol->load() : 0.0f, -60.0f));
    outputGain.reset (sampleRate, 0.02);
    outputGain.setCurrentAndTargetValue (
        juce::Decibels::decibelsToGain (pOutputVolume != nullptr ? pOutputVolume->load() : 0.0f, -60.0f));
    outEnv.fill (0.0f);
    outHoldEnv.fill (0.0f);
    for (auto& l : outLevel) l.store (-100.0f, std::memory_order_relaxed);
    for (auto& l : outHold)  l.store (-100.0f, std::memory_order_relaxed);

    busChain.prepare (sampleRate, 2, samplesPerBlock);
    masterChain.prepare (sampleRate, 2, samplesPerBlock);
    // A slot already set to Cab or Reverb (a restored session) loads its IR
    // now, while the host is not processing yet, so it plays from the first
    // block; later changes are the loader thread's.
    busChain.loadActiveEffects();
    masterChain.loadActiveEffects();
    if (! effectLoader.isThreadRunning())
        effectLoader.startThread (juce::Thread::Priority::background);

    modEngine.prepare (sampleRate);
    modEngine.assignParameters (apvts);

    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* voice = dynamic_cast<SynthVoice*> (synth.getVoice (i)))
        {
            voice->prepare (spec);
            voice->assignParameters (apvts);
        }
}

void MechanOddAudioProcessor::releaseResources()
{
    // When playback stops, you can use this as an opportunity to free up any
    // spare memory, etc.
}

#ifndef JucePlugin_PreferredChannelConfigurations
bool MechanOddAudioProcessor::isBusesLayoutSupported (const BusesLayout& layouts) const
{
  #if JucePlugin_IsMidiEffect
    juce::ignoreUnused (layouts);
    return true;
  #else
    // Main output must be mono or stereo.
    const auto out = layouts.getMainOutputChannelSet();
    if (out != juce::AudioChannelSet::mono() && out != juce::AudioChannelSet::stereo())
        return false;

    // Audio input may be disabled, mono or stereo (read by the Input L/R sources).
    const auto in = layouts.getMainInputChannelSet();
    if (in != juce::AudioChannelSet::disabled()
     && in != juce::AudioChannelSet::mono()
     && in != juce::AudioChannelSet::stereo())
        return false;

    return true;
  #endif
}
#endif

void MechanOddAudioProcessor::processBlock (juce::AudioBuffer<float>& buffer, juce::MidiBuffer& midiMessages)
{
    juce::ScopedNoDenormals noDenormals;

    const int numSamples = buffer.getNumSamples();

    if (pNumVoices != nullptr)
        synth.setMaxActiveVoices ((int) pNumVoices->load());

    // Capture the host's audio input before clearing the buffer, so the
    // "Input L/R" sources can read it. Missing channels stay silent.
    inputCapture.clear();
    const int numIn = juce::jmin (2, getTotalNumInputChannels(), buffer.getNumChannels());
    for (int ch = 0; ch < numIn; ++ch)
        inputCapture.copyFrom (ch, 0, buffer, ch, 0, numSamples);

    buffer.clear();

    // Apply modulation first so every module reads modulated parameter values this block.
    {
        double bpm = 120.0, ppq = 0.0;
        bool playing = false;
        if (auto* ph = getPlayHead())
            if (auto pos = ph->getPosition())
            {
                bpm     = pos->getBpm().orFallback (120.0);
                ppq     = pos->getPpqPosition().orFallback (0.0);
                playing = pos->getIsPlaying();
            }

        // Track held notes (read-only; doesn't consume the buffer) to derive the global
        // ADSR gate: attack on the first note after silence, release on the last note off.
        for (const auto meta : midiMessages)
        {
            const auto msg = meta.getMessage();
            if (msg.isNoteOn())
                ++heldNoteCount;
            else if (msg.isNoteOff())
                heldNoteCount = juce::jmax (0, heldNoteCount - 1);
            else if (msg.isAllNotesOff() || msg.isAllSoundOff())
                heldNoteCount = 0;
        }

        modEngine.process (numSamples, bpm, ppq, playing, heldNoteCount > 0);

        // The tempo-synced effects (Delay's time, the modulation effects' LFO).
        // After checkParameters (below), a slot's active type is the one it
        // had last block: one block late on a type change, which is harmless.
        busChain.setTransport (bpm, ppq, playing);
        masterChain.setTransport (bpm, ppq, playing);
    }

    // Pick ping-pong roles: voices read last block's global output (prev); global writes this block (cur).
    auto& prevBuf = useAasPrev ? globalOutA : globalOutB;
    auto& curBuf  = useAasPrev ? globalOutB : globalOutA;

    columnSum.clear();
    sendBus.clear();

    for (int i = 0; i < synth.getNumVoices(); ++i)
        if (auto* voice = dynamic_cast<SynthVoice*> (synth.getVoice (i)))
        {
            // Shared buffers/input must be set for every voice (a note may start on an
            // idle one mid-block). prepareBlock() then does the per-voice modulation +
            // parameter work for active voices only, so idle voices cost almost nothing.
            voice->setSharedBuffers (&columnSum, &prevBuf, &sendBus, &prevSendBusOut);
            voice->setInputBuffer (&inputCapture);
            voice->prepareBlock (numSamples);
        }

    for (auto& slot : globalResonators)
        slot.checkParameters();
    globalMatrix.checkParameters();
    busChain.checkParameters();
    masterChain.checkParameters();

    // Voices render: per-voice output + accumulate columnSum, reading prevBuf for global columns.
    synth.renderNextBlock (buffer, midiMessages, 0, numSamples);

    // Global resonator rows: fed by columnSum, mixed into the main output, written to curBuf.
    curBuf.clear();
    {
        const float* colPtrs[FeedbackMatrix::numColumns];
        for (int c = 0; c < FeedbackMatrix::numColumns; ++c)
            colPtrs[c] = columnSum.getReadPointer (c);

        float* gOutPtrs[FeedbackMatrix::numResonators];
        for (int k = 0; k < FeedbackMatrix::numResonators; ++k)
            gOutPtrs[k] = curBuf.getWritePointer (k);

        float* outL = buffer.getWritePointer (0);
        float* outR = buffer.getNumChannels() > 1 ? buffer.getWritePointer (1) : outL;

        const bool stereoBus = sendBus.getNumChannels() > 1;
        float* sendL = sendBus.getWritePointer (0);
        float* sendR = stereoBus ? sendBus.getWritePointer (1) : sendL;

        globalMatrix.processGlobal (colPtrs, globalResonators, prevSendBusOut.getReadPointer (0),
                                    outL, outR, sendL, sendR, gOutPtrs, numSamples);

        // Per-column "entering signal" level for the matrix meters. Sources and
        // per-voice resonators are summed in columnSum; global resonators are in
        // this block's global output (curBuf).
        //
        // Peak-hold ballistics: jump to the block peak instantly, then release
        // slowly, so brief transients (e.g. very short-attack sources) stay
        // visible between the 30 Hz GUI frames instead of flashing for one block.
        constexpr double meterReleaseSeconds = 0.6;
        const double sr = getSampleRate();
        const float relCoeff = sr > 0.0
            ? (float) (1.0 - std::exp (-((double) numSamples / sr) / meterReleaseSeconds))
            : 1.0f;

        for (int c = 0; c < FeedbackMatrix::numColumns; ++c)
        {
            float mag;
            if (c < FeedbackMatrix::numSources)
                mag = columnSum.getMagnitude (c, 0, numSamples);
            else if (c == FeedbackMatrix::busFeedbackCol)
                mag = prevSendBusOut.getMagnitude (0, 0, numSamples);   // previous block's bus output
            else
            {
                const int k = c - FeedbackMatrix::numSources;
                mag = globalMatrix.isGlobal (k) ? curBuf.getMagnitude (k, 0, numSamples)
                                                : columnSum.getMagnitude (FeedbackMatrix::numSources + k, 0, numSamples);
            }

            float& env = columnEnv[(size_t) c];
            env = (mag > env) ? mag : env + relCoeff * (mag - env);
            columnLevel[(size_t) c].store (env, std::memory_order_relaxed);
        }
    }

    useAasPrev = ! useAasPrev;

    // Send bus: process its effect chain, then mix back into the main output.
    // When "post master" is enabled the bus chain runs after the master chain so
    // it is not coloured by the master processing; otherwise (default) the bus
    // output is folded into the mix before the master chain runs.
    const bool busPostMaster = pBusPostMaster != nullptr && pBusPostMaster->load() > 0.5f;

    // Apply a per-sample smoothed output level to the send bus (runs in both branches).
    auto applyBusOutputGain = [&]()
    {
        busOutputGain.setTargetValue (
            juce::Decibels::decibelsToGain (pBusOutVol != nullptr ? pBusOutVol->load() : 0.0f, -60.0f));
        const int nch = sendBus.getNumChannels();
        for (int i = 0; i < numSamples; ++i)
        {
            const float g = busOutputGain.getNextValue();
            for (int ch = 0; ch < nch; ++ch)
                sendBus.getWritePointer (ch)[i] *= g;
        }
    };

    // Store a mono (L+R)/2 mix of the levelled send bus for next block's
    // resonator feedback column.
    auto captureSendMono = [&]()
    {
        auto* dst        = prevSendBusOut.getWritePointer (0);
        const auto* busL = sendBus.getReadPointer (0);
        const auto* busR = sendBus.getNumChannels() > 1 ? sendBus.getReadPointer (1) : busL;
        for (int i = 0; i < numSamples; ++i)
        {
            // This mono mix re-enters the matrix as a feedback column next block, so a
            // non-finite sample from the bus FX would poison the loop permanently — drop it.
            const float m = 0.5f * (busL[i] + busR[i]);
            dst[i] = std::isfinite (m) ? m : 0.0f;
        }
    };

    if (busPostMaster)
    {
        masterChain.process (buffer);
        busChain.process (sendBus);
        captureSendMono();
        applyBusOutputGain();
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.addFrom (ch, 0, sendBus, juce::jmin (ch, sendBus.getNumChannels() - 1), 0, numSamples);
    }
    else
    {
        busChain.process (sendBus);
        captureSendMono();
        applyBusOutputGain();
        for (int ch = 0; ch < buffer.getNumChannels(); ++ch)
            buffer.addFrom (ch, 0, sendBus, juce::jmin (ch, sendBus.getNumChannels() - 1), 0, numSamples);
        masterChain.process (buffer);
    }

    // Output volume (smoothed) applied to the full mix.
    outputGain.setTargetValue (
        juce::Decibels::decibelsToGain (pOutputVolume != nullptr ? pOutputVolume->load() : 0.0f, -60.0f));
    const int outChannels = buffer.getNumChannels();
    for (int i = 0; i < numSamples; ++i)
    {
        const float g = outputGain.getNextValue();
        for (int ch = 0; ch < outChannels; ++ch)
            buffer.getWritePointer (ch)[i] *= g;
    }

    // Post-gain stereo level for the output meter: fast peak (moving bar) and a
    // slow peak-hold (trailing marker), stored in dB. Same peak-hold idea as the
    // matrix meters: jump to the block peak, then release.
    {
        const double sr = getSampleRate();
        const auto relCoeff = [sr, numSamples] (double seconds)
        {
            return sr > 0.0 ? (float) (1.0 - std::exp (-((double) numSamples / sr) / seconds)) : 1.0f;
        };
        const float relFast = relCoeff (0.15);
        const float relHold = relCoeff (1.2);

        for (int ch = 0; ch < 2; ++ch)
        {
            const float mag = ch < outChannels ? buffer.getMagnitude (ch, 0, numSamples) : 0.0f;

            float& e = outEnv[(size_t) ch];
            e = (mag > e) ? mag : e + relFast * (mag - e);
            float& h = outHoldEnv[(size_t) ch];
            h = (mag > h) ? mag : h + relHold * (mag - h);

            outLevel[(size_t) ch].store (juce::Decibels::gainToDecibels (e, -100.0f), std::memory_order_relaxed);
            outHold [(size_t) ch].store (juce::Decibels::gainToDecibels (h, -100.0f), std::memory_order_relaxed);
        }
    }
}

//==============================================================================
bool MechanOddAudioProcessor::hasEditor() const
{
    return true; // (change this to false if you choose to not supply an editor)
}

juce::AudioProcessorEditor* MechanOddAudioProcessor::createEditor()
{
    return new MechanOddAudioProcessorEditor (*this);
}

//==============================================================================
void MechanOddAudioProcessor::getStateInformation (juce::MemoryBlock& destData)
{
    auto state = apvts.copyState();
    state.setProperty (stateVersionId, stateVersion, nullptr);
    writeModTargetIds (state);
    if (auto xml = state.createXml())
        copyXmlToBinary (*xml, destData);
}

void MechanOddAudioProcessor::setStateInformation (const void* data, int sizeInBytes)
{
    if (auto xml = getXmlFromBinary (data, sizeInBytes))
        if (xml->hasTagName (apvts.state.getType()))
        {
            auto state = juce::ValueTree::fromXml (*xml);

            // Parameters were only ever added (a missing one keeps its
            // default); what moved is the modulation targets' list.
            const int savedVersion = (int) state.getProperty (stateVersionId, 0);
            restoreModTargets (state, savedVersion);

            state.setProperty (stateVersionId, stateVersion, nullptr);   // now in the current format

            // FxmeNet: a state handed over is no edit to report.
            const juce::ScopedValueSetter<bool> restoring (embeddedAudioWatcher.restoring, true);
            apvts.replaceState (state);
        }
}

//==============================================================================
// This creates new instances of the plugin..
juce::AudioProcessor* JUCE_CALLTYPE createPluginFilter()
{
    return new MechanOddAudioProcessor();
}

# MechanOdd: architecture

How the plugin is put together, for whoever changes it. What it does for
the user, and the physics and maths of the resonators and the matrix, are in
the [README](../README.md); the audio routing in detail is in
[AUDIO_ROUTING.md](AUDIO_ROUTING.md). This file is kept in sync with the
code; [todo.md](todo.md) and [done.md](done.md) say what is planned and
what changed.

## Dependencies and build

- JUCE 9, [FxmeTools](https://github.com/odoare/FxmeTools) (GUI controls,
  look-and-feel, presets, DSP kernels, WDL convolution) and
  [FxmeFX](https://github.com/odoare/FxmeFX) (the effects), resolved by
  `cmake/FxmeDeps.cmake` to sibling clones (`../JUCE`, `../FxmeTools`,
  `../FxmeFX`) or to the commits pinned in `cmake/Dependencies.cmake`
  (`-DFXME_USE_SIBLINGS=OFF` for a release). No submodules.
- FxmeFX is used as a source library: MechanOdd compiles each effect's DSP
  class and component (not its plugin wrapper), its images and IRs, and its
  factory module presets (`fxmefx_add_module_presets`). FxmeFX's own
  CMakeLists never runs. The effects are listed in `FXMEFX_EFFECTS` in
  `CMakeLists.txt`.
- The version comes from the git tag (`cmake/Version.cmake`, before
  `project()`): `MECHANODD_VERSION_NUMBER` for the hosts,
  `MECHANODD_VERSION_DISPLAY` (in the generated `MechanOddVersion.h`) for the
  top bar, `build/version.txt` for the release workflow. Release notes come
  from `CHANGELOG.md` (`.github/changelog-notes.sh`).
- Formats: VST3, AU, CLAP (clap-juce-extensions, `fxmetools_add_clap`, ID
  `com.fx-mechanics.MechanOdd`, permanent), Standalone.
- Sources are globbed (`Source/**`), and every folder under `Source/` is an
  include root: re-run the configure step after adding a file.

## Code layout

```
Source/
  PluginProcessor.*   the engine's owner: parameters, voices, global tier,
                      effect chains, modulation, state, presets
  PluginEditor.*      top bar, tabs, output fader and meter, splash
  Theme.h, Tooltips.h, AppSettings.h, GlobalPanel.*, OutputMeter.h
  Synth/              PolySynth (voice cap), SynthVoice, SynthSound
  Sources/            Source base, NoiseSource, WavetableOscSource,
                      CracksSource, InputSource; SourceSlot, SourceFactory,
                      WavetableLibrary; their components
  Resonators/         Resonator base, WaveguideResonator, ModalResonator
                      (PlateResonator, MembraneResonator), BeamString,
                      Passthrough, Block; ResonatorSlot, ResonatorFactory;
                      their components
  Matrix/             FeedbackMatrix and its component
  Effects/            Effect (adapter), EffectFactory, EffectSlot,
                      EffectChain, EffectsTabComponent
  Modulation/         ModEngine, VoiceModEngine, ParamSource, the tab
  Assets/             factory presets (XML), logo, splash, icon
```

## Registries, slots and parameter IDs

Sources, resonators and effects follow one pattern. A factory
(`SourceFactory`, `ResonatorFactory`, `EffectFactory`) lists the types; a
slot pre-instantiates one DSP object of every type and selects the active one
with a `_type` choice parameter, so switching type on the audio thread is an
index change (no allocation, no lock). Parameters, panels and the modulation
target list all derive from the factory.

Parameter IDs:

```
<slot>_type                     choice: Off / the types
<slot>_<TypeName>_<param>       that type's parameters
```

with `src<n>` for sources, `res<n>` (plus `_global`, `_globalFreq`) for
resonators, `mtx_*` for the matrix, `bus_fx<n>` and `master_fx<n>` for the
effect slots, `mod<n>_*` for the modulators. An FxmeFX effect adds its own
tag after the type name (`bus_fx0_Comp_Comp_Ratio`).

Two rules follow, both written in `EffectFactory::types()`:

- **Append only.** The type choice stores an index: inserting, removing or
  reordering a type changes every saved session.
- **Never rename a type's `name`**: it is in the parameter IDs. What the type
  box shows is `label` when set ("Conv Reverb" for the type named "Reverb").

`Effect` / `EffectAdapter<T, PrepareArgs>` wrap the FxmeFX classes, whose
`prepare()` arguments differ: each entry states them (`PrepareArgs`), since
two of the forms cannot be told apart by their signature. Cab and
ConvolReverb have hand-written adapters (`DeferredIRAdapter`) that put off
loading their IR until a slot uses them. `setTransport` passes the host's
tempo and position to the tempo-synced effects every block.

## The engine: per-voice and global tiers

Up to 8 voices (`PolySynth` caps how many sound; all stay allocated). Each
`SynthVoice` owns 4 source slots, 4 resonator slots and a `FeedbackMatrix`
(rows: resonators; columns: 4 sources, 4 resonators, the send bus).

A resonator slot is per-voice (tuned to the note) or global (one instance in
the processor, tuned to Base Hz). The matrix runs in two roles sharing the
same gains:

- `processVoice`, in each voice: the per-voice rows, sample-accurate with a
  one-sample feedback delay. Global resonator columns are read from the
  previous block's global output.
- `processGlobal`, in the processor after the voices: the global rows, fed by
  the column sums of all voices for this block.

The global output is double-buffered (`globalOutA` / `globalOutB`, swapped
each block): voices read last block's, the global rows write this block's.
The send bus goes through the bus effect chain, whose mono output re-enters
the matrix (the Fx column) one block later (`prevSendBusOut`). By default the
bus chain's output is mixed in before the master chain; with Post Master it
is added after it, so the master chain does not colour it.
Every resonator output passes a loop guard (NaN guard, DC blocker, soft
limit) before it re-enters the matrix.

A voice stays alive while its resonators ring, not only while its source
envelopes are open.

## Modulation

12 modulators (`ModEngine`), each an LFO or an ADSR on one target.

- **Global modulation** overwrites the target parameter's raw-value atomic
  (the one every module caches from `getRawParameterValue`, the FxmeFX
  effects included) each block, before the modules read their parameters.
  The base value is read from the parameter object, so automation and the
  GUI are never fought: base + modulation is recomputed from scratch each
  block.
- **Per-voice modulation** (`VoiceModEngine`, one per voice): the ADSR
  modulators on per-voice targets (sources, resonators, the per-voice
  matrix) are gated by that voice's note. The voice's modules read per-voice
  shadow atomics instead of the shared ones; `ParamSource` substitutes them
  at assign time, so the audio path never looks anything up.
- **The target list** is "None", every float parameter in layout order, then
  each LFO's rate and depth. The target is a choice parameter over it (an
  index), which is why targets are also saved by ID (see State).

## Threads

- **Audio thread**: `processBlock`. Reads parameters through cached atomics,
  works in buffers allocated in `prepareToPlay`; no allocation, lock or I/O.
- **Message thread**: the editor, preset loading and saving, module presets.
  The effect panels bind to the processor's own effect instances, as FxmeFX's
  editors do (the effects lock what their GUI calls touch).
- **`EffectLoader`** (background thread, 20 ms poll): calls `ensureLoaded()`
  on the effect each slot is set to, so a slot switched to Cab or Conv Reverb
  (by the GUI, automation, a preset or a session) loads its IR off the audio
  thread; the slot outputs silence meanwhile. `prepareToPlay` pauses it and
  loads what restored sessions need synchronously.
- Cab and ConvolReverb also run their own IR polling threads once loaded.

## State and presets

- **The state is the APVTS tree** (`Parameters`), saved as XML, plus:
  - `stateVersion` on the root, currently 2 (history and the rules for
    bumping it: the comment on `stateVersion` in `PluginProcessor.cpp`);
  - a `ModTargets` child: each modulator's target by parameter ID. On load,
    `restoreModTargets` sets the target indices from the IDs; a state older
    than version 2 has its indices read against the list of its version (the
    current list without what `addedInVersion` says came later);
  - `<ModulePresets>`: the current module preset of each effect slot;
  - embedded audio (`fxme::EmbeddedAudio`): Cab's and Conv Reverb's external
    IRs, so sessions need no file.
- **Global presets**: `fxme::PresetManager` in
  `FX-Mechanics/MechanOdd/Presets` (`importLegacyUserPresets` copies the old
  `MechanOdd/Presets` once), factory presets in `Source/Assets/*.xml`. Its
  `onBeforeSave` / `onAfterLoad` hooks write and convert the modulation
  targets as `getStateInformation` / `setStateInformation` do.
- **Module presets** of the effects: one `fxme::ModulePresetLibrary` per
  effect type, one `ModulePresetTarget` per effect per slot (2 chains x 4
  slots x 15 types), in `FX-Mechanics/Modules/<Effect>/Presets`, shared with
  FxmeFX's own plugins and every host. Conv Reverb's target also keeps its
  external IR's path (`EffectTypeInfo::bindPresetExtras`).
- **Machine-wide settings** (`AppSettings.h`, `FX-Mechanics/MechanOdd.settings`):
  the tooltips switch.

## FxmeNet

`fxme::net::NetBridge net`, the processor's last member, returned by
`getVST3ClientExtensions()`. Under FxmeNet the server's copy (the source)
processes and never shows an editor; the DAW's copy (the mirror) shows the
editor and never processes. Parameters travel by themselves. The rest:

- **Telemetry** (`registerTelemetry`): the output meter's atomics
  (`outLevel0/1`, `outHold0/1`), the 9 column levels (`column0..8`, the
  matrix's and the resonator slots' meters), and every effect's own meters,
  taps and read-outs in every slot, under the slot's prefix
  (`bus_fx0_Comp_gr`), through `EffectTypeInfo::registerTelemetry` (what the
  effect's own FxmeFX plugin registers). In the mirror the values are written
  back into the same atomics, so the editor did not change.
- **State**: the non-parameter state is the effects' embedded IRs.
  `EmbeddedAudioWatcher` (a listener on `apvts.state`) calls
  `notifyStateChanged()` in a mirror on any change to embedded audio, except
  during `setStateInformation` (a state handed over is no edit, and Cab tidies
  a legacy entry while restoring). A global preset loaded in a mirror is
  reported too (`onAfterLoad`).
- **No events**: nothing in the editor triggers the DSP (no learn, no panic).
- Testing: `FxmeNetLoopback ~/.vst3/MechanOdd.vst3` (FxmeNet's
  `Tools/Loopback`), then a DAW with the client and the server installed with
  `make` in `~/src/FxmeNet`.

## Editor

- `fxme::TopBar`: logo, name, tagline, icon, global preset bar with its
  browser, gear (`GlobalPanel` in a callout: voices, portamento, "?"), info
  button, version, link. The logo or icon shows the `fxme::SplashOverlay`
  (also 1.5 s on the first opening per instance).
- Five tabs (Sources, Resonators, Matrix, Effects, Modulation); the output
  fader and `OutputMeter` sit over the right end of the tab row.
- Each component owns its `fxme::FxmeLookAndFeel`; `MechanOddTheme::applyAccent`
  tints a slot's controls and its look-and-feel's menus with the slot's
  colour (`Theme.h`). The editor's own look-and-feel is set on its output
  fader and the tooltip window only, never on the editor (applyAccent would
  re-tint it).
- Every hover text is in `Tooltips.h`; the tooltip window asks
  `AppSettings` before each tip. One `fxme::TextEntryFocusFixer` for the
  knobs' value entry and the preset browsers' name fields.

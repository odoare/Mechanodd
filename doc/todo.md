# MechanOdd: todo

The single list of what is left to do. Numbered, scoped items; when one is
done it moves to [done.md](done.md) with its number (and the numbers of the
older items it absorbed). Numbers are never reused.

This file replaces three earlier ones (2026-12-09): `transition.md` (the
FxmeJuceTools removal, entirely done since), the compliance audit
`doc/fxme-audit-2026-08-20.md` (its open findings are below, with their audit
ids R2, R4, R5, R6, H1, H2, H3) and the previous todo list.

## Roadmap

Each step is built and committed by the user before the next one starts.
Phase 1 brings the project to the current FX-Mechanics standards (the
`fxme-build-migration` and `FxMechanicsSuperSkill` skills); phase 2 is the
effects. Camshaft is the reference for the build and the top bar.

| Step | Item | What |
|---|---|---|
| 1 | 15 | Siblings and pins, JUCE 9 (done) |
| 2 | 16 | Version from the git tag, CHANGELOG, release workflow (done) |
| 3 | 24 | CLAP |
| 4 | 17 | The standard top bar, splash and icon |
| 5 | 18 | The improved look-and-feel, JUCE deprecations |
| 6 | 19 | The latest versions of the embedded FxmeFX effects |
| 7 | 20 | New FxmeFX effects in the slots |
| 8 | 21 | Docs and release |

Decisions still open: the CLAP ID (`com.fx-mechanics.MechanOdd` proposed, the
bundle ID stays `com.FXMechanics.MechanOdd`); the output slider in the top bar
or in the Global panel.

## Phase 1: FX-Mechanics standards

24. **Step 3: CLAP.**
    - `fxmetools_add_clap(MechanOdd ID com.fx-mechanics.MechanOdd FEATURES
      instrument synthesizer stereo)`. The CLAP ID is permanent once released.
    - `release.yml`: CLAP in the zips, the pkg, lipo and codesign.
    - Check: the CLAP loads in a host (Reaper or Bitwig); a
      `workflow_dispatch` run.

17. **Step 4: the standard top bar.** Order, left to right: FX-Mechanics logo,
    title, description, plugin icon, meter, presets, buttons, version, link.
    It absorbs three older items:
    - (1) **Splash.** `fxme::SplashOverlay` with the fx-mechanics.com link:
      3 s once per instance (`takeFirstSplash()` on the processor), and until
      clicked from the top bar's logo (`topBar.onLogoClicked`). Placeholder
      art until there is some.
    - (2) **Plugin icon** (`topBar.setDecoration`), a transparent PNG in
      `Source/Assets`; a placeholder until the artwork exists.
    - (8) **`GearButton`**: FxmeTools now has `fxme::GearButton`; drop the
      local copy in `GlobalPanel.h`.
    - The meter: an FxmeTools meter in place of `Source/OutputMeter.h` if one
      fits, else keep it (Camshaft keeps its own).

18. **Step 5: the improved look-and-feel** (`laf-controls-upgrade.md`
    checklist, then the audit's remaining retrofit findings).
    - (audit R2) **`FxmeLookAndFeel::setAccentColour()`**: only the editor's
      and `GlobalPanel`'s look-and-feels call it; 14 files own one. The six
      with combo boxes first (`SourceSlotComponent`,
      `WavetableOscSourceComponent`, `EffectsTabComponent`,
      `ResonatorSlotComponent`, `ModulationComponent`, plus any left after
      item 9), then the rest. Otherwise drop-down menus open in neutral grey.
      Consider one look-and-feel set at editor level instead of one per
      component.
    - (audit R4) The deprecated font constructor
      [EffectsTabComponent.cpp:40](../Source/Effects/EffectsTabComponent.cpp#L40):
      `juce::Font (12.0f, juce::Font::bold)` becomes
      `juce::Font (juce::FontOptions (12.0f).withStyle ("Bold"))`. The bare
      `g.setFont (12.0f)` calls are a different, non-deprecated overload.
    - (audit R5) Hand-attached toggles to `fxme::FxmeButton`: `prePostButton`
      ([EffectsTabComponent.h:53](../Source/Effects/EffectsTabComponent.h#L53)),
      `globalButton`
      ([ResonatorSlotComponent.h:46](../Source/Resonators/ResonatorSlotComponent.h#L46)),
      `syncButton`
      ([ModulationComponent.h:62](../Source/Modulation/ModulationComponent.h#L62)).
    - (audit R6) In each modulation row, `rate` is ignored when sync is on and
      `syncRateBox` when it is off: `setEnabled()` on both, polled from a
      ~10 Hz timer (so host automation of sync is seen), not from `onClick`.
    - The JUCE 8/9 deprecation sweep: the compiler's warnings from the
      step 1 build list them all.

## Phase 2: effects

19. **Step 6: the latest versions of the nine slot effects** (StereoDelay,
    Tube, Equalizer, Oct, Compressor, Limiter, Transient, Cab, ConvolReverb).
    - First (audit H1) **a version attribute on the plugin state**:
      `getStateInformation` writes none, `setStateInformation` reads none.
      Any state saved before it exists can only be guessed at, and this step
      is the first that may need a conversion on load.
    - Adopt what is new in FxmeFX: compact panels, the shared theme, Limiter
      true peak, per-band M/S in the Equalizer, Tube oversampling.
    - List the parameter IDs that changed: sessions, host automation, the 18
      factory presets and the module presets depend on them.
    - Latency: Tube's oversampling and the Limiter's True Peak mode (both
      already reachable since step 1, off by default) delay the chain by a
      few samples that the processor does not report (`Tube::
      getLatencySamples()`, the limiter's 6 samples). Report the sum through
      `setLatencySamples`, or accept it and say so (CHANGELOG "Known
      issues" for now).
    - Cab's external IR (Load... per side, new in FxmeFX) is reachable from
      the panel: check that it is stored in MechanOdd's sessions and
      presets like in FxmeFX's own plugin.
    - Decide what the Compressor's sidechain means in a synth's effect chain
      (hidden, or fed from somewhere).
    - (7) Listen to the effects' factory presets in MechanOdd's context.

20. **Step 7: new effects in the slots**, a few per commit, always appended at
    the end of `EffectFactory::typeChoices()`: the slot type parameter stores
    an index, so existing sessions keep their effects, and new types have
    their own parameter IDs.
    - First batch, the ones a synth wants most: Chorus, Flanger, Phaser,
      Reverb (algorithmic), Crusher, Tape.
    - Later, if wanted: Freeze (interesting on resonator tails), Gate,
      DeEsser. NeuralAmp is its own decision (models in the binary,
      `FxmeNeural.cmake`).
    - (13) **The algorithmic reverb** now exists in FxmeFX
      (`Source/Reverb`, class `ReverbEffect` on `fxme::Reverb`): it costs
      nothing to create, unlike the convolution reverb, which is what makes
      MechanOdd slow to load (each slot in use decodes a 5 s, 96 kHz IR,
      builds a convolution engine and starts a polling thread). Give the two
      distinct names in the type list. Keep the convolution reverb: removing
      it would load old sessions with an empty or wrong slot and lose their
      automation. If it is ever retired, keep its entry (renamed "Reverb
      (legacy)") and convert on load, which needs the version attribute of
      item 19.

21. **Step 8: docs and release.**
    - (5) `doc/architecture.md`: signal flow, classes, parameters, threading,
      state.
    - README: CLAP, the installation section, the new effects.
    - CHANGELOG, then the tag.

## Presets

6. **ConvolReverb external IR in module presets.** FxmeFX's own plugin saves
   the external IR path in the preset's `<Extra>`
   (`onWriteExtra` / `onReadExtra`); MechanOdd's targets do not, so a reverb
   preset saved here holds only the built-in IR index. Needs the audio-thread
   `ConvolReverb` of each slot reachable from the processor (`EffectSlot`
   keeps it private). The IR should travel as `fxme::EmbeddedAudio`, not as a
   path. Look at it during step 6. Low priority.

## Code

10. **Tooltips for the meters.** The resonator slots' and the matrix's meters
    are FxmeFX's `VuMeterComponent` (`Source/VuMeter` in FxmeFX), not a
    tooltip client, so they have no tip (the top bar's meter has one). Either
    a tooltip-client wrapper here or `SettableTooltipClient` on the FxmeFX
    class. Low priority.
11. **Tooltips in the FxmeFX effect panels** are partial (one to five per
    effect). They come from FxmeFX, so the fix belongs there, for every host
    at once. Check what step 6 brings first. Low priority.
22. (audit H2) **`Source/Resonators/Biquad.h` duplicates `fxme::Biquad`**
    (FxmeTools `core/`, `fxme::BiquadCoeffs::bandpass` +
    `fxme::Biquad::processSample`). One user, `ModalResonator.h`. Safe, but
    check the sound: the modal bank is sensitive to coefficient details.
23. (audit H3, decision) **Promote the resonator and matrix DSP to FxmeTools
    `core/`.** `PlateResonator.h` names no `juce::` type; `WaveguideResonator.h`,
    `ModalResonator.h` and `FeedbackMatrix.h` are close. Only worth it if
    another plugin will reuse them; it is design work on a shared library,
    not a cleanup.

## Resonators

12. **IR resonator: a resonator from an impulse response file** (a body, a
    bell, a room, any recorded object). New feature; touches `Source/
    Resonators/` only, unless the IR analysis below goes to FxmeTools
    `core/`.

    Pitching an IR means time-scaling it: played at ratio r = target /
    base frequency, every mode moves by r and every decay time by 1 / r (a
    smaller or larger copy of the same object). Base Hz is the pitch the
    recorded IR is taken to have (set by the user; detecting it is
    unreliable for inharmonic bodies). Both requested modes are possible,
    at very different costs:

    - **Global, fixed pitch, with a pitch control.** One convolver
      (`fxme::FirFilter`, WDL, zero latency: needed, since any latency adds
      to the loop delay in the matrix). The pitch control resamples the IR
      off the audio thread and swaps it in. `FirFilter` as it is does that
      on the message thread and, while a load is in flight, passes blocks
      through unconvolved: here that would leak the raw excitation into the
      matrix for a few blocks. So two convolvers and a short crossfade (or
      a muted gap) around each swap. A pitch change is then a jump, not a
      glide: a setting, not something to modulate. Cheap and faithful (the
      whole IR, noise and diffuse tail included). The natural first step.
    - **Per voice, following the note.** Each voice needs the IR at its
      own ratio and its own convolver: 8 convolutions, and an IR per note.
      Resampling and re-partitioning an IR at note-on is too heavy for the
      audio thread, so the IRs would be prepared in advance (one per
      semitone over the playable range, a few MB), and continuous pitch
      (Fine, portamento, pitch modulation) would not follow. Workable
      for short IRs, awkward otherwise.
    - **Per voice, the better route: fit modes to the IR.** At load, off the
      audio thread, extract the IR's strongest modes (frequency, decay,
      amplitude; peak picking on the spectrum refined per peak, or a
      subspace method such as ESPRIT / matrix pencil) and drive the
      existing modal engine (`ModalResonator`'s biquad bank, up to 128
      modes) with them, frequencies scaled by the note. Continuous pitch,
      the same cost as a plate, and it gets the On / Off resonance pair
      and the note release for free (the measured decays become the On
      values, scaled). It loses what modes do not capture (noise, the
      diffuse part of a long tail), which matters little for objects and
      a lot for rooms. The analysis is JUCE-free and reusable (FxmeTools
      `core/`).

    Proposal: one resonator type, "IR", with a Mode switch: Convolution
    (global only, exact) and Modal (global or per voice, follows the note).
    The IR file travels with sessions and presets through
    `fxme::EmbeddedAudio`, never as a bare path.

## Not visible from the code

- R1 (the text-entry focus fixer, done 2026-10-05) was never tried in a host:
  right-click a knob, type a value, press Enter, in Reaper at least.
- Anything only a running plugin shows: voice stealing, CPU under load,
  denormal stalls on long resonator tails.

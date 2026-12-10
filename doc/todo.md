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
| 3 | 24 | CLAP (done) |
| 4 | 17 | The standard top bar, splash and icon (done) |
| 5 | 18 | The improved look-and-feel, JUCE deprecations (done) |
| 6 | 19 | The latest versions of the embedded FxmeFX effects (done) |
| 7 | 20 | New FxmeFX effects in the slots (first batch done) |
| 8 | 21 | Docs and release (done; 0.4.0) |

## Phase 1: FX-Mechanics standards

Done (items 15, 16, 24, 17, 18; see [done.md](done.md)).

## Phase 2: effects

20. **Step 7, second batch (optional): more effects in the slots.** The
    first batch is done (see done.md). Always appended at the end of
    `EffectFactory::types()`. New types need nothing for the modulation
    targets (`addedInVersion` takes every type from Chorus on). But a float
    parameter FxmeFX adds to one of the first nine effects, on a later pin
    bump, must be listed in `addedInVersion` under a new state version, or
    0.3.1-era states would read their targets one place off (comment on
    `stateVersion` in `PluginProcessor.cpp`).
    - Freeze (interesting on resonator tails), Gate, DeEsser.
    - NeuralAmp is its own decision (models in the binary,
      `FxmeNeural.cmake`).

## Docs

25. **New screenshots** for the README (`doc/sources.png`, `resonators.png`,
    `matrix.png`, `effects.png`, `modulators.png`): they show the bottom bar
    and the old effect panels, from before 0.4.0. Needs the plugin running.

## Presets

7. **Listen to the effect factory presets** in MechanOdd's context (three
   per effect, drafted for FxmeFX's plugins): whether they suit a synth's
   send and master chains. Low priority.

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

27. **FxmeFX, not here: its Conv Reverb plugin does not report an external
    IR under FxmeNet** (`Source/ConvolReverb/PluginProcessor.cpp` registers
    nothing and never calls `notifyStateChanged()`; its Cab plugin does,
    through `CabComponent::onExternalLoaded`). A file loaded in the DAW's
    copy never reaches the server there. MechanOdd covers it itself (item 26,
    `EmbeddedAudioWatcher`). Low priority, FxmeFX's own todo.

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

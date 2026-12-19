# MechanOdd: done

Implemented items, newest first. Items that came from [todo.md](todo.md) keep
their number there.

## GUI size (2026-12-18; not built or tried yet)

A "GUI size" choice in the gear's panel, 50 to 200 %: the whole window and
everything in it, saved machine-wide in the plugin's settings file (`guiScale`)
and applied at once to every open window. The editor derives from
`fxme::ScalableEditor` (FxmeTools, `components/ScalableEditor.h`), which draws it
through a scale transform combined with the host's own scale; the layout code is
unchanged. The selector is `fxme::GuiScaleCombo`.

## The splash art, 0.4.1 (2026-12-11)

`Source/Assets/splash.jpg` (1344 x 756, the user's) replaces the blank
placeholder `splash.png` (item 17); the editor loads `splash_jpg`. Shown
1.5 s on the first opening per instance instead of 3 s.

## 26. FxmeNet support (2026-12-10)

For 0.4.0, at the user's request, after the roadmap (FxMechanicsSuperSkill's
`fxmenet-aware.md`; Camshaft's `aced17d` as the model, much smaller here).

- `fxme::net::NetBridge net` as the processor's last member,
  `getVST3ClientExtensions()`.
- Editor survey: outside the APVTS it reads the output meter's atomics, the
  column levels, and the effect panels' own displays (bound to the
  processor's effects); it triggers nothing, so there are no events.
- Telemetry (`registerTelemetry`): `outLevel0/1`, `outHold0/1`, `column0..8`
  as `addValue`; each effect's own registrations in every slot through
  `EffectTypeInfo::registerTelemetry` (Delay read-outs, EQ taps, Comp /
  Limit gr, Transient gain, Chorus / Flanger / Phaser phase, Crusher taps,
  Tape meters and taps; Tube, Oct, Cab and the two reverbs show nothing of
  the kind).
- State: `EmbeddedAudioWatcher` reports, in a mirror, any change to the
  embedded IRs (one mechanism for the Cab and Conv Reverb panels, global
  presets and reverb module presets: FxmeFX's own Conv Reverb plugin does not
  report its IR, a gap there), silenced during `setStateInformation`. A
  global preset load in a mirror is reported (`onAfterLoad`).
- README "Under FxmeNet", CHANGELOG (0.4.0, Added), architecture.md.

Checked: configure. Not yet: a build, `FxmeNetLoopback`, a DAW with
FxmeNet.

## 21 (5). Docs and release 0.4.0 (2026-12-10)

Step 8, the last of the roadmap.

- (5) `doc/architecture.md`: dependencies and build, code layout, the
  registries and parameter IDs (append only, names never renamed, labels),
  the per-voice and global tiers, modulation (global atomics, per-voice
  shadows, the target list), threads (audio, message, `EffectLoader`), state
  and presets (state version, `ModTargets`, module presets, embedded audio),
  editor. Linked from the README's Building section and from the changelog.
- README: the effect table (15 effects, the shown names, the new options),
  the concept list.
- CHANGELOG: `[Unreleased]` is now `[0.4.0] - 2026-12-10`, with an empty
  `[Unreleased]` above it and the comparison links; "Reverb" where the
  convolution reverb is meant became "Conv Reverb". The notes script
  extracts the section.
- Not done: new screenshots (todo 25).

Next: the tag, `v0.4.0`, once this is committed and pushed.

## 20 (13), first batch. Six new effects in the slots (2026-12-10)

Step 7 of the roadmap.

- **Chorus, Flanger, Phaser, Algo Reverb (FxmeFX's `ReverbEffect`), Crusher,
  Tape**, appended to `EffectFactory::types()` (slot type indices 10 to 15),
  with their module presets (`fxmefx_add_module_presets`) and panel sizes from
  FxmeFX's editors. The registry now says APPEND ONLY, and why.
- **Names and labels.** The name is in the parameter IDs, so the new reverb is
  "AlgoReverb" (the convolution reverb's IDs say "Reverb"). A new optional
  `EffectTypeInfo::label` is what the type box and the host show: "Conv
  Reverb" and "Algo Reverb". The type is stored as an index, so relabelling
  breaks nothing. The modulation tab looked the active effect up by its
  shown name; it now goes through the factory index (as for resonators).
- **`PrepareArgs`** (from Camshaft): each entry states its `prepare()`
  arguments. The overload guess passed (rate, channels, block) in that order:
  StereoDelay got the channel count as its block size (unused, harmless),
  and the six new effects, `prepare (rate, block, channels)`, would have had
  the two swapped.
- **Host tempo to the effects**: `Effect::setTransport`, forwarded by the
  chains to each slot's active effect every block; the adapter calls the
  effect's `setTransport` (Chorus, Flanger, Phaser) or `setBPM` (StereoDelay).
  Fixes the Delay's synced times, which always ran at 120 BPM here.
- **Modulation targets by ID** (state version 2). A target was only an index
  into "every float parameter in layout order", and effect parameters sit in
  the middle of that list: step 1 had already moved every target after the
  first bus slot's Compressor (FxmeFX's four new float parameters per slot),
  and these six types would have moved them again. Now:
  - `writeModTargetIds` saves each target's parameter ID in a `ModTargets`
    child, in sessions (`getStateInformation`) and global presets
    (`PresetManager::onBeforeSave`);
  - `restoreModTargets` sets the indices again from those IDs, or, for an
    older state, reads its indices against its version's list (the current
    one without the parameters added since: `addedInVersion`); on session
    restore and after a preset load (`onAfterLoad`), so the 12 factory
    presets that use modulation (version 0) are converted too.
  - Checked before writing it: since 0.3.1, MechanOdd's own parameters and
    the effect order are unchanged, and FxmeFX added only StereoDelay's mode
    choices (not floats) before the old pin, then the four floats of step 1.
  - Not covered: development states saved between the step 1 and step 6
    commits (2026-12-09/10) carry no version, are read as 0.3.1's, and their
    targets past the first bus Compressor may land wrong.
- (13) Both reverbs stay; the convolution one keeps its entry and IDs.

Checked: configure. Not yet: a build, a host (an old session and the factory
presets with modulation: targets unchanged; each new effect; Delay synced to
a host tempo other than 120).

## 19 (6). The latest versions of the slot effects (2026-12-10)

Step 6 of the roadmap. The effects themselves came with step 1 (FxmeFX 0.4.2
to 0.6.1); this step checks and finishes what that implies for MechanOdd.

- **Sessions are safe.** Between the two FxmeFX pins the nine effects'
  parameters were only added (Del PingPong, Tube Oversampling, EQ band
  `_Mode`, Comp ExtSc / ScHighPass / ScLowPass, Lim TruePeak, Rev
  FilterLive / LowCut / HighCut), none renamed or removed, and no range or
  default changed (the logarithmic frequency knobs are a display setting of
  the panels). A missing parameter keeps its default, which is the old
  behaviour for every one of them. Compared with a script over
  `addParameters` at both commits.
- (audit H1) **State version.** `stateVersion` (1) is a property of the APVTS
  state's root: stamped at construction, on save, and after a restore, so
  sessions and global presets carry it. A state without it is 0; nothing
  needs converting yet (comment in `setStateInformation` says when to).
- **Panel sizes** from FxmeFX's own editors (`kPreferredWidth` /
  `kPreferredHeight` less its top bar): Delay 600 x 340, Tube 500 x 350,
  Limiter 600 x 220, Transient 480 x 220, Reverb 530 x 460.
- (6) **Reverb external IR in its module presets**, as in FxmeFX's own
  plugin: its path in the preset's `<Extra>`. A new optional
  `EffectTypeInfo::bindPresetExtras` hook, set for ConvolReverb, binds each
  slot's reverb instance to its preset target (`createEffectPresets`).
- **Cab's external IR** (new in FxmeFX) needed nothing: Cab embeds it in the
  APVTS state itself (`fxme::EmbeddedAudio`, slot-prefixed), so sessions and
  global presets carry it. Its module presets do not, as in FxmeFX.
- **Decided, nothing to do:**
  - Compressor side-chain: not offered. `addParameters` and the component
    are called without it (the defaults), so there is no Ext SC switch;
    the detector filters (SC HP / LP) work on the input as usual.
  - Compact panels: not used; the Effects tab shows one effect at full size.
  - Latency of Tube's oversampling and the Limiter's True Peak mode (a few
    samples, both off by default): not reported. Inside the send chain it
    is part of the feedback loop, where reporting means nothing, and an
    instrument whose latency changes with a switch makes hosts re-sync.
    Left in the CHANGELOG's "Known issues".
- The changelog's "Tube has no factory presets" was stale: each of the nine
  effects has three.

Checked: configure. Not yet: a build, a host (an old session with effects,
a Reverb module preset with an external IR saved and reloaded).

## 18. The improved look-and-feel (2026-12-10)

Step 5 of the standards roadmap (the FxMechanicsSuperSkill's
`laf-controls-upgrade.md` checklist, and the 2026-08-20 audit's retrofit
items).

- **Output fader and meter on the tab row.** At the user's request they are
  visible on every tab again: editor children over the right end of the tab
  row (which the five tab buttons leave empty), not in the Effects tab as in
  item 17, nor in the top bar. Tips back in `tips::bar`.
- (audit R2) **Menus tinted.** `MechanOddTheme::applyAccent` also gives its
  accent to every `FxmeLookAndFeel` it finds in the subtree, so each source
  and resonator slot's menus take its colour, the modulation tab's steel. The
  Effects tab has two look-and-feels (send amber, master steel), the matrix
  and the global panel set theirs. The editor keeps its look-and-feel on its
  own controls and on the tooltip window rather than on itself: one shared
  instance would be re-tinted by every `applyAccent`.
- **Tooltips** drawn by `FxmeLookAndFeel` (dark panel, accent hairline):
  `tooltipWindow.setLookAndFeel`.
- (audit R6) **Greyed-out controls**: in each modulation row, Rate when Sync
  is on, the note-length box when it is off (a 10 Hz timer on the Sync
  parameters, so automation is seen); a resonator's Base Hz and its label
  when Global is off (the slot's existing timer).
- (audit R4) The last deprecated `juce::Font (float, int)`
  (`EffectsTabComponent`). A grep finds no other `juce::Font`,
  `Label::setFont (float)` or `createWriterFor`; the compiler's warnings
  would show anything else.
- (audit R5) **Not done, on purpose**: `fxme::FxmeButton` around the three
  hand-attached toggles. It wraps the same `ToggleButton`, drawn the same,
  so nothing changes for the user, while their tooltips would have to move
  to the inner button and the modulation rows be restructured.
- Combo boxes: all have their component's look-and-feel already (checked
  in the audit; the Effects tab's now one of two).
- Knob style left classic. `FxmeLookAndFeel::KnobStyle::flat` (Camshaft's,
  FxmeFX's compact panels) is one line per look-and-feel if wanted.

Checked: configure. Not yet: a build, a host.

## 17 (1, 2, 8). The standard top bar, splash and icon (2026-12-10)

Step 4 of the standards roadmap.

- **Top bar**, as the FX-Mechanics standard: logo, name, tagline, the
  plugin's icon (`setDecoration`), the preset bar with its browser, the gear,
  the info button, the version (from the tag, item 16) and the link. The
  output fader and meter left it, at the user's request.
- **Output section in the Effects tab**, under the master chain (the signal
  order): the `outputVolume` fader and `OutputMeter`, their tooltips moved
  from `tips::bar` to `tips::effects`. Nothing changes in the processor.
- (1) **Splash**: `fxme::SplashOverlay` with the fx-mechanics.com link,
  3 s once per instance (`takeFirstSplash()` on the processor), and until
  clicked from the top bar's logo or icon. `Source/Assets/splash.png` is a
  dark blank placeholder (1024 x 560) until there is art.
- (2) **Icon**: `Source/Assets/icon.png`, a transparent 256 x 256
  placeholder; replace the file to show the artwork (it is centred and
  scaled to the bar's height).
- (8) **`fxme::GearButton`** in place of the local copy (removed from
  `GlobalPanel.h/.cpp`).
- The editor's own look-and-feel (it only served the output fader) is gone;
  `assetImage()` replaces `logoImage()`. Help text and README updated.

Checked: configure. Not yet: a build, a host.

## 24. CLAP (2026-12-10)

Step 3 of the standards roadmap. clap-juce-extensions pinned at `7adee3a`
(JUCE 9 support; its last tag predates it) in `cmake/Dependencies.cmake`,
`fxmetools_add_clap(MechanOdd ID com.fx-mechanics.MechanOdd FEATURES
instrument synthesizer stereo)`: a `MechanOdd_CLAP` target, also built by
`MechanOdd_All`, copied to `~/.clap` after the build like the VST3. The CLAP
ID is permanent. `release.yml` puts the CLAP in every zip, the pkg, the
universal-binary check and the codesign (Camshaft's workflow, which it now
matches but for the names). README: formats and installation.

Checked: configure (the target exists). Not yet: a build, a host.

## 16. Version from the git tag, CHANGELOG, release workflow (2026-12-09)

Step 2 of the standards roadmap, copied from Camshaft.

- `cmake/Version.cmake`, before `project()`: the version is the latest
  `vX.Y.Z` tag reachable from HEAD (`git describe`), `MECHANODD_VERSION_NUMBER`
  for `project()` and the hosts, `MECHANODD_VERSION_DISPLAY` for the window
  (`0.3.1-9-gccf2644` between tags). `-DMECHANODD_VERSION=X.Y.Z` overrides
  it. This fixes the hosts seeing 0.1.0 (the number in `project()` had never
  been bumped). Until the next tag they see 0.3.1.
- `cmake/MechanOddVersion.h.in`, generated into `build/generated/`; the top
  bar shows `MECHANODD_VERSION_DISPLAY`. `build/version.txt` for the workflow.
- `CHANGELOG.md` (Keep a Changelog): `[Unreleased]` from
  `git log v0.3.1..HEAD`, this file and FxmeFX's changelog from 0.4.2 to
  0.6.1; the earlier releases point to their GitHub release.
- `.github/changelog-notes.sh` and `release.yml` as Camshaft's: a
  `changelog` job first, pins (`-DFXME_USE_SIBLINGS=OFF`), no submodule nor
  JUCE checkout, `fetch-depth: 0`, libxi-dev / libegl-dev, the version
  checked against the tag, every version read from `build/version.txt`,
  release notes from the changelog, `macos-15`. No CLAP yet (item 24). The
  macOS installer keeps its identifier `com.FXMechanics.MechanOdd`.

Checked: configure, the notes script on a copy of the changelog (and its
failure on a missing version), the workflow parses. Not yet: a build, a
`workflow_dispatch` run.

## 15. Siblings and pins, JUCE 9 (2026-12-09)

Step 1 of the standards roadmap. The `lib/FxmeFX` submodule (and its nested
FxmeTools) is gone: `cmake/FxmeDeps.cmake` (verbatim from FxmeFX) and
`cmake/Dependencies.cmake` resolve JUCE, FxmeTools and FxmeFX to sibling
clones or to the pins (JUCE 9.0.4, FxmeTools `3fc3820`, FxmeFX `91bd8c1`,
that is FxmeFX 0.4.2 to 0.6.1). `/lib/` is ignored. No source change was
needed: every new FxmeFX constructor and `addParameters` argument is
defaulted, the IRs are unchanged, and the effect preset format is still 1.
Built and tested by the user.

## 9. Unused `EffectChainComponent` / `EffectSlotComponent` removed (2026-12-09)

Done with item 15, so they did not have to be ported.

## Effect panels show what plays: bound to the processor's effects (2026-10-05)

Picking another IR in a Cab or Reverb panel did not update its drawing (nor
Length, Shape or Offset the reverb's curve). Each panel was bound to a
GUI-side copy of its effect, never prepared, so the copy's loader thread
(started by `prepare`) never ran: the copy never loaded the IR the combo
box selected, and the panel draws from it. The sound was right, since the
processor's own instance does load it. In FxmeFX's plugins the editor binds
to the processor's instance, which is why they work. This dates from FxmeFX
moving IR loading to a background thread, not from today's changes.

Now the effects tab binds each panel to the processor's instance of that
effect in that slot (`EffectChain::getSlot`, `EffectSlot::getEffect`,
`getBusChain` / `getMasterChain` on the processor), as FxmeFX's editors do;
the effects are written for it. Also fixes anything else a panel shows from
its effect (meters, gain reduction: a copy never processed audio), and
showing a Cab or Reverb panel no longer loads an IR of its own.

The effects' parameter connections (`EffectChain::assignParameters`) moved
from `prepareToPlay` to the processor's constructor, so a panel opened
before the host prepares the plugin is bound to a connected effect (a
reverb embedding an external IR needs its link to the state). Every
effect's `assignParameters` only looks up parameters (and, for the reverb,
registers a state listener), so it does not depend on `prepare`.

Checked: no build run yet.

FxmeFX also bumped to 0.4.2 (`Source/Common/Version.h`). It said 0.4.0: the
v0.4.1 tag was made without bumping it, so 0.4.1 builds show 0.4.0.

## 14. FxmeFX: Cab and ConvolReverb IRs at the session rate (2026-10-05)

A bug in FxmeFX, found while making the IR loading lazy. Cab and
ConvolReverb resample an IR to their current rate when they load it, and
start at 44.1 kHz; every host gives them their IR list (which loads the
selected IR) before the first `prepare`, and `prepare` rebuilt the engine
from that buffer without reloading it. So in any session not at 44.1 kHz,
the IR selected at startup played at the wrong speed: at 48 kHz about 9 %
fast, 1.5 semitones high and 8 % shorter. An IR picked later was right
(the loader thread loads at the current rate), until the next rate change.

Fixed in the FxmeFX submodule (`Source/Cab/Cab.cpp`,
`Source/ConvolReverb/ConvolReverb.{h,cpp}`): `prepare` reloads the current
IRs from their source when the rate changed (`ConvolReverb::reloadCurrentIR`,
now also used by the normalisation switch; Cab reloads its two slots),
then rebuilds as before. The rate is now written under the loader lock, as
the loader thread reads it. External reverb IRs reload too (from the
embedded audio).

Affects every FxmeFX plugin built on these two effects (FxmeCab,
FxmeConvolReverb, MechanOdd, FxmeSampler): existing sessions at 48 kHz and
above will sound different, now as intended. `fxme::FirFilter` (FxmeTools)
was checked and does not have the problem: it keeps the IR at its source
rate and resamples on every rebuild.

Checked: no build run yet.

## Faster loading: IRs loaded only by slots that use them (2026-10-05)

The second half of the load-time work: every slot still held a Cab and a
ConvolReverb that loaded an IR (and, once prepared, ran a polling thread)
whether the slot used them or not.

- `DeferredIRAdapter` (in `EffectFactory.cpp`), the base of the Cab and
  ConvolReverb adapters: nothing is loaded at construction; `prepare` only
  records the rate and block size; `ensureLoaded()` (a new `Effect` hook,
  never on the audio thread) gives the effect its IR list, which loads the
  IR, and then prepares it. Until then `process` outputs silence. Once
  loaded, an effect stays loaded.
- The processor's `EffectLoader` thread polls the slot types every 20 ms
  and calls `ensureLoaded()` on the effect each slot is set to
  (`EffectChain::loadActiveEffects`), so a slot switched to Reverb by the
  GUI, automation, a preset or a session loads within a moment, with a
  short silence on that slot. `prepareToPlay` pauses the thread, does the
  same synchronously (a restored session plays its reverb from the first
  block), and restarts it. The destructor stops it first.
- The effects tab's GUI-side instance calls `ensureLoaded()` before its
  panel is made (the panel reads the IR list).
- The order inside `ensureLoaded()` (list, then prepare) is the one used
  before; the other way round the effects' polling thread would mark the
  IR parameter handled while the list is still empty. In a session not at
  44.1 kHz the IR is therefore loaded twice when a slot first uses it (at
  the effects' 44.1 kHz default, then again at the session rate by
  `prepare`, since the fix of todo 14).

Remaining load cost: whatever Cab or Reverb slots are in use. A host that
renders offline right after setting the state, without a `prepareToPlay`
in between, could get a short silence at the start of such a slot.

Checked: no build run yet.

## Faster loading: no throwaway effects, effect panels made on demand (2026-10-05)

Load time was dominated by the convolution reverb: every instance decodes a
5 s, 96 kHz stereo IR, builds a convolution engine and starts a polling
thread as soon as it is created, and they were created far more often than
used.

- **No probe instances for the parameter layout.** `EffectSlot::addParameters`
  made an instance of every effect in every slot just to ask for its
  parameters (8 reverbs and 8 cabs, thrown away). `EffectTypeInfo` now has
  a static `addParameters`; the Cab and ConvolReverb adapters keep their IR
  tables as class members so they know the IR count without an instance.
  `Effect::addParametersToLayout` is gone. The parameter layout is the
  same as before (same IDs, same IR counts: 19 and 6).
- **Effect panels made when shown.** The Effects tab made a GUI-side effect
  and its panel for every effect in every slot (72, 8 of them reverbs) each
  time the editor opened. Now only the shown one exists; it is made when
  shown and dropped when another is. (Later the same day the panels were
  bound to the processor's instances instead of GUI-side copies: see
  above.)

Left as is: the 8 processor-side reverbs, one per slot whether used or not
(see todo 13 for the options).

Checked: no build run yet.

## 3, 4. Tooltips, "?" switch, info button (2026-10-05)

- `Source/Tooltips.h`: every hover-help string, one sub-namespace per pane
  (`mechanodd::tips::bar`, `global`, `source`, `resonator`, `matrix`,
  `effects`, `modulation`). No `setTooltip ("...")` literal anywhere else.
  Covered: the top bar (output, meter, gear), the gear's callout, every
  source and resonator control, every matrix knob (by column kind: source,
  resonator, Fx), the effects tab's selectors, show buttons, post master and
  send level, and every modulation row control.
- `Source/AppSettings.h`: `getUiTooltips` / `setUiTooltips`, saved in
  `FX-Mechanics/MechanOdd.settings` (Linux: `~/.config/FX-Mechanics`, not
  `~`).
- The editor's `TooltipWindow` asks the setting before each tip, so the
  switch covers the callouts too. The "?" (`fxme::AccentToggle`) is in the
  gear's callout, now with a "Global" title row (150 px high instead of
  120).
- `fxme::InfoButton` at the right end of the top bar, with an overview of
  the plugin (in `PluginEditor.cpp`).
- `OutputMeter` is a tooltip client; its bars let the mouse through.
- This settles the audit's R3: tips now appear everywhere, on by default.

Not covered: the small meters in the resonator slots and the matrix (todo
10), and the FxmeFX effect panels beyond their own tips (todo 11).

Checked: no build run yet.

## FX-Mechanics shell: top bar, preset folders, effect module presets (2026-10-05)

Brings the plugin to the FX-Mechanics shell (the FxMechanicsSuperSkill's
`plugin-shell.md`), first part.

**Top bar.** `fxme::TopBar` (logo, name, tagline, version and the
fx-mechanics.com link) replaces the bottom bar. Its right side carries, left
to right: the output level as a horizontal `FxmeSlider` (dB), the stereo
output meter (`OutputMeter.h`, the same two `HorizontalVuMeter`s as before,
stacked), the global preset bar with its "..." browser
(`setBrowserButtonVisible`), and a gear (`GlobalPanel.h`, after Dede's) that
opens Voices and Portamento in a callout. The preset strip that sat on the
tab row has moved to the top bar, and the Presets tab is gone (the browser
replaces it). The old L / S
buttons (raw XML through a file chooser) are gone: the browser covers loading
and saving. The default window is 654 px high instead of 700, so the tabs
keep their size.

**Global presets folder.** User presets move to
`FX-Mechanics/MechanOdd/Presets` (`getVendorPresetDirectory`). The old
`MechanOdd/Presets` is imported once on first run (`importLegacyUserPresets`:
copies, leaves a marker, the old folder stays as it was).

**Effect module presets (local presets).** Each of the nine FxmeFX effects a
slot can hold has its module presets, the same as FxmeFX's own effect plugins
(`Modules/<Effect>/Presets`, shared with them and with every other host):

- One `fxme::ModulePresetLibrary` per effect type, shared by all slots, and
  one `fxme::ModulePresetTarget` per effect per slot (2 chains x 4 slots x 9
  effects = 72), owned by the processor (`getEffectPresets (perTypePrefix)`).
  Scope `<chain>_fx<n>_<Type>_<Tag>_`; module names and tags are in
  `EffectFactory` (`moduleName`, `paramTag`).
- The Effects tab shows a preset bar with its browser above the shown
  effect's panel, for that effect in that slot.
- Factory presets come from FxmeFX (`fxmefx_add_module_presets` in
  CMakeLists.txt). Tube has none yet.

**Fixed on the way.** The reverb adapter did not pass the mid / side list to
`ConvolReverb::setImpulseList`, so Council Chamber and both Forest IRs were
convolved as left / right (loud, lopsided to the left). They are now decoded
like in FxmeFX's own plugin. This changes the sound of existing sessions and
presets that use those three IRs.

**Also.** `EDITOR_WANTS_KEYBOARD_FOCUS` is on and the editor owns a
`fxme::TextEntryFocusFixer` (audit R1), for the browsers' name fields and the
knobs' right-click value entry.

**Checked.** CMake configure only; not compiled or run yet.

**Changes for existing sessions.** Parameters and state are unchanged, so
sessions load as before (apart from the reverb fix above). Sessions now also
store each effect slot's current module preset name.

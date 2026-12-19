# Changelog

All notable changes to MechanOdd. The format follows
[Keep a Changelog](https://keepachangelog.com/en/1.1.0/), and versions follow
[Semantic Versioning](https://semver.org/).

To release: rename `[Unreleased]` to `[X.Y.Z] - YYYY-MM-DD`, start a new empty
`[Unreleased]` above it, commit, then tag `vX.Y.Z`. The version comes from the
tag alone (`cmake/Version.cmake`). The release workflow publishes that section
as the release notes, and stops before building if the tag has no section
here (`.github/changelog-notes.sh`).

## [Unreleased]

## [0.4.2] - 2026-12-19

### Added

- **GUI size.** In the gear's settings, 50 to 200 % in steps of 10: the
  whole window and everything in it. Saved for every instance; open windows
  follow at once.
- **Makefile** (Linux). `make` builds the plugins in Release; `make install`
  also copies them in: VST3 to `~/.vst3`, CLAP to `~/.clap`, the standalone
  app to `~/bin`. `make uninstall` removes them.

## [0.4.1] - 2026-12-11

### Fixed

- The Linux build (the plugin and the standalone) is made on Ubuntu 24.04
  again: built on GitHub's newest Ubuntu, it asked for glibc 2.43 and did
  not load on older systems. It now runs with glibc 2.39 or later
  (Ubuntu 24.04, Debian 13 and later).

## [0.4.0] - 2026-12-11

### Added

- 3 new factory presets

- **FxmeNet support.** Under [FxmeNet](https://github.com/odoare/FxmeNet),
  MechanOdd plays on the server while its editor stays in the DAW and works
  as usual: the output meter, the matrix's and resonators' meters and the
  effects' own displays (gain reduction, analysers, delay read-outs, LFO
  phases, tape) show what the server plays; parameters, presets and the IRs
  loaded into a Cab or Conv Reverb slot reach the server.

- **Six new effects** for the slots, from FxmeFX: Chorus, Flanger, Phaser, an
  algorithmic reverb (Algo Reverb, light to load, unlike the convolution
  reverb), Crusher (bit depth and sample-rate reduction) and Tape
  saturation, each with its factory presets.
- **CLAP format**, beside VST3, AU and the standalone, in every package and
  in the macOS installer.
- **A top bar** in place of the bottom bar: the FX-Mechanics logo, the name,
  the preset bar, a gear (Voices and Portamento), an info button with an
  overview of the plugin, the version and a link to fx-mechanics.com. The
  window is 654 pixels high instead of 700, and the tabs keep their size.
- **An about box**: shown for 3 s when the plugin window first opens, and
  from the top bar's logo, with a link to fx-mechanics.com.
- **The output level and meter** are at the right end of the tab row,
  visible on every tab.
- **A preset browser** ("..." in the preset bar) to load, save, rename and
  delete presets. It replaces the Presets tab and the L / S buttons.
- **Presets for each effect.** Each effect in a slot has a preset bar of its
  own, with the same presets as the effect's FxmeFX plugin: a preset saved in
  MechanOdd shows up there, in every slot, and the other way round. They live
  in `FX-Mechanics/Modules/<Effect>/Presets`. Each effect comes with three
  factory presets. A Conv Reverb preset also remembers its external IR file (by
  its path: loading the preset finds it again if it is still there).
- **Tooltips** on every control, with a "?" switch in the gear's panel to
  turn them off (remembered for the whole machine).
- **From the new FxmeFX effects** (the effects in the slots are now FxmeFX
  0.6.1's, from 0.4.2):
  - Limiter: a True Peak mode, which also holds the peaks between samples.
  - Equalizer: each band can work on the stereo signal, the mid or the side.
  - Tube: oversampling (Off, 2x, 4x) against aliasing on hard drive.
  - ConvolReverb: Low Cut and High Cut on the reverb.
  - Compressor: a high-pass and a low-pass on the detector.
  - StereoDelay: a Ping-pong switch.
  - Cab: an IR file of your own on each side, stored in the session.

  All of them are off by default, so existing sessions sound as before.

- **A licence**: AGPL-3.0-or-later, or commercial terms from the author for
  holders of a commercial JUCE licence (`LICENSE`, `LICENSE.md`), also in
  every release zip and installed by the macOS package in
  `/Library/Application Support/FX-Mechanics/MechanOdd`. The repository had
  none.

- **The about box shows MechanOdd's artwork** (it was a blank placeholder),
  and opens for 1.5 s instead of 3 s the first time the plugin window opens.
  Clicking the top bar's logo still shows it until clicked.

### Changed

- **User presets move** to `FX-Mechanics/MechanOdd/Presets` (under
  `~/.config` on Linux, `~/Library/Application Support` on macOS, `%APPDATA%`
  on Windows). The presets of the old `MechanOdd/Presets` folder are copied
  there on first run; the old folder is left as it was.
- **Faster loading.** A plugin instance no longer creates every effect of
  every slot (eight convolution reverbs, each decoding a 5 s IR): an IR is
  loaded only once a slot is set to Cab or Conv Reverb, and an effect panel is
  made only when shown.
- **The new look of the FxmeFX effects**: an accent colour per effect family,
  console-style faders, reworked layouts, frequency knobs on a logarithmic
  scale. Each effect's panel has the size of the effect's own plugin window
  (Tube wider and lower, Limiter and Transient lower, Reverb taller).
- **Drop-down menus** take the colour of their section (each source and
  resonator its own, amber for the send chain), with the current choice
  ticked in that colour; **tooltips** have the same dark panel.
- **Settings that do not apply are greyed out**: a modulator's Rate when it
  is synced to the tempo (and its note length when it is not), a resonator's
  Base Hz when it is not global. They follow automation and presets too.
- The convolution reverb is now listed as "Conv Reverb", beside the new
  "Algo Reverb". Sessions are not affected.
- The plugin is built with JUCE 9.

### Fixed

- **Tempo sync of the effects.** The Delay's synced times ran at 120 BPM
  whatever the host's tempo; they now follow it, as do the new modulation
  effects' synced rates.
- **Modulation targets kept after an update.** A modulator's target was
  saved as a position in the list of parameters, which moves whenever an
  effect gains parameters. Targets are now saved by name, and sessions and
  presets from earlier versions are converted, so they keep their targets.
- **Cab and Reverb played their IR at the wrong speed** in any session not at
  44.1 kHz (at 48 kHz, about 1.5 semitones high and 8 % shorter), until
  another IR was picked. Existing sessions at 48 kHz and above now sound as
  intended, so different from before.
- **Three reverb IRs** (Council Chamber, Forest short, Forest long) are
  recorded as mid / side and were played as left / right, loud and lopsided
  to the left. Sessions and presets using them sound different, now right.
- Picking another IR in a Cab or Reverb panel did not update its drawing, and
  the meters and gain reduction of an effect panel showed nothing.
- The effects no longer go silent for good, or output NaN, after a bad
  sample from upstream.
- Hosts showed version 0.1.0 whatever the release; the version now comes from
  the release tag.

### Known issues

- Tube's oversampling, the Limiter's True Peak mode and Tape (always) delay
  the effect chain by a few samples without reporting it to the host.

### For developers

- No more submodules: JUCE, FxmeTools and FxmeFX are sibling clones or the
  commits pinned in `cmake/Dependencies.cmake` (`-DFXME_USE_SIBLINGS=OFF` for
  a release build).
- The version comes from the git tag (`cmake/Version.cmake`), and the release
  notes from this file.
- `doc/architecture.md` describes the code: registries, parameter IDs, the
  per-voice and global tiers, modulation, threads, state and presets.
- The plugin state carries a format version (`stateVersion`, 2), in sessions
  and global presets; a state without it is version 0. Modulation targets are
  saved by parameter ID (a `ModTargets` child) as well as by index.
- Each effect entry states its `prepare()` arguments (`PrepareArgs`), as in
  Camshaft: the guess by overload had StereoDelay receive the channel count as
  its block size, and would have swapped the new effects' block size and
  channel count.

## [0.3.1] - 2026-08-03

See the [GitHub release](https://github.com/odoare/Mechanodd/releases/tag/v0.3.1).

## [0.3.0] - 2026-07-05

See the [GitHub release](https://github.com/odoare/Mechanodd/releases/tag/v0.3.0).

## [0.2.0] - 2026-07-02

See the [GitHub release](https://github.com/odoare/Mechanodd/releases/tag/v0.2.0).

## [0.1.0] - 2026-06-26

See the [GitHub release](https://github.com/odoare/Mechanodd/releases/tag/v0.1.0).

## [0.0.1] - 2026-06-11

The releases before this file have their notes on the
[GitHub releases page](https://github.com/odoare/Mechanodd/releases).

[Unreleased]: https://github.com/odoare/Mechanodd/compare/v0.4.2...HEAD
[0.4.2]: https://github.com/odoare/Mechanodd/compare/v0.4.1...v0.4.2
[0.4.1]: https://github.com/odoare/Mechanodd/compare/v0.4.0...v0.4.1
[0.4.0]: https://github.com/odoare/Mechanodd/compare/v0.3.1...v0.4.0
[0.3.1]: https://github.com/odoare/Mechanodd/compare/v0.3.0...v0.3.1
[0.3.0]: https://github.com/odoare/Mechanodd/compare/v0.2.0...v0.3.0
[0.2.0]: https://github.com/odoare/Mechanodd/compare/v0.1.0...v0.2.0
[0.1.0]: https://github.com/odoare/Mechanodd/compare/v0.0.1...v0.1.0
[0.0.1]: https://github.com/odoare/Mechanodd/releases/tag/v0.0.1

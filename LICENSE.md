# Licensing

MechanOdd is a JUCE plugin built on [FxmeTools](https://github.com/odoare/FxmeTools)
and [FxmeFX](https://github.com/odoare/FxmeFX), both fetched at build time
rather than vendored. Everything in this repository is under one licence:

    SPDX-License-Identifier: AGPL-3.0-or-later OR LicenseRef-FXME-Commercial

## AGPL-3.0-or-later, or commercial

The whole plugin (sources, resonators, matrix, modulation, effect hosting,
processor and editor) compiles against JUCE and against FxmeTools' JUCE
module. JUCE 9 is itself dual-licensed (AGPLv3, or a commercial JUCE licence),
and MechanOdd follows the same shape. Distributing it therefore means one of:

- **Under the AGPLv3** (full text in [`LICENSE`](LICENSE)): use, modify and
  distribute freely, including as a hosted service, provided the complete
  corresponding source is offered to anyone who receives the plugin (or uses
  it over a network), under the same licence. This pairs with using JUCE under
  its own AGPLv3 option.
- **Under commercial terms** from the author, for those holding a commercial
  JUCE licence who do not wish to release under the AGPL.
  `LicenseRef-FXME-Commercial` refers to the same commercial terms FxmeTools
  offers; contact via [github.com/odoare](https://github.com/odoare) or
  www.fx-mechanics.com. A commercial grant here does not include a JUCE
  licence, which is separate, from Raw Material Software.

No file in this repository is framework-free in the sense of FxmeTools'
`core/` (its LGPL half): a few resonator files name no JUCE type, but they
derive from classes that do and are never built without JUCE. Code moved to
FxmeTools' `core/` would take that half's licence (LGPL-3.0-or-later).

The documentation (`README.md` and `doc/`) is under the same terms.

## Third-party components

These are not in this repository; they are fetched or compiled in at build
time and keep their own licences.

| Component | Licence |
|---|---|
| [JUCE](https://juce.com) | AGPLv3, or commercial (Raw Material Software) |
| [FxmeTools](https://github.com/odoare/FxmeTools) | JUCE module: AGPL-3.0-or-later or commercial; `core/`: LGPL-3.0-or-later (see its `LICENSE.md`) |
| [FxmeFX](https://github.com/odoare/FxmeFX) (the effects in the slots, their impulse responses and presets) | see its `LICENSE.md` |
| WDL (convolution engine, Freeverb, FFT), through FxmeTools | zlib (Cockos) |
| [clap-juce-extensions](https://github.com/free-audio/clap-juce-extensions), clap, clap-helpers (the CLAP build) | MIT |

---

Copyright (c) 2026 Olivier Doaré.

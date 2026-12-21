# FAT//SAT — JUCE edition

VST3 saturation/dynamics plugin. **Same parameters and DSP as the VST3/VSTGUI
edition** (`fat-sat-vst3-windows`), but the GUI is rendered directly from the
HTML mockup (`design/FatSat-plugin-mockup.html`) into skin bitmaps — the plugin
window is pixel-for-pixel the mockup.

## How the GUI works

The interface is a bitmap skin generated from the mockup, with live value
texts drawn on top:

- `design/render_mockup.py` renders `design/FatSat-plugin-mockup.html` with
  headless Chromium (Playwright) into `Resources/bg_off.png` / `bg_on.png` /
  `bg_legacy.png` / `bg_legacy_on.png` (Bypass x Legacy states, 2x resolution)
  plus `Source/SkinLayout.h` (measured geometry of knobs, value texts and the
  Bypass/Legacy buttons).
- The three value texts (`24`, `5.0`, …) are the only dynamic visuals; they are
  drawn in JUCE with the same font as the mockup (Inter ExtraBold, embedded as
  `Resources/Inter-ExtraBold.ttf`) at the exact measured positions.
- Knobs respond to **vertical mouse dragging** (full range over 180 px, exactly
  like the mockup's `cursor: ns-resize` controls), double-click resets to the
  default, arrow keys step, Home/End jump to min/max.
- Bypass and Legacy toggle by clicking the buttons; the pressed look is the
  mockup's `aria-pressed="true"` state.

After changing the mockup or its CSS, re-run the render:

```bash
pip install playwright && python -m playwright install chromium
python3 design/render_mockup.py
```

## Parameters (identical to the VST3 edition)

| Parameter | Range (normalised) | Default | Display |
|-----------|--------------------|---------|---------|
| Fatness   | 0..1 | 0.24 | `%` drive, `v*100` |
| Color     | 0..1 | 0.50 | dB peak EQ, `v*10` |
| Upward    | 0..1 | 0.50 | parallel upward comp, `v*4` |
| Bypass    | off/on | off | smooth 25 ms bypass ramp |
| Legacy    | off/on | off | html WaveShaper-4x sound mode |

DSP chain (verbatim port): 35 Hz HP → Color peaking EQ (6 kHz) → upward
compression with program-dependent release and mid/side width → pre-gain →
headroom dynamics → ADAA asymmetric soft saturation → residual blend →
DC blocker → post-isolation EQ (120/3.2k/9k, Fatness-dependent).

### Legacy mode

The Legacy button switches the saturator stage to the sound the html prototype
had before the ADAA/headroom "smoothing" work — i.e. exactly its fallback
WaveShaper-4x path: the same asymmetric knee curve, evaluated pointwise over a
4x oversampler (32-tap windowed-sinc). Headroom dynamics, ADAA and the
residual blend are bypassed; pre-clip, DC blocker and the post-isolation EQ
stay. Everything else (upward comp, EQs, bypass ramp) is unchanged.

## Building

Requires CMake ≥ 3.22 and a C++17 compiler. JUCE 9 is fetched automatically
(FetchContent) or can be provided explicitly:

```bash
# Linux
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --target FatSat_VST3 -j

# Windows (Visual Studio 2022)
scripts\setup-juce.ps1      # clones JUCE into third_party\juce
scripts\build-windows.ps1   # builds Release x64 VST3

# macOS (universal: x86_64 + arm64)
scripts/build-macos.sh      # Release VST3 + AU, min macOS 10.13 (High Sierra)

```

To use a local JUCE checkout instead of FetchContent:

```bash
cmake -S . -B build -DFATSAT_JUCE_DIR=/path/to/JUCE
```

## GitHub Actions

`.github/workflows/build.yml` builds Windows, Linux and macOS VST3 binaries
(manual `workflow_dispatch` only) and uploads them as artifacts. The macOS job
produces a universal binary (x86_64 for macOS 10.13+, arm64 for macOS 11+) in
two formats: VST3 and AU. Logic Pro hosts Audio Units only -- install the
`FatSat.component` bundle into `~/Library/Audio/Plug-Ins/Components/` (the CI
job validates it with `auval`).

macOS notes: the x86_64 slice runs on High Sierra 10.13.6 (e.g. 2011 MacBook
Pro); the arm64 slice covers Apple Silicon natively. Binaries are ad-hoc
signed; when copying a downloaded `.vst3` on newer macOS, clear the quarantine
flag if a host refuses to load it: `xattr -dr com.apple.quarantine FatSat.vst3`.
For distribution without Gatekeeper warnings sign with a Developer ID.

## License

The FAT//SAT plugin (source code, DSP, GUI assets and documentation) is
**All rights reserved** — see [LICENSE](LICENSE).

Third-party components:

- **JUCE** (build dependency) — GPLv3 or commercial license. Distributing the
  built plugin requires complying with one of those (see https://juce.com/legal/).
- **Inter** typeface (bundled for the value displays) — SIL Open Font License 1.1
  (`Resources/Inter-LICENSE.txt`).

## Layout source

The mockup is the single source of truth for the layout. Do not edit
`Source/SkinLayout.h` by hand — regenerate it with `design/render_mockup.py`.

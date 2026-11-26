# MK Dub Machine

A dub synthesizer and Jamaican dub effects workstation for **VST3 (Windows/macOS)**, **AUv3 (iOS/iPadOS)** and standalone.

An analog-modelled sub-bass/chord synthesizer plays into a complete dub mixing chain: tape echo, BBD delay, ping-pong, spring/plate/shimmer reverbs, a feedback network with infinite/self-oscillating echo, modulation effects, saturation, bit crushing, frequency shifting and the console filter — all driven from a hardware-inspired panel built for live dub mixing.

![MK Dub Machine icon](Resources/Icon-512.png)

---

## 1. What is in it

### Synthesis engine

| Section | What it does |
| --- | --- |
| Oscillators | Two band-limited wavetable oscillators with continuous waveform morphing (sine → triangle → saw → pulse → organ), variable pulse width, octave/semitone/fine tuning |
| FM | Oscillator 1 phase-modulates oscillator 2 with a ratio control up to 16x |
| Sub / noise / ring | Dedicated sub sine (one or two octaves down), coloured noise, ring modulation |
| Unison | Up to 8 detuned unison voices with equal-power stereo spread and analog drift |
| Filter | Zero-delay-feedback 4-pole ladder, six modes (LP24/LP12/BP12/HP12/BP24/HP24), antialiased tanh drive, resonance into self-oscillation, key tracking, bipolar envelope amount |
| Envelopes | True per-sample analog-style ADSR for filter and amplifier (exponential curves with target-ratio shapes) |
| Voicing | Poly / mono / legato, glide, velocity sensitivity, pitch-bend range, master tuning |
| Dub chord generator | Eight chord types, inversions, register spread, strum and chord panning |

### Dub effects

* **Multi-head tape echo** — three virtual heads, head spacing, per-repeat HF loss, tape compression, wow/flutter and tape age.
* **Vintage BBD delay** — companding pre/de-emphasis, clock jitter, dark soft feedback.
* **Ping-pong delay** — cross-fed stereo repeats.
* **Hybrid machine** — tape heads plus a short BBD slap (the classic dub double-tap).
* **Dub feedback network** — resonant breathing loop filter, drive stage, feedback up to +1.0 (self-oscillating), **Infinite** and **Freeze**.
* **Spring reverb** — two dispersive tanks with the characteristic chirp.
* **Plate reverb** — 8-line feedback delay network with a Hadamard mixing matrix.
* **Shimmer** — the plate with a +12 semitone granular shifter inside the feedback path.
* **Modulation** — chorus, vibrato, 8-stage phaser and flanger.
* **Colour** — tape/tube/transistor/fuzz saturation (2x oversampled on demand), bit crusher, frequency shifter (quadrature Hilbert), stereo width with bass mono.
* **Console filter** — resonant LP/HP/BP across the whole mix with an LFO sweep, plus a click-free **Kill**.

### Modulation

Three tempo-syncable LFOs (6 shapes), random sample & hold, envelope follower, and a 6-slot **modulation matrix** with 11 sources and 18 destinations. Every parameter is host-automatable, and any knob can be **MIDI learned** (shift-click or right-click).

### Presets

`Jamaican Roots Dub`, `King Tubby Style Dub`, `Deep Dub Techno`, `Basic Channel Atmosphere`, `Industrial Dub`, `Space Echo`, `Analog Chord Machine`, `Deep Sub Bass`, `Infinite Feedback`, `Psychedelic Dub`.
Factory presets are also exposed as host programs. User presets save/load as `.mkdubpreset` files.

---

## 2. Signal flow

```
 MIDI ──► voices (unison / sub / noise / FM)
            │
            ▼
        ladder filter ──► VCA
            │
            ▼
     tremolo / pan (mod matrix) ──► kill switch
            │
            ▼
  chorus ─► phaser ─► flanger ─► vibrato
            │
            ▼
  echo machine ──┐  (tape / BBD / ping-pong / hybrid)
   feedback net ◄┘
            │
            ▼
  spring / plate / shimmer reverb
            │
            ▼
  saturation ─► bit crush ─► frequency shift ─► width
            │
            ▼
  console filter (LP/HP/BP + LFO) ─► DC guard ─► limiter ─► out
```

Everything runs in fixed 32-sample control chunks: parameter mapping, modulation and effect-coefficient updates happen once per chunk while the sample loops stay branch-simple.

---

## 3. Building

Requirements: CMake 3.22+, a C++17 compiler, and JUCE 9 (a local checkout at `../JUCE` is used automatically; otherwise CMake fetches the tagged release).

### Windows (VST3 + Standalone)

```powershell
cmake -S . -B build -G "Visual Studio 17 2022" -A x64
cmake --build build --config Release --parallel 8
```

Artefacts land in `build/MKDubMachine_artefacts/Release/`:

* `VST3/MK Dub Machine.vst3`
* `Standalone/MK Dub Machine.exe`

Set `-DMK_INSTALL_PLUGINS=ON` to copy the plugin into the system plug-in folder after the build.

### macOS (VST3 + AU + AUv3 + Standalone)

```bash
cmake -S . -B build -G Xcode
cmake --build build --config Release --target MKDubMachine_All
```

### iOS / iPadOS (AUv3 + Standalone)

```bash
cmake -S . -B build-ios -G Xcode \
      -DCMAKE_SYSTEM_NAME=iOS \
      -DCMAKE_OSX_ARCHITECTURES=arm64 \
      -DCMAKE_OSX_SYSROOT=iphoneos \
      -DMK_JUCE_PATH=/path/to/JUCE
cmake --build build-ios --config Release --target MKDubMachine_Standalone MKDubMachine_AUv3
```

The iOS targets are configured as iPad-only (`TARGETED_DEVICE_FAMILY 2`), iPadOS 17 minimum, arm64 only, with `-O3`, LTO, hardened runtime and the app icon generated from `Resources/Icon-1024.png`.

### iPadOS IPA from GitHub Actions

`.github/workflows/ios.yml` builds the AUv3 extension and the standalone host app on a
`macos-15` runner and packages a sideloadable `.ipa`. It runs on every push to
`main`, on pull requests, and on demand from the Actions tab.

Two jobs:

1. **DSP tests** (`ubuntu-latest`, ~20 s) — configures with `MK_BUILD_PLUGIN=OFF`, so the
   portable core builds without JUCE, runs CTest and renders every factory preset. A
   broken engine never reaches the macOS runner.
2. **AUv3 + IPA** (`macos-15`, ~6 min) — picks the newest installed Xcode, caches the JUCE
   download, configures for iOS/arm64, builds `MKDubMachine_Standalone` +
   `MKDubMachine_AUv3`, verifies the `.appex` really is embedded in `PlugIns`, and
   uploads three artefacts: the IPA, the raw `.appex` zip, and `SHA256SUMS`.

Get the IPA from the run page (**Actions → iOS (AUv3 + IPA) → the run → Artifacts**), or:

```bash
gh run download --repo miirovalle/mk-dub-machine -n mk-dub-machine-ipa -D ipa
```

The IPA is **unsigned**. Install it by re-signing on device with Sideloadly, AltStore or
TrollStore. After installing, **launch the app once** — iOS only registers an AUv3
extension with the system after its host app has run. The plug-in then appears in
GarageBand, AUM, Cubasis and any other AUv3 host as *MK: MK Dub Machine*
(`aumu`, subtype `Mkds`).

For a signed IPA that installs directly, add these repository secrets; the workflow
detects `BUILD_CERTIFICATE_BASE64` and switches to manual code signing automatically:

| Secret | Contents |
| --- | --- |
| `BUILD_CERTIFICATE_BASE64` | Apple Development `.p12`, base64 encoded |
| `P12_PASSWORD` | password of that `.p12` |
| `PROVISIONING_PROFILE_BASE64` | `.mobileprovision`, base64 encoded |
| `PROVISIONING_PROFILE_SPECIFIER` | profile name exactly as shown in the portal |
| `DEVELOPMENT_TEAM` | Apple team id |

Without the secrets the workflow still produces a working unsigned IPA.

### Tests, renderer, benchmark

```bash
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure

build/Release/mkdub_tests.exe                       # portable DSP suite (27 tests)
build/Release/mkdub_render.exe renders              # renders every preset to WAV
build/Release/mkdub_bench.exe                       # CPU benchmark, worst-case patch
build/MKDubMachineSmoke_artefacts/Release/MKDubMachineSmoke.exe   # host-level smoke test
```

---

## 4. Interface

The editor is a 1240x780 hardware-style panel that scales as one canvas, so it is identical on a 4K monitor and on an iPad, and it is freely resizable (aspect locked).

* **Header** — preset browser (previous/next/menu), save/load, MIDI-learn status, master meter.
* **Synthesis engine** (left) — three tabs: oscillators, filter + envelopes (with a live filter response), voicing + chord generator.
* **Dub Console** (centre, always visible) — oscilloscope, animated echo/head visualiser, the four large performance controls (Echo Time, Feedback, Dub Depth, Feedback Drive), delay send/return/tone/age/wow, machine type, heads, spacing, width, Freeze / Infinite / Kill, and the console filter.
* **Space / Mod FX / LFO / Colour / Matrix** (right) — five tabs covering reverb, modulation effects, LFOs and routing, colour/master, and the modulation matrix.
* **Footer** — playable keyboard, current patch name, MIDI-learn hint.

**MIDI learn:** shift-click or right-click any knob → *MIDI Learn*, then move a controller. The mapping is stored in the plugin state.

---

## 5. Performance on iPad (A10X, 4 GB, iPadOS 17)

The engine was designed around that budget:

| Decision | Why |
| --- | --- |
| One ladder filter per voice (not per channel) | Halves the hottest per-voice cost; the stereo unison image is carried in the side signal and reconstructed after the filter |
| Filter coefficients recomputed only when the envelope moves meaningfully | Removes a `tan()` per voice per sample |
| Variable-length wavetable mips (86 KB total) | A one-harmonic table needs 64 samples, not 4096 — the tables an oscillator reads stay in cache |
| One shared stereo delay line for every echo machine | Tape, BBD, ping-pong and hybrid reuse the same 2 s buffers |
| Shared reverb buffers across spring/plate/shimmer | No allocation when switching types |

Measured on the development machine (`mkdub_bench`, one core, 64-sample block, 8 voices x 4 unison, every effect active): **19x realtime, 5% of one core**. Typical factory presets are far cheaper. If an A10X is roughly 8x slower per core, the worst case still runs with comfortable headroom at a 256-sample buffer.

RAM: the DSP core allocates about 1.3 MB (86 KB wavetables, 0.8 MB echo, 0.2 MB reverb, plus small buffers). Nothing is allocated on the audio thread after `prepareToPlay`.

If you need more headroom on an older iPad, lower **Polyphony** and **Unison** first — they scale the per-voice cost linearly.

---

## 6. Audio quality

* Band-limited wavetables: no oscillator aliasing at any pitch, no oversampling needed.
* Antiderivative anti-aliased tanh drive in the echo feedback path; rational tanh inside the ladder (the four poles reject the aliasing it creates).
* Optional 2x oversampling on the saturator (windowed-sinc halfband, unity DC gain verified by tests).
* Delay/read interpolation: Catmull-Rom for tape and spring, linear for chorus/flanger taps.
* A 20 Hz DC guard and an asymptote output stage that **cannot reach full scale**, so no clipped sample ever leaves the plugin. Verified on the rendered presets: peak < 1.0, DC < 0.001, zero clipped samples.
* Denormal handling: FTZ/DAZ guard on x86 plus explicit flushing in every recursive state update.
* The audio path is 32-bit float with 64-bit phase/time accumulation and 64-bit coefficient maths where precision matters — the fastest correct choice on A10X, with a noise floor far below 24-bit.

---

## 7. Architecture

```
Source/
  DSP/                     portable C++17 audio core (no JUCE, no host)
    MkCommon.h             maths, denormal handling, ADAA, random, smoothing
    Params.h/.cpp          the single parameter table (drives everything)
    Wavetable.h/.cpp       band-limited mip-mapped wavetables
    Filters.h              TPT SVF, ZDF ladder, allpass, 2x oversampler
    DelayLine.h            power-of-two delay line, cubic/allpass reads
    Envelope.h             ADSR + envelope follower
    Lfo.h                  LFO with tempo sync and S&H
    Voice.h/.cpp           one synth voice
    SynthEngine.h/.cpp     voice pool, mono/legato, chords, sustain
    Effects/               echo, reverb, modulation FX, colour/master stages
    DubEngine.h/.cpp       parameter mapping, modulation, signal flow, telemetry
    Presets.h/.cpp         the ten factory presets
  Plugin/                  JUCE wrapper (processor, editor)
  UI/                      theme, knobs, displays, tab pages
Tests/                     portable DSP test suite
Tools/                     renderer, benchmark, smoke test, icon generator
Resources/                 app icon and iOS asset catalogue
```

The whole audio core builds and runs without JUCE, which is why the DSP test suite runs in about a second.

---

## 8. Verification

| Check | Result |
| --- | --- |
| `mkdub_tests` (27 DSP tests) | all pass — wavetable budget, filter stability at maximum resonance, envelope release to silence, polyphony cap, chords, kill/freeze/infinite echo, reverb decay per type, saturation bounds, bit-crush quantisation, frequency-shift spectrum, width, oversampler DC gain, parameter range/normalisation, every preset renders audible finite audio |
| `MKDubMachineSmoke` | processor, parameters, MIDI, state, preset files, MIDI learn, thread safety (1.7M parameter writes + state round trips while processing), editor construction and offscreen rendering of every tab |
| `pluginval --strictness-level 10` | passes |
| GitHub Actions iOS build | DSP tests pass on Linux; AUv3 + IPA build green in 6m12s on macOS |
| IPA inspection | app `com.mk.dubmachine` and appex `com.mk.dubmachine.dubmachineAUv3`, `com.apple.AudioUnit-UI`, `aumu` / `Mkds` / `Mkdm`, both binaries arm64, appex embedded in `PlugIns` |
| Preset renders | 10/10 audible, peak < 1.0, no clipped samples, no DC offset |
| Benchmark | 19x realtime on the worst-case patch |

---

## 9. Regenerating the app icon

```bash
python Tools/make_icon.py
```

Writes `Resources/Icon-1024.png` (opaque, App Store compliant), a 512 preview, small legibility previews, and a complete `AppIcon.appiconset` for Xcode.

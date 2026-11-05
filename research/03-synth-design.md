# Job 3 — Combined synth design: clean, easy, deep

Working title: **"Lumen"** (placeholder; check for trademarks before release).

This combines [01-ui-research.md](01-ui-research.md) (how to show lots of features and still look good) with [02-engine-merge.md](02-engine-merge.md) (one voice that is both wavetable and additive).

---

## 1. Product statement

A hybrid wavetable + additive synth where **every oscillator can switch between "Wave" and "Spectral" view with one click**. Beginners get a Serum-like experience; when they're curious, the same oscillator opens up Harmor-like partial tools. No second engine, no modular rack.

**Design rules**
1. Every visual shows the sound. No decoration.
2. 80% of sound design on one page.
3. No more than 3 levels deep.
4. Same colour = same thing, everywhere.
5. Spectral power is *opt-in* per oscillator.

## 2. Feature set (v1.0)

**Sound sources**
- 3 oscillators: modes *Wavetable*, *Additive*, *Resynth* (audio → partials). Sample/Granular postponed to v1.x.
- Sub oscillator + noise.
- Per oscillator: level, pan, pitch, unison (up to 16), wavetable position / additive "brightness".
- **Wave ⇄ Spectral toggle** per oscillator. Spectral enables a 4-slot strip: *Spectral Filter*, *Stretch*, *Blur*, *Harmonize*.

**Shaping**
- 2 filters (ladder, SVF, comb, formant), serial/parallel.
- FX rack: distortion, chorus, phaser, delay, reverb, EQ, compressor (7 slots, reorderable).

**Modulation**
- 4 envelopes (one per-partial "decay tilt" option, which gives natural plucks), 4 drawable LFOs, 8 macros, velocity/aftertouch/MPE/random.
- Drag-and-drop with rings on the knobs; Mod matrix tab.

**Performance**
- Arpeggiator (v1.0); step/clip sequencer (v1.x).
- Glide, mono/legato/poly, MPE.

**Out of scope for v1.0:** image resynthesis, granular, a free-form modular routing view.

## 3. Screens (3 levels max)

| Level | Screen | Contents |
|---|---|---|
| 0 | **Easy** | Preset browser + 8 big macros + hero display. For people who use presets. |
| 1 | **Main** | Everything in the layout below. |
| 1 | **Mod / FX / Arp** | Tabs: mod matrix, FX rack, arpeggiator. |
| 2 | **Oscillator editor** | Full-screen wavetable editor or partial editor (draw partials, load audio for resynth). |
| 3 | Right-click menus | Copy/paste, init, MIDI learn, advanced options. |

### Main page

```
┌──────────────────────────────────────────────────────────────────────┐
│ ◉ Lumen │ ◀ Preset name ▶ ★ │ Easy  Main  Mod  FX  Arp │  100% ⚙  │
├───────────┬──────────────────────────────────────────┬───────────────┤
│ A ● WAVE  │                                          │ FILTER 1      │
│   pos lvl │          HERO DISPLAY                    │ ╲___ curve    │
│ B ● SPEC  │  Wave mode: 3D wavetable, live frame     │ cut res drv   │
│   bri lvl │  Spectral mode: partial bars, live       │───────────────│
│ C ○ RESYN │  [Wave | Spectral] toggle on top         │ FILTER 2      │
│   time lvl│  Spectral strip: [Filt][Stretch][Blur][Harm]│            │
│ SUB  NOISE│                                          │ ser/par  mix  │
├───────────┴──────────────┬───────────────────────────┴───────────────┤
│ ENV1  ENV2  ENV3  ENV4   │ LFO1  LFO2  LFO3  LFO4   ← drag to target │
├──────────────────────────┴───────────────────────────────────────────┤
│ M1  M2  M3  M4  M5  M6  M7  M8 │ voices  unison  glide │ vol ▮▮ meter │
└──────────────────────────────────────────────────────────────────────┘
```

Oscillator colours: **A cyan, B amber, C magenta**. The hero display, the oscillator strip and the mod rings all use these colours.

## 4. How it stays easy

- **Defaults that already sound good:** init patch = saw wavetable, filter open, light reverb. Spectral strip off.
- **One concept per control:** "Brightness" in additive mode is one knob (harmonic tilt) instead of a curve. The curve is in the level-2 editor.
- **Tooltips + status bar** explain every control in plain language ("Stretch: pulls overtones out of tune, giving bells and metal").
- **Undo/redo**, A/B compare, and randomize per section.
- **Preset tags** (bass, pad, lead, pluck, fx) and a "Like" filter.

## 5. Technical architecture

| Layer | Choice |
|---|---|
| Framework | JUCE 8, C++20; formats VST3, AU, CLAP (AAX later) |
| DSP | Per voice: 3 oscillators → (optional spectral strip via iFFT/overlap-add, or baked wavetable when static) → mix → 2 filters → VCA. Global FX afterwards. SIMD via xsimd. |
| Spectral render | 2048-point iFFT, 4× overlap; bake to wavetable when partials aren't modulated; sine bank for < 32 partials |
| Resynth analysis | STFT + peak tracking on a background thread at load time; stored with the preset |
| UI | JUCE components on an 8 px grid, vector drawing; OpenGL only for the hero display; lock-free FIFO from audio → UI; 30/60 fps adaptive; "Low-CPU UI" option |
| State | `AudioProcessorValueTreeState`; presets as XML/JSON plus embedded wavetables/partials |
| Testing | pluginval, DSP unit tests (aliasing, CPU per voice), Catch2 |

### Source layout (proposed)
```
vst-synth/
  CMakeLists.txt           # JUCE via CPM or submodule
  source/
    PluginProcessor.*      # host interface, parameters
    dsp/
      Voice.*  VoiceManager.*
      WavetableOsc.*  AdditiveOsc.*  ResynthOsc.*
      SpectralStrip.*      # filter, stretch, blur, harmonize
      SpectralRenderer.*   # iFFT overlap-add + bake
      Filters.*  Fx/*.*  Modulation.*
    ui/
      PluginEditor.*  HeroDisplay.*  OscStrip.*
      ModRingKnob.*  EnvelopeView.*  LfoView.*  Theme.*
  tests/
  presets/
```

## 6. Build plan

| Milestone | Delivers | Rough size |
|---|---|---|
| **M0 Skeleton** | CMake + JUCE project, empty plug-in loads in a DAW, parameter system | 1 week |
| **M1 Wavetable synth** | 3 wavetable oscs, 2 filters, envelopes, LFOs, poly voices; basic UI | 3–4 weeks |
| **M2 Modulation + UI polish** | drag-and-drop mod, rings on knobs, hero display (wave mode), theme, scaling | 3 weeks |
| **M3 Spectral engine** | Additive osc, Wave⇄Spectral toggle, iFFT renderer, spectral strip, hero display (spectral mode) | 4–6 weeks |
| **M4 Resynth** | audio drop → partials, time scrubber | 3 weeks |
| **M5 FX, arp, presets** | FX rack, arpeggiator, Easy page, 100+ presets | 3–4 weeks |
| **M6 Beta** | pluginval, CPU tuning, accessibility, installer, code signing | 2–3 weeks |

Rough total: about 5–6 months for one experienced developer.

## 7. Decisions

| Topic | Decision (2026-11-05) |
|---|---|
| Format | **VST3 only** for v1.0 (CLAP/AU later) |
| Platform | **Windows first** (macOS later) |
| License | **Open source first (GPLv3), commercial later** |
| Name / look | Still open |

### What "open source now, commercial later" requires
- **JUCE under GPLv3** while open source. To sell a closed-source version later you'll need a commercial JUCE licence (check JUCE's current tiers and revenue limits at that point).
- **You must own all the code.** You can relicense your own GPL code later, but not code other people contribute. Have outside contributors sign a **CLA** (Contributor License Agreement) from the first pull request, or don't accept outside code.
- Already-released GPL versions stay GPL forever. Anyone can keep using and forking them.
- Common option: stay "open core" (the GPL engine stays open; paid presets, skins or extra features are commercial).
- The VST3 SDK's licence must allow this setup; check Steinberg's current terms.
- Effect on the build plan: M0 targets VST3 on Windows (MSVC, CMake), plus a `LICENSE` (GPLv3) and a `CONTRIBUTING.md` with the CLA.

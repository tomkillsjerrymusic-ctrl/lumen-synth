# Job 2 — Combining a Serum 2-style engine with a Harmor-style engine

**Goal:** design one synth voice that has Serum 2's approachable multi-mode oscillators *and* Harmor's additive/resynthesis power, without having two separate synths glued together.

> This is about combining *synthesis techniques*. The product must be original: no use of either product's names, presets, wavetables, artwork or layout.

---

## 1. What each one brings

**Serum 2 (time domain, oscillator-centric)**
- 3 oscillators, each one of 5 types: Wavetable, Multisample (SFZ), Sample (loop/slice), Granular, Spectral (real-time resynthesis).
- Wavetable warp modes (sync, bend, PWM, FM/AM/RM from other oscillators), unison, sub and noise oscillators.
- Two filters, an FX rack, a mod matrix, an arpeggiator and a clip sequencer.
- Strength: fast, intuitive, "what you see is what you hear".

**Harmor (frequency domain, partial-centric)**
- Additive engine: each sound is a set of partials (up to 516), each with its own level and pitch.
- Subtractive-style modules that act *on the partials*: filters (drawn curves, not real IIR filters), phaser, harmonizer, prism (stretches partial pitches away from the harmonic series), blur (smears partials over time/frequency), pluck, tremolo, unison.
- Resynthesis of audio and **images** into partials, which allows time-stretching and pitch-shifting without artifacts.
- "Envelopes across partials": many parameters can be drawn as a curve against harmonic number.
- Two parts (A/B), semi-modular ordering of the processing units.
- Strength: sound design impossible in the time domain. Weakness: hard to learn.

## 2. The key idea: one voice, two domains

Both engines can be expressed as **a spectrum of partials per frame**. A wavetable frame is just a single-cycle wave, and its FFT gives the harmonic amplitudes and phases. So:

```
           ┌────────────── SOURCE (per oscillator) ──────────────┐
           │ Wavetable │ Sample │ Granular │ Additive │ Resynth  │
           └─────┬──────────┬────────┬──────────┬──────────┬─────┘
                 │ (time domain)     │          │ (partials)│
                 ▼                   ▼          ▼           ▼
        ┌──────────────────┐    ┌────────────────────────────────┐
        │ TIME path        │    │ SPECTRAL path (partials)       │
        │ warp, FM, sync   │◀──▶│ prism, blur, harmonize, spectral│
        │                  │FFT │ filter, partial envelopes       │
        └────────┬─────────┘    └──────────────┬─────────────────┘
                 │                 iFFT/additive bank
                 ▼                             ▼
            ┌──────────────── MIX → analog-style FILTERS → FX ────┐
            └─────────────────────────────────────────────────────┘
```

- **Wavetable oscillators can go spectral.** A switch ("Spectral" on the oscillator) converts the current frame to partials, so the partial tools (prism, blur, harmonizer, partial envelopes) apply to wavetables.
- **Additive oscillators produce wavetables.** A partial set can be "baked" into a wavetable frame for cheap playback and time-domain warps such as sync/FM.
- **Resynthesis** analyses an audio file (or image) into a partial set over time, and it then plays back like a wavetable whose position is the time scrubber.
- Afterwards, *real* time-domain filters (ladder, state-variable, comb) are applied to the mixed output, so you get both Harmor-style "drawn" spectral filters and Serum-style analog filters.

## 3. Engine design details

### Oscillator types (3 oscillators + sub + noise)
1. **Wavetable**: up to 256 frames, mip-mapped band-limited tables, warp modes.
2. **Additive**: 1–512 partials. Controls: harmonic level curve, odd/even, *stretch* (inharmonicity, our version of "prism"), *spread*, a per-partial phase/random option.
3. **Resynth**: drop in audio → analysis (STFT + peak tracking) into partials per frame. Scrubber = time; stretch and pitch are independent.
4. **Sample / Granular**: as in modern wavetable synths, for completeness.

### Spectral processors (work on partials; available to any oscillator in spectral mode)
- **Spectral filter**: drawn or preset curve (LP/HP/BP/comb/formant) that multiplies partial levels. Zero phase problems, unlimited steepness.
- **Stretch/Prism**: shift partial frequencies by `f_n = f0 · n^(1+s)`, i.e. bell-like/metallic tones.
- **Blur**: smoothing across partials (frequency) and across frames (time) for pads and reverb-like smears.
- **Harmonize**: adds shifted copies of the partial set (chord/octave layers).
- **Partial envelopes**: a level envelope whose attack/decay times are scaled per partial by a curve, e.g. high partials decay faster, which gives natural plucks.

### Rendering the partials
- **Option A: oscillator bank** (sum of sines). Exact and flexible, but CPU heavy: 512 partials × 16 voices × unison is far too much.
- **Option B: inverse FFT / overlap-add** (recommended). Build each frame's spectrum and render with an iFFT (e.g. 2048 points, 4× overlap). Cost is nearly independent of partial count.
- **Option C: bake to wavetable** for static or slowly changing partials: costs almost nothing.
- **Hybrid strategy:** when a spectral oscillator's spectrum is static, bake (C). When it's modulated, use the iFFT (B), and only use the sine bank for small partial counts (< 32) where exact per-partial pitch matters.

### Modulation (shared by both domains)
- Sources: 4 envelopes, 4 LFOs (drawable), velocity, aftertouch, MPE, macros, random, note number.
- **New target type, partial curves**: a modulator can drive a *curve* (e.g. spectral filter shape), not just a number.
- Drag-and-drop on any knob; matrix tab for the full list.

## 4. CPU and quality budget

| Item | Approach |
|---|---|
| Aliasing (wavetable) | mip-mapped tables per octave, 2× oversampling for warps/FM |
| Spectral latency | iFFT engine is generated per voice; no added plug-in latency because it's synthesis, not effect processing |
| Resynthesis | analysis done offline when the file is loaded, on a background thread |
| Target | 16 voices, 3 oscillators, 1 spectral oscillator active: ~5–10% of one modern core at 48 kHz |
| SIMD | JUCE `dsp::SIMDRegister` or xsimd; voices processed in blocks |

## 5. Risks

- **Too many options.** Keep the spectral processors on one strip with 4 slots, not a free-form modular rack.
- **Two kinds of filters may confuse people.** Label them clearly: "Spectral shape" on the oscillator vs. "Filter" after the mix.
- **Licensing/IP.** Techniques (additive, wavetable, resynthesis) are not owned by anyone, but the names "Prism", "Serum", "Harmor", the factory wavetables and their artwork are. Use our own names and assets.

## Sources

- [MusicTech – Serum 2: everything you need to know](https://musictech.com/news/gear/serum-2-everything-you-need-to-know/)
- [Xfer Records – Serum 2 What's New (PDF)](https://static.xferrecords.com/Serum%202%20What's%20New.pdf)
- [KVR – Xfer Records releases Serum 2](https://www.kvraudio.com/news/xfer-records-releases-serum-2---free-update-63286)
- [Image-Line – Harmor manual](https://www.image-line.com/support/flstudio_online_manual/html/plugins/Harmor.htm)
- [KVR – Image-Line releases Harmor](https://www.kvraudio.com/news/image-line-releases-harmor---additive-synth-17293)
- Harmor's prism, harmonizer and partial-count details come from general product knowledge and weren't confirmed by the searches; check them against the manual.

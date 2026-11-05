# Job 1 — Synth UI research: lots of features vs. eye candy

**Goal:** decide how a new synth can offer deep features and still look great, without the visuals getting in the way of making sounds.

---

## 1. What the reference synths teach us

| Synth | What works | What doesn't |
|---|---|---|
| **Serum / Serum 2** | Big, animated wavetable display at the center of each oscillator, so you see the sound as you shape it. Drag-and-drop modulation (drag the LFO onto a knob) with a coloured ring showing the depth. Tabs (OSC / FX / MATRIX / GLOBAL, plus ARP and CLIP in v2) keep each screen readable. | Version 2 adds 3 oscillators × 5 types, an arpeggiator and a clip sequencer, and the main page is now much busier than v1. Some features sit behind small right-click menus. |
| **Vital** | Possibly the best live feedback anywhere: the wavetable is drawn in 3D and its frame moves with modulation, envelopes and LFOs show a moving playhead, and every modulated knob moves in real time. It's free, so a lot of people know its layout. | Dense. Small text at default size. The GPU-driven visuals can cost noticeable CPU/GPU on older machines. |
| **Phase Plant** | Fully modular: you add only the generators/modulators you need, so a new patch starts empty and simple. Modulators are cards in a strip at the bottom. | An empty patch puts a lot of pressure on beginners ("what do I add?"). Lots of scrolling. |
| **Pigments** | Great colour-coding (each modulation source has its own colour, and that colour appears everywhere it's used). Clear split between the sound engines (top) and the modulators (bottom). | Lots of panels, so it can feel like a dashboard. |
| **Harmor** | The spectrum/partials display makes additive synthesis understandable. Nearly every parameter can have an envelope drawn across the partials (harmonic number on the X axis). | Very technical look, small controls, deep menus. Lots of power, but few people ever learn it all. It's the cautionary example for this project. |
| **Massive X** | A routing view that's separate from the sound-making view, so complexity is hidden until you ask for it. | The routing view is hard to read. |
| **Diva / Surge XT** | Diva: skeuomorphic hardware look with very clear grouping of controls. Surge XT: scalable skins and screen-reader accessibility. | Diva's skin is beautiful but static. Surge's default skin is functional but plain. |

## 2. Patterns that work

1. **Visuals that explain the sound.** The best eye candy is a live display: wavetable/spectrum shape, filter curve, envelope playhead, LFO dot. It looks good *and* tells you what's happening. Purely decorative animation (glows, particles) adds nothing.
2. **Show modulation on the control itself.** A coloured ring or arc on a knob shows the modulation range; the indicator moves while the note plays.
3. **Drag-and-drop modulation.** Drag a source onto a target, then adjust depth on the target itself. Backed up by a matrix/list view for power users.
4. **Tabs or pages, no more than 2–3 levels deep.** A main page holds about 80% of what people tweak; deeper pages hold the rest. Hiding things deeper than that makes features impossible to find.
5. **Simple and advanced views.** "Macro" or "Easy" page with 4–8 big controls, and the full engine one click away. Keep the layout *stable*: panels shouldn't jump around or appear unexpectedly.
6. **Colour as information.** One colour per modulation source or oscillator, used consistently everywhere it appears.
7. **Resizable, vector-based UI.** It must look sharp at 100–200% and on HiDPI screens. Bitmaps-only UIs look dated quickly.
8. **Hovering shows values and help.** A status bar or tooltip shows the exact value and a one-line explanation.

## 3. Where eye candy helps and where it hurts

**Helps:** live displays of what's being heard; smooth knob/indicator movement; a clear visual hierarchy (big main display, smaller secondary controls); colour coding; a polished, consistent theme, which makes people trust the product and want to use it.

**Hurts:**
- **Performance:** animation running at 60 fps on every panel, including hidden ones. Fix: render only visible panels, drop to ~30 fps when idle, GPU-render the large displays only.
- **Clutter:** too many animated things at once. The eye should go to one moving thing at a time.
- **Readability:** low-contrast text on dark gradients, tiny labels. Aim for WCAG AA contrast on labels and values.
- **Decoration that looks like a control:** if it looks like you can click it but it does nothing, it's confusing.

## 4. Implementation notes

- **Framework:** **JUCE 8** is the standard (VST3, AU, AAX, CLAP via the clap-juce-extensions or JUCE's own support). JUCE 8 has Direct2D on Windows for faster 2D drawing. Alternatives: iPlug2, or a WebView UI (JUCE 8 supports it), which is easy to make beautiful but needs care for latency and memory.
- **Rendering:** use the 2D renderer for knobs/text and OpenGL (or the JUCE 8 GPU path) for the big wavetable/spectrum displays only.
- **Thread safety:** the UI reads audio-thread data (playheads, spectra) through lock-free FIFOs or atomics. Never lock the audio thread for the UI.
- **Scaling:** design at 1× on a fixed grid (e.g. 8 px), draw everything as vectors, and offer 75–200% zoom.
- **Accessibility:** keyboard focus, screen-reader names (JUCE has accessibility support), high-contrast theme, colour-blind-safe source palette.

## 5. Recommended UI principles for our synth

1. **One hero display**: a large live display in the centre showing the active oscillator (wavetable view ↔ partials/spectrum view).
2. **A main page that covers 80% of sound design**: oscillators, filter, envelopes, 2 LFOs and macros, all visible without switching tabs.
3. **No more than 3 levels**: Main page → engine detail tab (e.g. partials editor) → right-click or "more" menu.
4. **Easy mode**: 8 macros plus a preset browser, for people who just want presets.
5. **Drag-and-drop modulation with rings on the knobs**, plus a matrix tab.
6. **Fixed colours**: e.g. OSC A = cyan, OSC B = amber, OSC C = magenta, and each modulator has its own colour.
7. **Animation only where it carries information**, and a "low-CPU UI" switch.
8. **Vector, resizable, dark and light themes**, AA contrast.

## 6. Rough layout sketch

```
┌──────────────────────────────────────────────────────────────────────┐
│ [Logo]  Preset ◀ Name ▶  ★   │ Easy | Main | Mod | FX | Arp/Seq │ ⚙ % │
├──────────┬───────────────────────────────────────────┬───────────────┤
│ OSC A    │                                           │ FILTER 1 / 2  │
│ OSC B    │        HERO DISPLAY (live)                │ curve display │
│ OSC C    │   wavetable 3D  ⇄  partials/spectrum      │ cutoff  res   │
│ (tabs:   │   + morph/position scrubber below         │ drive  mix    │
│  type,   │                                           │               │
│  level)  │                                           │               │
├──────────┴──────────────┬────────────────────────────┴───────────────┤
│ ENV 1  ENV 2  ENV 3     │ LFO 1  LFO 2  LFO 3  LFO 4  (drag handles) │
│ (live playhead)         │ (live dot)                                 │
├─────────────────────────┴────────────────────────────────────────────┤
│ MACRO 1 … MACRO 8     │  voices/unison  glide  │  master  ▮▮ meter   │
└──────────────────────────────────────────────────────────────────────┘
```

## Sources

- [MusicTech – Serum 2 review](https://musictech.com/reviews/software-instruments/xfer-records-serum-2-review)
- [CDM – Serum 2](https://cdm.link/serum-2/)
- [Image-Line – Harmor manual](https://www.image-line.com/support/flstudio_online_manual/html/plugins/Harmor.htm)
- [Microsoft – Progressive disclosure controls (warns about unstable layouts)](https://learn.microsoft.com/sk-sk/windows/win32/uxguide/ctrl-progressive-disclosure-controls)
- [arc42 – Progressive disclosure](https://quality.arc42.org/approaches/progressive-disclosure)
- Observations on Vital, Phase Plant, Pigments, Massive X, Diva and Surge XT come from general product knowledge; check against current versions before relying on specifics.

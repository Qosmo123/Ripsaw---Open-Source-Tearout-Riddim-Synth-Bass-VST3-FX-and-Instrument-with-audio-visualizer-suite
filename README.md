# RIPSAW — Tearout / Riddim / Wonky FX (VST3)

A tempo-synced multi-effect for heavy dubstep bass, built with JUCE 9. Put it after any synth
(Serum, Phase Plant, Omnisphere...) or on a resampled bass. The code and design are original; the
feature ideas come from the usual tearout toolkit.

![Ripsaw](screenshot-glass.png)

## Layout

- **Header**: page tabs (BASS FX / SPECTRAL / GUNSMITH / DRUMS / MOD / DRAW / RACK / LOOP / DROP STUDIO / SYNTH / COLOUR), Forge style + FORGE + MUTATE, theme,
  A/B compare, SAVE, and the categorised preset menu.
- **Macro row**: six macros and the in/out meters.
- **Centre**: the liquid visualizer, with LFO 1 and Drop Tools on its left and LFO 2, Master and Riser on its right.
- **Bottom**: the current page. Modules keep running when their page is hidden.

### Macros

| Macro | Moves |
|---|---|
| **Filth** | Distortion drive (+18 dB) and Crunch |
| **Wub** | LFO 1 depth, filter LFO amount and resonance |
| **Spread** | Stereo width and comb spread |
| **Space** | Space and Ensemble mix |
| **Crush** | OTT depth and Slam (+9 dB) |
| **Chaos** | LFO 1 chaos and gate hit variation |

## Signal chain

```
IN → PITCH BEND → [SUB split] → DISTORT (4x oversampled) → DISPERSE → COMBS → FORMANT → WOBBLE → PHASE → OTT
   → [SUB rejoins] → GUNSHOT gate → + GUNSMITH → RISER → DROP TOOLS (tone, sub+, duck)
   → SPECTRAL (SMEAR → FREAKY → SUPPRESS) → TAPE → RACK (CRUSH → RING → SHIFT → TRANSIENT → GLITCH → TAPE STOP)
   → SCATTER → LOOPER → AUTO-PAN → ENSEMBLE → SPACE → + DRUMS
   → WIDTH → OUTPUT → SLAM limiter → CLIP → MIX
```

LFO 1 moves Comb, Formant, Wobble and Phase. LFO 2 moves Drive, Cutoff, Comb, Vowel and Volume.

## Modules

| Module | What it does | Sweet spots |
|---|---|---|
| **Distort** | 8 modes: Saturate, Hard Clip, Wavefold, Asym Tube, Bitcrush, Rectify, Grind, Shred. **Crunch** tilts the tone before distorting. Live transfer-curve display. | Grind/Shred + 24 dB for tearout |
| **Disperse** | A stack of up to 32 allpass filters: the riddim "pew". **Amount** (stages), **Freq**, **Pinch** (width), LFO. | 12–24 stages at 250–500 Hz |
| **Combs** | Two tuned resonators with saturated feedback (metallic tearout): **C1/C2 Freq** and **Mix**, shared Feedback and Damp, **Mod Amt** from LFO 1. | C1 110 Hz, C2 a fifth above |
| **Formant** | Vowel filter A→E→I→O→U ("yoi" bass). **Shift** moves the formants ±12 semitones. | Vowel A, LFO 80–100% |
| **Wobble** | LP / BP / HP / Notch, ±4 octave LFO sweep, **Env** follower, pre-drive. Its live curve is drawn on the spectrum. | LP 250 Hz, Reso 55%, LFO +65% |
| **Phase** | Phaser or Flanger with its own slow free-running sweep (the riddim flange), stereo **Spread**, optional LFO 1 link. | Flanger, 0.1 Hz, feedback 80% |
| **OTT** | 3-band (120 Hz / 2.5 kHz) upward + downward compression with per-band meters. | Depth 50–100% |
| **Gunshot** | 16-step gate, 10 patterns + Random, **Punch**, **Swing**, **Vary**, Attack, Release, Depth. | Gunshot, 1/16, Punch 85% |
| **Riser** | Build-up tools on one **Rise** control: a low-cut **Filter** sweep, an accelerating **Stutter** (1/4 up to 1/64), a white-**Noise** sweep and a **Tone** that climbs four octaves. **Manual** (automate Rise) or **Auto** over 1, 2, 4 or 8 bars, snapping back on the next bar for the drop. | Auto 4 Bars, Noise 90%, Filter 70% |
| **Drop Tools** | Bass/drop finishing: **Slam** limiter, **Sub+** (clean lows from the input added back), **Body** 140 Hz, **Growl** 1.2 kHz, **Fizz** 6 kHz shelf, beat-synced **Duck**. | Slam 4-8 dB, Sub+ 50% |
| **Master** (right of the visualizer) | Mix, Input, Output, stereo **Width**, soft **Clip**, and **Sub** keeper: lows below Sub Hz stay clean and mono. | Sub on at 90 Hz for club mixes |

## Page 2: Spectral + Pitch

Switch pages with **BASS FX / SPECTRAL** in the header. Modules keep running when their page is hidden.

| Module | What it does |
|---|---|
| **Pitch** | Pitch bends before the rest of the chain. Modes: Static, **Bend In**, **Dive Out**, Up-Down, **Per Note** (every new note bends in), LFO 2, Random Steps. Bend ±24 semitones, tempo-synced Rate, Time, Curve, Mix. |
| **Freaky** | A filter whose shape is the harmonic series of a wavetable or WAV (after EB-FreakyTable). Built-in shapes: Saw, Square, Organ, Vowel, Bell, Comb, plus **Noise** mode (a re-rolling random shape) and **User WAV** via LOAD. Depth, Shift, LFO, Noise rate. |
| **Smear** | Spectral resynthesis (after EB-Diøne): spectral **Smear** (decay) and **Attack**, phase **Blur**, **Core** shift, and **FREEZE** to hold the current spectrum. |
| **Suppress** | Spectral resonance suppressor (after Florah): Depth, Sharp, Speed, and **Side** to duck only the frequencies used by the sidechain input. |
| **Tape** | Warble, Flutter, Hiss, Drive, Age (the tape emulator from EB-Diøne). |
| **Ensemble** | 2, 4 or 6 drifting copies spread across the stereo field: Detune, Rate, Spread, Mix. |
| **Space** | Tempo-synced ping-pong **Delay**, **Hall** or **Room**, with Low Cut and Hi Cut on the wet signal so the sub stays dry. |
| **Spectral View** | Output spectrum, the Freaky filter shape and the Suppress cuts, live. |

The three spectral modules share one 2048-point STFT. It adds 2048 samples of latency, reported to the
host, only while at least one of them is on. Not included from EB-Diøne: its sample recorder and player
(Ripsaw is a live effect; FREEZE covers the sustained-texture use).

**Sidechain:** Ripsaw has a sidechain input. In Live, open the plugin's sidechain chooser on the device
title bar and pick the track to duck against, then raise **Side** on Suppress.

## Page 3: GunSmith

A tearout gun builder with one row per layer. Each row has an on/off switch, a **ROLL** button that
randomises just that layer, a waveform preview rendered by the same code that plays it, and its knobs.

| Layer | Knobs |
|---|---|
| **Transient** | Level, Tone, Decay (the crack) |
| **Body** | Level, Tune, Drop, Decay, Metal (the pitched thump) |
| **Noise** | Level, Tone, Decay, Ring (the tail) |
| **High** | Level, Tune, Sweep, Decay (the metallic zap) |

The control strip on the left has the trigger (Gate Steps, MIDI Note, Input Hit, every 1/4, 1/8, 1/16),
**BUILD** (rolls all four layers), **FIRE** (audition) and the overall Level.

## Page 4: Drums

Six synthesized instruments, each on one of eight 16-step patterns, locked to the host: **Kick**, **Snare**,
**Hats**, plus **Clap** (three noise bursts and a tail), **Perc** (tuned tom / tribal perc with a pitch drop) and
**808** (long sub boom with a pitch swoop; Tone saturates it). Clap, Perc and 808 start switched off.
Each row: pattern, ROLL, waveform preview, Punch, Decay, Pitch, Tone, Level. The control strip has
ROLL ALL, Level, and a drum clipper with **Clip** and **Knee**. Drums play only while the transport runs.

## Modulation

- **LFO 1**: 1/1–1/32 incl. triplets. Shapes: Sine, Triangle, Saws, Square, S&H, Wonk, Yoi.
  **Depth, Skew, Chaos, Smooth, Phase** knobs.
- **Wub patterns**: the LFO speed changes every beat over two bars (Riddim Roll, Gallop, Triplet Flip,
  Speed Up, Tearout, Half & Half, Stutter Step, Wonk Walk).
- **LFO 2**: independent rate and shape with five depth knobs (Drive, Cutoff, Comb, Vowel, Volume pump).
- **Envelope follower** on the wobble filter.

## Forge and Mutate

- **FORGE** builds a new patch from one press in the selected style: Riddim, Tearout, Wonky or Gunshot.
  Your Input, Output and Mix are kept.
- **MUTATE** nudges every sound-shaping knob slightly to give a variation of the current patch.

## Displays

- **Goo visualizer** (centre): one floating mass of black, wet goo, raymarched on the GPU at the screen's
  native resolution, so it is as sharp as the display allows (including 4K). It moves slowly on its own;
  the music pushes it around. Bass stretches it and makes the drip sag, mids pull its lobes further out,
  highs raise soft bumps on the skin, every hit snaps it outward and lights its rim, LFO 1 and LFO 2 drag
  the lobes around, and it grows as a riser builds. The glow along the bottom is the spectrum. Drag to
  rotate it, double-click to recentre. If the GPU path cannot start, a CPU display takes its place.
- **Particles visualizer** (switch with **GOO / PARTICLES** in the bar above the visual): tens of
  thousands of GPU particles with motion trails and bloom, rendered at native resolution. Four shapes,
  picked in the **Shape** menu or cycled every 24 s on **Auto**: 2D **Flower** (layered rose petals around a glowing core ring), **Portal** (a ring with a star at its heart
  in a field of dust), **Ribbon** (folding iridescent sheets) **Bloom** (organic superformula shapes), **Galaxy** (spiral arms) and **Lotus** (overlapping petal
  rings), plus rotating 3D forms: **Knot** (torus knot), **Sphere** (bulges with the spectrum), **Helix**
  (double helix) and **Tunnel** (rings flying towards you).
  Bass swells the shape, mids stir it, highs make it sparkle, every hit bursts it outward, and petals and
  the ring bulge where the spectrum is loudest. Colours: Iridescent, Theme, Neon Rose, Gold Nebula.
  Click it (or **NEXT SHAPE**) for the next shape. **POP OUT** (or double-click) opens the current
  visualizer in its own window, for a second screen or full screen.
- **LFO 1** shape with live playhead, current rate and the wub-pattern slots.
- Per-module displays: distortion curve, comb note name and cents, vowel position, live filter curve,
  OTT band meters, gate steps, in/out meters.
- **Tip bar**: hover any control for a plain-language explanation and suggested settings. Small knobs show
  their value in place of their name while you hover or drag.

757 factory presets across 18 categories. Among them is a modern tearout pack: a clean, loud sub under heavy mids that never stop moving (talking formants, choppy gates, metallic combs, ring-mod grit, pitch dives, wook whistles and mainstage yoi). The window is resizable (drag the corner); the size is remembered.

## Page 5: MOD (modulation)

A Phase Plant / Serum-style modulation system.

- **Mod matrix**: 8 slots, each routing a **source** to a **destination** with a bipolar **amount** (a share of
  the destination's whole range). 36 destinations across every module, with a live meter per source.
- **Sources**: LFO 1, LFO 2, **Step Seq**, **Envelope** (input loudness), **Random** (tempo-synced S&H with
  smoothing), Gate, Riser, and the six macros.
- **Step sequencer**: 16 steps you draw with the mouse, tempo-synced rate, Length (1-16 steps, for patterns
  that drift against the bar), Glide, and RANDOM.
- **Drag to modulate**: drag the crosshair handle on LFO 1, LFO 2, Step Seq, Envelope or Random onto any knob
  to create a route at +35%. Modulated knobs show a white ring and dot at their real, moving position.
  **Right-click** a knob to change the amount, remove a route, or open the matrix.
- Audio is processed in 32-sample slices, so modulation is smooth at any host buffer size.

## Page 6: RACK (finishing effects)

![Rack page](screenshot-rack.png)

Six effects in signal order, after the spectral stage and tape and before Ensemble and Space:

- **Crush**: sample-rate reduction (400 Hz - 44.1 kHz) with **Jitter** (uneven hold lengths) and **Bits** (2-16).
- **Ring Mod**: sine-to-square carrier (5 Hz - 5 kHz) with random **Drift**.
- **Freq Shift**: single-sideband (Bode) shifter, +-1500 Hz, with **Feedback** spirals and **Spread** (left and
  right shift opposite ways).
- **Transient**: boost or soften the **Attack** and **Sustain** of every hit, stereo-linked.
- **Glitch**: tempo-synced slice repeat. Every 1/4, 1/8 or 1/16 it rolls **Chance**; on a hit it loops the slice
  that just played (1/8 down to 1/128), with **Reverse** chance and **Pitch**. The display shows the last 16 steps.
- **Tape Stop**: slows the sound to a stop over **Time** with a **Curve**, either while **STOP** is on (automate it
  or map it to a MIDI button) or automatically at the end of every 1, 2 or 4 bars.

Crush rate and bits, ring freq and mix, shift Hz and mix, transient attack and sustain, and glitch chance and
mix are all mod-matrix destinations. FORGE sometimes adds one rack effect to a new patch.

## Page 7: LOOP (looper, granular, auto-pan)

![Loop page](screenshot-loop.png)

- **Looper**: switch **LOOP** on to loop the last **Length** (1/16 to 2 bars), locked to the beat grid so it
  stays in time even if you engage it off the beat. **Trigger** can also loop automatically at the end of every
  2 or 4 bars (instant fills) or on beat 4 of every bar. **Speed**: Forward, Reverse, Half speed, Double,
  Half reverse. **Fade** makes each repeat quieter. The display shows the captured loop and its playhead
  (or, while waiting, what LOOP would capture).
- **Scatter**: granular processing of the last 3 seconds. **Size**, **Density**, **Pitch**, random pitch
  **Spread**, **Spray** (how far back grains start), **Reverse** chance and **Mix**; **FREEZE** stops recording
  for frozen textures. Each live grain is drawn as a dot (time back vs pitch).
- **Auto-Pan**: tempo-synced pan or tremolo with any LFO shape, plus a **Haas** delay for width.

Order: rack -> Scatter -> Looper -> Auto-Pan -> Ensemble -> Space.

## More modulation: LFO 3 and Drunk

Two more sources on the MOD page, each with a drag handle: **LFO 3**, a slow tempo-synced LFO (up to 4 bars
per cycle), and **Drunk**, a free-running smooth random walk (Rate, Step). Scatter size, density, pitch, spray
and mix, Looper fade and mix, and Auto-Pan depth are new mod destinations (54 in all).

**Particle colour themes:** Iridescent, Theme, Neon Rose, Gold Nebula, Cycle (drifts through the rest), Ember,
Ocean, Aurora, Toxic, Vaporwave, Blood Moon, Glacier, Royal, Sunset, Bioluminescent, Silver and Rainbow.

![Particle colour themes](screenshot-particle-themes.png)

## DRAW page (drawable envelopes and key curve)

**12 Draw envelopes.** Draw any shape you like. You're not limited to attack-decay-sustain-release. Each one is a mod source (**Draw 1–12**) with a drag handle (D1–D12), so drop it on any knob.
- **Editing:** click to add a point, drag to move it, double-click to delete. Alt-drag a segment to bend it into a fast or slow curve, and Shift-drag (or turn on **PENCIL**) to draw freehand. Hold Ctrl while dragging to place points off the grid.
- **Right-click menu:** starting shapes (Pluck, Swell, Ramp, Triangle, Stairs, Bounce, Wobble, Chop, Double Hit, Wave, Scatter and more), snap grid, flip, reverse, copy/paste and reset.
- **Trigger:** **Sync Loop** follows the song position. **MIDI Note** restarts on every note-on. **Audio Hit** restarts on transients in the incoming audio, so a drawn shape can follow your drums or plucks without any MIDI. Set how easily hits fire with **Audio Hit Sensitivity**.
- **Length:** 1/16 to 8 bars, locked to tempo. **Loop** keeps a note- or hit-triggered shape cycling. **Smooth** rounds off steps so they don't click.

**Key curve.** Draw how the last played MIDI note maps to a level. It's a mod source called **MIDI: Key Curve**, with the KC handle.

**Character panel** (for the bass synth; turn the synth on from the SYNTH page):
- **Engine:** seven voice characters applied to every voice separately, so chords keep their own grit: Clean, Analog, Digital, Tube, Fold, Grit and Crushed. **Character** sets how strong it is.
- **Glide Mode:** **Last Note** slides from the previous note. **Voice Lead** is a polyphonic glide: each note of a new chord slides from the nearest note of the last chord. **Rise** and **Dive** slide in from an octave below or above.
- **3-Band amp envelope:** the low, mid and high bands of every note get their own decay and sustain, so a sub can hold while the top plucks away.
- **DNA:** mutates the synth voice and all drawn curves around the current sound. **DNA Amt** sets how far it strays. Press it again to explore more variations, and use Undo to go back.
- **One-shot export:** every MIDI note you play is captured with all effects applied. Drag the tile straight onto a DAW track, or click it to save the WAV to `Documents\Ripsaw\One-Shots`.

Draw curves are saved with your project and with user presets. Factory presets reset them to the default shapes. The 8 **Draw:** presets (in Modulation) are ready-made examples.

## 4K Visualizers (GOO, PARTICLES, INK, MYCELIUM, BIOLUME, AETHER)

Six audio-reactive GPU simulations on the VISUAL bar, also available in the pop-out window and standalone **Ripsaw Visuals** (keys `1`–`5` switch **Particles**, **Ink Bloom**, **Mycelium**, **Abyssal Biolume**, **Aetherium**):

- **GOO (`LiquidGL`)**: native-resolution raymarched liquid-chrome ferrofluid with 3-octave surface flow, prismatic Fresnel dispersion, subsurface neck glow, caustic floor ripples and soft specular halo.
- **Particles**: 85,000 luminous particles (130,000 in pop-out and 4K standalone) with golden-angle bokeh bloom, hue-preserving tone mapping and interactive drag-vortex gravity.
- **Ink Bloom**: a 2K MacCormack fluid simulation (vorticity confinement + curl ambient flow, 28 Jacobi passes, 3-point liquid silk lighting, separable Gaussian bloom). Bass pours & pushes, mids tighten curls, highs spark iridescent micro-tendrils, hits bloom spiral rosettes, and dragging stirs & paints fresh ink. RESHUFFLE pours fresh streams.
- **Mycelium**: 102,400 slime-mould agents (200,700 in pop-out and 4K standalone) weaving 3D-lit trails and glowing inter-colony synaptic junctions across a 1.5K–2K trail canvas. Drag to paint nutrient pheromones; click / RESHUFFLE restarts from a new colony layout.
- **Abyssal Biolume**: native 4K volumetric raymarched translucent glass medusae & deep-sea organisms (**Crown Medusa**, **Ribbon Siphonophore**, **Abyssal Lotus**, **Comb Ctenophore**) with Beer-Lambert subsurface scattering, volumetric god-rays, and bokeh marine snow. Drag to orbit & bend currents with water flow; SPECIES morphs smoothly between organisms.
- **Aetherium**: real-time wave-membrane & Chladni standing-wave PDE refracted at native 4K into true RGB chromatic-dispersion cathedral caustics and 3D silk aurora curtains (**Cathedral Caustics**, **Liquid Aurora**, **Cymatic Silk**, **Opal Refraction**). Drag to ripple the optical membrane; CRYSTAL switches optical regimes.
- **Colour themes** (shared across Ink, Mycelium, Biolume, Aetherium): Cycle, Neon, Theme, Bioluminescent, Ember, Aurora, Glacier, Toxic, Royal, Blood Moon, Silver and Vaporwave. Changing theme cross-fades smoothly.

![Mycelium colour themes](screenshot-mycelium-themes.png)
## Page 8: DROP STUDIO (Drop & Riser Studio)

A dedicated build-up, pre-drop transition and drop impact designer, available alongside the quick **RISER** panel:

- **Timeline & Transport**: interactive bar-synced timeline with live playhead, curve-tension dragging, pre-drop gap resizing and one-click drop audition. **PLAY** auditions the full build into Beat 1 even when the DAW is stopped, **DROP** previews the final beat and impact, and **ARM** queues a bar-synced 1-shot build. **MIDI Note** mode triggers full builds on notes `C3+` and instant key-tuned drop impacts below `C3`.
- **5 Sculpted Layers** (each with its own power switch, mode selector, **ROLL** generator and live waveform preview):
  - **Tone**: SuperSaw, infinite-climbing **Shepard**, FM Siren, tension Chord and accelerating Laser, locked to **Key** with vibrato/tremolo pulse and LP sweep.
  - **Noise**: White Air, Pink Wash, Jet Flange, key-tuned Metal Wind and accelerating Static, plus **Pre-Drop Suck** reverse suction.
  - **Roll**: tempo-locked accelerating drum builds (`1/4` up to `1/64`) in Snare Roll, Kick Build, Tearout Gun, Triplet and Hybrid Kit modes.
  - **Drop FX**: sweeping high-pass, track stutter, pre-chain pitch climb, stereo width morph, **Washout** reverb (`Tail: Cut / Ring / Duck`), **Drop Lift** (`-dB` build / `+dB` drop punch) and 5 **Pre-Drop Gap FX** (`Mute Cut`, `Tape Brake`, `Rev Suck`, `Filter Slam`, `Fakeout`).
  - **Impact**: key-tuned mono Sub Boom + Crash, Tearout Slam, Cinema Braam (5-voice brass chord), Laser Drop and Rev Impact with sweeping stereo Downlifter.
- **Studio Forge & 24-Bit WAV Export**: one-click **FORGE** across 6 styles (Festival, Tearout, Riddim, Cinema, Shepard, Fakeout) and **WAV** export for bouncing normalized 24-bit stereo stems (Full Build + Drop, Riser Only or Drop Impact Only).

## Page 9: SYNTH (Playable Dual-Wavetable Bass Synth + Companion `Ripsaw Synth.vst3`)

Ripsaw includes a full polyphonic/mono **Bass Synth** at the front of the chain, built as both Page 9 inside **Ripsaw.vst3** (Effect) and as a dedicated MIDI Instrument bundle **`Ripsaw Synth.vst3`** (so you can drop it straight onto an Ableton MIDI track, with optional Sidechain audio routing for Audio-In FM and hybrid filtering):

- **Voice & Playability**: 8-voice **Poly**, **Mono**, or **Legato** with portamento **Glide**, configurable **PB Range** (`±2..24 st`), **SYNTH FORGE** across 6 bass archetypes (Riddim, Tearout, Neuro, Reese, Chord, Pluck), and a hands-free **HOLD NOTE** (`C1–C3`) audition strip.
- **Dual Morphing Wavetables (OSC A & OSC B)**: 12 procedural 16-frame wavetables plus **User WAV** import (auto-sliced into 16 single-cycle frames), 8 real-time warp modes (**FM Other**, **FM Audio-In**, **Hard Sync**, **Bend +/-**, **PWM**, **Wavefold**, **AM/Quant**), and 1–7 voice **Unison** with Detune & Stereo Spread.
- **Sub Direct-Out & Noise/Audio-In Texture**: phase-locked Sub (Sine, Triangle, Saw, Heavy Sub) with **DIRECT OUT** bypass straight to Master/Drop Tools (skipping Distort/Combs/Space), plus Noise/Texture (White, Pink, Metal Grit, Air/Vinyl, Pitch Buzz, Audio-In, User WAV loop) and **IN>FILT** hybrid resynthesis.
- **Dual Per-Voice ZDF Filters & 3 Envelopes**: Serial/Parallel Filter A & B (LP12, LP24, BP12, HP12, Notch, Peak, Comb, Vowel) with live frequency response curve and Keytrack, driven by 3 interactive ADSR envelopes (**Amp 1**, **Filter 2**, **Pitch/Punch 3**) with drag handles for **Env 2**, **Env 3**, **MIDI Velocity**, and **Keytrack** in the Mod Matrix.

## Risers & drops

The Riser (right of the visualizer) builds a drop from one **Rise** control, by hand or automatically over
1, 2, 4, 8 or 16 bars:
**Filter** (low cut sweep), **Stutter** (1/4 up to 1/64), **Noise** sweep, rising **Tone**, **Pitch** climb (up to
+24 st), **Wash** (a reverb that blooms and rings out over the drop), **Width**, **Curve** (shape of the build)
and **Impact** (a sub boom and down-sweeping crash on the drop). "Build & Drop" presets pair a build with a
drop-ready sound.

## Heavy bass (Drop & Sub)

**Octave** (a clean sub one octave down, from a zero-crossing divider), **Weight** (saturated low harmonics
that read on small speakers), **Thump** (low transient boost) and **Focus** (the crossover they work below),
next to Slam, Sub+, Body, Growl, Fizz and Duck. All added low end is mono.

## Presets

Factory presets are grouped in the menu (Riddim & Wubs, Wonky & Vowels, Tearout, Heavy Bass, Modulation, Chillstep, Flowing,
Guns & Chops, Pitch, Spectral, Rack FX, Loop & Granular, Space & Width, Drop & Mix, Drums, Risers & Drops). **SAVE** writes your own
preset to `Documents\Ripsaw\Presets`; they appear under **User**. **A / B** holds two versions of a sound
to compare; Shift-click the other letter to copy the current sound into it.

## Themes

Glass (default), Midnight, Retro, Light, Paper. Same colour tokens as the Pumper app. Saved with the
project and used as the default for new instances.

## Ripsaw Visuals (standalone app)

The particle visualizer also runs on its own, listening to any audio input:
`D:\RipSaw\Ripsaw Visuals.exe` (built to `D:\RipsawBuild\RipsawVisuals_artefacts\Release`).

- **AUDIO INPUT** picks the device and channels. To visualise whatever the computer is playing, choose a
  loopback input such as "Stereo Mix" (enable it in Windows Sound settings → Recording) or your audio
  interface's loopback channels.
- Shape and colour menus as in the plugin. **Click** = next shape, **Double-click / F11** = full screen,
  **Esc** leaves full screen, **H** hides the top bar, **Space** = next shape.

## Build (Windows)

Requires CMake ≥ 3.22 and Visual Studio 2022/2026 with the C++ workload. JUCE is fetched automatically.
Keep the build folder on a short path: MSBuild fails on very long paths.

```powershell
cmake -S D:\RipSaw\Ripsaw -B D:\RipsawBuild -G "Visual Studio 18 2026" -A x64
cmake --build D:\RipsawBuild --config Release --parallel
```

Output: `D:\RipsawBuild\Ripsaw_artefacts\Release\VST3\Ripsaw.vst3`

### Engine test

`RipsawTest.exe` runs every factory preset plus 160 Forge-generated patches through the engine and
fails if any output is non-finite, silent or over +6 dBFS. It also checks user preset save/load, A/B, that the frequency shifter moves
a 1 kHz tone to 1.3 kHz, ring-mod sidebands, tape stop silence, crusher harmonics,
that the mod matrix changes the sound, riser drops, and that Octave adds energy an octave down.

```powershell
D:\RipsawBuild\Release\RipsawTest.exe
```

## Install in Ableton Live

1. Copy `Ripsaw.vst3` to `C:\Program Files\Common Files\VST3\`.
2. Live → Options → Preferences → Plug-Ins → enable **Use VST3 Plug-In System Folders** → **Rescan**
   (hold Alt while clicking for a full rescan).
3. Browser → Plug-Ins → VST3 → **Ripsaw Audio → Ripsaw**.

To fire the GunSmith from MIDI: set its trigger to **MIDI Note**, create a MIDI track, and set that
track's **MIDI To** to the audio track holding Ripsaw. The played note sets the gun's pitch.

The LFOs, wub patterns and gate lock to Live's transport. When Live is stopped they free-run at the
session tempo.

## License

Ripsaw is free software, released under the GNU General Public License v3.0; see [LICENSE](LICENSE).
It is built on [JUCE](https://juce.com), used under JUCE's AGPLv3 open-source licence. GPLv3 code
may be combined with AGPLv3 code, so builds of Ripsaw are covered by the AGPLv3 terms as well.

# MUSCINAE — User Manual (v1.0.0)

*An experimental granular multi-effect by trockenmoos.*

---

## 1. Quick start

1. Insert MUSCINAE on an audio track or a send/return bus.
2. Pick a preset (centre of the header) or an **engine** on the left.
3. Play. Turn the six big **macros**. Each does something meaningful in every engine.
4. Hit **FREEZE** when you hear something you like, then keep turning knobs. The frozen material stays alive.
5. Press **INSPIRATION** for a new, musically coherent configuration. Lock what you want to keep.

On a send bus, set MIX to 100 %. On an insert, 30–60 % is a good start.

---

## 2. Signal flow

```
input ──┬──────────────────────────────────────────────── dry ──┐
        │                                                        │
        └─(+)── capture memory (14 s, freeze-aware) ─┐           │
          ▲                                          ▼           │
          │                            ACTIVE ENGINE (1 of 8)    │
          │                                          │           │
          │                     wet tone ◄───────────┘           │
          │                         │                            │
          └── feedback path ◄───────┤                            │
     (tone · drive · route ·        ▼                            │
      diffusion · governor)   width (M/S) · space reverb ·       │
                              safety limiter                     │
                                    │                            │
                                    └──────── MIX (equal power) ─┴── OUTPUT
```

* The engines share one **capture memory**: the last 14 seconds of input plus feedback, stored at three
  band-limited resolutions so that fast or upward-pitched playback does not alias.
* HALO and CASCADE also keep their own feedback memories; SPECTRAL works on the live stream.
* Engine changes crossfade over 80 ms, so you can switch engines while playing.
* Everything runs in 32-sample control blocks: modulation, clock and feedback timing are identical in
  every host and at every buffer size.

---

## 3. The macros

| Macro | General meaning |
|---|---|
| **SIZE** | duration: grains, slices, echo time, memory length |
| **DENSITY** | how many events: grains per second, transformed steps, overlap, partials |
| **MOTION** | internal movement: scanning, wow & flutter, modulation speed |
| **SPACE** | stereo width, dispersion, diffusion and the global reverb send |
| **PITCH** | transposition (see *Pitch Quantise* below) |
| **CHAOS** | randomness, instability, mutation |

**MIX** blends dry and wet with an equal-power law. **OUTPUT** is the final gain (−24 to +12 dB).

The *Advanced → Engine* page shows exactly what each macro does in the selected engine.

A white dot on a macro ring shows the **modulated** value whenever the modulation matrix moves it.
The small padlock above each macro protects it from INSPIRATION.

**Pitch Quantise** (Advanced → Rhythm):
* *Musical* (default): −24, −19, −12, −7, −5, 0, +5, +7, +12, +19, +24 semitones. The zero zone is twice as wide, so "no transposition" is easy to find.
* *Octaves*: −24, −12, 0, +12, +24.
* *Free*: continuous, finer near the centre.

Modulating PITCH in a quantised mode produces clean melodic jumps instead of glides.

---

## 4. The engines

### 01 PARTICLE — micro-granular cloud
Grains of 5–500 ms are continuously drawn from the recent past.

| Control | |
|---|---|
| Position | how far back grains are taken (0–2.5 s) |
| Pos Random | random spread of the read position |
| Pitch Random | chance of a grain jumping to another interval (octaves and fifths first; wider leaps at higher values) |
| Reverse | probability of reversed grains |
| Dispersion | stereo scatter |
| Envelope | morphs Gauss → Hann → Tukey → **Percussive** → **Swell** |
| Clocked | *on*: grains fire as bursts on the clock grid (DENSITY = grains per step) |

Tips: Clocked + Envelope around 75 % turns any input into granular percussion. Long grains, low density and high Pos Random give a slow pointillist haze.

### 02 FRAGMENTS — rhythmic slice sequencer
A 16-step probabilistic sequencer on the global *Division* grid. On each step it either streams the live
signal or applies one of: **Repeat** (stutter, which can hold over several steps), **Skip** (gap),
**Shuffle** (an earlier step from history), **Reverse**, **Ratchet** (2/3/4/6 retriggers).
DENSITY sets the chance that a step is transformed; the weights decide which action. *Gate* shortens
slices for staccato. CHAOS slowly mutates the pattern bar by bar; *Pattern* (Rhythm tab) is the seed.
The same seed gives the same pattern.

### 03 HALO — shimmering pitched echoes
Echoes pass through pitch-shifting voices inside a diffused feedback loop.
*Voices*: Octave Up, Octave Down, Octaves ±, Fifth, Fourth, Fifth + Octave, Fourths & Fifths, Choir.
*Shimmer* blends plain repeats with the pitched voices; *Window* sets the shifter grain (short = grainy,
long = smooth); *Damping* darkens the loop. SIZE picks the echo time (1/16 to 1 bar). Changing it glides like tape.
With **FREEZE**, the loop becomes a lossless, slowly diffusing hold, while the pitched voices keep sounding on top.

### 04 MEMORY — tape heads in the past
One to four playback heads wander through up to 10 s of memory (SIZE) at a tape speed set by PITCH and
*Speed*. *Head Spread* detunes the heads against each other (½×, 2×, ¾×). On clock steps, heads may
**jump** to a random point and flip direction (*Jumps*, *Reverse*). *Degrade* adds saturation, high
loss, wow & flutter, dropouts and faint hiss under the signal.

### 05 CASCADE — multitap granular delay
Up to 16 taps on the musical grid, each made of grains with its own pitch.
*Spacing*: Even, Dotted, Accelerate, Decelerate, Euclidean, Scattered (seeded).
*Tap Pitch*: Unison, Rising, Falling, Octaves, Fifths, Random Scale.
DENSITY sets grain overlap: sparse gives distinct granular echoes, dense gives smooth pitched repeats.
*Feedback* recirculates the taps (pitched taps climb or fall with every pass), *Ping-Pong* alternates
taps and feedback between channels, *Jitter* humanises timing.

### 06 SPECTRAL — phase-vocoder spectra
A phase vocoder (2048-point FFT at 44.1/48 kHz, larger at higher rates).
*Smear* blurs the spectrum over time, *Decay* lets every partial ring out, *Blur* smears across frequency,
*Scramble* randomly modulates and swaps bins, *Shift* adds fine spectral shifting on top of PITCH.
DENSITY works as a partial gate: low values leave only the strongest partials, a crystalline skeleton.
With **FREEZE**, the spectrum is held with true phase advance, so it keeps singing instead of buzzing.
*Freeze Morph* blends the frozen spectrum with the live input.

### 07 BLOOM — evolving ambient textures
Long soft grains (80–1500 ms) from deep in the memory feed a modulated 8-line reverb network
(*Tail* 1.5–30 s). *Evolve* lets density and grain length wander on their own. *Harmony* chooses the
pitch set (Unison, Octaves, Fifths, Suspended, Minor, Major, Cluster), *Pitch Diffuse* detunes grains,
*Darkness* filters grains and tail, and *Depth* sets how far back the cloud reaches.

### 08 CHAOS — probability glitch lab
Events fire on the clock (DENSITY = 1–4 per step) with a probability set by CHAOS. Each event picks one of:
**micro-loop** (5–250 ms, captured live), **pitch jump** (½×, 2×, 1.5×, ¾×, fourths… sometimes reversed),
**dropout**, or a **crush burst**. *Transient* captures and loops attacks the moment they happen.
*Bit Crush* and *Downsample* run continuously and are deliberately aliasing.

---

## 5. FREEZE

FREEZE stops recording into the memory (with a 20 ms fade, so no clicks) and lets the engines keep
working on what was captured:

* grain engines roam through the frozen window instead of replaying a loop;
* HALO's loop turns into a lossless diffused hold;
* SPECTRAL holds the spectrum with living phases and per-bin wobble;
* MEMORY's heads keep travelling and jumping inside the frozen tape;
* FRAGMENTS and CHAOS sequence and glitch the frozen material.

Pitch, size, position, density, reverse, spectral settings and all modulation stay active. Releasing
FREEZE fades recording back in.

---

## 6. Rhythm (Advanced → Rhythm)

* **Follow host tempo**: on = host BPM and transport position. When the host is stopped, the clock
  free-runs at the host tempo, so the effect works while you play live.
* **Internal BPM**: used when host sync is off.
* **Division**: 1/64 to 4 bars, including triplets and dotted values. It drives FRAGMENTS, CASCADE, CHAOS, MEMORY jumps and clocked PARTICLE.
* **Swing**: delays every second step. **Humanize**: random lateness of up to 18 ms.
* **Probability**: global chance that a rhythmic event happens.
* **Pattern**: seed for FRAGMENTS' sequence and CASCADE's scattered/random-scale taps. *New Pattern* rolls one.
* **Wet Tone**: tilt filter on the wet signal.

The 16 dots in the visualiser show the current clock step.

---

## 7. Modulation (Advanced → Modulation)

Sources:
* **LFO 1 / LFO 2**: Sine, Triangle, Saw, Square, Stepped, Smooth Random. Free (0.01–20 Hz) or synced to a division.
* **Drift**: three random walks at golden-ratio related rates, so it never repeats.
* **S&H**: a new random value on every clock division, with adjustable slew.
* **Envelope**: input level follower (attack, release, sensitivity).

**Matrix**: 6 slots of source → destination × amount (bipolar).
Destinations: Size, Density, Motion, Space, Pitch, Chaos, Position, Feedback, Tone, Mix.
*Position* is an extra offset for read position and depth in PARTICLE, BLOOM, CASCADE and others.

The default patch already routes Drift → Position and LFO 1 → Space, gently, so sounds evolve.

---

## 8. Feedback (Advanced → Feedback)

The wet signal can feed back into the engine input and its memory:

*Amount* · *Route* (Direct, Diffuse, Shimmer +12, Sub −12, Cross L/R, Reverse) · *Tone* (tilt) ·
*Saturation* · *Diffusion*.

A **stability governor** watches the loop's RMS level and gently pulls it down above about −8 dBFS.
Its meter is on the Feedback page. Even at 100 % with full drive, the sound blooms instead of running
away. Tested on every route.

---

## 9. INSPIRATION

Choose a mode and press **INSPIRATION**:

* **SUBTLE**: nudges the current sound; never changes engine, rhythm or routing.
* **EXPERIMENTAL**: may switch engine (50 %), re-rolls rhythm and two modulation slots, sets new feedback.
* **EXTREME**: anything goes, within musical safety bounds (feedback, crush depth, mix range).

**Locks** (padlocks on the macros, or the Random tab) protect: Engine, each macro, Mix & Output,
Rhythm, Modulation, Feedback and Engine Detail. Output level is locked by default and is never randomised.

Each result gets a generated name, for example *Lichen Thread \**, which you can save as a user preset.

---

## 10. Presets

Factory presets (header, or the arrows to step through them). *Save* stores a user preset as a
`.muscinae` file:

* Windows `%APPDATA%\trockenmoos\MUSCINAE\Presets`
* macOS `~/Library/trockenmoos/MUSCINAE/Presets`
* Linux `~/.config/trockenmoos/MUSCINAE/Presets`

| Category | Presets |
|---|---|
| Ambient Landscapes | Lichen Fog (BLOOM) · Moss Cathedral (HALO choir) · Morning Dew (PARTICLE) · Slow Spores (SPECTRAL) |
| Rhythmic Glitches | Broken Lattice (FRAGMENTS 1/16) · Stutter Garden (FRAGMENTS + S&H pitch) · Data Moss (CHAOS) · Skip Signal (swung FRAGMENTS) |
| Granular Percussion | Seed Rattle (clocked PARTICLE) · Pebble Swarm (percussive grains) · Woodpecker Taps (accelerating CASCADE) · Transient Cutter (CHAOS transient loops) |
| Cinematic Textures | Glacier Halo (octaves ±) · Distant Machines (MEMORY + sub feedback) · Ember Rise (CASCADE fifths) · Sub Bloom (BLOOM −12) |
| Experimental Drones | Infinite Lichen (SPECTRAL decay) · Choir of Pipes (HALO + shimmer feedback) · Drone Mycelium (BLOOM 30 s tail) · Feedback Spiral (PARTICLE in a shimmer loop) |
| Melodic Fragments | Fifth Bloom Echo · Octave Sprinkles · Arp Fragments (LFO-stepped pitch) · Lullaby Tape (+5 tape) |
| Tape & Memory | Worn Cassette · Reverse Diary · Half-Speed Dreams · Loop Archive |
| Unpredictable Chaos | Static Swarm · Mutant Pollen · Spectral Shatter · Rogue Cascade |

The presets differ in *behaviour*, not just values: different engines, clocking, feedback routes and modulation.

---

## 11. The interface

* **Left**: engine selector.
* **Centre**: the microscope. Grains and events appear as particles: horizontal = how far in the past the
  material lies (now on the right, 3 s on the left), vertical = pitch (octave lines), colour drift =
  stereo position. Thin threads connect successive events. Below, the **memory filament** shows the
  capture buffer (it turns frost-blue and breathes while frozen). Bottom right: stereo field.
* **Right**: FREEZE, INSPIRATION and its modes, IN / WET / OUT meters.
* **Bottom**: the six macros, MIX and OUTPUT.
* **ADVANCED** (header): Engine, Modulation, Rhythm, Feedback and Random tabs.
* The window scales freely (bottom-right corner) and keeps its proportions.
* Double-click any knob to reset it.

---

## 12. Technical notes

* Sample rates 44.1–192 kHz; mono→stereo, mono→mono and stereo→stereo layouts.
* Zero reported latency (SPECTRAL's wet path has an inherent FFT delay).
* Anti-aliasing: band-limited memory levels for fast heads, pre-filtered pitch shifters, cubic
  (Hermite) interpolation, windowed loops and crossfaded jumps everywhere (except CHAOS crush/downsample, where aliasing is the point).
* Silence is handled cleanly: grain engines go to digital silence, tails decay, hiss only appears under signal.
* Denormal protection, no allocation and no locks on the audio thread.

---

*MUSCINAE v1.0.0 · trockenmoos audio plugins · code written with Claude (Anthropic) from concept and testing by trockenmoos.*

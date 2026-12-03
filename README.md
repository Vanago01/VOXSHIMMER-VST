# VOXSHIMMER — Ethereal Vocal Designer

*Turn a human voice into an infinite atmosphere.*

VOXSHIMMER is a creative vocal effect (VST3 / AU / Standalone) written in C++20 with JUCE.
Eight engines — a shimmer reverb, a spectral processor, an eight-voice octave cloud, reverse
and granular engines, a modulation matrix, a stereo stage and a tone section — work on one
voice at the same time, with a handful of large controls on top and a detailed page for each
engine underneath.

![VOXSHIMMER](docs/voxshimmer-main.png)

The interface is the sibling of DLAY's: a white instrument with windows onto deep space. The
body — lacquered cards, dials with anodised skirts that run from pink to ice blue across the
instrument, dark glass in a rim — is modelled and rendered in Blender; everything that moves
is drawn on top of it.

## Download

Installers for Windows and macOS are free for members of VBEATS and are handed out on the
VBEATS website, next to DLAY's. On Linux, or if you would rather build it yourself, the
source in this repository builds in a few minutes: see [Building](#building).

## Updates

When a window of the plug-in opens, it asks the VBEATS website which version is the newest
(`<site>/api/plugins/voxshimmer/latest`, at most every six hours; the answer is remembered in
`VBEATS/VOXSHIMMER-updates.settings`, next to the plug-in's other settings). If the website
has a newer one for this system, a notice comes down over the display:

![The notice of a newer version](docs/voxshimmer-update.png)

**LATER** puts it off for a day. **UPDATE** opens the plug-in's page on the website at the
download, with the steps (download, close the DAW, run the installer; presets and projects
stay as they are), and the notice stays away for the rest of the session. The question
carries nothing about the person asking: no account, no computer, no music. Without internet
the plug-in simply says nothing, and Linux builds do not ask (the website has no Linux
installers).

To publish an update:

1. Raise the version in `CMakeLists.txt`: `project(VOXSHIMMER VERSION 1.1.0 ...)`.
2. Push. The workflow builds `VOXSHIMMER-1.1.0-Windows.zip` and `VOXSHIMMER-1.1.0-macOS.zip`
   and keeps them in the draft release.
3. Upload both to the `voxshimmer` folder of the website's `plugin-files` bucket (Supabase →
   Storage), names unchanged.

Within a few minutes the website offers the new version, and every copy of VOXSHIMMER that
has the update check (1.0.1 and later) shows the notice the next time its window opens.
1.0.0 has no update check: its owners get 1.0.1 the usual way, from the website.

## What is in it

| | Engine | What it does |
|---|---|---|
| 01 | **Shimmer reverb** | Nine algorithms (Large Hall, Cathedral, Infinite Space, Cloud, Bloom, Shimmer Chamber, Dark Ambient, Vintage Plate, Frozen Atmosphere). A four-step diffuser into a sixteen-line feedback network with three-band decay, early reflections, pre-delay and a modulated tail. Three pitch-shifted layers feed the tail back into itself, each with its own interval and feedback. |
| 02 | **Spectral shimmer** | Works on the partials of the voice: sustain and smear, freeze (all of it or any of four bands), shift, frequency-dependent stretch, redistribution, added octave and twelfth, band-by-band motion, and diffusion that dissolves a note into its colour. |
| 03 | **Octave cloud** | Up to eight transposed copies of the voice from one phase-locked analysis, with the formants measured and put back: a layer an octave up is the same singer, not a smaller one. Pitch, fine, level, pan, delay, formant and filter per layer. |
| 04 | **Reverse atmosphere** | Up to six overlapping streams play the recent past backwards under swell envelopes; reverse shimmer, feedback, host-tempo lengths and freeze. |
| 05 | **Granular cloud** | Eleven seconds of memory played as grains in seven modes (Smooth, Scattered, Frozen, Reverse, Rhythmic, Random, Atmospheric). |
| 06 | **Modulation** | Four LFOs (seven shapes, one of them drawn by hand, tempo sync, phase, smoothing), an envelope follower and a random source, routed to thirteen destinations in a matrix. Sources can be dragged onto a column or onto a dial. |
| 07 | **Stereo space** | Mid/side width below and above a crossover, decorrelation that vanishes in mono, asymmetric reflections, auto-pan, rotation, depth, position, independent left/right movement, and a guard that keeps the side from outweighing the mid. |
| 08 | **Tone & texture** | High- and low-pass with resonance, four-band EQ, three saturation types, tape colour, harmonic enhancer, bit and rate reduction, a noise layer that follows the sound — and a separate, smaller chain for the dry voice. |

On top of the engines:

- **Infinite Bloom** — one dial that lets the tail build slowly into an endless texture; a gain
  control inside the reverb and level-dependent damping keep it from getting loud or harsh.
- **Dream** — one dial for shimmer, reverse, spectral diffusion, pitch layers, grains and
  stereo movement together.
- **Frozen Universe** — the FREEZE key catches the spectrum of the wet signal and holds it
  for as long as it is lit, while everything else keeps running: you sing over it. Snapshot
  or gathering, with sustain, release, pitch and motion of its own.
- **Vocal to Pad** — crossfades the dry voice into a sustained pad made of the spectral
  engine, grains, pitch layers and reverb.
- **Evolve** — a curve you draw, one cycle long (bars of the host or seconds), that eight
  targets follow at once.
- **Morph** — an XY pad between four stored states of the whole plug-in.

Around it: three routings (parallel, cascade in any order, post-reverb), a send and a level
per engine, independent dry and wet levels, wet-only, ducking from the voice or from a
side-chain input, 2x / 4x oversampling of everything that bends the waveform, A/B, undo and
redo, a searchable preset library with favourites, and MIDI learn.

**338 parameters, all automatable. 128 factory presets** in six categories (Ethereal Vocals,
Cinematic, Ambient, Electronic, Experimental, Subtle Mixing).

| | |
|---|---|
| ![FREEZE held, MORPH on](docs/voxshimmer-freeze-morph.png) | ![The preset library](docs/voxshimmer-presets.png) |
| ![Spectral shimmer](docs/voxshimmer-spectral.png) | ![Modulation matrix](docs/voxshimmer-mod.png) |
| ![Evolve](docs/voxshimmer-evolve.png) | ![Routing](docs/voxshimmer-routing.png) |

### Things worth knowing

- The plug-in reports **no latency**: the dry voice passes without delay (and bit for bit
  when its own tone controls are at rest). The pitch and spectral engines need to look at a
  window of sound; that delay (43 ms for the cloud, 85 ms for the spectral engine at 48 kHz)
  stays inside the wet signal, where it is part of the effect.
- Audio is processed in 32-bit floating point; the builds are 64-bit.
- **MIDI learn** (right-click any control) works where controllers reach the plug-in as
  MIDI: the standalone app and Audio Unit hosts. In VST3 the same would cost two thousand
  extra host parameters, and every VST3 host can link its own controllers to plug-in
  parameters — FL Studio: right-click the control in the wrapper, *Link to controller*.
- A wet signal that would leave above full scale is bent back smoothly; the dry voice is
  never touched by that.
- **Nothing steps.** A control that leaps - a click on a dial, a square LFO, a jump in
  automation - is followed over a few hundredths of a second: filters move their
  coefficients sample by sample, levels and amounts are ramped, delay times are travelled
  to like a tape head. Switches that change the signal path (routing, engine order, a
  section on or off) change over inside a 12 ms dip of the wet signal, and a preset change
  fades the wet signal out, clears it and lets it start again while the dry voice glides
  to its new level. The tests leap every one of the 338 parameters there and back in the
  middle of a sound, and step through all 128 presets, to hold it to that.

## Building

Requirements: CMake 3.22+, a C++20 compiler (Visual Studio 2022 on Windows, Xcode 14+ on
macOS, GCC 11+ or Clang 14+ on Linux). JUCE 9.0.5 is fetched by CMake.

```
cmake -S . -B build -DCMAKE_BUILD_TYPE=Release
cmake --build build --config Release --parallel 4
ctest --test-dir build -C Release --output-on-failure
```

The plug-ins end up in `build/VOXSHIMMER_artefacts/Release/` (`VST3`, `Standalone`, and `AU`
on a Mac).

| Option | Default | |
|---|---|---|
| `VOX_JUCE_TAG` | `9.0.5` | JUCE version to fetch |
| `VOX_JUCE_PATH` | | use a JUCE checkout that is already on disk |
| `VOX_BUILD_TESTS` | `ON` | `VOX_Tests` (headless DSP and preset tests) and `VOX_UiSnapshot` |
| `VOX_BUILD_HOST_CHECK` | `OFF` | `VOX_HostCheck`: loads the built VST3 the way a DAW does |
| `VOX_COPY_PLUGIN` | `OFF` | copy the plug-ins into the system plug-in folders after building |
| `VOX_ENABLE_LTO` | `OFF` | link-time optimisation |
| `VOX_SITE_URL` | `https://beat-website-q7eq.vercel.app` | the VBEATS website, asked for updates |

`.github/workflows/build.yml` builds and tests Windows, macOS (universal, with the Audio
Unit) and Linux on every push, makes the installers (Inno Setup, a macOS package) and keeps
them as a draft release — the same pipeline as DLAY's.

## Tests

`VOX_Tests` runs the plug-in the way a host does and measures what comes out: decay times
against the DECAY dial, smoothness of every reverb algorithm's tail, pitch accuracy of the
cloud and of the spectral shift, stability with every feedback at full and with an endless
decay, levels of every engine against the voice, every factory preset (ids, ranges, level,
uniqueness), session state, bypass, every parameter moving at once, clicks (27 switches of
the signal path at three sample rates, every preset change, every parameter leaping to the
far end of its range and back while a chord sounds), and processor load.
`VOX_Tests --render <folder>` also writes WAV files to listen to; `--quick` runs a shorter
version, `--only <group>` one group, `--jump <text> --trace` and `--change <from> <to>` look
at one leap or one preset change millisecond by millisecond.

The `updates` group checks the update notice against a small web server of its own: what is
asked and sent, what is remembered, LATER and UPDATE, answers that are not answers, and that
closing the last window calls a question off at once. With `VOX_LIVE_UPDATE_CHECK=1` in the
environment it also asks the real website (Windows and macOS; the workflow does).

`VOX_UiSnapshot <folder> [scale]` draws every page of the editor into PNG files without
opening a window (the update notice too).

## The interface art

Everything under `Assets/UI/` is rendered by `Assets/Blender/build_assets.py` (Blender 5.x,
Cycles):

```
blender --background --factory-startup --python Assets/Blender/build_assets.py
```

`Assets/Blender/layout.py` holds the positions and sizes of everything on the faceplate, in
the same logical pixels as `Source/UI/Layout.h`. Move a dial in both, render, build, and the
picture and the controls line up again. `--draft` renders at half size for a quick look,
`--only faceplate,knobs,...` renders a part, `--save file.blend` keeps the scene
(`Assets/Blender/voxshimmer_ui.blend` is the one the shipped art came from).

## Layout of the source

```
Source/Params      every parameter in one table: host layout, engine, presets and editor are built from it
Source/DSP         the engines (header-only building blocks) and VoxEngine, which routes them
Source/Presets     the factory library and the preset manager (user presets are files)
Source/UI          theme, controls, the display, the ten pages, preset browser, MORPH pad, update notice
Source/Update      asks the VBEATS website for the newest version and remembers the answer
Tests              VOX_Tests, VOX_UiSnapshot, VOX_HostCheck
Assets             fonts (Geist, SIL OFL 1.1), rendered art, the Blender scene and scripts
Installer          Inno Setup script (Windows) and package script (macOS)
```

## Licence

VOXSHIMMER is free software under the GNU Affero General Public License, version 3 (see
`LICENSE`). It uses JUCE under the same licence; a closed-source product built from this
code would need a commercial JUCE licence. The Geist typefaces are under the SIL Open Font
License 1.1 (`Assets/Fonts/OFL-Geist.txt`).

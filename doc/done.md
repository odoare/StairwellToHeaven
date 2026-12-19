# Stairwell to Heaven: done

Newest first. Items that came from `todo.md` keep their number.

## GUI size (2026-12-18; not built or tried yet)

A gear in the top bar (`fxme::GuiScaleGearButton`, between the "?" and the
info button, recoloured with the floor in `applyAccent`) opens a small settings
callout with the GUI size, 50 to 200 %: the whole window and everything in it,
saved machine-wide in StairwellToHeaven.settings (`guiScale`) and applied at
once to every open window. The editor derives from `fxme::ScalableEditor`
(FxmeTools, `components/ScalableEditor.h`); the layout code is unchanged.

## The version comes from the git tag (2026-11-18)

The version was set by hand in `project()` (0.1.0), and the macOS installer
fell back to 0.1.0 without a tag. Now `cmake/Version.cmake` reads the latest
`vX.Y.Z` tag (`git describe`): X.Y.Z for the hosts, the full description
in the window (`0.1.0`, `0.1.0-3-gabc1234`, `0.0.0-dev` before any tag),
`-DSTH_VERSION` to override. CMake reconfigures on a commit, checkout or
new tag. `release.yml`: checkouts with tags, a check that a tag run builds
the tag's version, the macOS installer's version from the build. FxmeTools
`TopBar` widens its version area for a long version (a dev build's). Tested
in a throwaway clone: no tag, on a tag, two commits after, the override, a
malformed override, the reconfigure on a new tag and a new commit.

## GUI CPU: a fifth to a half of what it was (2026-11-18)

Reported: about 35 % of a core with the window open in Reaper, then 20 %.
Measured in the standalone, CPU of the GUI thread alone, with a temporary
build (removed) feeding noise bursts every half second, so every animation
runs, and sampling the GUI thread's stacks (eu-stack; perf is not
allowed on this machine). The cost grows with the window's pixels:

| GUI thread, % of one core | 900 x 600 | 1800 x 1200 |
|---|---|---|
| before (whole process, GUI and DSP) | 29 | not measured |
| first pass (caches, below) | 5.3 | 21.7 |
| after | 3.4 | 9.5 |

- Every control and display is cached as an image (`setBufferedToImage`),
  the top bar is opaque.
- The window's light: the backdrop is two pre-rendered layers (stone, and
  the light at full strength blended at the tail's level), repainted only
  where the light reaches (the top 55 %), in 1 % steps; the level glides
  apart from what is drawn, so a slow fade still reaches dark (it stopped
  up to 7 % above before).
- The decay stairs: their light is a pre-rendered gradient blended at the
  tail's level, the steps, grid and read-out an image redrawn only when the
  parameters, colours or size change; only the plot is repainted for the
  light (20 Hz, 2 % steps), only its top edge for Freeze's breathing.
- The early reflections: during the sweep only the circles' squares are
  repainted (the whole view, 30 times a second, was the largest cost); the
  view runs at 20 Hz, the editor's rate, so their repaints share frames.
- Both displays repaint only on a visible change (they repainted at 30 Hz
  in silence); the meters only when what they draw moves (FxmeTools
  `StereoLevelMeter::update`, so every plugin using it gains).

Not checked visually here (no screen capture on this session).

## 1. FxmeTools pin bumped (2026-11-18)

`cmake/Dependencies.cmake` pins FxmeTools `4522ff2` (the glides for
continuous changes), which includes everything this plugin needs:
`TankReverb`, `EarlyReflections`, `TopBar::setTitleImage`, the Freeze and
delay-line fixes. Pinned and CI builds now match the local sibling build.

## Continuous changes: Decay, Pre-delay, mode, Size (2026-11-18)

Changing Decay, Pre-delay or the mode clicked. Measured with two steady
sines through the wet and the output's energy above 6 kHz (a click is
broadband): a Decay jump gave -24 dB under the signal, every mode change
and Pre-delay jump clicked too. Now all stay under -90 dB (`EngineTests`
11, every pair of floors included):

- Decay (FxmeTools `TankReverb`): the loop's gains, the diffusers, the
  modulation depth and the shimmer gains glide per sample (30 ms) instead
  of stepping per block; each gain stays <= 1 along the glide.
- Pre-delay: no more glide (it swept the pitch, and jumped under 2
  samples); a change crossfades between two read heads over 50 ms.
- Mode: the input moves from the old space to the new over 50 ms (a steady
  sound entering an empty space at once started with a click); the new
  space starts at its own size (`reset()` now ends every glide).
- Size: the reflections' taps glide too (FxmeTools `EarlyReflections`),
  and every Size glide is capped at 0.25 samples per sample (a bend of
  about 4 semitones; a big jump takes about a second). Still a faint trace
  above 6 kHz while it moves (-64 to -71 dB): a moving read point's
  interpolation, as in any chorus, not a click.

FxmeTools changed again (`TankReverb.h`, `EarlyReflections.h`,
`CoreReverbTests` 8): the pin needs another bump.

## Fix: output bursts and a reverb stuck silent (2026-11-16)

Seen in Reaper: a very loud burst (Reaper muted the track), then nothing
from the plugin, meters included, until the instance was reloaded. Two
bugs, both in FxmeTools (not pushed yet: todo 1), found by fuzzing the
engine (random parameters, modes and Freeze, 44.1/48/96 kHz):

- `TankReverb`, Freeze glide: the mid gain and the shelves' ratios blended
  to 1 separately, so their product (the loop gain) passed 1 halfway; with
  a short Decay and Bass up the low shelf's ratio is in the thousands
  (+127 dB in the test). The guard then cleared the tank, and a frozen empty
  tank stays silent. Now each band's gain (mid, low, high) blends to 1 on
  its own, the low shelf is computed without the ratio, and the guard also
  checks the absorption's output (before the lines the taps read fill up).
  `CoreReverbTests` 9.
- `ModDelayLine::read`: a position a hair behind the write pointer rounded
  to one past the buffer's end (a read out of bounds, of whatever lies
  there: up to 1e23, or a NaN that then stayed in a filter). Every line was
  exposed (pre-delay, ER, tank). `CoreReverbTests` 10.

The engine also mutes a wet that goes bad anyway (NaN, past +60 dBFS) and
clears itself at the end of the block. After the fixes the fuzz's worst
output is 2.9 (input up to 1), never non-finite.

## 5, 13, 14, 15, 16. Crossfade, meters, fader names, title, floor colours (2026-11-16)

- 5. A true crossfade on mode change: two spaces (tank and ER each); the
  new mode starts clean in the idle one and takes the input, the old one's
  tail fades out over 1 s (or sooner once it is under -100 dB). A change
  while a tail still fades hurries it (30 ms) and waits. `EngineTests` 6
  rewritten: no click, the tail kept (-1.8 dB 50 ms after the switch), gone
  after 1.6 s, a quick second change without a click.
- 13. Input and output meters (`fxme::StereoLevelMeter`, from four
  `fxme::VuMeter`s in the engine), registered with FxmeNet as `inL`, `inR`,
  `outL`, `outR`.
- 14. "In", "Mix", "Gain" and "Out" above the meters and faders; the Output
  fader is named Gain on screen (the parameter keeps its name and ID).
- 15. The title is `Source/Assets/title.png`, through a new
  `fxme::TopBar::setTitleImage` (FxmeTools, not pushed yet: see todo 1).
- 16. The accent follows the floor: pale gold (Room) to salmon (Hall) to
  blue (Heaven), gliding on a change; every control, both displays, the
  meters and the window's light take it.
- Built (VST3, CLAP, Standalone, Linux) and checked in the standalone on the
  three colours; not yet in a host.

## 8. Artwork (2026-11-16)

The splash and the icon are the real ones (by the author), replacing the
placeholders drawn by a script.

## 10. FxmeNet (2026-11-07)

The processor holds a `fxme::net::NetBridge` and registers the editor's
non-parameter reads: `tail` and `fade` (the engine's atomics), `floor` (a
scalar; `getActiveFloor` answers from telemetry on a mirror) and `input` (a
peak; `takeInputPeakDb` takes it from telemetry on a mirror). On a mirror
`processBlock` returns at once; `getTailLengthSeconds` now computes from the
parameters (right on a mirror, which never processes). The editor is
unchanged. Not built yet; to check with FxmeNet's `FxmeNetLoopback`.

## Knob rows rebalanced, a HEAVEN group (2026-11-06)

Motion had seven knobs and a column of two menus. Now every row has six
columns: Early/Late moved into Space's empty cell; Motion keeps Mod rate,
Mod depth and Width, then a framed HEAVEN group (Shimmer 1 and 2, each with
its interval menu under it, and Pitched in), lit on the top floor and dim
elsewhere. Not built as a plugin yet.

## Pitched input: the shimmer alone (2026-11-06)

Heaven gained Pitched input (0 to 100 %): the reverb's input (early
reflections and tank) crossfaded with a pitched copy, two input
`SplicePitchShifter`s at the two voices' intervals weighted by their
amounts. At 100 % the original pitch leaves the wet entirely; with Mix at
100 % only the shimmer is heard. `EngineTests` 10: a 440 Hz sine at +12
comes out with 440 Hz 68 dB under 880 Hz at 100 %, and 66 dB over it at 0 %
(the plain path untouched). A new preset, Only Heaven. A seventh knob in
Motion. Not built as a plugin yet.

## Shimmer: every interval, a second voice; reflections follow Width (2026-11-06)

- The shimmer interval is any semitone from -24 to +24 (49 choices, the
  musical ones named), instead of five.
- A second shimmer voice (Shimmer 2, its own interval, off by default):
  `fxme::TankReverb` gained `shimmer2` / `shimmerSemitones2` (a second
  `SplicePitchShifter`); the two voices share the loop's headroom, and
  `CoreReverbTests` checks both at full stay bounded and decay. In the GUI:
  a second knob, the two interval menus stacked in Motion's last column.
- Presets regenerated (interval indices changed; nothing released, so no
  migration), two new ones using both voices: Choir Loft, Undertow.
- The early reflections view places each circle where it is heard after
  Width (`StairwellEngine::panAfterWidth`, checked against the engine's
  output in `EngineTests` 9).
- Not built as a plugin yet. MIDI-driven intervals: todo 12.

## 7 (part). Early reflections view replaces the footsteps (2026-11-06)

The footsteps did not convince: `Components/Footsteps` became
`Components/ReflectionsView`. Time now runs from the bottom (the dry sound)
to the top, each reflection a circle placed left or right by its pan, sized
by its level, darker when duller; the pre-delay a dashed stretch up the
centre. The sweep on input onsets is kept as it was (now bottom to top).
Not built as a plugin yet.

## 7 (part). Themed GUI: halo Freeze (2026-11-06)

Proposal F of `architecture.md`: Freeze as a halo (`Components/HaloButton`),
a dim ring off, a glowing breathing ring on; the decay stairs' top edge
glows while frozen, on the same breathing clock. Not built as a plugin yet.

Proposal E (the knob rows as ascending landings on stone slabs, and stone
knob caps with brass rims through a look-and-feel subclass) was built the
same day and reverted at the user's request: the rows are aligned again and
the knobs are FxmeLookAndFeel's.

## 7 (part). Themed GUI: footsteps (2026-11-06)

Revised the same day: the walk now starts on every input onset (the
input's peak, held by the engine until the GUI takes it, 4 dB over its
recent average) rather than on jumps of the tail's energy, which were rare
on continuous material; and the two displays span the whole width, the
floors, knobs and faders under them.

Proposal B of `architecture.md`: `Components/Footsteps`, left of the decay
stairs, draws the early reflections as footprints climbing a flight (time
to the right, size the level, foot by pan, darker when duller, the
pre-delay as the gap before the first step), lit in turn when a sound
starts. The engine gained `earlyReflectionsFor`, `erTimeScaleFor` and
`erLevelFor` (also used by its own processing, so the drawing and the sound
share one computation), and a test that the first reflection drawn is heard
within 0.3 ms of its place (it is within 0.1 ms in every mode). Engine tests
pass; not built as a plugin yet.

## 7 (part). Themed GUI: floor indicator, a window lit by the tail (2026-11-06)

Proposals A and C of `architecture.md`:

- A: `Components/FloorIndicator`, the lift's floor display above the floor
  selector: the floor sounding now, an arrow while a mode change travels
  (held 0.6 s so it is seen), a flash on arrival. The engine now exposes the
  floor it plays and its mode fade (`getActiveFloor`, `getModeFade`).
- C: the backdrop's light follows the tail's energy (`theme::paintBackdrop`
  takes a level and a colour; the editor's timer drives it): brighter as the
  reverb blooms, dimmer as it dies, steady while frozen, pale blue in Heaven.
- Checked: the engine tests still pass. Not built as a plugin yet.

## First implementation (2026-11-06)

The advanced reverb planned in FxmeFX's `todo.md` (section 4), as a new
project on the FX-Mechanics template:

- FxmeTools core: `fxme::TankReverb` (Dattorro tank, calibrated and
  frequency-dependent decay, modulation, freeze, shimmer, safety) and
  `fxme::EarlyReflections` (four patterns, one of them the stairwell
  flutter), with `CoreReverbTests` (21 checks pass).
- The engine (`Source/Dsp/StairwellEngine`, JUCE-free): five floors (Room,
  Stairwell, Plate, Hall, Heaven), synced pre-delay, Early/Late, Width, wet
  low and high cuts, Mix, Output, click-free mode change; `EngineTests` (11
  checks pass).
- The plugin: APVTS (22 parameters, version 1), global presets with nine
  factory ones, the house shell (top bar, preset bar and browser, splash,
  tooltips with the "?" switch, info), the lift-panel mode selector, the
  decay stairs display, CLAP, release workflow.
- Checked: the core and engine tests (compiled with g++ against the core
  headers), a CMake configure with the sibling clones. Not built as a plugin
  yet (todo 2).

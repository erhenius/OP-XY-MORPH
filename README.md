<div align="center">
  <img src="docs/images/morph-logo.png" alt="Morph" width="200">
  <h1>Morph for OP-XY</h1>
  <p><strong>Move between two sounds across eight tracks with one gesture.</strong></p>
  <p><a href="docs/QUICK_REFERENCE.md#1-morph-on-aux-4">Play Morph</a> · <a href="docs/Morph-Quick-Reference.pdf">Printable controls</a> · <a href="docs/INSTALLATION.md">Build from source</a></p>
  <img src="docs/r31/sweep.gif" width="480" alt="The Morph marker moves between the filled A circle and the outlined B circle">
</div>

Morph is a performance controller for the OP-XY. Capture two versions of a sound, choose which tracks move together and play the transition with K4, the pressure pad or MIDI. Give the bass a slow rise, bring the chords in late and leave the drums untouched.

Morph lives on **AUX 4**. Its instrument overlay, or HUD, lets you edit either scene directly from the track you are playing.

## Your first sweep

On a system running Morph R31, select **Morph** on AUX 4. K1–K4 are the knobs above the screen. M1–M4 are the page keys below it.

1. On **M2**, use the knobs to include the tracks you want to move. Press any knob to switch between tracks 1–4 and 5–8.
2. On **M1**, press **K3** to keep your current sound as **S**. Press **K1** to capture **A**.
3. Edit the sound on an instrument track. Return to AUX 4 → M1 and press **K2** to capture **B**.
4. Turn **K4** to sweep. Press it to switch between LIVE and BYPASS. Double-press for an immediate return to S.

**S is your return sound.** The middle of the sweep is its origin. You can move back to the origin and stay LIVE, or bypass Morph to hear S.

## Shape the movement

| AUX 4 | What to try |
| --- | --- |
| **M1 · Scenes** | While playing, hold Record and turn K4 to record the sweep. |
| **M2 · Tracks** | Hold Shift and turn a track's knob to choose how it moves. Try Linear on one track and Stagger on another. |
| **M3 · Feel** | Use K1 to assign the pressure pad to Morph. Try Elastic for a return on lift. Set the transition time with K4. |
| **M4 · LFO** | Use the stock LFO for repeating movement. |

<img src="docs/r31/aux_phrase_bank.png" width="360" alt="Eight tracks with individual Morph phrases"> <img src="docs/r31/aux3_live.png" width="360" alt="Pressure response and transition time">

## Edit a sound while you play

Briefly tap the **already selected instrument key**. Morph opens on the current page. M1 edits the instrument, M2 the envelopes and M3 the filter. Press K2 to switch between A and B. Hold and turn K4 to sweep. Tap the track again to close.

On **Shift + M1** in the HUD, use K1 and K2 to choose a grid action. Turn K3 to pick one of 16 memories. Tap K3 to load or hold it until the progress bar fills to save. [All HUD gestures](docs/QUICK_REFERENCE.md#2-the-instrument-hud)

<img src="docs/r31/hud1.png" width="360" alt="Morph's instrument overlay with A and B values"> <img src="docs/r31/hud_memory.png" width="360" alt="Morph actions on the left and memory slots on the right">

Save the project with playback stopped and any Print or Mic menu closed. Keep its `.xy` and `.oxy` files together. Morph recalls the saved scenes in BYPASS.

## Build Morph

**SDK 2 is the current development line.** The [R31 source](sdk2/morphcapture) builds Morph as a single AUX controller with three additional performance tools. You can play Morph without using any of them. They share platform services and compile together in this version.

- [Build the R31 reference configuration](docs/INSTALLATION.md) with the pinned SDK changes and your own stock OS. The repository contains source, tests and example assignments. It includes no device image.
- [Explore standalone Morph on SDK 2](integration/sdk-2/README.md). This earlier port uses its own SDK revision and has different gestures.
- [Use the original SDK 1.46 release](https://github.com/erhenius/OP-XY-MORPH/tree/40be0bbe67828bfdb0087dd11c42e683dbb0a6e3) with its [matching guide](docs/legacy/Morph-Quick-Reference.pdf). The ZIPs in `release/` belong to the standalone line.

### Also available in R31

[Hocket](docs/QUICK_REFERENCE.md#3-hocket) opens on instrument HUD M4. Hold Tempo for [Print Player](docs/QUICK_REFERENCE.md#4-print-player) or press Shift + Tempo for [Mic Triggers](docs/QUICK_REFERENCE.md#5-mic-triggers). [See the three tools in action](docs/R31.md).

[Catalog development](CONTRIBUTING.md) · [Test results](docs/VALIDATION.md) · [Screen and source credits](docs/PROVENANCE.md) · [License](LICENSE) · [Component notices](LICENSES/)

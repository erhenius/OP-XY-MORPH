<div align="center">
  <img src="docs/images/morph-logo.png" alt="Morph: a filled A circle and an outlined B circle, joined at the midpoint" width="240">
  <h1>Morph for OP-XY</h1>
  <p><strong>Two scenes. Eight tracks. One performance.</strong></p>
  <p>Capture sounds, choose the tracks that follow, and move towards either scene.</p>
  <p>
    <a href="docs/Morph-Quick-Reference.pdf">Illustrated guide</a> ·
    <a href="docs/INSTALLATION.md">Installation</a> ·
    <a href="docs/VALIDATION.md">Validation</a>
  </p>
</div>

Morph is a custom OP-XY machine that captures **A and B scenes across all eight instrument tracks**. Each scene holds supported instrument, envelope, filter and send settings. Perform changes with an encoder, the onboard pressure pad, MIDI or the stock LFO, while choosing which tracks participate.

AUX is Morph's home for capture, routing, pad settings and transition time. Hold a selected instrument track to open its **Morph HUD**, where you can inspect and edit the captured scenes beside the sound controls.

## SDK 2 on main

Start with the [controller and build guide](integration/sdk-2/README.md). Use the [matching SDK 2 controller branch](https://github.com/erhenius/open-xy/commit/e3a7058af99b0dba4b699156ca89b3a5b35a2f4c). The controller uses services outside standard staging. Host tests passed for the eight-track sweep, HUD, storage and project reload. Hardware validation of this standalone build remains open.

The [standalone 1.46 source](https://github.com/erhenius/OP-XY-MORPH/tree/40be0bbe67828bfdb0087dd11c42e683dbb0a6e3) contains the matching installer, artwork and earlier control guide.

**Earlier collections.** Morph rc3 with Elastic and transition timing through 32 bars is included in the Open-XY 0.0.8 / SDK 1.42 collection. For a standalone TE Builder import, choose the rc3 download matching your SDK in the table below. [Collection build and verification](https://github.com/erhenius/OP-XY-Mic-Trigger/blob/c6eddfa88a5ca1095d13f3c20a773ff55aa68e36/docs/BUILDING.md#sdk-142-collection-build)

## Legacy SDK 1.46 source

**[Download the SDK 1.46 source ZIP](https://github.com/erhenius/OP-XY-MORPH/raw/40be0bbe67828bfdb0087dd11c42e683dbb0a6e3/release/Morph-1.5.0-rc3-SDK1.46.zip)** · [Open-XY v0.0.8.5](https://github.com/etcetc000/open-xy/tree/v0.0.8.5) · OP-XY OS 1.2.1

The host checks passed. The Linux Blackfin development build matched a fresh rebuild. Hardware testing is pending. This package contains source code. Supply your own stock OS for the build.

The standalone recipe carries the Morph-specific controller adapter. Its host suite covers scene changes, Shift ownership, guarded writes, HUD priority and the hardware control model. Run `python3 tools/check_performance.py ../open-xy` against a clean SDK checkout. The adapter is independent of the [generic display proposal](https://github.com/etcetc000/open-xy/pull/637).

## AUX M2 sweep phrases

On AUX M2, hold **Shift** and turn K1–K4 to choose a phrase for each track in the highlighted bank. Click any encoder while holding Shift to switch between tracks 1–4 and 5–8. Turn clockwise past Accent to reach the three new phrases.

![Morph AUX M2 with tracks 5–8 selected, showing Accent, Random, Zigzag and Jitter from left to right](docs/source/assets/aux_phrase_bank.png)

| Phrase | What you hear as you sweep |
| --- | --- |
| **Random** | Each track draws its own position between A and B. The first 30% of travel from center toward either scene is unbiased. Beyond that point, new draws lean progressively toward that scene. |
| **Zigzag** | Tracks using Zigzag reverse together in broad strokes. The swings narrow as you approach A or B. |
| **Jitter** | Short, frequent jumps of uneven height follow the sweep. The jumps narrow toward either end. |

Hold the sweep still to hold the sound. All three phrases land exactly on A and B. A project remembers each track’s phrase.

### Downloads for stock OS 1.2.1

| SDK in your build | Morph bundle | Phrase validation |
| --- | --- | --- |
| Open-XY **1.46** | [1.5.0-rc3](release/Morph-1.5.0-rc3-SDK1.46.zip) | Host checks and development link passed. |
| Open-XY **1.17** | [1.5.0-rc3 for SDK 1.17](release/Morph-1.5.0-rc3-SDK1.17.zip) | Eren verified the Elastic indicator fix on XY2. |
| Open-XY **1.40** | [1.5.0-rc3](release/Morph-1.5.0-rc3.zip) | Host controller and display regressions passed. |
| Open-XY **1.46** | [1.5.0-rc3](release/Morph-1.5.0-rc3-SDK1.46.zip) | Host checks and development link passed. |
| Open-XY **1.17** | [1.5.0-rc2 for SDK 1.17](release/Morph-1.5.0-rc2-SDK1.17.zip) | Passed Eren’s OP-XY hardware test on XY2 with the Sweep2 collection. |
| Open-XY **1.40** | [1.5.0-rc1 for SDK 1.40](release/Morph-1.5.0-rc1.zip) | Passed the host controller and display tests. Hardware feedback for the new phrases is from the 1.17 build. |

The rc3 test bundles add a fine transition scale through 32 bars and an Elastic pad mode. On AUX M3, press K1 to select the Morph pad and turn K1 to switch Normal / Elastic.

### Playing across song scenes

With Morph LIVE on AUX 4, change stock song scenes in the same project and the sweep continues from its current position. A and B, the movement origin, routing and phrases carry over. S picks up each incoming pattern’s stored sound, so pressing BYPASS returns routed tracks to that sound. A pattern shared by two scenes keeps its original return sound.

If a scene uses a different synth or filter, that model keeps its own controls. Compatible parameters still follow Morph, and stock parameter locks continue to play.

## Read the circles

| Symbol | Meaning |
| --- | --- |
| **Filled circle — A** | The first captured scene; left in AUX, above in the HUD. |
| **Outline circle — B** | The second captured scene; right in AUX, below in the HUD. |
| **Small moving square** | Your position in the sweep. |
| **Outer capsule** | Appears at the exact midpoint only. |
| **S** | A separate stored return snapshot. BYPASS returns participating tracks to S. |

<p align="center">
  <img src="docs/source/assets/sweep_0.png" alt="Morph sweep at A" width="32%">
  <img src="docs/source/assets/sweep_2.png" alt="Morph sweep at the midpoint" width="32%">
  <img src="docs/source/assets/sweep_4.png" alt="Morph sweep at B" width="32%">
</p>

**The midpoint is the movement origin, not necessarily S.** The square used for the SET S command is a button symbol; the moving square in the sweep indicates position.

## Performance controls

![Morph performance grid with Track 3, Filter and Fan selected](docs/source/assets/hud_creative.png)

AUX M3 sets how quickly the sound follows. In LIVE the red square shows the target and grey follows the tempo-clocked sweep. The guide covers the two grids, all four creative tools and the scope of each save.

## Eight views of Morph

![Eight Morph screens: AUX capture, routing and pad/presets; instrument, envelope and filter HUDs; dynamic filter and SHIFT sends](docs/images/morph-eight-screens.gif)

This 12-second loop uses the gui2d16 renderer with scripted inputs and a substitute preview font. Each tile demonstrates its own controls. [View the static collage](docs/images/morph-eight-screens.png).

### AUX: capture, route and perform

- **M1 — capture & sweep.** Capture A and B, set the return snapshot S, move towards either scene, and switch LIVE/BYPASS.
- **M2 — track routing.** Include or exclude each instrument track. Hold Shift to set each track’s phrase. Capture still includes all eight tracks.
- **M3 — performance settings.** Set the pad response, HUD sensitivity and transition time. Hold Shift to adjust Fan spread, Limits, Random delta and timing.
- **M4 — stock LFO.** Modulate Morph's movement control using the normal LFO interface. LIVE must be enabled.

### Instrument HUD: edit the scenes

Hold the selected numbered instrument track for **150 ms** to open the HUD. Keep holding it as playback changes scenes, or add **Shift after the track** to keep the shifted HUD open. Release the track to close a momentary HUD. **Shift + Tempo** latches the HUD across scene changes. Press **Instrument** to clear the latch.

- **M1:** supported instrument parameters in A/S/B rows. An unset A or B starts at S. The first knob turn edits the selected endpoint directly.
- **M1 with Shift** opens two 4×4 grids. K1 selects memory. K2 and K3 select a creative action. K4 sweeps. Overlap K1+K2 to load or apply, or K2+K3 to save memory. Hold Track, then Shift, then tap M1 to toggle Global / Track.
- **M2:** AMP and FILTER envelopes, with A above B. Red identifies the selected scene/envelope; the white title marks the selected bank.
- **M3:** the current filter model and its A/B graphical controls. With Trine selected, each scene shows its sweep response, resonance and decay. Dynamic uses K1 low cut, K2 compression, K3 distortion and K4 high cut.
- **M2/M3 with SHIFT:** current/A/B values beside stock parameter icons. Unsupported scene fields show dashes.

The stock scramble/copy/paste/save menu hides after **1.5 seconds** of eligible track hold, while its actions remain available. Hold the track **before** SHIFT for Morph gestures; SHIFT before track preserves stock menu access.

## Make your first morph

**K1–K4** are the encoders above the screen. **M1–M4** are the module buttons below it.

1. Open Morph on AUX, normally AUX 4 / CV, and select M1.
2. Prepare a sound, then press **K1** to capture A across all eight tracks.
3. Change the sound, then press **K2** to capture B.
4. On AUX M2, choose which tracks should follow the performance.
5. Return to M1 and turn **K4** to sweep. Press K4 to enter BYPASS and return participating tracks to S.

Press **K3** on AUX M1 to set S explicitly. In BYPASS, S follows stored instrument settings. In LIVE, S holds within the current scene and takes the incoming pattern’s values when the song changes scenes.

![LIVE and BYPASS side by side: the latter uses red striping and a grey position square](docs/images/morph-live-bypass.png)

## Movement, recording and presets

| Feature | How it works |
| --- | --- |
| **Encoder** | AUX M1 K4 sweeps. In the HUD, hold K4 while turning to sweep. Set its sensitivity with AUX M3 K3 from −95% to +300% in 5% steps. |
| **Pressure pad** | AUX M3 K1 toggles pad mode; turn K2 from −90% to +200% or Instant. Press K2 to cycle Light Touch, Linear and EXP. At half pressure they give about 80%, 50% and 15% of full speed. Down/left moves towards A, up/right towards B. Release holds position. Enable LIVE first. |
| **MIDI** | Receive channel 12, CC15: `0` = A, `63/64` = movement origin, `127` = B. Enable LIVE first. |
| **Recording** | While playing, hold RECORD and turn AUX M1 K4. Only this physical AUX encoder movement is recorded as Morph automation. |
| **Erase automation** | Hold BAR, then press M2 on Morph AUX. This clears all parameter locks in that AUX pattern, retaining notes and other tracks. |
| **A/B presets** | On the M1 Shift HUD, turn K1 to select 01–16. K1+K2 loads and K2+K3 saves the selected scope. Track saves preserve the other seven tracks in the file. Both gestures work in LIVE. |
| **Project persistence** | Keep the `.xy` project and its `.oxy` companion together. Loading a project starts in BYPASS. API 1.40 reads companion versions 1–11 and uses v11 for model-specific defaults. The API 1.17 Sweep2 build reads through v10. Keep a project backup for use with earlier firmware. |

Double-click K4 on AUX M1 or the ordinary instrument HUD to return immediately to S. In the shifted HUD, repeat the K3+K4 bypass chord. The next sweep uses your selected Transition time.

Manual BYPASS stays bypassed when the LFO or recorded movement continues. Excluded tracks stay at their current sound, including when returning to S. See the [illustrated guide](docs/Morph-Quick-Reference.pdf) for source takeover, captures, SHIFT chords, preset compatibility and the full gesture reference.

## Install or update a legacy build

The download includes the machine source, SDK manifest and illustrated guide. Follow the [installation instructions](docs/INSTALLATION.md).

## Development

For SDK 2, follow the [controller checks](integration/sdk-2/README.md). For the older bundle, the source path is [machine/morphcapture](machine/morphcapture). Run `python3 tools/package_manager.py` to rebuild the release bundle and `python3 tools/package_manager.py --check` to verify it against the checkout. To export source for local development, run `python3 tools/package_source.py`.

The Trine A/B display is hardware-confirmed. The brief low-pass visual when holding Instrument with Trine selected is tracked in [validation notes](docs/VALIDATION.md).

## Licensing

See [LICENSE](LICENSE) and [component notices](LICENSES/). Morph is an independent OP-XY project.

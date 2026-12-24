<div align="center">
  <img src="docs/images/morph-logo.png" alt="Morph" width="192">
  <h1>Morph for OP-XY</h1>
  <p><strong>R31 · Open-XY SDK 2 · Liminal Operator</strong></p>
  <p><a href="docs/QUICK_REFERENCE.md">Controls and screens</a> · <a href="docs/Morph-Quick-Reference.pdf">Printable quick reference</a> · <a href="docs/INSTALLATION.md">Source setup</a> · <a href="docs/VALIDATION.md">Test results</a></p>
</div>

Morph moves a sound between two scenes across up to eight instrument tracks. With R31 you can also route notes through Hocket, print a phrase into a pattern and play the instruments with your voice. **All four tools share one AUX 4 controller.** The instrument track's own player stays available.

The [combined R31 source](sdk2/morphcapture) is the default on `main`. It needs the [included SDK 2 changes](sdk2/open-xy-r31.patch). The older ZIPs in `release/` are for standalone Morph. This repository provides source and host tests. It does not distribute a firmware image.

## Start playing

On a system running R31, select **Morph on AUX 4**. Use the instrument keys T1–T8 to select a track. K1–K4 are the encoders above the display, from left to right. M1–M4 are the page keys below it.

| Open | Gesture | What you can do |
| --- | --- | --- |
| [Morph](docs/QUICK_REFERENCE.md#1-morph-on-aux-4) | AUX 4 → M1 | Capture A and B, set the return sound S and sweep. |
| [Instrument HUD](docs/QUICK_REFERENCE.md#2-the-instrument-hud) | Tap the selected instrument key again | Edit an endpoint on the current page. Tap again to close. |
| [Hocket](docs/QUICK_REFERENCE.md#3-hocket) | Instrument HUD → M4 | Route notes or play Arp and Spray phrases. |
| [Print Player](docs/QUICK_REFERENCE.md#4-print-player) | Hold Tempo for one second | Audition and print the last complete pass. |
| [Mic Triggers](docs/QUICK_REFERENCE.md#5-mic-triggers) | Shift + Tempo | Sing a pitch or trigger mapped notes with a sound. |

### Morph

<img src="docs/r31/sweep.gif" width="480" alt="Morph sweep between the filled A and outlined B circles">

Start with a sound worth returning to. On AUX M1 press **K3** to set S, then **K1** to capture A. Edit the instrument, return to AUX M1 and press **K2** to capture B. Turn **K4** to sweep. Press it to switch between LIVE and BYPASS. S is the return sound. The middle of the sweep can sound different.

### Hocket

<img src="docs/r31/hocket.gif" width="480" alt="Hocket routing, Arp, semitone editor and Spray pages">

Open the instrument HUD and choose **M4**. Use **K1** for Note, Arp or Spray. Hocket takes the track player's output, or the track notes when no player is active. Arp and Spray replace the held root with the phrase on the source track. Close the HUD to keep playing with Hocket running.

### Print Player

<img src="docs/r31/print.gif" width="480" alt="Print Player capture length, track selection and audition">

Play a complete loop with recording off. Hold **Tempo**, choose the tracks, then press **M3** to audition. Press **M4** to print into pattern copies. The original patterns remain available. Use **Shift + M2** on the main Print page to undo before further edits.

### Mic Triggers

<img src="docs/r31/mic.gif" width="480" alt="Mic Triggers Hum, Hit and track routing with the eye indicator">

Press **Shift + Tempo**, release Shift and press **K2** to activate Hum. With no destinations selected on **M2**, the mic follows the active instrument. Select tracks to keep the routing fixed. AUX 5 monitoring can stay off. Choose **Off** to disarm. Closing the menu leaves the mic running.

## Projects and versions

Save with playback stopped and the Print and Mic menus closed. Keep each project's `.xy` and matching `.oxy` together. R31 restores the saved scenes in BYPASS. Mic Triggers starts disarmed on project change.

- **R31** · [Prepare the pinned SDK and run the checks](docs/INSTALLATION.md). The screens above come from the controller renderer. GIF timing illustrates the controls.
- **Earlier standalone SDK 2** · [Archived source and instructions](https://github.com/erhenius/OP-XY-MORPH/tree/41c9aa5623c62ff32445511e5056fe7abb6927bc/integration/sdk-2).
- **SDK 1.46** · [Standalone source and downloads](https://github.com/erhenius/OP-XY-MORPH/tree/40be0bbe67828bfdb0087dd11c42e683dbb0a6e3) · [Original quick reference](docs/legacy/Morph-Quick-Reference.pdf).

[Source history and attribution](docs/PROVENANCE.md) · [License](LICENSE) · [Component notices](LICENSES/)

<div align="center">
  <img src="docs/images/morph-logo.png" alt="Morph" width="172">
  <h1>Morph for OP-XY</h1>
  <p><strong>Move between two sounds across eight tracks with one gesture.</strong></p>
  <p><a href="docs/Morph-Quick-Reference.pdf">40-page illustrated guide</a> · <a href="docs/QUICK_REFERENCE.md">Web reference</a> · <a href="docs/INSTALLATION.md">Build Morph</a></p>
  <img width="480" src="docs/r31/sweep.gif" alt="Morph travels between the filled A circle and the outlined B circle">
</div>

**RC4b · Open-XY 0.9.3 · SDK 2**

[Download RC4b](https://github.com/erhenius/OP-XY-Liminal-Operator/releases/download/rc4b/Liminal-Operator-RC4b.zip) · [Release notes](https://github.com/erhenius/OP-XY-Liminal-Operator/releases/tag/rc4b) · [Build guide](https://github.com/erhenius/OP-XY-Liminal-Operator/tree/rc4b#build-locally) · [Test record](https://github.com/erhenius/OP-XY-Liminal-Operator/blob/rc4b/VALIDATION.md)

Select Morph on **AUX 4**. Tap the active instrument track on M1, M2 or M3 for the HUD. Hold the track key to use the stock menu.

Morph is the AUX controller. Hocket, Print Player and Mic Triggers can each be selected independently. Only Morph needs AUX 4. The [Liminal Operator builder](https://github.com/erhenius/OP-XY-Liminal-Operator/tree/rc4b) includes the shared services once. Choose tools when building the OS. They require resident code and cannot be added by copying an `.xymod` file.

[RC4b source map](RC4b.md) · [All four tools](https://github.com/erhenius/OP-XY-Liminal-Operator/blob/rc4b/TOOLS.md)

| I want to… | Start here | Reference |
| --- | --- | --- |
| Sweep between A and B, then return to S | AUX 4 → Morph → M1 | [Morph · pp. 3–9](docs/QUICK_REFERENCE.md#1-morph-on-aux-4) |
| Edit the sound I am playing | Tap the active instrument track again | [Instrument HUD · pp. 10–14](docs/QUICK_REFERENCE.md#2-the-instrument-hud) |
| Route notes, build an Arp or play Spray | Instrument HUD → M4 | [Hocket · pp. 15–23](docs/QUICK_REFERENCE.md#3-hocket) |
| Turn a performance into pattern notes | Hold Tempo for one second | [Print Player · pp. 24–31](docs/QUICK_REFERENCE.md#4-print-player) |
| Sing or tap a sound to trigger notes | Shift + Tempo | [Mic Triggers · pp. 32–40](docs/QUICK_REFERENCE.md#5-mic-triggers) |

K1–K4 are the knobs above the screen. M1–M4 are the page keys below it. T1–T8 are the instrument tracks. The images use the R31 renderer. The GIFs illustrate gestures and menu changes.

## Your first sweep

Try a sustained sound on T1. Keep the drums outside the sweep so you can hear the change.

1. Select **Morph on AUX 4**. On **M2**, turn K1 clockwise to include T1 in the first bank. Turn the other tracks off for this example. Press any knob to swap banks.
2. On **M1** in BYPASS, press **K3** to keep the current sound as **S**. Press **K1** to capture **A**.
3. On T1, open the filter or lengthen the decay. Return to AUX 4 → M1 and press **K2** to capture **B**.
4. Turn **K4** to sweep. Press it to switch between LIVE and BYPASS. Double-press within 350 ms to return to S immediately.

<img src="docs/r31/aux1_live.png" width="380" alt="LIVE with a red position marker between A and B"> <img src="docs/r31/aux1_bypass.png" width="380" alt="BYPASS shown in red hatching">

**Read the circles.** The filled circle is A and the outline is B. The red marker shows the sweep. The centre is the sweep origin. **S is the sound you set for bypass.** Try a dry S with two heavily processed endpoints to hear the difference.

### Make the movement your own

<img src="docs/r31/aux_phrase_bank.png" width="380" alt="The eight track phrases in the M2 Shift view"> <img src="docs/r31/aux3_live.png" width="380" alt="Pressure response and transition time on M3">

| Control | What to listen for |
| --- | --- |
| **AUX M2 · Shift + turn** | Set the bass to Push and the chords to Pull. The bass moves first. Try Stagger, Accent, Random, Zigzag or Jitter on a single track. |
| **AUX M3 · K1 and K2** | Press K1 to assign the pad to Morph. Turn K1 for Normal or Elastic. K2 sets speed and a press changes the curve. In Normal at Instant, tap the same side again to return to the origin and stay LIVE. |
| **AUX M3 · K3 and K4** | K3 adjusts the sensitivity of the HUD sweep. K4 sets transition time from Cut to 32 bars. |
| **AUX M1 · Record + K4** | While playing, hold Record and turn K4 to record movement. The pad and MIDI can still be used for live expression. |
| **CC15 in LIVE** | Send to AUX 4, normally MIDI channel 12. Values 0 and 127 reach A and B. Both 63 and 64 return to the origin. |

### Edit on the instrument

Tap the instrument key you already have selected. The HUD opens on the current page. Tap again or switch instruments to close it. A long hold leaves the normal track menu available.

<img src="docs/r31/hud1.png" width="380" alt="M1 instrument parameters for A and B"> <img src="docs/r31/hud2.png" width="380" alt="M2 amp and filter envelope comparison">

<img src="docs/r31/hud3.png" width="380" alt="M3 low-pass filter comparison"> <img src="docs/r31/hud_memory.png" width="380" alt="Shift on HUD M1 with action grid on the left and memory 05 highlighted on the right">

On **M1–M3**, turn to edit. Press **K2** to switch between A and B, **K3** to set S or **K4** to switch LIVE and BYPASS. **Hold and turn K4** to sweep. M2 switches envelope banks with K1. Opening M3 keeps a disabled filter off.

**Hold Shift on HUD M1** for the two grids.

| Gesture | Result |
| --- | --- |
| Press K1 + K2 or K2 + K3 together | Capture A or B on the current track. |
| Press K1 + K3 together | Switch between the current Track and Global, which uses the AUX M2 selection. |
| Turn K1 and K2, then press either | Select a row and column in the left grid and apply it. Use Limits, Fan, Random A or Random B on All, Synth, Filter or Envelopes. Set amounts on AUX M3 with Shift. |
| Turn K3, then tap it | Pick one of 16 memories on the right. A tap under 250 ms loads the slot. |
| Hold K3 until the bar fills | Release K3 at 800 ms or later to save. Keep Shift held. An intermediate hold cancels. |
| Turn or press K4 | Sweep or switch LIVE and BYPASS while Shift is down. |

[Detailed controls and project recall](docs/QUICK_REFERENCE.md#2-the-instrument-hud)

## Hocket

A single note on T1 can play a bass, start an arpeggio on T2 and send a delayed answer to T3. Hocket sits **after** the selected player. With no player, it takes played or sequenced notes directly.

**Open it** · On **M4**, tap the active instrument track to open Hocket. AUX 4 M4 is still the stock LFO. Hocket keeps running when the HUD closes.

<img src="docs/r31/hocket.gif" width="480" alt="Hocket playhead, handoffs, interval editor and Spray">

| On the playhead | Turn | Press |
| --- | --- | --- |
| **K1** | Off, Note, Spray or Arp | In Arp or Spray, send the incoming Root or the generated Steps. |
| **K2** | Note velocity split, Arp swing or Spray nudge | Open the semitone editor. |
| **K3** | Phrase rate from 1/32 to 1/2, including dotted values | Arp Once or Repeat. Spray decay from 250 ms to 5 s. |
| **K4** | Phrase gate from 5% to 100% | Skip disabled steps or keep them as rests. |

**Try a split.** Choose Note. Hold Shift and turn K1 for T2, K2 for its delay, K3 for T3 and K4 for its delay. Set Vel fork to 64. Notes at 64 or above go to T2 and softer notes go to T3. Turn the fork Off to send to both. The source still sounds.

**Build a phrase.** Choose Arp or Spray. The phrase replaces the held root on the source. Press K2 to edit intervals. Turn K1–K4 for steps 1–4, or hold Shift for steps 5–8. Press K4 to switch pitch and step activity. Press K1 to change order. K2 returns to the playhead.

<img src="docs/r31/editor.png" width="380" alt="Eight intervals with steps one to four enabled"> <img src="docs/r31/capture.png" width="380" alt="Keyboard capture after two notes">

**Play the intervals in.** Press K3 in the editor, play up to eight notes, then press K3 to keep or K4 to cancel. The first note sets zero. In Spray, release a note to hear the tail. Six released phrases can fade on each track. The seventh retires the oldest with a short handoff.

[Hocket reference · pp. 15–23](docs/QUICK_REFERENCE.md#3-hocket) · [Integrated source](sdk2/morphcapture/NoteRoutes.hpp) · [Standalone development](https://github.com/erhenius/OP-XY-HOCKET)

## Print Player

Keep a phrase after it happens. Print Player captures the resulting notes across all eight instrument tracks. Choose the parts you want and turn them into editable pattern copies.

**Open it** · With recording off, play one complete pass. The default is two bars. On an instrument track, hold **Tempo for one second**. Print Player selects the last complete pass when you press the key. A short tap keeps the normal Tempo action.

<img src="docs/r31/print.gif" width="480" alt="Print Player settings, scope and audition screens">

| Main page | What it does |
| --- | --- |
| **M1 or turn K1** | Select Current, All or Selected. In Selected, tap T1–T8 to change the lit tracks. |
| **M2** | Open Settings. M1 toggles capture. M2 and M3 shorten or lengthen the pass from 1/4 to 16 bars. M4 goes back. Play another complete pass after a change. |
| **Turn K2** | Align the first selected attack to a sixteenth, then shift the whole passage in sixteenths. Press K2 for the original Raw timing. |
| **M3** | Audition or stop. Listen at the join and check the first note. |
| **M4** | Print the selected tracks into new pattern copies. The original patterns remain available. |
| **Shift + M2** | Undo the last print on the main page. Reopen with Tempo before editing the copies or changing scenes. |

**Keep a delayed answer.** If T1 sends a phrase to T2, select both before turning K2. The same offset moves both tracks and keeps the delay between them. Press M3 to check it. Hold Tempo again to leave without writing.

<img src="docs/r31/print-settings.png" width="380" alt="Capture enabled for a two-bar pass"> <img src="docs/r31/audition.png" width="380" alt="Audition running with M3 showing Stop">

**After printing**, the copies bypass the generator and retain its settings. Printed notes skip repeat processing by Hocket. Live keys still work through Hocket. A print stores notes and timing. Use AUX M1 with Record + K4 to record a Morph sweep separately.

Check that each selected track has a free pattern slot. RC4b rejects a print if a selected track has parked BAR notes. Deselect that track before printing. If a long or dense pass exceeds the format, shorten the capture window and play a fresh pass.

[Print Player reference · pp. 24–31](docs/QUICK_REFERENCE.md#4-print-player) · [Integrated source](sdk2/morphcapture/platform/liminal_notes/pp_writer.hpp) · [Standalone development](https://github.com/erhenius/OP-XY-Print-Player)

## Mic Triggers

Play an instrument with your voice or teach a sound to trigger a key. The internal mic works independently of the AUX 5 monitor.

**Open it** · Select an instrument and press **Shift + Tempo**. Release Shift. Hum is highlighted on first use. Press **K2** to activate it. Look for Active beside the selected mode.

<img src="docs/r31/mic.gif" width="480" alt="Mic Triggers mode, routing, Hum and Hit pages">

| Page | Controls |
| --- | --- |
| **M1 · Mode** | Turn K1 to scroll and press K2 for Hum, Hit or Off. Closing the menu leaves the active mode running. |
| **M2 · Route** | With all eight switches Off, the mic follows the active instrument. Turn a knob clockwise to include a fixed track or counterclockwise to remove it. Press any knob for the other bank. Clear every selection to follow again. |
| **M3 · Settings** | K1 selects a row. Press K2 to open or toggle. Turn K2 to adjust. Set Hold, Scale lock, Root and Scale, then open Hum settings or the Hit sound map. |
| **M4 · Back** | Step out of the current menu. Shift + Tempo closes the panel. Choose Off on M1 to stop listening. |

**Hold a melody.** Enable Hum and Hold on a sustaining patch. Sing C, then E, then go quiet. E stays. Clap or press Stop to release it. With Hocket Arp on Repeat the phrase follows the new pitch. Hum settings include Pitch lock, Transpose and Release clap.

<img src="docs/r31/route.png" width="380" alt="Fixed mic routes to tracks 2 and 5"> <img src="docs/r31/hit.png" width="380" alt="Trained notes and empty slots in the Hit sound map">

**Teach a hit.** Choose Hit and open the sound map. Select an empty slot, make the sound, then play the requested keyboard note. There are eight slots. Open a trained slot to change its assigned key or relearn the sound.

**Before changing projects**, release held notes, close both panels, stop and save. Changing projects disarms the microphone. Activate the desired mode again when you return.

[Mic Triggers reference · pp. 32–40](docs/QUICK_REFERENCE.md#5-mic-triggers) · [Integrated source](sdk2/morphcapture/platform/liminal_triggers/Performance.hpp) · [Standalone development](https://github.com/erhenius/OP-XY-Mic-Trigger)

## Play all four together

1. On a sustained patch on T1, capture a darker A and a brighter B. Include T1 on AUX M2.
2. On T1’s HUD M4, set Hocket to Arp and Repeat. Leave the destinations Off to hear the source first.
3. Press Shift + Tempo and choose Hum. Clear all M2 destinations for Follow. Enable Hold on M3. Close the panel, sing a note, then another. The phrase changes root. Hold and turn K4 on HUD M1 to sweep the sound.
4. Start the sequencer with recording off. Let one full pass play. Hold Tempo, audition Current and print the notes if you like the result. Clap to release Hum. Select Off when finished.

**Save the project** with the transport stopped and both menus closed. Keep its matching `.xy` and `.oxy` files together. Morph recalls the saved A and B in BYPASS. Hearing S on reopening is expected. Enter LIVE to check both endpoints.

## Build Morph

Use the [RC4b builder](https://github.com/erhenius/OP-XY-Liminal-Operator/releases/tag/rc4b) and the top-level `build.py`. [Build Morph alone or with all four tools](RC4b.md). The [illustrated reference](docs/QUICK_REFERENCE.md) shows the original R31 screens. Use the RC4b instructions above for installation and direct M4 access.

## Earlier builds

[RC3 on 0.9.2](https://github.com/erhenius/OP-XY-MORPH/releases/tag/r31-sdk2-rc3) used one combined AUX controller. Its [source](sdk2/morphcapture) stays pinned for reproducible builds.

- [RC3 release notes](docs/RC3.md) · [Original R31 source release](https://github.com/erhenius/OP-XY-MORPH/tree/r31-sdk2-docs1)
- [Standalone SDK 2 prototype](integration/sdk-2/README.md) · [Original SDK 1.46 source](https://github.com/erhenius/OP-XY-MORPH/tree/40be0bbe67828bfdb0087dd11c42e683dbb0a6e3) · [Matching 1.46 guide](docs/legacy/Morph-Quick-Reference.pdf)

R31 uses local platform extensions and requires the documented build path. The root `VERSION`, `machine/`, bundle manifest and ZIPs under `release/` apply to earlier standalone releases. See the [catalog notes](CONTRIBUTING.md) before preparing an upstream submission.

[Screen and source credits](docs/PROVENANCE.md) · [License](LICENSE) · [Component notices](LICENSES/)

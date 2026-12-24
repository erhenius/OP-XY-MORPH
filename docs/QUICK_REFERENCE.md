# Morph R31 · Quick reference

[Printable PDF](Morph-Quick-Reference.pdf) · [SDK 2 setup](INSTALLATION.md) · [Overview](../README.md)

K1–K4 are the knobs above the screen. M1–M4 are the page keys below it. T1–T8 are the instrument tracks. Start with Morph selected on AUX 4. The screen previews use the controller renderer. Fonts can differ on the instrument.

## 1. Morph on AUX 4

Set two scenes, choose the tracks that move and decide how to return.

<img src="r31/aux1_live.png" width="360" alt="M1  •  Sweep in LIVE"> <img src="r31/aux2.png" width="360" alt="M2  •  Choose tracks">

### M1 · Capture and perform

| Control | Action |
| --- | --- |
| **K1 / K2** | Press K1 to capture A. Press K2 to capture B. Start with two sounds that are easy to tell apart. |
| **K3** | Press to set S, the sound you want back on bypass. S is independent of the midpoint between A and B. |
| **K4** | Turn to sweep and enter LIVE. Press for LIVE or BYPASS. Double-press within 350 ms for immediate bypass. |
| **Record** | While playing, hold Record and turn K4 on AUX M1 to record movement. The pad and MIDI can move the sound without writing this lane. |

### M2 · Decide which tracks follow

| Control | Action |
| --- | --- |
| **Turn K1–K4** | Each knob controls one track. Turn clockwise to include it or counterclockwise to remove it. Press any knob to swap T1–4 and T5–8. |
| **Shift + turn** | Choose the track's phrase. Try Linear, Push, Pull, Stagger, Accent, Random, Zigzag or Jitter. |

### M3 · Shape the gesture

| Control | Action |
| --- | --- |
| **K1 / K2** | Press K1 to assign the pad to pitch or Morph. Turn K1 for Normal or Elastic. Elastic returns on lift. Turn K2 for speed and press it for the response curve. |
| **Instant** | At maximum speed in Normal mode, tap the same side of the pad again to return to the sweep origin and stay LIVE. |
| **K3 / K4** | K3 sets HUD sweep sensitivity. K4 sets transition time from Cut to 32 bars. M4 here remains the stock LFO. |
| **MIDI CC15** | Enable LIVE. Send CC15 to AUX 4, normally MIDI channel 12. Values 0 and 127 reach A and B. Values 63 and 64 return to the sweep origin. |

> Save the project with playback stopped. Keep its .xy and .oxy files together. Reopening restores the saved A and B scenes in BYPASS.

<details>
<summary>More screens</summary>

<img src="r31/aux1_bypass.png" width="360" alt="M1  •  Return to S"> <img src="r31/aux_phrase_bank.png" width="360" alt="Shift + M2  •  Phrases">

<img src="r31/aux3_live.png" width="360" alt="M3  •  Pad and transition"> <img src="r31/aux3_settings.png" width="360" alt="Shift + M3  •  Settings">

</details>

## 2. The instrument HUD

Tap the selected instrument key again to open the HUD on its current page.

<img src="r31/hud1.png" width="360" alt="M1  •  Edit the instrument"> <img src="r31/hud_memory.png" width="360" alt="Shift + M1  •  Actions and memory">

### Open, edit and close

| Control | Action |
| --- | --- |
| **T1–T8** | Tap the active track key briefly to latch the HUD. Tap it again or change instruments to close. Holding the key keeps the stock menu available. |
| **M1 / M2 / M3** | M1 shows the instrument. M2 shows envelopes. Press K1 on M2 to switch banks. M3 shows the filter. Opening it leaves a disabled filter off. |
| **K1–K4** | Turn the knobs to edit the displayed parameters. Press K2 to switch between editing A and B. Press K3 to set S. |
| **K4 / M4** | Press K4 for LIVE or BYPASS. Hold and turn K4 to sweep. Use M4 to open Hocket. |

### Hold Shift on M1 · Actions on the left, memories on the right

| Control | Action |
| --- | --- |
| **K1 / K2** | Turn K1 for the row and K2 for the column. Press either to apply the selected action. Check the selection before pressing. |
| **Grid** | Choose All, Synth, Filter or Envelopes. Apply Limits, Fan, Random A or Random B to that group. |
| **K1 + K3** | Press together to change scope. Global uses the AUX M2 tracks. Track acts on the current instrument. |
| **K1 + K2 / K2 + K3** | On the current track, press K1 and K2 together to capture A or K2 and K3 for B. Keep Shift held through the chord. |
| **K3 / K4** | Turn K3 to select one of 16 memories. Tap K3 for less than 250 ms to load. While holding Shift, turn K4 to sweep or press it for LIVE or BYPASS. |

> To save a memory, hold Shift + K3 until the progress indicator fills at 800 ms, then release. Releasing between a tap and a full hold cancels.

<details>
<summary>More screens</summary>

<img src="r31/hud2.png" width="360" alt="M2  •  Envelopes"> <img src="r31/hud3.png" width="360" alt="M3  •  Filter">

</details>

## 3. Hocket

Open M4 inside the instrument HUD. The track player remains available.

<img src="r31/playhead.png" width="360" alt="Note  •  Two destinations"> <img src="r31/arp.png" width="360" alt="Arp  •  Steps and timing">

### Route a track

| Control | Action |
| --- | --- |
| **Turn K1** | Choose Off, Note, Arp or Spray. The selected player feeds Hocket. With no player, Hocket receives the track notes directly. |
| **Shift + turn** | K1 selects destination A and K2 sets its delay. K3 and K4 do the same for destination B. Set an unused destination to Off. |
| **Note** | The source note still plays. Turn K2 to adjust the velocity split between destinations. Held describes the gate. |

### Arp and Spray · Play the phrase on the source track

| Control | Action |
| --- | --- |
| **Turn K2 / K3 / K4** | K2 sets Swing in Arp or Nudge in Spray. K3 sets rate. K4 sets gate. The source plays the phrase with no extra sustained root. |
| **Press K1 / K2** | K1 switches the destination feed between Root and Steps. K2 opens the semitone editor. |
| **Press K3 / K4** | K3 selects Once or Repeat in Arp, or controls decay in Spray. K4 selects Skip or Rest for disabled steps. |

### Semitones · Play or dial in intervals

| Control | Action |
| --- | --- |
| **Turn K1–K4** | Edit steps 1–4. Hold Shift for steps 5–8. Pitch range is ±48 semitones. Press K4 to switch between pitch and step enable. |
| **Press K1 / K2** | K1 changes the step order. K2 takes you back to the phrase controls. |
| **Press K3** | Start keyboard capture. Your first note sets zero. Play the remaining intervals. K3 keeps the result and K4 cancels. |

> Press M4 to return to Morph. Closing the HUD leaves Hocket running. Each track allows six released Spray phrases. A seventh retires the oldest with a short handoff.

<details>
<summary>More screens</summary>

<img src="r31/spray.png" width="360" alt="Spray  •  Decay"> <img src="r31/editor.png" width="360" alt="Semitones  •  Step editing">

<img src="r31/capture.png" width="360" alt="Capture  •  Play intervals">

</details>

## 4. Print Player

Hold Tempo for one second to open Print Player. A short tap keeps its usual function.

<img src="r31/print.png" width="360" alt="Main  •  Select the tracks"> <img src="r31/audition.png" width="360" alt="Audition  •  Check the phrase">

### Capture the performance

| Control | Action |
| --- | --- |
| **Play first** | Leave recording off. Let a full pass finish before opening Print Player. Capture uses the last complete pass. The default length is two bars. |
| **M2** | Open Settings. M1 turns capture on or off. M2 shortens the pass and M3 lengthens it, from a quarter of a bar to 16 bars. M4 goes back. |
| **After a change** | After enabling capture or changing its length, play another complete pass. Use a short pass for a dense pattern. |

### Choose the material

| Control | Action |
| --- | --- |
| **M1 or K1** | Cycle the scope with M1 or turn K1. Current uses the source track. All includes all eight tracks. Selected lets you pick a set. |
| **T1–T8** | In Selected, tap the instrument keys to include or remove tracks. Check the numbered boxes before printing. |
| **K2** | Turn to move the pass in sixteenth-note steps. Press K2 to restore the captured timing shown as Raw. |

### Listen, then write

| Control | Action |
| --- | --- |
| **M3** | Start or stop audition. Check the first beat and any notes that cross the loop boundary. |
| **M4** | Print the chosen tracks into pattern copies. The original patterns remain available. If a check fails, read the status before trying again. |
| **Shift + M2** | To undo, reopen Print Player and use this chord on its main page before editing the printed patterns or changing scenes. |

> Printed patterns remember that their notes have already passed through Hocket. Live keyboard notes on those tracks can still go through Hocket.

<details>
<summary>More screens</summary>

<img src="r31/print-settings.png" width="360" alt="Settings  •  Capture length">

</details>

## 5. Mic Triggers

Press Shift + Tempo, then release Shift. No AUX 5 monitoring is required.

<img src="r31/settings.png" width="360" alt="M3  •  Hum and Hold"> <img src="r31/route.png" width="360" alt="M2  •  Fixed destinations">

### M1 · Choose the input

| Control | Action |
| --- | --- |
| **K1 / K2** | Turn K1 to scroll. Press K2 to select and turn it to edit a value. Hum is highlighted on first use. Press K2 to activate it. |
| **Hum** | Sing a steady pitch. Use M3 to adjust Hold, scale lock, root and scale. Open Hum settings for pitch lock, transposition and the clap that releases held notes. |
| **Hit** | Select Hit for percussive sounds. Open the Hit map, select an empty slot, make the sound and press an instrument keyboard key to assign its note. There are eight slots. |

### M2 · Follow or fix the destination

| Control | Action |
| --- | --- |
| **No tracks selected** | Mic notes follow the active instrument. Switching to AUX pauses this automatic route. Clear all eight selections to return to Follow. |
| **One or more selected** | Only the selected tracks receive notes. Turn K1–K4 clockwise to include or counterclockwise to remove. Press any knob to switch banks. |

### M3 · Play with Hold

| Control | Action |
| --- | --- |
| **Hold on** | Sing a note, then sing a different pitch. The new note replaces the old one and stays after you go quiet. Clap or press Stop to release it. |
| **With Hocket Arp** | A new pitch moves the running phrase. You can also use the instrument's own player. |
| **Back / Off** | Use M4 to go back. Shift + Tempo closes the menu. Select Off on M1 when you want to stop listening. |

> Closing the menu leaves Mic Triggers active. Changing project disarms it. To save your settings, stop playback and close both the Mic and Print menus.

<details>
<summary>More screens</summary>

<img src="r31/modes.png" width="360" alt="M1  •  Choose the mode"> <img src="r31/follow.png" width="360" alt="M2  •  Follow the active instrument">

<img src="r31/hum.png" width="360" alt="Hum  •  Pitch settings"> <img src="r31/hit.png" width="360" alt="Hit  •  Sound mapping">

</details>

# Morph R31 · Illustrated quick reference

[Download the PDF](Morph-Quick-Reference.pdf) · [SDK 2 setup](INSTALLATION.md) · [Morph](../README.md)

**Morph is one SDK 2 controller on AUX 4. Hocket, Print Player and Mic Triggers are built into it.** Build the [integrated source](../sdk2/morphcapture) once. Leave the standalone packages out of this build.

## Contents

K1–K4 are the knobs above the screen. M1–M4 are the page keys below it. T1–T8 select instrument tracks. A plus sign means hold the controls together. Screens come from the R31 renderer. Example values and fonts may differ on the instrument.

| Tool | Open it | PDF |
| --- | --- | --- |
| [Morph](#1-morph-on-aux-4) | AUX 4 | 3–9 |
| [HUD](#2-the-instrument-hud) | Tap the active track | 10–14 |
| [Hocket](#3-hocket) | Instrument HUD M4 | 15–23 |
| [Print Player](#4-print-player) | Hold Tempo for 1 s | 24–31 |
| [Mic Triggers](#5-mic-triggers) | Shift + Tempo | 32–40 |

## One performance across all four tools

Choose a sustained patch on T1. Start Hum with Hold and leave the mic route on Follow. Select Hocket Arp on T1 and choose Repeat. Sing two different pitches, then clap to release. Use Morph to sweep the sound. To keep the notes, play a complete pass with the sequencer running and use Print Player. Record the K4 movement separately on AUX M1.

## 1. Morph on AUX 4

[Your first sweep](#your-first-sweep) · [Read the circles](#read-the-circles) · [Choose the tracks that move](#choose-the-tracks-that-move) · [Give each track a different motion](#give-each-track-a-different-motion) · [Play the pressure pad](#play-the-pressure-pad) · [Set timing and action depth](#set-timing-and-action-depth) · [Record a sweep or use MIDI](#record-a-sweep-or-use-midi)

### Your first sweep

Start with one sustained sound so you can hear exactly what changes.

<img src="r31/aux1_live.png" width="480" alt="AUX 4   /   M1 · Your first sweep">

**Push**　K1 · Capture A　 / 　K2 · Capture B　 / 　K3 · Set S　 / 　K4 · Live / bypass

- **Choose a track** — Select Morph on AUX 4. On M2, turn the knob for your instrument clockwise. Switch off the other tracks for this example.
- **Keep a way back** — Go to AUX M1. Press K3 to set S, then K1 to capture A. Leave Morph in BYPASS while you make the second sound.
- **Make B** — On the instrument, open the filter or lengthen the decay. Return to AUX 4, M1 and press K2. Turn K4 to enter LIVE and move between A and B.

> **Listen** · Try a dull A and a bright B. Sweep slowly, then press K4 to hear S. You can capture S separately from either endpoint.

[Back to Morph](#1-morph-on-aux-4) · [Top](#contents)

### Read the circles

A and B are the two ends of the gesture. S is the sound you can return to.

<img src="r31/aux1_bypass.png" width="480" alt="AUX 4   /   M1 · Read the circles">

**Push**　K1 · Capture A　 / 　K2 · Capture B　 / 　K3 · Set S　 / 　K4 · Live / bypass

- **LIVE** — The filled circle represents A. The outline represents B. Watch the red marker as you turn K4. The overlap changes as the sweep moves.
- **BYPASS** — Red hatching marks bypass. K4 switches between LIVE and BYPASS. Turning K4 starts a live sweep again.
- **Return now** — Double-press K4 within 350 ms to bypass immediately. This skips the transition time and returns the routed tracks to S.

> **Listen** · Set S to a short pluck and give both A and B a long decay. The centre of the sweep stays long. Bypass brings the pluck back.

[Back to Morph](#1-morph-on-aux-4) · [Top](#contents)

### Choose the tracks that move

Choose a group once and play it from a single knob.

<img src="r31/aux2.png" width="480" alt="AUX 4   /   M2 · Choose the tracks that move">

**Turn**　K1 · T1 or T5　 / 　K2 · T2 or T6　 / 　K3 · T3 or T7　 / 　K4 · T4 or T8

- **Read the bank** — The highlighted half shows which four tracks the knobs control. In the first bank K1–K4 address T1–T4. Press any knob for T5–T8.
- **Include or remove** — Turn clockwise for On and counterclockwise for Off. Read the On and Off labels above the track numbers. The small boxes show the individual routes.
- **Separate the jobs** — This selection sets the Morph sweep group. Hocket destinations, Print Player selections and the mic routing page each have their own track choices.

> **Try it** · Keep T1 drums steady. Include bass on T2 and chords on T5. Switch banks and check both numbered boxes before the next capture.

[Back to Morph](#1-morph-on-aux-4) · [Top](#contents)

### Give each track a different motion

A phrase changes how one track responds as you cross the sweep.

<img src="r31/aux_phrase_bank.png" width="480" alt="AUX 4   /   M2 + SHIFT · Give each track a different motion">

**Shift + turn**　K1 · T1 or T5　 / 　K2 · T2 or T6　 / 　K3 · T3 or T7　 / 　K4 · T4 or T8

- **Linear · Push · Pull** — Hold Shift and turn the track knob. Linear follows the sweep evenly. Push moves earlier through the range. Pull saves more of the change for later.
- **Stagger · Accent** — Stagger offsets the movement of different parameter groups. Accent swells the tape send partway through the gesture. Try it with an audible send effect.
- **Random · Zigzag · Jitter** — Random chooses new positions in bands and converges at the ends. Zigzag moves back and forth along the sweep. Jitter adds small, fast deviations.

> **Try it** · Set one track to Push and a second to Pull. Move slowly from A to B. Listen for one sound to arrive before the other, then try the same move with both on Linear.

[Back to Morph](#1-morph-on-aux-4) · [Top](#contents)

### Play the pressure pad

Use your thumb to leave the centre and return while your other hand plays.

<img src="r31/aux3_live.png" width="480" alt="AUX 4   /   M3 · Play the pressure pad">

**Turn**　K1 · Pad mode　 / 　K2 · Pad speed　 / 　K3 · HUD feel　 / 　K4 · Transition

- **Assign the pad** — Press K1 to switch the pad between pitch and Morph. Turn K1 for Normal or Elastic. Elastic returns when you lift your thumb.
- **Set the response** — Turn K2 for speed. Press K2 to cycle the three response curves. The drawing on the left shows how the response changes.
- **Use Instant** — Choose Normal and turn K2 up to maximum. Tap one side to jump, then tap that side again to return to the sweep origin. Morph stays LIVE.

> **Check** · The same-side toggle only applies at Instant. With a slower setting, allow time for the sweep to travel. Bypass is the separate command for returning to S.

[Back to Morph](#1-morph-on-aux-4) · [Top](#contents)

### Set timing and action depth

Set how far an edit can reach before you apply it in the instrument HUD.

<img src="r31/aux3_settings.png" width="480" alt="AUX 4   /   M3 + SHIFT · Set timing and action depth">

**Shift + turn**　K1 · Fan　 / 　K2 · Limit　 / 　K3 · Random　 / 　K4 · Time

- **On M3** — Turn K3 to change the response of the HUD sweep. K4 sets transition time from Cut to 32 bars. The stock LFO remains on AUX M4.
- **Hold Shift** — K1 sets the spread for Fan. K2 sets a limit. Press K2 to swap the high and low values. K3 sets the maximum random change. K4 still sets time.
- **Check the scale** — The action amounts use a 0–99 scale. The transition display uses fractions of a four-beat bar. Cut requests an immediate change.

> **Timing** · Time describes the full travel. At 120 BPM a quarter note lasts 500 ms. A move over half that distance takes about 250 ms at that setting.

[Back to Morph](#1-morph-on-aux-4) · [Top](#contents)

### Record a sweep or use MIDI

Decide whether you want a live movement or a repeatable K4 performance.

[See the AUX 4   /   M1 screen](#your-first-sweep)

**CC15**　0 to A　 / 　63 centre　 / 　64 centre　 / 　127 to B

- **Record K4** — Start playback. On AUX M1 hold Record and turn K4. Release Record at the end of the move. Listen on the next pass before adding more movement.
- **Play from MIDI** — Enable LIVE. Send CC15 to the channel assigned to AUX 4, normally channel 12. Send 0 for A or 127 for B. Values 63 and 64 both return to the origin.
- **Keep a live gesture** — The pad and CC15 can move the sound without writing the K4 recording lane. Use the instrument HUD to watch the movement while you play.

> **Remember** · Print Player captures notes. To retain a Morph sweep, use the K4 recording gesture on AUX M1.

[Back to Morph](#1-morph-on-aux-4) · [Top](#contents)

## 2. The instrument HUD

[Open Morph on the current page](#open-morph-on-the-current-page) · [Shape the envelopes](#shape-the-envelopes) · [Compare filter settings](#compare-filter-settings) · [Capture or transform a scene](#capture-or-transform-a-scene) · [Save a sound and recover it](#save-a-sound-and-recover-it)

### Open Morph on the current page

Tap the instrument key you already have selected. A short tap latches the HUD.

<img src="r31/hud1.png" width="480" alt="INSTRUMENT   /   M1 · Open Morph on the current page">

**Page**　M1 · Instrument　 / 　M2 · Envelopes　 / 　M3 · Filter　 / 　M4 · Hocket

- **Enter and leave** — Select T1, then briefly tap T1 again. A tap on an active instrument opens the HUD on its current page. Tap again or switch instruments to close it. A long hold leaves the stock menu available.
- **Edit the endpoint** — Press K2 to switch between A and B. Turn K1–K4 to edit the displayed parameters for that endpoint. Press K3 to set S. Read the values for both scenes before editing.
- **Sweep from the HUD** — Hold K4 down as you turn it to sweep. A plain K4 turn edits a parameter. A press without turning switches LIVE and BYPASS.

> **Check** · M1 follows the current engine, including supported sampler controls. The letters M1–M4 always refer to the page keys under the screen.

[Back to HUD](#2-the-instrument-hud) · [Top](#contents)

### Shape the envelopes

Compare the amp and filter envelopes without leaving the instrument.

<img src="r31/hud2.png" width="480" alt="INSTRUMENT HUD   /   M2 · Shape the envelopes">

**Push**　K1 · Swap bank　 / 　K2 · Edit A / B　 / 　K3 · Set S　 / 　K4 · Live / bypass

- **Read the curves** — The left column shows the amp envelope and the right column shows the filter envelope. The filled and outlined symbols identify A and B.
- **Pick the bank** — Press K1 to change which envelope the four knobs edit. Check the highlighted heading before moving a knob. Press K2 to change the scene you are editing.
- **Hear the difference** — Give A a short release and B a longer one. Play the same short note at both ends. Hold and turn K4 to hear the transition between them.

> **Tip** · Use a patch that responds to the filter envelope before editing it. The curve can change even when the current sound makes the change hard to hear.

[Back to HUD](#2-the-instrument-hud) · [Top](#contents)

### Compare filter settings

Open the HUD while looking at the filter to compare both settings directly.

<img src="r31/hud3.png" width="480" alt="INSTRUMENT HUD   /   M3 · Compare filter settings">

**Push**　K1 · —　 / 　K2 · Edit A / B　 / 　K3 · Set S　 / 　K4 · Live / bypass

- **Read the page** — The plots show the filter settings for A and B. The shape depends on filter type. Read the highlighted values while you turn a knob.
- **Keep Off intact** — Opening the HUD with the filter disabled leaves it off. Plain filter turns are ignored while it is off. Enable the filter deliberately on the instrument to edit it.
- **Change one side** — Press K2 to switch the edit target. Change the cutoff on one side and hold K4 while turning to compare. Release the knob before making another edit.

> **Two M4 pages** · M4 from here opens Hocket on this instrument. M4 on AUX 4 still belongs to the LFO. Use the track key to leave the HUD.

[Back to HUD](#2-the-instrument-hud) · [Top](#contents)

### Capture or transform a scene

The left grid changes sounds. The right grid holds 16 memories.

<img src="r31/hud_memory.png" width="480" alt="INSTRUMENT HUD   /   M1 + SHIFT · Capture or transform a scene">

**Shift + turn**　K1 · Row　 / 　K2 · Column　 / 　K3 · Memory　 / 　K4 · Sweep

- **Capture a track** — Hold Shift. Press K1 + K2 together to capture A or K2 + K3 for B. Both knobs must overlap. Release them before leaving Shift.
- **Choose the scope** — On HUD M1, hold Shift and press K1 + K3 together. Track affects this instrument. Global uses the tracks selected on AUX M2. Check the red scope label.
- **Use the left grid** — Keep Shift held. K1 selects All, Synth, Filter or Envelopes. K2 selects Limits, Fan, Random A or Random B. Press either knob alone to apply the cell.

> **Action guide** · Limits sets A high and B low. Fan spreads the pair around a value within range. Random changes only its named scene. Set the amounts on AUX M3 with Shift.

[Back to HUD](#2-the-instrument-hud) · [Top](#contents)

### Save a sound and recover it

A memory slot keeps a scene pair. The project keeps the working state.

[See the INSTRUMENT HUD   /   M1 + SHIFT screen](#capture-or-transform-a-scene)

**K3**　Turn to select　 / 　Tap to load　 / 　Hold to save　 / 　Release

- **Pick a memory** — Hold Shift on HUD M1. Turn K3 through slots 01–16. Check the red cell on the right and the Global or Track scope. Moving the cursor alone keeps the sound unchanged.
- **Load or save** — Tap K3 for less than 250 ms to load. To save, hold K3 for 800 ms until the bar fills, then release K3 while still holding Shift. An intermediate hold cancels.
- **Save the project** — Stop playback, close the Print and Mic menus and save the project. Keep the matching .xy and .oxy files together. Reopening starts in BYPASS with the saved A and B available.

> **Check a recall** · Enter LIVE and check both ends before capturing again. Hearing S immediately after reopening is expected. An Empty message means the selected memory has no take.

[Back to HUD](#2-the-instrument-hud) · [Top](#contents)

## 3. Hocket

[Put Hocket after the player](#put-hocket-after-the-player) · [Build two handoffs](#build-two-handoffs) · [Split soft and loud notes](#split-soft-and-loud-notes) · [Choose what the receiver plays](#choose-what-the-receiver-plays) · [Set the pulse of an arpeggio](#set-the-pulse-of-an-arpeggio) · [Edit eight intervals](#edit-eight-intervals) · [Capture intervals from the keys](#capture-intervals-from-the-keys) · [Give Spray a natural tail](#give-spray-a-natural-tail) · [Keep layers under control](#keep-layers-under-control)

### Put Hocket after the player

Route a melody to other sounds without giving up the track player.

<img src="r31/playhead.png" width="480" alt="INSTRUMENT HUD   /   M4 · Put Hocket after the player">

**Turn**　K1 · Mode　 / 　K2 · Vel fork　 / 　K3 · —　 / 　K4 · —

- **Open the page** — Select the source instrument. Briefly tap its track key again, then press M4 inside the HUD. Turn K1 through Off, Note, Spray and Arp.
- **Feed the source** — With no track player, Hocket receives the notes you play or sequence. If you choose a player, its output feeds Hocket. Turn K1 to Note for a first test.
- **Leave it running** — Tap the active track key to dismiss the HUD. Hocket keeps processing. Return to this track’s HUD M4 and set K1 to Off when you want to stop routing.

> **Where to look** · The left box is the source. Follow the upper and lower lines to the two receivers. AUX 4 M4 shows the stock LFO. Start from an instrument to see Hocket.

[Back to Hocket](#3-hocket) · [Top](#contents)

### Build two handoffs

Put a second sound behind the first, then decide when the third should arrive.

[See the HOCKET   /   PLAYHEAD + SHIFT screen](#put-hocket-after-the-player)

**Shift + turn**　K1 · Upper track　 / 　K2 · Upper delay　 / 　K3 · Lower track　 / 　K4 · Lower delay

- **Choose the receivers** — Hold Shift on the playhead. Turn K1 for the upper track and K3 for the lower. Each can be Off or T1–T8. Start with two unmuted tracks that sound quite different.
- **Add delay** — Turn K2 for the upper delay and K4 for the lower. Choose 0, 1/64, 1/32 or 1/16 through 15/16. For a fixed offset choose 20, 50, 100, 250 or 500 ms.
- **Read the feedback** — Watch the Shift page for a pending handoff or a sent or received track number. If the queue fills, reduce the number of repeated steps or long delayed branches.

> **Try it** · On T1 in Note, turn Vel fork Off. Send to T2 at 0 and T3 at 1/16. The first pair should sound together. Turn up the tempo and listen to T3 follow it.

[Back to Hocket](#3-hocket) · [Top](#contents)

### Split soft and loud notes

Note keeps the incoming gate on the source. Velocity decides who joins it.

[See the HOCKET   /   NOTE screen](#put-hocket-after-the-player)

**Velocity**　Off = both　 / 　Below to lower　 / 　Equal to upper　 / 　Above to upper

- **Set a threshold** — Release Shift and turn K2 for Vel fork. Choose Off or a threshold from 16 to 120 in steps of eight. Each destination can have a different delay.
- **Play the split** — At 64, values 1–63 use the lower branch. Values 64–127 use the upper branch. With the fork Off, both enabled branches receive the note.
- **Make space** — Set one branch to Off to let part of the range play only on the source. If a sequence sends a single velocity, vary its accents to hear the split.

> **Try it** · Set the upper receiver to an Arp track and the lower to a Spray track. Alternate a soft note with an accent. Leave the two receivers’ own sends Off for a simple split.

[Back to Hocket](#3-hocket) · [Top](#contents)

### Choose what the receiver plays

Arp and Spray play a phrase on the source track. There is no extra held root there.

<img src="r31/arp.png" width="480" alt="HOCKET   /   ARP OR SPRAY · Choose what the receiver plays">

**Push**　K1 · Root / Steps　 / 　K2 · Semitones　 / 　K3 · Run / decay　 / 　K4 · Skip / Rest

- **Root** — Press K1 until the footer says Root. Each input passes its starting pitch to the enabled receivers once. The receiver can use its own Hocket phrase.
- **Steps** — Press K1 for Steps. Each sounding step carries its own pitch, timing and gate to the destination, plus the delay on that branch. Silent steps send nothing.
- **Chain with care** — Start with an unprocessed receiver. Add the next route only after the first one sounds right. Hocket skips muted or already visited tracks along a route.

> **Listen** · Hold a note on a T1 Arp. Put a sustained patch on T2. Switch Root to Steps and play again. T2 changes from the input note to the pattern of attacks.

[Back to Hocket](#3-hocket) · [Top](#contents)

### Set the pulse of an arpeggio

Use the top row for timing and the bottom row for knob presses.

[See the HOCKET   /   ARP screen](#choose-what-the-receiver-plays)

**Turn**　K1 · Mode　 / 　K2 · Swing　 / 　K3 · Rate　 / 　K4 · Gate

- **Rate and gate** — Turn K3 from 1/32 through 1/2. A dot makes the value one and a half times as long. K4 sets the gate from 5% to 100% in 5% increments.
- **Swing** — Turn K2 to move alternate steps. Positive values delay them. Negative values bring them forward. Zero is straight. Try +34% against a straight 1/16 pulse.
- **Once or Repeat** — Press K3. Once runs one pass. Repeat keeps cycling while the root is held. Press K4 for Skip to close gaps or Rest to leave disabled steps in time.

> **Read the plot** · The columns are steps. Their height shows the offset from the root, in semitones. A single pitch sits in the middle. Changing the enabled pitches can rescale the plot.

[Back to Hocket](#3-hocket) · [Top](#contents)

### Edit eight intervals

Write a shape once and move the whole phrase by changing the input note.

<img src="r31/editor.png" width="480" alt="HOCKET   /   SEMITONES · Edit eight intervals">

**Push**　K1 · Order　 / 　K2 · Playhead　 / 　K3 · Capture　 / 　K4 · Pitch / on-off

- **Select the bank** — Press K2 on the playhead. Turn K1–K4 for steps 1–4. Hold Shift while turning for steps 5–8. Here Shift selects the other steps instead of the handoffs.
- **Edit pitch or activity** — Press K4 to switch editing modes. Pitch covers −48 to +48 semitones. In on/off mode, turn clockwise to enable or counterclockwise to disable a step.
- **Change order** — Press K1 to toggle Shuffle. The normal Arp order is Forward. The normal Spray order is Scatter. Press K2 to return to the playhead.

> **Try it** · Enable four steps at 0, +7, +12 and +19. Disable steps 5–8. Play with Skip, then choose Rest and listen to the longer gap before the figure repeats.

[Back to Hocket](#3-hocket) · [Top](#contents)

### Capture intervals from the keys

Play the intervals in order. The first key becomes the reference for all the others.

<img src="r31/capture.png" width="480" alt="HOCKET   /   SEMITONES + K3 · Capture intervals from the keys">

**Capture**　First = zero　 / 　Up to eight　 / 　K3 keep　 / 　K4 cancel

- **Arm capture** — Open Semitones with K2 and press K3. Wait for Play notes. Use the keyboard on the source instrument. The count shows how many steps you have entered.
- **Play the shape** — Play C, then the G above it, then the next C. The cells should read 0, +7 and +12. If you enter more than eight notes the newest eight remain.
- **Keep or cancel** — Press K3 to keep the take. The captured steps become active and the unused ones switch off. Press K4 instead to discard the take. K2 returns to the playhead after capture.

> **Check** · Play a different root. The shape follows it. Keep the take before closing the HUD or changing project, since the capture buffer is temporary.

[Back to Hocket](#3-hocket) · [Top](#contents)

### Give Spray a natural tail

Spray draws pitches from the enabled steps. Release the input to start the fade.

<img src="r31/spray.png" width="480" alt="HOCKET   /   SPRAY · Give Spray a natural tail">

**Turn**　K1 · Mode　 / 　K2 · Nudge　 / 　K3 · Rate　 / 　K4 · Gate

- **Set the density** — Start with 1/16 on K3 and 50% gate on K4. Press K2 to set the interval pool. Scatter can pick the same pitch twice. Try Shuffle for a different order.
- **Loosen timing** — K2 sets Nudge from 0 to 100%. At full depth, later hits can move by up to half a rate step on either side of the grid. The first attack stays in place.
- **Set decay** — Press K3 to cycle 1, 2, 3 or 5 seconds, then 250 or 500 ms. The fade follows the released phrase. Gate controls individual notes inside it.

> **Listen** · Start with a sustained patch and a two-second decay. Release a short note, then play another pitch. Listen for the previous figure to fade underneath the new one.

[Back to Hocket](#3-hocket) · [Top](#contents)

### Keep layers under control

A released Spray phrase can keep sounding while a new one starts.

[See the HOCKET   /   SPRAY + STEPS screen](#give-spray-a-natural-tail)

**Listen**　Source　 / 　Upper send　 / 　Lower send　 / 　Tail

- **Count phrases** — Each track allows six released Spray phrases. When a seventh starts fading, the oldest retires with a short handoff. A fading phrase can contain many notes.
- **Choose a feed** — Use Steps if a receiver should follow the individual hits. Use Root to let a receiver handle the starting note with its own sound and timing.
- **Check a busy arrangement** — Start with one branch. Shorten decay, slow the rate or turn off the second destination if hits disappear. A queue warning refers to pending events, separately from the six released phrases.

> **Print tip** · Print Player captures the resulting notes and their velocities. Audio fades, room sound and effect tails stay in the sound engine.

[Back to Hocket](#3-hocket) · [Top](#contents)

## 4. Print Player

[Keep the pass you just played](#keep-the-pass-you-just-played) · [Choose the capture window](#choose-the-capture-window) · [Decide which tracks to print](#decide-which-tracks-to-print) · [Read the note display](#read-the-note-display) · [Line up the downbeat](#line-up-the-downbeat) · [Audition the loop](#audition-the-loop) · [Write copies and undo](#write-copies-and-undo) · [When Print pauses](#when-print-pauses)

### Keep the pass you just played

Print Player turns a completed performance into editable notes in pattern copies.

<img src="r31/print.png" width="480" alt="INSTRUMENT   /   HOLD TEMPO · Keep the pass you just played">

**Page**　M1 · Scope　 / 　M2 · Settings　 / 　M3 · Audition　 / 　M4 · Print

- **Play first** — On an instrument track, leave recording off and start playback. Let a full pass finish. The initial setting is two bars. Include the notes you want before opening the menu.
- **Hold Tempo** — Press Tempo without Shift and hold for one second. The last complete pass is selected when you press the key. A short tap keeps the normal Tempo action.
- **Listen before writing** — Press M3 to audition and again to stop. Use M4 to print only when you want new pattern copies. Hold Tempo again to close without printing.

> **Example** · If you like what happened in bars 1–2, press and hold Tempo during bar 3. Waiting until the end of bar 4 selects a newer complete pass.

[Back to Print Player](#4-print-player) · [Top](#contents)

### Choose the capture window

Pass size sets how much music Print Player keeps at one time.

<img src="r31/print-settings.png" width="480" alt="PRINT PLAYER   /   M2 · Choose the capture window">

**Page**　M1 · Capture　 / 　M2 · Shorter　 / 　M3 · Longer　 / 　M4 · Back

- **Enable capture** — From the main page press M2. M1 switches Capture on or off. You can also turn K1. Capture listens across all eight tracks. You choose the tracks to print later.
- **Set the length** — Use M2 for shorter or M3 for longer, or turn K2. Choose 1/4, 1/2 or 3/4 of a bar, any whole length from 1 to 8, then 12 or 16 bars.
- **Start fresh** — Changing Capture or Pass size clears the previous take. Press M4 to go back, leave the panel, play a complete pass at the new length and reopen it.

> **Check** · If playback starts partway through a pass, let the next full window finish. Long capture windows can exceed a pattern’s available steps or note capacity.

[Back to Print Player](#4-print-player) · [Top](#contents)

### Decide which tracks to print

The numbered boxes show which tracks will receive new pattern copies.

[See the PRINT PLAYER   /   MAIN screen](#keep-the-pass-you-just-played)

**Scope**　Current　 / 　All　 / 　Selected　 / 　T1–T8

- **Current** — Press M1 to cycle scope or turn K1 to select it. Current uses the instrument you were on when you opened Print Player. Each new opening starts here.
- **All** — All includes every instrument track. Each selected track needs a free, eligible pattern slot. Even a silent track can receive a copy when other tracks in the selection have notes.
- **Selected** — Tap T1–T8 to include or remove tracks. The source starts selected. Check the lit numbers again before printing, especially if you only want the destinations.

> **Example** · T1 feeds T2 and T3 through Hocket. For two independent receiver patterns, choose Selected and leave only 2 and 3 lit. Keep T1 if you also want its performed phrase.

[Back to Print Player](#4-print-player) · [Top](#contents)

### Read the note display

The graph shows notes for the selected tracks across the entire pass.

[See the PRINT PLAYER   /   MAIN screen](#keep-the-pass-you-just-played)

**Read**　Scope　 / 　K2 offset　 / 　Tracks　 / 　Note length

- **Time** — Read left to right. Short passes use a sixteenth-note grid. Longer passes with more than 64 columns switch to quarter-note divisions so the graph stays readable.
- **Pitch and duration** — Higher notes appear higher. A single pitch sits in the middle. Each line starts at the attack and its width represents duration. The source uses brighter lines.
- **Selection** — Switch between Current and All to see which notes the destination tracks contribute. The graph rescales to the selected pitch range.

> **Check** · A blank graph can mean the selected tracks were silent. First pass incomplete means no complete pass was available when you pressed Tempo.

[Back to Print Player](#4-print-player) · [Top](#contents)

### Line up the downbeat

Slide all selected parts together while preserving the timing between notes.

[See the PRINT PLAYER   /   K2 screen](#keep-the-pass-you-just-played)

**K2**　Turn earlier　 / 　Turn later　 / 　Push for Raw　 / 　M3 listen

- **Find the anchor** — The earliest note in the selected tracks determines the alignment. Select the tracks first. Raw means the captured position is unchanged.
- **Turn K2** — If the first note is off the grid, one detent aligns it to the nearest sixteenth. Further detents shift by a sixteenth at a time. Notes wrap around the ends of the pass.
- **Read the offset** — The display reports ticks. One quarter note is 96 ticks, so a sixteenth is 24. Press K2 to restore Raw. The spacing between notes stays intact.

> **Example** · A note five ticks late first moves back five ticks. A further turn to the right moves the passage one sixteenth later. Press K2 to compare the original feel.

[Back to Print Player](#4-print-player) · [Top](#contents)

### Audition the loop

Listen to the selected pass before changing any patterns.

<img src="r31/audition.png" width="480" alt="PRINT PLAYER   /   M3 · Audition the loop">

**Page**　M1 · Scope　 / 　M2 · Settings　 / 　M3 · Stop　 / 　M4 · Print

- **Start** — Press M3 on the main page. The footer changes from Audition to Stop. With the transport running, the preview joins the current pass position. With playback stopped it starts at the beginning.
- **Compare** — Turn K2 as you listen. Check the first attack, the last note and the join between them. Press K2 for Raw. Changing scope or toggling tracks ends audition.
- **Leave** — Press M3 to stop audition. Hold Tempo to leave the panel if you want to capture again. M4 on this screen prints, even while the footer says Stop under M3.

> **Tip** · Use a two-bar phrase with a pickup. Compare the pickup against the beat before deciding whether a perfectly aligned first note improves it.

[Back to Print Player](#4-print-player) · [Top](#contents)

### Write copies and undo

One successful print creates a new pattern on each selected track and selects those copies.

[See the PRINT PLAYER   /   MAIN screen](#keep-the-pass-you-just-played)

**Action**　M3 listen　 / 　M4 write　 / 　Hold Tempo　 / 　Shift + M2

- **Print** — Confirm the lit track numbers and timing. Press M4 on the main page. Look for Patterns printed. The source patterns remain in the project.
- **Play the copies** — The generator is bypassed on each copy. The player settings remain available. Printed pattern notes are protected from a second Hocket pass. Live keys can still use Hocket.
- **Undo immediately** — Hold Tempo to reopen, then press Shift + M2 on the main page. Do this before editing the copies, changing scenes or printing another take. Undo depends on the last write still matching.

> **Keep it** · Once you decide to keep the result, stop and save the project with both panels closed. The note patterns store pitch, velocity, timing and length. They contain no audio.

[Back to Print Player](#4-print-player) · [Top](#contents)

### When Print pauses

Read the message before changing the pattern. Most problems need a shorter or fresh take.

[See the PRINT PLAYER   /   STATUS screen](#choose-the-capture-window)

**Check**　Take　 / 　Tracks　 / 　Space　 / 　Scene

- **No pass or tracks** — Check Capture, then close the menu and play a full pass. If the selected pass is empty, choose a track with notes. Check Selected for an empty row of boxes.
- **Overflow or format** — Each track can capture 120 notes per pass. The written pattern must fit 128 steps at its current scale. Try a shorter pass for dense or long passages.
- **No free or eligible slot** — Check that every selected track has room for another pattern. A track can have 16 slots. For Track transpose active, check transposition before taking a fresh pass.

> **Scene or pattern changed** · Close the panel and start again from the intended scene. Undo unavailable means the last print could not be reversed safely. Look for the preserved originals.

[Back to Print Player](#4-print-player) · [Top](#contents)

## 5. Mic Triggers

[Play a note with your voice](#play-a-note-with-your-voice) · [Follow the selected instrument](#follow-the-selected-instrument) · [Send to several tracks](#send-to-several-tracks) · [Hold the latest pitch](#hold-the-latest-pitch) · [Keep pitches in a scale](#keep-pitches-in-a-scale) · [Tune Hum and teach a clap](#tune-hum-and-teach-a-clap) · [Teach a percussion sound](#teach-a-percussion-sound) · [Change a Hit without starting over](#change-a-hit-without-starting-over) · [Check the mic before a take](#check-the-mic-before-a-take)

### Play a note with your voice

Use the internal mic to play the selected instrument. AUX 5 monitoring can stay off.

<img src="r31/modes.png" width="480" alt="INSTRUMENT   /   SHIFT + TEMPO · Play a note with your voice">

**Page**　M1 · Mode　 / 　M2 · Route　 / 　M3 · Settings　 / 　M4 · Back

- **Open the panel** — Pick a sustained patch on an instrument. Hold Shift, press Tempo and release Shift. Hum is highlighted on first use. Check which row says Active.
- **Start listening** — Turn K1 to scroll and press K2 to select Hum. The panel opens Settings. Sing a steady note near the mic. Check the eye indicator and the instrument sound.
- **Stop listening** — Use M1 to return to Mode and choose Off with K2. Shift + Tempo simply closes the panel. You can keep singing while you work on another screen.

> **Remember** · A highlighted row is a choice. Active marks the mode in use. If Active still sits beside Off, select Hum before trying the microphone.

[Back to Mic Triggers](#5-mic-triggers) · [Top](#contents)

### Follow the selected instrument

An empty route selection means Follow. The active instrument receives mic notes.

<img src="r31/follow.png" width="480" alt="MIC TRIGGERS   /   M2 · Follow the selected instrument">

**Page**　M1 · Mode　 / 　M2 · Route　 / 　M3 · Settings　 / 　M4 · Back

- **Read the label** — Press M2 to see the route. With all eight switches Off, the label shows Follow and the active instrument number. In the example it follows T2.
- **Move between sounds** — Close the panel while Hum is active. Play one note into the first sound. Select another instrument and sing again. Follow moves to that track automatically.
- **Leave the instruments** — Switching to AUX pauses Follow because there is no active instrument target. Return to an instrument to resume, or select fixed tracks for a specific arrangement.

> **Tip** · If the mic always plays a previous track, reopen M2. Check both banks and clear every fixed destination. One lit switch is enough to disable Follow.

[Back to Mic Triggers](#5-mic-triggers) · [Top](#contents)

### Send to several tracks

One or more selected tracks replace Follow with a fixed destination list.

<img src="r31/route.png" width="480" alt="MIC TRIGGERS   /   M2 · Send to several tracks">

**Turn**　K1 · T1 or T5　 / 　K2 · T2 or T6　 / 　K3 · T3 or T7　 / 　K4 · T4 or T8

- **Set a route** — Turn the knob for a track clockwise to include it or counterclockwise to remove it. Press any knob to swap banks. Check the Tracks 1–4 or Tracks 5–8 heading.
- **Read all eight** — The highlighted half shows the bank you can edit. On and Off above the numbers show the routes. The example sends to T2 and T5, even while you edit another track.
- **Return to Follow** — Turn the selected tracks off. Once the last one clears, the label changes to Follow. Select Off on M1 to silence the mic entirely.

> **Try it** · On T2 use a plain sound and on T5 a quiet Hocket Arp. Select both destinations. Sing one pitch and listen for the sustained layer under the moving one.

[Back to Mic Triggers](#5-mic-triggers) · [Top](#contents)

### Hold the latest pitch

Hum Hold lets a note continue after you stop singing.

<img src="r31/settings.png" width="480" alt="MIC TRIGGERS   /   M3 · Hold the latest pitch">

**Settings**　K1 scroll　 / 　K2 toggle　 / 　Clap release　 / 　Stop release

- **Enable Hold** — Activate Hum first. Press M3, turn K1 to Hold and press K2 to toggle it. You can also turn K2 clockwise for On or counterclockwise for Off.
- **Change the pitch** — Sing C and let it settle. Sing E and go quiet. E replaces C and remains held. A sustaining patch makes this easiest to hear. A short percussion sample still ends naturally.
- **Release** — Clap or press Stop to release the held note. Sing the next note after a brief quiet gap. Turn Hold off if you want the gate to follow the length of your voice.

> **With Hocket** · On a track running Hocket Arp, a new pitch moves the phrase to the new root. Use Repeat if you want it to keep running while the root is held.

[Back to Mic Triggers](#5-mic-triggers) · [Top](#contents)

### Keep pitches in a scale

Choose the note set independently of how firmly the mic tracks your voice.

[See the MIC TRIGGERS   /   M3 screen](#hold-the-latest-pitch)

**Settings**　Scale lock　 / 　Root　 / 　Scale　 / 　K2 confirm

- **Switch on Scale lock** — On M3, use K1 to find Scale lock. Press K2 to toggle it. With the lock enabled, recognized pitches move to notes in the chosen scale.
- **Choose the key** — Open Root with K2. Turn K1 to one of the twelve pitch classes and confirm with K2. Open Scale the same way. The list includes 17 choices.
- **Start simple** — Try Major or Minor Pentatonic first. Compare with Dorian or Minor Blues, then try Whole Tone. The root and scale remain separate controls.

> **Example** · Choose D and Hungarian Minor to match the screen. Sing slowly through neighbouring pitches. Switch Scale lock off to hear which pitches the scale had moved.

[Back to Mic Triggers](#5-mic-triggers) · [Top](#contents)

### Tune Hum and teach a clap

Hum settings control pitch tracking, register and the sound that releases Hold.

<img src="r31/hum.png" width="480" alt="MIC TRIGGERS   /   M3 · Tune Hum and teach a clap">

**Hum**　Pitch lock　 / 　Transpose　 / 　Release clap　 / 　Back

- **Pitch lock** — Select Hum settings with K2. Choose Pitch lock with K1 and turn K2 to adjust it in 5% steps. Compare the same sustained vowel at two settings before choosing one.
- **Transpose** — Move down to Transpose. Turn K2 to shift by up to 48 semitones in either direction. Start at 0 st. Try +12 to play an octave above your voice.
- **Release clap** — Choose Release clap, then Teach my clap. Wait for Clap once and clap near the mic. Use factory clap restores the original detector. M4 backs out.

> **Check** · Pitch lock changes tracking. Scale lock chooses the allowed notes. If a quiet note holds correctly but moves to the wrong scale degree, check Root and Scale first.

[Back to Mic Triggers](#5-mic-triggers) · [Top](#contents)

### Teach a percussion sound

Hit learns a sound and connects it to a keyboard note. There are eight slots.

<img src="r31/hit.png" width="480" alt="MIC TRIGGERS   /   HIT · Teach a percussion sound">

**Teach**　Pick a slot　 / 　Make a sound　 / 　Press a key　 / 　Test it

- **Choose Hit** — Press M1, select Hit with K1 and press K2. In Settings open Hit sound map. Pick an Empty slot and press K2 with the mic active.
- **Teach in order** — Wait for Make the sound. Make one clear short sound. When Press a piano key appears, play the keyboard note you want the sound to trigger.
- **Test the map** — Check the assigned note beside the slot. Repeat the sound and listen. Add a contrasting second sound, such as a low tap followed by a short hiss, in another slot.

> **Tip** · Use separate sounds for separate slots. If you enter teaching by mistake, press M4 to back out before assigning a key.

[Back to Mic Triggers](#5-mic-triggers) · [Top](#contents)

### Change a Hit without starting over

Keep the sound and change its note, or keep the slot and train it again.

[See the MIC TRIGGERS   /   HIT SOUND MAP screen](#teach-a-percussion-sound)

**Slot**　K1 select　 / 　K2 open　 / 　Assigned key　 / 　Relearn sound

- **Change the key** — Select an occupied slot and press K2. Choose Assigned key, then press a new keyboard note. Check the slot label before teaching another sound.
- **Replace the sound** — Choose Relearn sound to repeat the sound and key sequence. Wait for each prompt before moving on. Back out with M4 to abandon an unfinished take.
- **Use Hit Hold** — With Hold enabled in normal live play, a hit can latch its note. Repeat the same hit to release it. Turn Hold off for ordinary short percussion triggers.

> **Example** · If the correct tap plays the wrong drum, change Assigned key. If the wrong tap fires the slot, relearn the sound. The two operations solve different problems.

[Back to Mic Triggers](#5-mic-triggers) · [Top](#contents)

### Check the mic before a take

Use the status beside the eye and the route label to find a silent input.

[See the MIC TRIGGERS   /   STATUS screen](#play-a-note-with-your-voice)

**Check**　Mode　 / 　Input　 / 　Route　 / 　Instrument

- **Mode and input** — Check that Hum or Hit says Active. For Waiting for mic, check the internal microphone input. For Input paused, return to a playable instrument and check that input is available.
- **Destination and gate** — Check the Follow label or fixed routes. Use a sustained patch for Hold. If a phrase ends after one pass, check whether Hocket is set to Once.
- **Finish a session** — Release any held note. Choose Off on M1 if the mic should stop. Close Print and Mic, stop playback and save the project. Changing projects disarms the microphone.

> **Next time** · After reopening the project, deliberately activate Hum or Hit again. Check the destination before you play, especially when using fixed tracks.

[Back to Mic Triggers](#5-mic-triggers) · [Top](#contents)

[Source and preview credits](PROVENANCE.md) · [Test record](VALIDATION.md) · [Earlier SDK 1.46 guide](legacy/Morph-Quick-Reference.pdf)

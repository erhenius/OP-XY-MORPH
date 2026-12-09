# Morph 1.5.0-rc1 quick reference for SDK 1.40

## AUX M1

| Control | Action / symbol |
| --- | --- |
| K1 press | Capture A — filled circle |
| K2 press | Capture B — outlined circle |
| K3 press | Explicitly set S — square |
| K4 press | Toggle LIVE/BYPASS |
| K4 double-click | Force BYPASS and return routed tracks to S immediately |
| K4 turn | Sweep A ↔ B |

The main square travels from A to B. Red striping and a grey square indicate BYPASS. The outer capsule appears only at the exact midpoint. Icons flash twice after a press. In BYPASS, S follows the stored instrument settings. Press K3 to set S yourself.

If a stored value changes repeatedly while Morph is applying a LIVE sweep, turn AUX M1 K4 again to resume. Held K4 in the instrument HUD and K4 in the shifted M1 grid work the same way. During playback, recorded movement picks up from a HUD turn when its value next changes.

## Stock song scenes

Keep Morph LIVE to carry A, B and the current sweep through a song scene change. S takes the incoming pattern’s own values. BYPASS brings those values back. Shared patterns keep one return sound. If A or B has no compatible capture for a synth or filter, its parameters start at that instrument’s S values. Turn a knob to edit the selected endpoint immediately. The other endpoint keeps its values, and later changes to S leave the initialized endpoints in place. Stock parameter locks still play.

## AUX M2

Turn K1–K4 right to route a track, left to exclude it. Press any encoder to switch between tracks 1–4 and 5–8.

### AUX M2 / hold Shift

On AUX M2, hold Shift to see the phrase symbols. Turn K1–K4 to choose a phrase for the highlighted group of four tracks; all eight symbols are visible. Clockwise cycles through Linear, Push, Pull, Stagger, Accent, Random, Zigzag and Jitter, then back to Linear. Counterclockwise reverses the order. Click any encoder to change bank. Release Shift to return to routing.

| Phrase | Sound on the way from center to A or B |
| --- | --- |
| Linear | Follows the sweep. |
| Push | Moves early. Half travel covers 65% of the distance. |
| Pull | Moves late. Half travel covers 35% of the distance. |
| Stagger | Filter controls move early, sends late and envelopes follow the sweep. |
| Accent | Tape send swells at half travel. An audible tape effect makes it easier to hear. |
| Random | Each track draws a position anywhere between A and B. A draw holds for eight sweep steps. The first 30% from center in either direction is unbiased. Beyond it, the draws progressively converge on that scene. |
| Zigzag | Tracks share a broad forward-and-back motion around the sweep. The reversals narrow toward A and B. |
| Jitter | Small, rapid reversals around the sweep point. The uneven jumps narrow toward A and B. |

All eight phrases land exactly on A and B. Holding the sweep still holds the current sound. Random can spread tracks at the center. BYPASS still returns each routed track to S. Keep a project backup for Morph 1.4.0 before saving one of the new phrase choices.

Phrase assignments are stored per project. The portable A/B preset slots keep their existing scene format.

## AUX M3

| Control | Action |
| --- | --- |
| K1 press | Switch pitchbend / Morph pad mode |
| K1 turn in Morph pad mode | Toggle Normal / Elastic. Elastic follows pressure and returns the target to LIVE on release. |
| K2 press | Cycle Light Touch → LINEAR → EXP |
| K2 turn | Adjust pad speed from −90% to +200%, then Instant (∞) |
| K3 turn | Set held HUD K4 sensitivity from −95% to +300% in 5% steps |
| K4 turn | Set Transition to any duration from Cut to 32 bars in sixteenth-note increments |

On AUX M3, hold Shift to turn K1 for Fan spread, K2 for the low or high limit, K3 for Random delta, and K4 for the same transition setting. Press Shift + K2 to switch between high and low. Defaults are Fan 20, high 99, low 0, delta 12 and Cut. These settings apply throughout the project.

## M1 HUD performance grids

Hold the selected instrument track on M1, then hold Shift. The red frame shows which grid is active. The red background marks the active scope, Global or Track. Global follows the routing on AUX M2. Track affects the focused instrument, including when its route is off. Its sound follows Morph only while routed.

| Gesture | Action |
| --- | --- |
| Turn K1 | Select memory 01–16 and focus the memory grid |
| Turn K2 / K3 | Select creative row / column and focus the creative grid |
| Turn K4 | Sweep with the existing HUD sensitivity |
| Track held, then Shift held, tap M1 | Toggle scope for both grids |
| Overlap K1 + K2 | Load the selected memory or apply the creative cell |
| Overlap K2 + K3 | Save the memory in the selected scope |
| Overlap K3 + K4 | LIVE / BYPASS. Repeat the chord to force BYPASS |

Double-click K4 in the ordinary instrument HUD or on AUX M1, or repeat the shifted HUD bypass chord within 350 ms. The first press acts immediately. The second skips the glide and starts restoring S across the routed tracks. Your Transition setting is remembered for the next move.

The rows are **All**, **Synth**, **Filter**, and **Envelopes**. Synth includes supported engine controls and decoded Shift fields. Filter edits the four filter controls. Envelopes edits AMP and FILTER ADSR. All also includes sends, glide and level. The columns are **Limits**, **Fan**, **Random A**, and **Random B**. Limits sets A high and B low. Fan at 10 around 50 sets A to 60 and B to 40. At an edge the spread contracts equally. Random changes one endpoint by up to its configured delta on each application.

The cursor stays steady as you browse. Recall and Apply blink briefly. A verified save gives one longer pulse. A Track save updates that track in the selected slot and preserves the others. A new slot may contain just one track. Partial recalls keep missing tracks and incompatible instrument-specific fields. The slot contains A/B. S is a separate return snapshot.

Portable slots require both endpoints to match each selected track’s current synth and filter. Use a project save to retain endpoints from different models. Use Morph 1.4.0 to reopen projects with captures from different synth or filter models.

The red LIVE marker follows the requested sweep position. The grey marker follows the tempo-clocked glide and merges at the destination. The transition follows the project tempo over full A-to-B travel. At 120 BPM, 4, 8 and 16 bars take 8, 16 and 32 seconds respectively. Rapid gestures retarget the same movement. A fixed sweep position can still fade to changed scene values.

## Instrument HUD

During song playback, keep the numbered track held across scene changes. Add SHIFT after the track to keep the shifted HUD open. Releasing the track closes a momentary HUD. Hold SHIFT and press TEMPO to latch the HUD across scene changes while Morph owns AUX 4. Press INSTRUMENT to unlatch. Red values/curves identify the edited scene; a white title background identifies the selected bank. Filled circle = A, outlined circle = B, the S row shows the return snapshot. The grey trailing square in the sweep shows applied travel. HUD numbers show 0–99; underlying values retain full precision.

M1 keeps rows. M2 shows Amp/Filter A above Amp/Filter B. M3 shows the current filter type with A/B control-position graphics. M2 and M3 with SHIFT show stock icons and current/A/B columns; unsupported scene fields show dashes. The right sweep is vertical, with A at the top.

HUD M2 uses red only for the selected scene/envelope; AMP/FILTER title highlighting identifies the current bank. HUD M3 keeps the filter type name and shows values beside their graphical controls instead of CUT/Q/ENV/KEY text rows.

## gui2d2 display details

AUX M3 uses smooth square Light Touch/EXP curves. M1 HUD Shift contains the sixteen memory slots. Instrument menu paint hides after 1.5 seconds of an eligible held HUD; menu actions remain available.

Dynamic filter: K1 low cut / high-pass cutoff, K2 compression (C), K3 distortion (D), K4 high cut / low-pass cutoff. Cutoff edges are independent. C/D bars are parameter amounts. Other filters use the matching stored model and stock-derived outlines with a moving resonance value.

Filled circle is A; outline circle is B. The little square shows sweep travel, while S is a separate return snapshot. The midpoint is not necessarily S. The complete illustrated guide is `docs/Morph-Quick-Reference.pdf` in the repository, or `Morph-Quick-Reference.pdf` beside the machine folder in the source ZIP.

With Trine selected on an instrument, its Morph M3 HUD shows the captured Shape for each scene (low-pass through band-pass to high-pass), with Q and decay time.

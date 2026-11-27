# Morph performance grids

Implementation record and hardware acceptance for `1.4.0-dev-gui2d25`. The existing machine ID is `morphcapture`, the instrument HUD page is 219 and the SDK API is 1.17. The audio engine and voice callback are identical to gui2d22.

## Execution plan

| Step | Implementation | Evidence |
| --- | --- | --- |
| Preserve input ownership | Route Shift encoder edges on the visible M1 HUD. Require a physical track-first hold for the scope chord. On AUX, own shifted knob presses only in the Morph settings view under the stock AUX controller. K2 switches the edited limit. | Host tests cover both orders of each chord, single releases, scope and loss of ownership. The expected eight bytes at the stock GUI key site are checked when building. |
| Implement scoped actions | Global uses the AUX M2 route mask. Track uses the focused track. Use the same scope for creative actions, memory recall and memory save. | Exercised sparse slots, track merges, corrupt generations, mismatched instrument schemas and verified write feedback. |
| Add transition timing | Keep requested, scheduled and accepted sweep positions separate. Retarget a single GUI controller. Freeze a target while its writes are issued and verify the final target twice. | Eight-track host runs cover reversals, overlapping sources, fixed-position scene edits, reference restore and the write ceiling. |
| Ship actual screen assets | Use the registered SVG paths, existing palette, device typeface, control display words and private HUD snapshot. Reuse retired AUX slot graphics' binding numbers. | SDK panel validation, renderer assertions and device-size preview renders. The illustrated guide uses the same renderer. |
| Package and integrate | Pin the four SDK patches by hash, preserve existing shared patches, and compose the GUI hook only for a collection containing Morph. | Unmodified API 1.17 checkout, TE Builder import/catalog and SDK preparation, generated C++ bindings. |
| Audition on an XY | Build and stage the candidate, then run the single performance sequence below. | Native Blackfin build, real key ownership, sound and screen cadence require the device environment. |

## Gesture and indicator lifecycle

Holding the instrument track before Shift opens the M1 performance grids. The existing HUD latch can keep the page open. K1, K2 and K3 select the slot, row and column. K4 sweeps. A recognized encoder pair commits on overlap, in either order. Its releases cannot also jump or capture. Singles commit on release. Leaving the owning view drops an unfinished gesture. Holding Track, then Shift and tapping M1 changes scope.

The active grid has a red outline and the active cell has a red fill. The active scope has black text on a red background. Red hatching identifies LIVE. The cursor stays steady as it moves. Recall and Apply use the short header-style blink. The slower save pulse starts only after reopening and checking the new generation. The creative grid has no save action. The AUX M3 footer reuses the HUD load/save symbols alongside the button numbers.

Double-click K4 on AUX M1 or the ordinary HUD to force BYPASS. In the shifted HUD, repeat K3+K4 within 350 ms. This cuts the glide, restores S on the routed tracks and preserves Transition.

## Data and timing

- Limits sets A to the high bound and B to the low bound. Fan applies equal positive and negative offsets around the current stored sound. The spread contracts at an endpoint and reapplying the same fan preserves the centre. Random A/B changes only its named endpoint. Enumerated settings stay in range and the maximum random delta accounts for their step size.
- Global and Track edits affect both scenes only where the chosen action calls for it. The scope determines which scenes to edit. AUX M2 routing still determines what reaches the sound. S remains the separate return snapshot.
- Slot files retain their 2,396-byte format, capture masks and alternating generations. A scoped save carries forward out-of-scope schemas and values. Empty tracks can be filled later. Matching instrument schemas recall fully. A mismatch recalls the shared M2/M3 fields and keeps the destination instrument settings. A damaged generation can fall back to the other valid one.
- Project companion version 9 grows from 5,688 to 5,696 bytes. The reader also accepts the older versions. A new project and pre-v9 companions default to Global and Cut. Before rolling a project back to gui2d23, set Transition to 2 bars or less and save it.
- Transition is the time for the full 128-step travel. At 120 BPM, a quarter-note selection requests a 500 ms full sweep, or 250 ms from centre to an endpoint. The 4-, 8- and 16-bar settings take 8, 16 and 32 seconds respectively at that tempo. The red marker shows the newest request immediately. Grey advances after a complete position has been submitted across the routed tracks and the SDK reports acceptance. This is a control indication. Eight independently sounding instruments and per-track phrases can respond differently.
- Timed creative changes and recalls interpolate from the current stored values, even when the sweep sits still. A scene change at a fixed sweep position leaves both position markers together. An incoming command replaces the target of an in-flight movement. The final state is checked twice.
- Storage and parameter work stay on the GUI thread. The stock budget remains 16 parameter submissions per controller tick. Short musical transitions under heavy routing can therefore take longer than the requested time. An explicit save performs file I/O once and verifies the result. No per-sample filter or new audio oscillator is involved.

## Reproducing host checks

Run these from the Morph checkout, substituting the path to the pinned Open-XY checkout. The test script exports a temporary SDK tree and applies the manifest patches there.

```sh
python3 tools/check_performance.py /path/to/open-xy
python3 tools/package_source.py --check
python3 tools/package_manager.py --check
```

For a native build, import `Morph_gui2d25_Native.zip` and choose Morph gui2d25 in TE Builder. The machine-only archive is for development. The native bundle contains the machine, integration patches, licences and illustrated guide. The SDK, compiler and stock firmware are provided by the builder's local installation.

## Hardware checks

1. On M1, hold a sounding instrument track, then Shift. Turn K1 to a spare memory and overlap K2+K3. Check that the cursor stays steady while browsing and gives a single pulse when the save completes. Tap M1 with Track and Shift still held to check the scope chip. Repeat the save for a second track in the same slot.
2. Select Filter with K2 and Fan with K3. Apply with K1+K2. Recall the memory by turning K1 back to its cell and overlapping K1+K2. Check the two stored tracks and listen for the scope to follow the selected chip. Try Random A and check B retains its previous sound.
3. Set AUX M3 K4 to one bar. While playing, jump towards one end and then the other. Watch grey catch red on the AUX and HUD sweep. Compare Cut. Open AUX M3 Shift, toggle the Limit endpoint with K2, and check the 4-, 8- and 16-bar choices on both views.
4. Release the controls, visit the stock M1 view, then audition Morph M2 phrases and a Trine filter. Save and reopen the project. Check scope and transition, and recall the spare slot again.
5. Choose 16 bars and start a return to S. Double-click AUX M1 K4, then repeat on the ordinary HUD. On the shifted HUD, repeat the K3+K4 chord. Each double gesture should end in BYPASS and leave Transition at 16 bars.

# Validation and accepted state

## HUD requirements for the Open-XY catalog port

The gui2d28 song-scene fixture runs the shipping controller beside the GUI compositor generated from its eight pinned SDK patches. It walks the screen slots in paint order. The compositor tells the controller which page it selected. The host supplies key states, track selection, screen registration and project data. Run it with `python3 tools/check_performance.py <pinned-sdk-checkout>`.

| Case | Expected host behavior |
| --- | --- |
| Hold a numbered track, then optionally press Shift | The HUD opens after the hold delay. Releasing the track closes the momentary HUD. |
| Press Shift before holding the track | The stock view keeps the gesture. |
| Latch with Shift + Tempo | The HUD can appear without a held track and follows the incoming scene. |
| Change scenes while holding the track | The HUD can retain its previous frame while incoming data is pending. Encoder edits resume after the new context is ready. |
| Make the HUD screen unavailable | Stock keeps its screen and the controller declines raw encoder edits, even after an earlier accepted frame. |
| Open the HUD over a registered instrument screen | Its replacement occupies the instrument's promoted layer below the stock indicators. Each visited slot is painted once. |
| Keep holding past the 1.5-second menu timer | The held-track menu's paint slot is skipped. The HUD stays active and releasing the track restores normal traversal. |

### What current staging provides

In Open-XY `c08b4aff`, the compositor already registers machine screens, can substitute one screen slot for another and tracks screen activation. Candidate selection currently uses an internal player callback. The player also uses that call once per frame to publish Shift and refresh keyboard state. Extensions have no public registration interface for GUI overlays.

A host probe against the generated staging compositor offered registered page 219 in place of stock page 1. The compositor kept page 1. With registered instrument page 88 selected, it accepted the substitute but painted it at position 88; ordinarily the instrument paints immediately after slot 0. Both differences matter for Morph.

### Proposed SDK interface

Give a provider a way to request **its own registered screen** on an eligible instrument frame and to receive the **actual selection for that frame and track**. The build binds the provider to its screen. Morph supplies the held/latch decision and handles scene continuity. The GUI compositor checks registration and readiness, preserves the selected instrument's layer (including the page-1 instrument case), and delivers loss of selection as well as acceptance. Keep the existing per-frame player refresh running. Define how competing requests are resolved before enabling multiple providers.

The chosen frame lets Morph perform its own gesture and project checks before accepting input. A held scene transition specifically needs a visible frame with editing suspended. Hiding the held-track menu after its timer is a further, paint-only requirement. It can be reviewed separately from basic registration. The port also needs access to the machine's selected-track, page and physical key state to evaluate the shipped gestures.

The checks above cover host behavior. Native build, release verification and an OP-XY run against the eventual public interface are outstanding.

## gui2d28 stock song scenes

The maintainer reported a full OP-XY hardware pass for `1.4.0-dev-gui2d28` on 28 November 2026. The accepted build carries A/B and LIVE across stock song scenes, takes S from the incoming patterns, and keeps the latched, held and track-then-Shift HUD gestures available during playback.

The repository host suite passed with the eight manifest patches applied in order to Open-XY `ca122f4062f08f13a3023904620a4c35ff9b4a45` (API 1.17). The scene regression covers the following cases.

- A numbered track held, that track held before Shift, and a latched HUD. A retained frame blocks edits until the incoming scene is ready. Releasing the track closes the momentary HUD.
- The same sweep, A/B, origin, routing and phrases after a scene change. BYPASS restores each routed track’s incoming S, including a shared pattern. Excluded tracks keep their sound.
- Model-specific controls on an incoming synth or filter, compatible envelope movement, mixed-model v10 save/reload and a different project starting in BYPASS. A separate check exercises the SDK’s restoration of departing pattern values after a stock edit.

The suite also passed 16,250 GUI checks. The eight-track performance fixture peaked at 16 writes per tick. Both ZIPs passed their file-by-file checkout checks, and a rebuilt native ZIP matched the hardware-tested archive byte for byte. The [provenance record](PROVENANCE.md) gives its SHA-256 and identifies the two documents corrected for the repository.

## gui2d25 immediate bypass

The host controller fixture exercises separate and same-tick presses on AUX M1 K4, ordinary HUD K4 and the shifted M1 bypass chord. It checks long returns, a completed Cut return, excluded tracks, timeout, mute, both readbacks and the 16-write submission ceiling. The maintainer reported that gui2d25 passed all checks on OP-XY hardware. The release bundle is the same native ZIP used for that test.

## gui2d24 grid and transition update

The host display suite checks all 16 memory labels in both grids, the red Global and Track backgrounds, both AUX time views, and the recall, apply and save feedback. The suite passed 16,250 GUI checks. The declared display frame is 10,472 bytes, 84 more than gui2d23. Display state remains 2,168 bytes.

The controller tests cover the 4-, 8- and 16-bar durations, all three settings through project save and reload, and browsing immediately after an action. The eight-track test runs at 120 BPM with the same 16-write limit per tick. TE Builder prepared the candidate alone and alongside Trine, Septet, KILN, User Wavetable and AUX modulation in two orders on API 1.17. The generated bindings compiled against a 32-bit host ABI. A Blackfin build and an on-device audition are still pending.

## gui2d23 candidate

The GUI controller, retained artwork, portable slot files and project companion were checked against Open-XY API 1.17. The shipping host suite covers both chord orders, sparse and corrupt slot generations, timed movements and controller regressions. It observed at most 16 submitted values in a tick. Display checks include the two grids, shift settings, merged ghost and existing Trine and envelope plots. The TE Builder source ZIP includes the same files checked in the checkout.

TE Builder 0.5.8 build 30 prepared the package alone and in two orders with Trine, Septet, KILN, User Wavetable and AUX modulation. The reviewed base profile and existing shared SDK patch digests are preserved. The generated machine translation units and changed SDK C++ units compiled for a 32-bit host ABI. Native Blackfin compilation, device key dispatch and timing with audio running are pending. See [the implementation record and hardware pass](PERFORMANCE-GRID.md).

## Version history

| Revision | Change / evidence |
| --- | --- |
| gui2c | Owner accepted AUX M1/M2, instrument M1 and other unnamed behaviour; reported GUI issues |
| gui2d | Square plot, preset stepping/selection, 1.5s menu paint timeout, SHIFT colors, stock-derived envelope/LP/HP plots, stored filter-model source and moving resonance value |
| gui2d1 | Fixed adjacent clipping conditions rejected by `-Werror=misleading-indentation`; owner reported no regression and features working |
| gui2d2 | Dynamic K1/K4 independent cutoff edges; C/D bars follow K2/K3. AUX sqrt/exp malformed mixed absolute/relative steps replaced with native cubic paths |
| gui2d14 | Owner reported smooth routed encoder movement on hardware |
| gui2d16 | Public source package with AUX M3 controls and curves. Temporary sweep diagnostics removed |

gui2d14 was reported smooth on hardware. The gui2d16 public source release included the Trine HUD update, confirmed on OP-XY hardware on 18 November 2026.

## gui2d16 host checks

- 10,878 GUI invariants with UBSan. The host frame is 8,708 bytes and display state is 2,168 bytes.
- 137,088 geometry contracts, 256 dynamic control-isolation checks and 527,606 timeout/compositor assertions.
- Both AUX M3 curves match all 8,192 sampled pressure values within 0.11 display pixel.
- 293 controller and compositor checks include preset navigation, all 80 held-K4 gains and migration of the former Instant setting.
- Additional host runs covered the physical K4 input sampler, pad rate against a wide-integer reference, and routed encoder movement on up to eight tracks.
- Generated SDK bindings compiled on the host with warnings treated as errors.
- The original installer boundary suite recorded 18,350 checks against the bundled baseline machine.

The HUD fixture was compiled locally against the compatible patched SDK. CI verifies the public source archive.

## Historical SDK suite results

The prior full SDK run recorded 18 failures, 15 errors and 39 skips across 549 tests. Failing/error test names matched the unchanged active SDK, including missing Git metadata and temporary private-path policy classification. The logs are in `docs/validation/`. This is not a passing full SDK suite.

The historical full boundary harness with gui2c or the current machine fails an obsolete `M3 K4 did not open presets` expectation. It describes the removed preset-panel interaction. The focused current-machine harness is separate; no assertion was silently disabled in the original harness.

Host renders are illustrative, with a substitute font, not hardware screenshots. Geometry is sampled into 32 forward points retraced in 64-point retained paths. Dynamic is schematic. Native resource allocation, target stack usage and CPU profiling must come from an actual authenticated build/device run.

## Trine HUD

The owner confirmed the A/B graphs on hardware. The host GUI fixture passes 12,610 checks. With Trine selected, holding Instrument can briefly flash an “unknown” low-pass visual. This remains a minor open display bug.

## gui2d21 and Open-XY v0.0.7

The candidate keeps the gui2d20 runtime source. The exact tag and both SDK patches are bound by the import manifest. Verified against a fresh SDK prepared from the ZIPs through TE Builder 0.5.6.

- 15,063 GUI invariants and 7,631 controller/compositor integration checks passed, including the held-Shift phrase overlay and Trine A/B curves.
- Host validation passed for the Morph and Trine source bundles individually and together at both memory reservations. Git and ZIP source inputs produced the same build-review fingerprint.
- The BF707 build, measured allocations and device behavior await the Mac and OP-XY test. The hardware-tested fallback is gui2d20 with the original SDK pin.

## gui2d22 package

The unchanged gui2d20 machine code is packaged with all SDK patches for TE Builder 0.5.4. Trine’s companion bundle supplies dynamic display-page allocation and step-lock integration.

The owner confirmed Morph gui2d22 and Trine sdk-v0.0.7-rc2 work together on OP-XY hardware, built with TE Builder 0.5.4 and Open-XY v0.0.7, with no regressions observed. Extended musical evaluation of the phrases remains open.

# Validation and accepted state

## RC4b · Open-XY 0.9.3

The four-tool build passed hardware checks on XY2. Two Linux builds from the release launcher reproduced the accepted OS, SHA-256 `577ab104cb6ecda16323ffe43c814d95fc2e2a277764fd4c67c19ad82e6ca50e`. All 16 host profiles passed. [Evidence and scope](https://github.com/erhenius/OP-XY-Liminal-Operator/blob/rc4b/VALIDATION.md).

## Morph R31 · RC3 on Open-XY 0.9.2

**Result** · The public Linux x86-64 recipe produced the same OS as the hardware-tested RC3 upgrade, byte for byte. The tested [builder commit](https://github.com/erhenius/OP-XY-MORPH/commit/4278319b049c2dfd67b08a3ad9ffa1823735834c) contains the same `sdk2/` tree as this release. The OS is 3,457,348 bytes. Its SHA-256 is `5bd39c34f134d9c12d3b1582cae594c0260bd0abc9760e22a2975dc94c3af8f6`.

| Evidence | Scope |
| --- | --- |
| OP-XY hardware | The maintainer reported a full pass after upgrading an existing RC2 installation to RC3. Only the OS changed in that test. |
| Original collection comparison | Two RC3 builds matched. All 124 other files matched RC2, including 113 community modules and the Bar Controls 0.2.0-rc.2 module. These files are outside this source release. |
| Public local builder | A Linux runner used the public source with an authenticated OS and pinned Blackfin tools. The SDK rebuilt the image. The launcher verified the native identities, services, 38 controller helpers, all 288 loader export positions, eight content files and the OS. An independent SHA-256 and length check matched the original image. |
| Source integrity | Recreating the SDK archive from the public commits produced the same archive locally. The source checks cover the 117 controller files, four local providers and five fixed resident assignments. |
| Host coverage | The [recipe tests](../sdk2/tests/build_recipe.py) exercise the CLI, output protection, wrong stock rejection, archive integrity and output mismatch. The controller checks run with address and undefined-behavior sanitizers. |

| Area | Checked on the host |
| --- | --- |
| Morph | All 129 sweep positions on AUX and HUD against full redraws, sampler pages, track taps, eight-track movement, pad, MIDI, recording, mute, transitions and return to S. |
| Projects | Controller reload, saved scene handling, BYPASS, muted tracks and pending transitions. |
| Hocket | Note conflicts, six Spray tails per track, soft handoff, gain, timing, dry isolation and routing with the HUD closed. |
| Print Player | Direct and player notes through Hocket into capture, printed pattern protection across reload and live input. |
| Mic Triggers | Hum, Hold, Hit map, disarm, Follow and all 256 routing masks. |

**Limits** · This verifies the image and documents the existing hardware test. A fresh installation, different modules or assignments, and end-to-end builds on Apple silicon and Windows remain unverified. The Linux proof used a verified cached compiler. The cold Docker compiler path is separate. Profiling was off. No upstream catalog CPU measurement or timing certification is implied.

Print Player excludes tracks with parked BAR notes. The public builder never stages files, changes projects, transfers to USB or writes a boot partition. See [the build guide](INSTALLATION.md) for output and rollback precautions.

The legacy SDK 1.46 package and its performance checks are separate. The [earlier R31 source release](https://github.com/erhenius/OP-XY-MORPH/tree/r31-sdk2-docs1) remains available.

## Earlier standalone SDK 2 controller

The [pinned host suite](../integration/sdk-2/README.md) passed for movement, storage, the controller and display. Storage tests included 2,396 interruption points and project versions 1 to 11. The standalone SDK 2 controller still needs a hardware check. Older hardware results below apply to their named builds.

## AUX M2 Shift phrases on SDK 1.17 and 1.40

Eren reported that Random, Zigzag and Jitter worked well on XY2 with the SDK 1.17 Sweep2 build. The public 1.17 machine ZIP is byte-for-byte identical to the one in that test kit. Its SHA-256 is `8c5daa686da141bdadb9ee52677a9894b5db6b3e7695be5311128cb9423e04a0`.

On 1.17, 13 host programs passed, including menu selection in both banks, display glyphs, project recall, Random’s center region and 30% bias threshold, both endpoints, and the relative width and frequency of Zigzag and Jitter. Composing all 225 content files against the reference collection changed only the Morph panel artwork.

The API 1.40 implementation has separate host coverage for the same phrase behavior. The OP-XY acceptance above applies to the 1.17 build.

## Morph 1.4.0 on API 1.40

The regression reproduced the failed LIVE sweep on the previous API 1.40 controller. The port passes the same recovery cases on the v12 SDK, with one and eight routed tracks, stopped and playing transport, and immediate and timed movement. A stored edit during either readback triggers one resend. A persistent mismatch waits for an unmuted AUX, held K4 or shifted-grid sweep turn. A failed read and an interrupted BYPASS return retain their own recovery behavior.

The v12 tests also cover setting S from LIVE, a fresh automation value taking over after a HUD turn, song scene changes and the guarded store receipts. The full host suite passed 14 machine programs, two platform integration programs and the artwork checks. The eight-track fixture peaked at 16 writes per tick.

## Integration v12 on Open-XY API 1.40

Eren reported a functional pass on OP-XY for the combined machine and SDK. The held M1 HUD seeds an unset A or B from S, and the first ordinary knob turn edits the selected endpoint. The host suite checks this behavior alongside stock menu ownership, song scene changes and project recall. Hardware CPU measurements and independent Windows x86-64 release verification remain pending.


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

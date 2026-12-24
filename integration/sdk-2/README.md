# Earlier standalone Morph controller on SDK 2

The current [R31 controller](../../sdk2/morphcapture) has its own [setup guide](../../docs/INSTALLATION.md) and [controls](../../docs/QUICK_REFERENCE.md). The following instructions apply to the standalone version only.

This standalone version pairs [the complete Morph controller](controller/control.cpp) with
[Open-XY SDK 2 at e3a7058a](https://github.com/erhenius/open-xy/commit/e3a7058af99b0dba4b699156ca89b3a5b35a2f4c).
Use this directory with the SDK fork at `dev/sdk-2-morph-controller`. The pairing is for
source development and host testing. The repository's main machine folder,
1.46 patches, bundle manifest and release ZIP still target SDK 1.46.

## Reproduce the checks

Use a C++17 host compiler, Python 3.12 and the SDK prerequisites. From
the root of this Morph checkout, set `SDK` to the matching Open-XY checkout.

```sh
SDK=/path/to/open-xy
python3.12 -IB integration/sdk-2/check.py "$SDK" --sanitize
```

[check.py](check.py) runs the movement and storage tests followed by the
[combined controller test](controller_test.cpp). For the additional 1.46
byte comparisons, pass `--legacy-sdk /path/to/legacy-open-xy` to that command.
The legacy repository must contain the commit pinned in `machine-bundle.json`.
The script exports the pin, verifies each patch and applies it in a temporary
directory. To run just the combined test, use `check_controller.py` instead.

## Assemble a local machine

[assemble.py](assemble.py) creates a fresh `morphcapture` folder. Choose
an unused output location. It upgrades the definition to schema 2 with
the SDK converter, keeps saved slots and translates the existing audio,
drawing and math includes. It uses the original artwork and the new
controller. No change to a checkout or installed collection is needed.

```sh
OUT="$(mktemp -d)"
python3.12 -IB integration/sdk-2/assemble.py "$SDK" "$OUT"
python3.12 -B "$SDK/sdk.py" test --machine "$OUT/morphcapture"
```

The standard profile supports the AUX encoder, stock recording and
playback, shared LFO and instrument HUD. **MIDI CC15 and pitch contact**
require the local development provider. To include its declarations,
run the assembler with `--with-aux-inputs` and a new output directory.
[SDK local platform extensions](https://github.com/erhenius/open-xy/blob/e3a7058af99b0dba4b699156ca89b3a5b35a2f4c/docs/extensions.md#local-platform-extensions)
require a locally authenticated stock OS. The host simulator supplies
both inputs through test doubles. The optional profile is for local use
only. The normal preview smoke test covers synthesis and drawing. The
combined host test exercises the actual GUI and storage paths.

## What runs together

| Service | Morph behaviour |
|---|---|
| `instrumentScreen` | Offers the M1–M3 HUD after a 150 ms track hold or Shift + Tempo latch. Instrument clears the latch. Menu paint can hide after 1.5 s. |
| `instrumentInput` | Keeps Shift-first gestures with stock. Only the winning screen receives a batch. K4 release distinguishes a click from a held sweep. |
| `instrumentMapping` | Uses the bank at the time of each turn. The creative grid uses the available positions and enum counts of each instrument. |
| `guardedEdits` | Processes at most 16 scene fields per sweep callback, then verifies each settled target twice. Shift entries are written separately. |
| `performanceSources` | Shares one physical gesture snapshot between the AUX pages and movement. Only intentional AUX M1 K4 movement submits a stock parameter edit. Stock decides when to record. |
| `presetStorage` | Saves and recalls A/B pairs using a track mask. Project reload enters BYPASS and validates the incoming scene, patterns and models. |

The assignment remains unique on AUX 4 (track 12). The controller keeps
eight tracks of 34 values each. A and B are the endpoints. S is the
sound to restore. The origin is the sound at the start of movement.
A recorded sweep keeps its own origin.

On a song change, the controller first retires confirmed writes on
departing patterns. The SDK rechecks their identity, latest revision and
value. Even an edit away and back can invalidate an old receipt. Shared
patterns retain their dry values. A mute defers work on that track,
including restores that span multiple callbacks. A held HUD can retain
its last drawing during the handoff while old input is discarded.
Changes to the synth or filter use the incoming model's frozen defaults
for incompatible fields. A new assignment cannot inherit old receipts.

## Presets and projects

The GUI controller owns a single [Project](Project.hpp) and a transient
[Persistence](Persistence.hpp) adapter. The [scene codec](Scenes.hpp)
keeps the existing pair and model formats. File reads and writes stay
out of audio and sequencer callbacks.

| Data | Durable location | Format |
|---|---|---|
| A/B pair | `/fat32/morph-ab-01a.mab` through `morph-ab-16b.mab` | 16 slots with two 2,396-byte generations apiece |
| Project | `open-xy.control.machines.morphcapture` in the matching `.oxy` | Read v1–11. Write v9 at 5,696 bytes, v10 at 6,496 or v11 at 7,136 |

A single-track save preserves the other seven tracks. An incompatible
instrument can still recall shared fields. Morph writes the opposite
generation, rescans both copies before writing and verifies the saved
bytes after closing. It refuses to overwrite an unknown newer format,
an oversized file or conflicting generations. Stock reports the same
failure for missing and inaccessible files. An unreadable pair can
therefore report `Unavailable`. The SDK still enforces the overall project
companion budget. A full section can omit a controller entry.

## Evidence and limits

The controller test links the SDK's generated control and display bindings,
GUI dispatch, compositor traversal and project companion reader and writer
against simulated stock services. It covers routing, A/B capture, S return,
holds, bank changes, grid save/recall, glide, recording, competing inputs,
muting, retry after failed readback, mid-sweep song changes and reopening
a project. Isolated storage tests cover 16 slots, 2,396 interrupted write
lengths, project versions 1–11, CRC rejection and legacy byte comparisons.

The SDK migration command rejects the four extra track-control fields
in Morph's patched 1.46 definition. The test compares the original
machine ID, saved parameter order and choices directly. It then verifies
and removes only those four declarations from a temporary baseline for
the SDK migration check. The original definition stays intact.

The generated controller reserves **7,600 bytes** of runtime state.
Its project allowance remains **7,136 bytes**. A 32-bit x86 GCC build at
`-Os` measured 34,455 bytes of text, 1,116 of initialized data and 24,016
of BSS for the control object, including that runtime state. The display
object measured 25,477 bytes of text and 16 of BSS. These are host object
sizes. Blackfin linking, total device memory, GUI timing and power-loss
behaviour still need device-specific validation. A verified preset save
can read 11,980 payload bytes and write 2,396, plus length probes.

## Device checks still required

- On AUX M1, play while holding RECORD. Sweep K4 and confirm that the lane
  plays back once. Repeat with MIDI channel 12 CC15, pad pressure, HUD and
  LFO motion. The recorded lane must stay unchanged.
- Hold stock pitch, enable Morph pad mode, then release. Verify that only
  the next contact controls Morph. Repeat in the other direction.
- Select BYPASS during continuing modulation. Confirm the return to S and
  that excluded tracks are untouched.
- On a disposable pattern with notes and locks, hold BAR and press M2.
  All locks on the current AUX pattern should clear. Check that the notes,
  another AUX pattern and other tracks remain intact. The SDK test verifies
  delegation to stock. The instrument performs the erase.
- With disposable data, save a pair for all eight tracks, change one track,
  save just that track, then recall all eight. Check the other seven and
  measure GUI response during file I/O. Reopen the project in BYPASS and
  change song scenes. Check that the selected slot persists, A/B survive
  and S follows the new pattern.

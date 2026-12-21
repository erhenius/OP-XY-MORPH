# Morph movement and storage on SDK 2

Use [Open-XY SDK 2 at 6b678105](https://github.com/erhenius/open-xy/commit/6b678105d729c53765ad847907e31ed2a732ebc4)
for these development adapters. The shipped machine, SDK 1.46 integration,
companion format and release ZIP are unchanged. The host checks connect
isolated controller paths to the real SDK GUI tick and simulated hardware.
The complete SDK 2 machine and hardware validation are still pending.

## Run the checks

From the root of the Morph checkout, run the following with a C++17 host
compiler. The first command checks movement, presets and project persistence.
The second also compares bytes with Morph's pinned SDK 1.46 controller.
Supply a checkout containing the commit in `machine-bundle.json`. The
script exports it to a temporary directory, verifies the adapter patch
and applies the patch only there.

```sh
python3.12 -IB integration/sdk-2/check.py /path/to/open-xy --sanitize
python3.12 -IB integration/sdk-2/check.py /path/to/open-xy --sanitize --legacy-sdk /path/to/sdk-1.46
```

The optional sanitizer run uses AddressSanitizer and UndefinedBehaviorSanitizer.
No device or stock OS image is needed. The input tests check that the SDK
rejects unauthenticated routes. Verifying their operation requires a device.

## Presets and projects

Enable `presetStorage` alongside the existing experimental features.
Keep the unique AUX 12 assignment and set `presetPrefix` to `morph` and
`savedBytes` to 7136 under `resources.trackControl`.
[Persistence.hpp](Persistence.hpp) owns two scratch buffers and a
transient selection. [Project.hpp](Project.hpp) holds the scene data and
the project codec. [Scenes.hpp](Scenes.hpp) ports the release preset
codec and model matching to SDK 2 project rows.

| Data | Durable location | Format |
| --- | --- | --- |
| Reusable A/B pair | `/fat32/morph-ab-01a.mab` through `morph-ab-16b.mab` | 16 slots with two 2,396-byte generations apiece |
| Project | `open-xy.control.machines.morphcapture` in the matching `.oxy` | Read v1–11. Write v9 at 5,696 bytes, v10 at 6,496 or v11 at 7,136 |
| GUI selection, gestures and ownership | RAM only | Reset on project load. Never restore LIVE from a file |

- Keep one `storage::Project` in the unique controller state and one
  `storage::Persistence` outside it. See [storage_control.cpp](storage_control.cpp)
  for the host binding. Its state size applies to the isolated adapter.
  Wire reset, save and load to the corresponding methods. Reset movement
  and enter BYPASS on load. The project loader checks the companion's
  project length and CRC. Morph checks its own version, size, checksum,
  Shift schemas and field ranges. A decoded project stays pending until
  `bind` matches the scene, AUX pattern, eight instrument patterns and rows.
- During the GUI callback, pass `overlay.presets()` to `bind`. Supply eight
  dry tracks when starting fresh. Use `follow` after capturing incoming dry
  tracks on a song change. It keeps A/B and both origins, takes S from the
  new pattern and freezes defaults for incompatible models. A different
  project or AUX assignment cannot inherit this permission.
- Call `action` once for a deliberate grid load or save. Slots are 0–15.
  Scope is an eight-bit instrument mask. A single-track save preserves the
  other seven tracks, their captured bits and their schemas. On partial
  recall only shared fields are applied where the instrument changed.
  Use the returned affected mask for the existing LIVE sweep scheduler.
  No preset operation sends a parameter edit itself.
- Morph chooses the newest valid generation with wraparound and writes the
  opposite copy. It refuses to save over a detected newer format, an
  oversized file or conflicting generations. The SDK rescans both files
  before writing and compares every byte after close. Loads create nothing.
  Stock cannot distinguish a missing path from an inaccessible one on
  read-only open. If neither copy can be opened, the adapter reports
  `Unavailable`. A successful scan can still recover one good copy.

The host suite exercises all 16 slots, all 2,396 shorter write lengths,
a real earlier slot-16 fixture, schema changes, project mismatch and the
SDK companion section writer and reader. It checks generated v1–8 inputs.
The optional legacy comparison covers the three formats written by 1.46
and the preset payload. The test uses an in-memory file double and one
writer. It cannot establish physical power-loss durability.

A 32-bit x86 GCC build at `-Os` of the isolated Morph storage paths used
10,462 bytes of text and 12,620 bytes of BSS, including a 7,548-byte
controller state and 5,072 transient bytes. These figures include scene
arrays that the finished machine can share. An explicit successful save
reads up to 11,980 payload bytes and writes 2,396, plus up to five length
probes on the GUI thread. The SDK and Morph perform no preset I/O in
audio or sequencer callbacks. The SDK still enforces the overall project
companion budget. A full section can omit a controller entry.

## Movement integration

1. Keep the existing unique AUX 12 assignment and shared LFO. Add
   `performanceSources` to the SDK 2 manifest's experimental features.
   The future SDK 2 machine should include this adapter and the three
   movement headers within its own source folder.
2. Keep one transient `morphcapture::performance::Motion` outside the saved
   project state. Reset it on load, loss of assignment or a new performance.
   Each GUI tick, take `io = overlay.performance()` and `keys = io.gestures()`
   once. Use that same snapshot for panel handling and for movement.
3. Resolve the page, explicit LIVE or BYPASS action, HUD commands and
   permission to move before calling `motion.step(io, keys, frame)`. An
   intentional AUX M1 K4 turn can activate LIVE through the normal scene
   checks. Feed the resulting LIVE state to `frame.live`. A held pad,
   incoming CC, LFO or recorded value cannot activate LIVE.
4. Send a changed target to the existing glide and sweep scheduler.
   Preserve the recording origin when `captureOrigin` is set. Use that
   origin for `Source::Playback`. Only the adapter calls the stock editor.
   `submitted` means stock received an edit. Stock controls recording.
5. The local development provider is in `platform/auxperformance`. For a
   native development build, include this folder under the SDK 2 machine
   and declare `"platformExtensions": ["platform/auxperformance"]`. The two
   OS 1.2.1 declarations retain the same inputs as the 1.46 source.
   The SDK supplies the implementations. Follow the
   [SDK development extension instructions](https://github.com/erhenius/open-xy/blob/6b678105d729c53765ad847907e31ed2a732ebc4/docs/extensions.md#local-platform-extensions)
   with a verified stock OS. The base profile has no MIDI or pad routes.
   Catalog adoption requires SDK support for those two inputs.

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

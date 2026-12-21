# Morph movement on SDK 2

Use [Open-XY SDK 2 at 402ea52e](https://github.com/erhenius/open-xy/commit/402ea52e93722c03ae80e0b43ecc77390b8f9fc8)
for this development adapter. The shipped machine, SDK 1.46 integration,
companion format and release ZIP are unchanged. This branch exercises the
movement path in isolation while the rest of the machine is being ported.

## What runs

The host program drives the SDK GUI tick and the Morph movement adapter
with simulated hardware. It uses the existing MIDI mapping, pressure
curves and automation codec from `machine/morphcapture`. From this checkout
run the following with a matching SDK checkout.

```sh
python3.12 -IB integration/sdk-2/check.py /path/to/open-xy --sanitize
```

The check requires a C++17 host compiler. The optional sanitizer run uses
AddressSanitizer and UndefinedBehaviorSanitizer. No device or OS image is
needed. The test verifies that the SDK rejects unauthenticated input routes.
It cannot validate the two routes on a real OS.

## Integration contract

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
   [SDK development extension instructions](https://github.com/erhenius/open-xy/blob/402ea52e93722c03ae80e0b43ecc77390b8f9fc8/docs/extensions.md#local-platform-extensions)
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

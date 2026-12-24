# Build Morph from source

[Controls and screens](QUICK_REFERENCE.md) · [Test results](VALIDATION.md) · [Back to Morph](../README.md)

R31 combines Morph, Hocket, Print Player and Mic Triggers in one SDK 2 controller called `morphcapture`. It uses local platform extensions and changes to Open-XY. Dropping the machine folder into a stock catalog checkout will leave required services missing. The older TE Builder bundles contain standalone Morph.

## Choose your target

| Goal | Start here |
| --- | --- |
| Reproduce the Morph R31 feature set | Use the instructions below. The reference build has one Morph controller, with Hocket, Print Player and Mic Triggers integrated. |
| Work on Morph by itself | Use the [standalone controller](../integration/sdk-2/README.md) with its own SDK pin. It predates R31. |
| Prepare a catalog change | Check the [submission notes](../CONTRIBUTING.md) first. R31 uses local platform extensions. |

## Prepare a clean SDK

Use Git, Python 3.12 and a C++17 host compiler. The commands below run in a new working directory on a development computer. They leave the upstream checkout untouched. No instrument, stock OS or Blackfin toolchain is needed for these checks.

```sh
git clone https://github.com/erhenius/OP-XY-MORPH.git morph
git clone https://github.com/etcetc000/open-xy.git upstream
python3.12 -IB morph/sdk2/prepare.py upstream r31-sdk
python3.12 -IB morph/sdk2/build.py r31-sdk --check
python3.12 -IB morph/sdk2/check.py r31-sdk
```

Preparation checks out [Open-XY at 6a70c051](https://github.com/etcetc000/open-xy/tree/6a70c051a769662cd857a4bc16d0c1f31dafca32) in a **new** local copy. It applies the [R31 SDK changes](../sdk2/open-xy-r31.patch) and [host fixtures](../sdk2/host-tests.patch), then verifies the [source hashes](../sdk2/source-lock.json). Expect 117 controller files and 40 SDK changes. The controller stays in `morph/sdk2/morphcapture`.

A shallow upstream clone may lack this commit. Use a checkout containing the pinned revision. For another preparation choose a fresh output directory. To repeat the tests, run the last command again against the existing copy.

## Build a local reference package

Use **Apple silicon macOS** with native Python 3.12 and your own original **OP-XY OS 1.2.1**. Keep the OS and output outside both repositories. Start in the same working directory as above. Replace the quoted example path with the path to your own stock file.

```sh
python3.12 -IB morph/sdk2/build.py r31-sdk \
  --stock-os "/path/to/original/os.ldr" \
  --out morph-r31-dev
```

[The build script](../sdk2/build.py) checks the source, layout and stock file before fetching the SDK's pinned Mac toolchain. It also checks the release tool archive and extracts only the verified Blackfin arithmetic library from it. Both stay under `r31-sdk/local/`. The stock file stays on your computer.

The script calls the SDK's local build with profiling off and the standard 2 MiB module budget. The SDK independently rebuilds the package. Look for **Local R31 rebuild matched** and review `manifest.json`, `layout.json` and `verification.json` in the output folder. Each new output directory must be unused and end in `-dev`. The command does not stage files or access an instrument.

**This example builds only Morph and its integrated tools.** It does not merge an existing collection. The example uses engine 68 and page 228 for Morph. Check your own layout and keep your current project and collection backups separate. Do not mix in standalone handlers for the same controls.

**Verification scope** · The public source, build command, runtime checks and error handling have host coverage. The new public launcher still needs an end-to-end Apple silicon build with a user's own OS. The earlier R31 hardware test used a different local launcher. File hashes can differ between layouts.

## Run with sanitizers

On Linux with the compiler's address and undefined-behavior sanitizers available, run

```sh
ASAN_OPTIONS=detect_leaks=0 python3.12 -IB morph/sdk2/check.py r31-sdk --sanitize
```

The check generates the SDK bindings in a temporary directory, substitutes host fixtures for device services and runs the controller tests. It stops on a source mismatch, compilation error or failed test. Use the pinned files for a baseline before changing code.

## How the parts fit

| Source | Purpose |
| --- | --- |
| [Controller manifest](../sdk2/morphcapture/machine.json) | One AUX 4 controller with four local platform extensions. |
| [Layout](../sdk2/layout.json) | Minimal test layout for profile `opxy-1.2.1`, engine 68 and page 228. Check for conflicts before integrating with a collection. |
| [auxperformance](../sdk2/morphcapture/platform/auxperformance) | Morph pad input and MIDI CC15. |
| [liminal_notes](../sdk2/morphcapture/platform/liminal_notes) | Note delivery, Hocket, Spray gain, timing and Print Player capture. |
| [liminal_mic](../sdk2/morphcapture/platform/liminal_mic) | Shared mic input, independent of the AUX 5 monitor. |
| [liminal_triggers](../sdk2/morphcapture/platform/liminal_triggers) | Mic detection, track routing and the Print and Mic panels. |

## Earlier versions

For earlier releases use the [standalone SDK 2 guide](https://github.com/erhenius/OP-XY-MORPH/tree/41c9aa5623c62ff32445511e5056fe7abb6927bc/integration/sdk-2) or the [SDK 1.46 instructions](https://github.com/erhenius/OP-XY-MORPH/tree/40be0bbe67828bfdb0087dd11c42e683dbb0a6e3). The root bundle manifest, `VERSION`, `machine/`, packaging tools and release ZIPs belong to the older standalone line.

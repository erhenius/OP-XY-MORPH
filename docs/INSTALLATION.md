# Build Morph RC4b

[Download RC4b](https://github.com/erhenius/OP-XY-Liminal-Operator/releases/download/rc4b/Liminal-Operator-RC4b.zip) · [Release notes](https://github.com/erhenius/OP-XY-Liminal-Operator/releases/tag/rc4b) · [Build guide](https://github.com/erhenius/OP-XY-Liminal-Operator/tree/rc4b#build-locally) · [Test record](https://github.com/erhenius/OP-XY-Liminal-Operator/blob/rc4b/VALIDATION.md)

[Build the four tools or just Morph](../RC4b.md). RC4b uses the top-level `build.py` from **Liminal-Operator-RC4b.zip**. The commands below are for RC3 only.

---

## Archive · Build Morph RC3 from source

[Controls and screens](QUICK_REFERENCE.md) · [Test results](VALIDATION.md) · [Back to Morph](../README.md)

Use **Morph-R31-RC3.zip** from [the RC3 release](https://github.com/erhenius/OP-XY-MORPH/releases/tag/r31-sdk2-rc3). Extract the ZIP and open a terminal in the folder containing `sdk2`. The pinned SDK 2, four core sources, integrated controller, build recipe and guides are included. Keep `sdk2/rc3-sources.zip` intact. The launcher extracts it into a temporary directory.

## Prepare a clean SDK

Install Python **3.12**. The first command checks source hashes, controller IDs, platform providers and artwork without network access, a compiler, an OS file or an instrument.

```sh
python3.12 -IB sdk2/build.py --check
```

On Windows use `py -3.12 -IB sdk2/build.py --check`. A successful source check prints `PASS | 0.9.2 | five residents`. This check alone produces no firmware.

## Build a local reference package

Use your own **original OP-XY OS 1.2.1**. The stock file is 2,373,336 bytes with SHA-256 `60358afdaa9b58ed40411602f6d5d4e1e3e02553ff2da7e25038e71dd002b52f`. See [the pinned SDK build guide](https://github.com/etcetc000/open-xy/blob/43dd217ee52485f4387a30a6237ed437a827fc1d/docs/build.md) for the original OS location. Keep this file and the output outside any checkout. The root `os.ldr` on a modified instrument may already be a custom build.

**Apple silicon or Linux x86-64** · Adjust the input path. Choose an output folder that does not exist yet.

```sh
python3.12 -IB sdk2/build.py --stock-os "$HOME/stock-1.2.1/os.ldr" --out "$HOME/Morph-RC3-build"
```

**Windows x64, PowerShell** · Use a short extraction path.

```powershell
py -3.12 -IB sdk2/build.py --stock-os "$HOME\stock-1.2.1\os.ldr" --out "$HOME\Morph-RC3-build"
```

- On an Apple silicon Mac or Windows x64, the SDK fetches the pinned compiler and verifies the archive and files. Add `--archive PATH` for a previously downloaded [Mac](https://github.com/etcetc000/open-xy/releases/download/toolchain-2/open-xy-toolchain-darwin-arm64.zip) or [Windows](https://github.com/etcetc000/open-xy/releases/download/toolchain-1/open-xy-toolchain-windows-x86_64.zip) ZIP.
- On Linux x86-64, use `--compiler /path/to/toolchain` for the reviewed toolchain containing `bin/`. Without that option the script uses Git and Docker to build the pinned compiler. This takes time and disk space. The compiler build mounts only the extracted SDK, compiler source and compiler output. Docker retains its build cache.
- A verified local `--compiler` directory works on all three supported host types. No GitHub login is needed. The builder does not upload firmware.

The SDK checks the OS, compiler and source, then rebuilds and compares the result. The launcher checks IDs, services, the loader table, content and output hashes. Wait for **PASS | local rebuild and readback**. A stop message or incomplete folder means the output should be discarded. The launcher never connects to an OP-XY.

## Check the result before transfer

| Output | Use |
| --- | --- |
| `candidate/` | Nine files for the base, including `os.ldr` and matching content. |
| `receipt.json` | Host, OS comparison and file hashes for local verification. |
| `layout.json` | Five fixed resident assignments. Keep it with the receipt on your computer. |

The tested OS is 3,457,348 bytes. Linux x86-64 builds must match the [reference digest](RC3.md). If `rc3_image_match` is false on another host, keep the files for review. The hardware result applies only to the matching image.

**Before changing a device**, back up the working OS, content, projects and companions, plus the entire `open-xy/` directory, including settings and state. Check your current assignments against [the resident layout](../sdk2/layout.json). This builder does no project migration. It supplies neither a personal collection nor a replacement for existing loader state.

For a matching base, follow the [0.9.2 installation guide](https://github.com/etcetc000/open-xy/blob/43dd217ee52485f4387a30a6237ed437a827fc1d/docs/build.md#5-install). Check the boot method first. **If XY Forever is installed, do not use Write OS.** The public export contains the candidate files and a receipt. It is not a full SDK development folder for `xyf dev`. For standard file transfer, preserve the paths under `candidate/`, merge individual files into existing directories, and verify the files by reading them back before installation. Preserve unrelated content and all project data. Stop on any difference. No bootloader update is required.

## Use the loader

Morph is built into this base. Choose it on AUX 4. Leave the standalone Hocket, Print Player and Mic Triggers packages out. The four resident core machines are fm2op, macroosc, ringmod and timestretch. [Compatible community modules](https://github.com/etcetc000/open-xy/blob/43dd217ee52485f4387a30a6237ed437a827fc1d/docs/loadable.md) use the separate loader. The 113 modules used during upgrade testing are outside this release.

The base also supplies BAR1. Follow [Bar Controls 0.2.0](https://github.com/erhenius/OP-XY-Bar-Controls/releases/tag/v0.2.0) to add the optional startup module. Print Player will refuse to print a second pattern on a track with parked BAR notes. Choose eligible tracks before printing.

## Run with sanitizers

On Linux with G++ and address and undefined-behavior sanitizers available, run

```sh
python3.12 -IB sdk2/tests/build_recipe.py
ASAN_OPTIONS=detect_leaks=0 python3.12 -IB sdk2/build.py --test
```

## How the parts fit

| Source | Purpose |
| --- | --- |
| [Controller manifest](../sdk2/morphcapture/machine.json) | One AUX 4 controller with four local platform extensions. |
| [Layout](../sdk2/layout.json) | Five resident assignments for profile `opxy-1.2.1`, engine 68 and page 228. Check for conflicts before integrating with a collection. |
| [auxperformance](../sdk2/morphcapture/platform/auxperformance) | Morph pad input and MIDI CC15. |
| [liminal_notes](../sdk2/morphcapture/platform/liminal_notes) | Note delivery, Hocket, Spray gain, timing and Print Player capture. |
| [liminal_mic](../sdk2/morphcapture/platform/liminal_mic) | Shared mic input, independent of the AUX 5 monitor. |
| [liminal_triggers](../sdk2/morphcapture/platform/liminal_triggers) | Mic detection, track routing and the Print and Mic panels. |

## Earlier versions

For earlier releases use the [standalone SDK 2 guide](https://github.com/erhenius/OP-XY-MORPH/tree/41c9aa5623c62ff32445511e5056fe7abb6927bc/integration/sdk-2) or the [SDK 1.46 instructions](https://github.com/erhenius/OP-XY-MORPH/tree/40be0bbe67828bfdb0087dd11c42e683dbb0a6e3). The root bundle manifest, `VERSION`, `machine/`, packaging tools and release ZIPs belong to the older standalone line.

# Install Morph

> For current development, use the [SDK 2 controller guide](../integration/sdk-2/README.md). The packaging and device instructions below refer to earlier releases. For the 1.46 build, start from the [matching source](https://github.com/erhenius/OP-XY-MORPH/tree/40be0bbe67828bfdb0087dd11c42e683dbb0a6e3).

The Open-XY 0.0.8 / SDK 1.42 collection integrates Morph rc3 on stock OS 1.2.1, including Elastic pad response and transition times through 32 bars. Building this configuration requires the matching beta SDK, collection sources, layout and compiler. [SDK 1.42 collection requirements](https://github.com/erhenius/OP-XY-Mic-Trigger/blob/c6eddfa88a5ca1095d13f3c20a773ff55aa68e36/docs/BUILDING.md#sdk-142-collection-build)

## Standalone downloads

Choose the bundle for the SDK already used by your collection. Both target stock OP-XY OS 1.2.1 and use the existing machine ID `morphcapture`.

| Open-XY API | TE Builder machine ZIP | SDK commit |
| --- | --- | --- |
| 1.17 | [Morph 1.5.0-rc3 for SDK 1.17](../release/Morph-1.5.0-rc3-SDK1.17.zip) | `ca122f4062f08f13a3023904620a4c35ff9b4a45` |
| 1.40 | [Morph 1.5.0-rc3 for SDK 1.40](../release/Morph-1.5.0-rc3.zip) | `46fd94db1631ba9c146a854d2277399ea5885689` |

## TE Builder

Choose **File → Import Machine ZIP…** and select the ZIP for your SDK. Queue that version for the existing Morph slot in the receiving XY’s layout, then build and review the package. Stage the complete package so the updated display artwork reaches the device with the firmware.

Each ZIP contains its matching source, manifest and illustrated guide. The 1.17 bundle also carries the eight Sweep2 SDK integration patches. Keep a copy of your project and its companion if you plan to return to a version that predates the new phrase choices.

## Build the API 1.40 source from this checkout

From the Morph repository root, clone the pinned SDK into a separate directory and build with your existing stock OS and machine-number layout.

```sh
git clone https://github.com/erhenius/open-xy.git ../open-xy-morph
git -C ../open-xy-morph checkout --detach 46fd94db1631ba9c146a854d2277399ea5885689
python3.12 ../open-xy-morph/sdk.py toolchain fetch
python3.12 ../open-xy-morph/sdk.py build --machine "$PWD/machine/morphcapture" --stock-os "/path/to/stock-1.2.1/os.ldr" --layout "/path/to/layout.json" --out "$HOME/Morph-1.5.0-rc3-build" --profiling on --sweep on
```

Replace the stock image and layout paths with your own. The SDK uses its pinned Blackfin toolchain.

## Rebuild the API 1.40 download

Run `python3 tools/package_manager.py` from the Morph repository root. Use `python3 tools/package_manager.py --check` to verify every file against the checkout.

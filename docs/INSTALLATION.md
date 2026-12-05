# Install Morph

## Sweep2 on API 1.40 (integration v12)

The v12 build uses stock OS 1.2.1 and the Open-XY API 1.40 SDK integration. Use the same Blackfin toolchain and machine-number layout as your existing setup. The SDK and machine each have their own repository. Run these commands from the v12 Morph repository root on macOS. They create a separate SDK checkout alongside it.

```sh
git clone https://github.com/erhenius/open-xy.git ../open-xy-morph-v12
git -C ../open-xy-morph-v12 checkout --detach 46fd94db1631ba9c146a854d2277399ea5885689
python3.12 ../open-xy-morph-v12/sdk.py toolchain fetch
python3.12 ../open-xy-morph-v12/sdk.py build --machine "$PWD/machine/morphcapture" --stock-os "/path/to/stock-1.2.1/os.ldr" --layout "/path/to/layout.json" --out "$HOME/Morph-v12-build" --profiling on --sweep on
```

Replace the stock image and layout paths with your own. The SDK build uses your local pinned toolchain. The [v12 Sweep2 machine bundle](../release/Morph_gui2d28_v12_sweep2_Native.zip) includes the machine source and SDK commit in its manifest. The [v12 Sweep2 source ZIP](../release/Morph_gui2d28_v12_sweep2_Source.zip) contains the machine and guide.

Rebuild the archives with `python3.12 tools/package_source.py` and `python3.12 tools/package_manager.py`. Add `--check` to each command to compare the archive contents with the checkout.

## Sweep2 on API 1.17 (hardware-tested)

Download [Morph_gui2d28_sweep2_Native.zip](../release/Morph_gui2d28_sweep2_Native.zip). This bundle contains the machine source used for the OP-XY hardware test, the eight original SDK patches and a manifest that pins the compatible Open-XY revision.

1. In TE Builder, choose **File → Import Machine ZIP…** and select the downloaded ZIP. Wait for the local catalog scan to finish.
2. In **Available**, choose the Morph bundle with machine ID **morphcapture** and version **1.4.0-dev-gui2d28-sweep2**. Queue it for the intended XY and review the build.
3. The builder applies the included SDK patches to its build copy of Open-XY. If you need to supply the base SDK manually, import the [pinned Open-XY SDK ZIP](https://github.com/etcetc000/open-xy/archive/ca122f4062f08f13a3023904620a4c35ff9b4a45.zip) with **File → Import SDK…**.

Trine is a separate optional filter. For a combined build, choose a Trine version that lists SDK API 1.17. For a saved job pinned to the previous SDK, use your earlier Morph and Trine bundle versions. Build uses your local stock OS and the Blackfin compiler for your system.

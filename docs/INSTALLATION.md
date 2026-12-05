# Install Morph 1.4.0

Download the [Morph 1.4.0 machine bundle](../release/Morph-1.4.0.zip). It contains the machine source, SDK manifest, licences and illustrated guide. The machine ID is `morphcapture`. Use Open-XY API 1.40 and stock OS 1.2.1.

## TE Builder

Choose **File → Import Machine ZIP…** and select **Morph-1.4.0.zip**. Choose **Morph 1.4.0** for your existing machine layout. The manifest identifies the compatible SDK commit.

## Build from source

From the Morph repository root, clone the pinned SDK into a separate directory and build with your existing stock OS and machine-number layout.

```sh
git clone https://github.com/erhenius/open-xy.git ../open-xy-morph
git -C ../open-xy-morph checkout --detach 46fd94db1631ba9c146a854d2277399ea5885689
python3.12 ../open-xy-morph/sdk.py toolchain fetch
python3.12 ../open-xy-morph/sdk.py build --machine "$PWD/machine/morphcapture" --stock-os "/path/to/stock-1.2.1/os.ldr" --layout "/path/to/layout.json" --out "$HOME/Morph-1.4.0-build" --profiling on --sweep on
```

Replace the stock image and layout paths with your own. The SDK uses its pinned Blackfin toolchain.

## Rebuild the download

Run `python3 tools/package_manager.py` from the Morph repository root. Use `python3 tools/package_manager.py --check` to verify every file against the checkout.

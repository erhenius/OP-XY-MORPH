# Morph · RC4b

[Download RC4b](https://github.com/erhenius/OP-XY-Liminal-Operator/releases/download/rc4b/Liminal-Operator-RC4b.zip) · [Release notes](https://github.com/erhenius/OP-XY-Liminal-Operator/releases/tag/rc4b) · [Build guide](https://github.com/erhenius/OP-XY-Liminal-Operator/tree/rc4b#build-locally) · [Test record](https://github.com/erhenius/OP-XY-Liminal-Operator/blob/rc4b/VALIDATION.md)

Select Morph on **AUX 4**. Tap the active instrument track on M1, M2 or M3 for the HUD. Hold the track key to use the stock menu.

## Build Morph alone

Extract **Liminal-Operator-RC4b.zip**. Use Python 3.12 from the folder with the top-level `build.py`. Check the selection without a connected instrument.

```sh
python3.12 -IB build.py --check --tools morph
```

For a local build with your original OP-XY OS 1.2.1, choose a new output directory outside any repository.

```sh
python3.12 -IB build.py --stock-os "$HOME/stock-1.2.1/os.ldr" --out "$HOME/morph-RC4b" --tools morph
```

To build the hardware-tested four-tool configuration, omit `--tools morph`. Other selections have host coverage. They need a separate device check. The builder does not touch the instrument. Follow the [backup and installation instructions](https://github.com/erhenius/OP-XY-Liminal-Operator/tree/rc4b#before-installation).

## Source

[morph_adapter.py](https://github.com/erhenius/OP-XY-Liminal-Operator/blob/rc4b/src/liminal/native/morph_adapter.py) · [morph_sdk.py](https://github.com/erhenius/OP-XY-Liminal-Operator/blob/rc4b/src/liminal/target/morph_sdk.py) · [MorphSave.inc](https://github.com/erhenius/OP-XY-Liminal-Operator/blob/rc4b/src/liminal/target/MorphSave.inc) · [MorphProbe.cpp](https://github.com/erhenius/OP-XY-Liminal-Operator/blob/rc4b/src/liminal/target/MorphProbe.cpp)

The builder uses [pinned controller inputs](https://github.com/erhenius/OP-XY-MORPH/tree/cb3e950ef1498e872d292e530a617bfb2504b39b/sdk2) and the [shared service](https://github.com/erhenius/OP-XY-Liminal-Operator/tree/rc4b/src/liminal/resident). The release tag fixes the exact source for this tool. Earlier standalone code in this repository is retained for existing builds. The SDK platform adapters still need upstream support for catalog distribution.

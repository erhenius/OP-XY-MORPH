# Source provenance

## R31 combined controller

The RC3 [controller](../sdk2/morphcapture) integrates Morph, Hocket, Print Player and Mic Triggers. The [source lock](../sdk2/source-lock.json) records 117 controller files, the resident layout, the integrated SDK archive and the [reviewable patch](../sdk2/rc3-sdk.patch). It pins [Open-XY 0.9.2](https://github.com/etcetc000/open-xy/tree/43dd217ee52485f4387a30a6237ed437a827fc1d) and [Core Machines](https://github.com/etcetc000/open-xy-core-machines/tree/46feb2202e00853761062b68d81605c33280bd17). The source archive includes the upstream licenses and SDK catalog input. See [component notices](../LICENSES/).

The [source packer](../tools/pack_rc3_sources.py) fetches only those public commits, applies the patch, verifies both Git trees and exports the selected files in a stable order. To audit the archive from a checkout, run `python3.12 -IB tools/pack_rc3_sources.py ../repacked.zip` and compare the extracted contents with `sdk2/rc3-sources.zip`. ZIP compression bytes may vary with zlib. The original source-only R31 pin remains in [the earlier tag](https://github.com/erhenius/OP-XY-MORPH/tree/r31-sdk2-docs1).

The [screen previews](r31/) use the R31 display code with example controls and notes. [Morph frames](source/r31.cpp) use the controller panel. Hocket, Print Player and Mic Triggers use their own drawing routines. The GIFs illustrate control changes. They do not measure hardware timing.

The [control text](source/r31-guide.json) feeds both the [web guide](QUICK_REFERENCE.md) and [printable reference](Morph-Quick-Reference.pdf). To regenerate them, install ReportLab 4 and DejaVu Sans, set `DEJAVU_DIR` to the directory containing the regular and bold TTF files if needed, and run `python3.12 -IB docs/source/guide_r31.py` from the repository root.

## Morph 1.4.0

The controller changes come from the maintainer's hardware-tested Sweep2 build on API 1.17. They were ported onto Morph v12 at `5a0fd9e75bc96e1c8994dbbdbfe5e979c3b8fcdb` using the existing API 1.40 SDK pin `46fd94db1631ba9c146a854d2277399ea5885689` and its guarded store callbacks. See the [API 1.40 validation results](VALIDATION.md).

## Integration v12

The v12 machine comes from the hardware-tested Morph PR commit `10f405fec761519e4d5d6a9321379b6364a0f70f`. The separate [SDK integration commit](https://github.com/erhenius/open-xy/commit/46fd94db1631ba9c146a854d2277399ea5885689) reproduces the SDK source tree used for the test. The v12 archives are packaged from these sources. The records below describe the earlier API 1.17 release.

## Original gui2d28

The gui2d28 machine, bundle manifest and eight SDK patches come from the maintainer’s hardware-tested [archived native bundle](https://github.com/erhenius/OP-XY-MORPH/blob/3b713a14bbdb3bb05de374fe7561837885084453/release/Morph_gui2d28_Native.zip). Its SHA-256 is `297365ea5c9f96adfef7c428b88220ecd0de976616bf50030933af352f173396`.

The original packager used the [two documents shipped with that build](https://github.com/erhenius/OP-XY-MORPH/tree/3b713a14bbdb3bb05de374fe7561837885084453/docs/source/native/Morph-gui2d28) to reproduce its archive. The source checkout included the updated release note and the corrected illustrated guide. Page 12 describes S across stock song scenes and page 14 explains rollback for mixed-model saves.

See the [component notices](../LICENSES/).

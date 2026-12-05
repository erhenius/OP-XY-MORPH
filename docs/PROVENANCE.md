# Source provenance

## Morph 1.4.0

The controller changes come from the maintainer's hardware-tested Sweep2 build on API 1.17. They were ported onto Morph v12 at `5a0fd9e75bc96e1c8994dbbdbfe5e979c3b8fcdb` using the existing API 1.40 SDK pin `46fd94db1631ba9c146a854d2277399ea5885689` and its guarded store callbacks. See the [API 1.40 validation results](VALIDATION.md).

## Integration v12

The v12 machine comes from the hardware-tested Morph PR commit `10f405fec761519e4d5d6a9321379b6364a0f70f`. The separate [SDK integration commit](https://github.com/erhenius/open-xy/commit/46fd94db1631ba9c146a854d2277399ea5885689) reproduces the SDK source tree used for the test. The v12 archives are packaged from these sources. The records below describe the earlier API 1.17 release.

## Original gui2d28

The gui2d28 machine, bundle manifest and eight SDK patches come from the maintainer’s hardware-tested [archived native bundle](https://github.com/erhenius/OP-XY-MORPH/blob/3b713a14bbdb3bb05de374fe7561837885084453/release/Morph_gui2d28_Native.zip). Its SHA-256 is `297365ea5c9f96adfef7c428b88220ecd0de976616bf50030933af352f173396`.

The original packager used the [two documents shipped with that build](https://github.com/erhenius/OP-XY-MORPH/tree/3b713a14bbdb3bb05de374fe7561837885084453/docs/source/native/Morph-gui2d28) to reproduce its archive. The source checkout included the updated release note and the corrected illustrated guide. Page 12 describes S across stock song scenes and page 14 explains rollback for mixed-model saves.

See the [component notices](../LICENSES/).

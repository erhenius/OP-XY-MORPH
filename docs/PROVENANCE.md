# Source provenance

## Sweep2

The [API 1.17 native bundle](../release/Morph_gui2d28_sweep2_Native.zip) is a byte-for-byte copy of the machine bundle supplied in the maintainer's Sweep2 build kit. Its SHA-256 is `9fb0ebb728c654f0c449cff6f55c34bff5c4b7c50121ee6337ddd28c627cf767`. The maintainer confirmed the resulting build fixed the stuck sweep on OP-XY. Its manifest pins `ca122f4062f08f13a3023904620a4c35ff9b4a45`. All eight SDK patches match the earlier gui2d28 bundle.

The API 1.40 port applies the controller changes to v12 at Morph commit `5a0fd9e75bc96e1c8994dbbdbfe5e979c3b8fcdb`. It uses the v12 SDK pin `46fd94db1631ba9c146a854d2277399ea5885689` and its guarded store callbacks. The [validation notes](VALIDATION.md) describe the host tests.

## Integration v12

The v12 machine comes from the hardware-tested Morph PR commit `10f405fec761519e4d5d6a9321379b6364a0f70f`. The separate [SDK integration commit](https://github.com/erhenius/open-xy/commit/46fd94db1631ba9c146a854d2277399ea5885689) reproduces the SDK source tree used for the test. The v12 archives are packaged from these sources. The records below describe the earlier API 1.17 release.

## Original gui2d28

The gui2d28 machine, bundle manifest and eight SDK patches come from the maintainer’s hardware-tested [native archive](../release/Morph_gui2d28_Native.zip). Its SHA-256 is `297365ea5c9f96adfef7c428b88220ecd0de976616bf50030933af352f173396`.

The native packager uses the [two documents shipped with the test build](source/native/Morph-gui2d28/) to reproduce that archive. The repository and machine-only source ZIP include the updated release note and the corrected illustrated guide. Page 12 describes S across stock song scenes and page 14 explains rollback for mixed-model saves.

See the [component notices](../LICENSES/).

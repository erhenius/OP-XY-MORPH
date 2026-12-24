# OP-XY CFW DEV / Morph

Read README.md and docs/VALIDATION.md first. The default SDK 2 source is sdk2/morphcapture. Follow docs/INSTALLATION.md for the pinned R31 SDK and host checks. The integration/sdk-2 folder holds the earlier standalone controller. The 1.46 package uses machine/morphcapture. Current user controls are documented in docs/Morph-Quick-Reference.pdf and docs/QUICK_REFERENCE.md. Update docs/source/r31-guide.json and run docs/source/guide_r31.py to regenerate both.

- Preserve passing behaviour. gui2d28 passed the maintainer’s OP-XY hardware checks on Open-XY API 1.17, including stock song scene changes. gui2d25 is the immediate-bypass baseline. gui2d22 is the earlier hardware-tested Open-XY v0.0.7 release. gui2d14 is the hardware-confirmed smooth-sweep baseline. Consult docs/VALIDATION.md for current evidence.
- Do not confuse AUX M3 sensitivity curves with instrument M3 filter outlines.
- Keep stock/editor input behaviour separate from visual changes. The 1.5-second menu timeout hides paint; it does not remove menu actions.
- Preserve stock/profile/toolchain authentication, protected ranges, memory allocation checks, full reconstruction and device readback. Never change an expected digest to admit an error.
- Firmware, stock resource files and private device/build data belong outside the checkout. Do not upload them or include them in Git.
- Run the host checks in .github/workflows/host-checks.yml for machine changes. Host results do not establish Blackfin compilation, CPU performance or hardware acceptance. Record limitations candidly.
- Keep the machine, guide and release bundle consistent. tools/package_manager.py builds the legacy 1.46 bundle. tools/package_source.py exports source for local use.
- Installation help is authorized when requested; do not interpret a request for packaging or troubleshooting as permission to transfer or write firmware to a device.
- Do not publish, push or release to a remote repository unless the user requests it.

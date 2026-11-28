# Install Morph

Download [Morph_gui2d28_Native.zip](../release/Morph_gui2d28_Native.zip). This is the archive tested on OP-XY hardware. It includes the machine, eight SDK patches and a manifest that pins the compatible Open-XY revision.

1. In TE Builder, choose **File → Import Machine ZIP…** and select the downloaded ZIP. Wait for the local catalog scan to finish.
2. In **Available**, choose the Morph bundle with machine ID **morphcapture** and version **1.4.0-dev-gui2d28**. Queue it for the intended XY and review the build.
3. The builder applies the included SDK patches to its build copy of Open-XY. If you need to supply the base SDK manually, import the [pinned Open-XY SDK ZIP](https://github.com/etcetc000/open-xy/archive/ca122f4062f08f13a3023904620a4c35ff9b4a45.zip) with **File → Import SDK…**.

TE Builder can also import this repository by its Git URL. The root manifest supplies the same machine path, SDK pin and patches as the ZIP. Trine is a separate optional filter. For a combined build, choose a Trine version that lists SDK API 1.17. For a saved job pinned to the previous SDK, use your earlier Morph and Trine bundle versions. Build uses your local stock OS and the Blackfin compiler for your system.

## Package local changes

Run `python3 tools/package_manager.py` from a checkout to rebuild the import ZIP. Run `python3 tools/package_manager.py --check` to compare the published bundle against the checkout, including all declared patches and component licenses.

The [repository quick reference](Morph-Quick-Reference.pdf) includes the corrected song scene and project rollback instructions on pages 12 and 14.

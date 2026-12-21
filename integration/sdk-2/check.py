"""Run the SDK 2 GUI adapter against the SDK's simulated stock boundary. No device I/O."""
import argparse
from dataclasses import replace
import hashlib
import json
from shutil import copyfile
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("sdk", type=Path, help="Open-XY SDK 2 checkout with performanceSources and presetStorage")
parser.add_argument("--cxx", default="c++")
parser.add_argument("--sanitize", action="store_true")
parser.add_argument("--legacy-sdk", type=Path, help="Checkout containing Morph's SDK 1.46 pin for byte comparison")
args = parser.parse_args()
sdk = args.sdk.resolve()
sys.path[:0] = [str(root), str(sdk), str(sdk / "tests")]
from platform_fixture import copy_unit
from test_extension_runtime import map_stock
from tooling import boundary, local_platform, platform_files
from machine_fixtures import fixture
from tooling.adapters import generate_control, generate_screen_order
from tooling.machines.features import machine_features
from tooling.formats import require
from tooling.pipeline import config

prototype = local_platform.parse(root / "platform" / "auxperformance")
require(len(prototype.redirects) == 2 and
        {item["to"] for item in prototype.redirects} == {"sdk_aux_midi_control", "sdk_aux_pitch_contact"},
        "Missing input route")
for item in prototype.redirects:
    try:
        local_platform.raw_hook(item, None, config())
    except ValueError as exc:
        if "authenticated stock firmware" not in str(exc):
            raise
    else:
        raise RuntimeError("SDK did not require stock authentication")

machine = root.parents[1] / "machine" / "morphcapture"
with tempfile.TemporaryDirectory(prefix="morph-input-") as work:
    folder = Path(work)
    map_stock(folder)
    for name in ("TrackControl.cpp", "PerformanceSources.inc", "InstrumentPanel.hpp"):
        copy_unit(folder, name)
    generate_screen_order(folder)
    opts = [args.cxx, "-std=c++17", "-Wall", "-Werror", "-O1",
            "-I" + str(machine), "-I" + str(sdk / "sdk/include")]
    # Verify production code separately from the simulator's private platform imports.
    unit = folder / "machine.cpp"
    for name in ("Motion.hpp", "Scenes.hpp", "Project.hpp", "Persistence.hpp"):
        boundary.warn_qualified((root / name).read_text(), name, strict=True)
    unit.write_text('#include "Motion.hpp"\n#include "Persistence.hpp"\n', encoding="utf-8")
    trace = subprocess.run([*opts, "-DOPXY_SDK_V2=1", "-I" + str(root), "-H", "-nostdinc++", "-ffreestanding",
                            "-fno-exceptions", "-fno-rtti", "-fsyntax-only", str(unit)],
                           capture_output=True, text=True)
    require(trace.returncode == 0, trace.stderr)
    boundary.check_edges(trace.stderr, unit, root.parents[1], strict=True)
    flags = ["-DOPXY_INSTRUMENT_SCREEN=1", "-DOPXY_PERFORMANCE_SOURCES=1",
             "-DOPXY_PERFORMANCE_MIDI=1", "-DOPXY_PERFORMANCE_PAD=1"]
    if args.sanitize:
        flags.extend(["-fsanitize=address,undefined", "-fno-omit-frame-pointer",
                      "-fno-sanitize-recover=all"])
        if sys.platform.startswith("linux"):
            flags.append("-no-pie")
    binary = folder / "motion"
    subprocess.run([*opts, "-I" + str(folder), "-I" + str(sdk / "tests/fixtures"),
                    *platform_files.FLAGS, *flags, str(root / "movement.cpp"),
                    str(folder / "screen_order.cpp"), "-o", str(binary)], check=True)
    subprocess.run([str(binary)], check=True, timeout=30)

    # Keep the shipping SDK 1.46 source outside this controller. Generate the same
    # binding a unique SDK 2 machine gets, including its 7,136 byte companion limit.

    for name in ("PresetStorage.inc", "TrackControlProject.cpp", "ProjectFiles.hpp", "ProjectCompanion.hpp"):
        copy_unit(folder, name)
    copyfile(root / "storage_control.cpp", folder / "control.cpp")
    base = fixture("probesynth")
    resource = dict(stateBytes=7548, stateAlignment=4, unique=True, aux=[12],
                    savedBytes=7136, presetPrefix="morph")
    definition = dict(base.definition, id="morphcapture",
                      resources=dict(base.definition["resources"], trackControl=resource))
    features = machine_features({"experimental": ["presetStorage"]}, (2, 0), definition, False)
    generate_control(folder, replace(base, id="morphcapture", definition=definition,
                                     experimental=features, sdk=(2, 0)))
    if args.legacy_sdk:
        # Use a clean export of the exact bundle pin. No changes to either SDK checkout.
        repo = root.parents[1]
        spec = json.loads((repo / "machine-bundle.json").read_text())
        pin = spec["sdkCommit"]
        legacy = folder / "legacy"
        legacy.mkdir()
        archive = folder / "legacy.tar"
        subprocess.run(["git", "archive", "--output", str(archive), pin], cwd=args.legacy_sdk, check=True)
        subprocess.run(["tar", "-xf", archive, "-C", legacy], check=True)
        subprocess.run(["git", "init", "--quiet"], cwd=legacy, check=True)
        for patch in spec["patches"]:
            path = repo / patch["path"]
            require(hashlib.sha256(path.read_bytes()).hexdigest() == patch["sha256"], "Patch checksum")
            subprocess.run(["git", "apply", "--whitespace=nowarn", path], cwd=legacy, check=True)
        linker = "-Wl,-dead_strip" if sys.platform == "darwin" else "-Wl,--gc-sections"
        subprocess.run([args.cxx, "-std=c++17", "-O2", "-ffunction-sections", "-fdata-sections", linker,
                        "-I" + str(legacy / "sdk/include"), "-I" + str(machine),
                        root / "legacy_storage.cpp", "-o", folder / "oracle"], check=True)
        subprocess.run([folder / "oracle"], cwd=folder, check=True, timeout=30)
    binary = folder / "storage"
    subprocess.run([*opts, "-I" + str(folder), "-I" + str(root), "-I" + str(sdk / "tests/fixtures"),
                    *platform_files.FLAGS, *flags, "-DOPXY_PRESET_STORAGE=1", "-DOPXY_GUARDED_EDITS=1",
                    root / "storage.cpp", folder / "TrackControlProject.cpp", folder / "screen_order.cpp",
                    "-o", binary], check=True)
    subprocess.run([binary, root.parents[1] / "tests/fixtures/gui2d28-slot16b.mab",
                    "1" if args.legacy_sdk else "0"], cwd=folder, check=True, timeout=60)

# Exercise all six services in one real machine after the isolated codec checks.
from check_controller import run as run_controller
run_controller(sdk, args.cxx, args.sanitize)

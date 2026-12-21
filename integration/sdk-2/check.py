"""Run the SDK 2 GUI adapter against the SDK's simulated stock boundary. No device I/O."""
import argparse
from pathlib import Path
import subprocess
import sys
import tempfile

root = Path(__file__).resolve().parent
parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("sdk", type=Path, help="Open-XY SDK 2 checkout with performanceSources")
parser.add_argument("--cxx", default="c++")
parser.add_argument("--sanitize", action="store_true")
args = parser.parse_args()
sdk = args.sdk.resolve()
sys.path[:0] = [str(sdk), str(sdk / "tests")]
from platform_fixture import copy_unit
from test_extension_runtime import map_stock
from tooling import boundary, local_platform, platform_files
from tooling.adapters import generate_screen_order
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
    unit.write_text('#include "Motion.hpp"\n', encoding="utf-8")
    boundary.warn_qualified((root / "Motion.hpp").read_text(), "Motion.hpp", strict=True)
    trace = subprocess.run([*opts, "-I" + str(root), "-H", "-nostdinc++", "-ffreestanding",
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

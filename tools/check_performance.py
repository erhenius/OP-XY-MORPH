"""Run Morph's host regressions against an unmodified checkout of its pinned SDK."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import shutil
import sys
import subprocess
import tempfile

parser = argparse.ArgumentParser(description=__doc__)
parser.add_argument("sdk", type=Path, help="clean Open-XY checkout at the bundle's sdkCommit")
parser.add_argument("--cxx", default=os.environ.get("CXX", "c++"))
args = parser.parse_args()
root = Path(__file__).resolve().parents[1]
sdk = args.sdk.resolve()
spec = json.loads((root / "machine-bundle.json").read_text())
pin = subprocess.check_output(["git", "rev-parse", "HEAD"], cwd=sdk, text=True).strip()
if pin != spec["sdkCommit"]:
    parser.error("The supplied SDK checkout differs from the bundle pin")
machine = root / spec["machine"]
with tempfile.TemporaryDirectory() as tmp:
    work = Path(tmp)
    copy = work / "sdk"
    # Export the pinned tree to isolate the user's worktree, including local SDK edits.
    archive = work / "sdk.tar"
    subprocess.run(["git", "archive", "--output", str(archive), pin], cwd=sdk, check=True)
    copy.mkdir()
    subprocess.run(["tar", "-xf", str(archive), "-C", str(copy)], check=True)
    # TMPDIR can be inside the Morph checkout. Give git apply its own SDK root.
    subprocess.run(["git", "init", "--quiet"], cwd=copy, check=True)
    for patch in spec["patches"]:
        file = root / patch["path"]
        if hashlib.sha256(file.read_bytes()).hexdigest() != patch["sha256"]:
            parser.error("SDK patch checksum mismatch for " + patch["path"])
        subprocess.run(["git", "apply", "--whitespace=nowarn", str(file)], cwd=copy, check=True)
    sources = sorted((root / "tests").glob("*.cpp")) + sorted((machine / "tests").glob("*.cpp"))
    for source in [*sources, machine / "test10_order.cpp"]:
        exe = work / source.stem
        units = [source]
        if source == root / "tests/song_scenes.cpp":
            # Run the compositor from the exact patch stack shipped in the bundle.
            frame = work / "compositor"
            frame.mkdir()
            subprocess.run([sys.executable, "-c",
                            "from tooling.adapters import generate_screen_order; "
                            "import sys; generate_screen_order(sys.argv[1])", str(frame)],
                           cwd=copy, check=True)
            shutil.copyfile(root / "tests/compositor/stock.hpp", frame / "stock.hpp")
            units.append(frame / "screen_order.cpp")
        subprocess.run([args.cxx, "-std=c++11", "-O2", "-fsanitize=undefined",
                        "-fno-sanitize-recover=undefined", "-I", copy / "sdk/include",
                        "-I", copy / "sdk/platform/opxy-1.2.1", "-I", machine,
                        *units, "-o", exe], check=True)
        subprocess.run([exe], check=True)
    subprocess.run([sys.executable, machine / "tests/sensitivity_artwork.py"], check=True)

"""Run Morph's host regressions against an unmodified checkout of its pinned SDK."""
import argparse
import hashlib
import json
import os
from pathlib import Path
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
    subprocess.run([sys.executable, root / "tools/check_staging_port.py", copy,
                    "--cxx", args.cxx], check=True)

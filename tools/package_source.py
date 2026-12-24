"""Verify the source in the release bundle or export a local source-only ZIP."""
import argparse
from pathlib import Path
import zipfile

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser()
parser.add_argument('--check', action='store_true')
args = parser.parse_args()
version = (root / 'VERSION').read_text().strip()
machine = root / 'machine/morphcapture'
files = {f'{machine.name}/{p.relative_to(machine).as_posix()}': p.read_bytes()
         for p in machine.rglob('*') if p.is_file() and '__pycache__' not in p.parts and p.suffix != '.pyc'}
files['Morph-Quick-Reference.pdf'] = (root / 'docs/legacy/Morph-Quick-Reference.pdf').read_bytes()
if args.check:
    archive = root / 'release' / f'Morph-{version}-SDK1.46.zip'
    prefix = 'machine/'
    guide = 'Morph-Quick-Reference.pdf'
    with zipfile.ZipFile(archive) as z:
        members = {n[len(prefix):]: n for n in z.namelist() if n.startswith(prefix)}
        members[guide] = guide
        if members.keys() != files.keys() or any(z.read(members[n]) != data for n, data in files.items()):
            raise SystemExit('Release ZIP differs from source')
else:
    archive = root / 'local' / f'Morph-{version}-Source.zip'
    archive.parent.mkdir(exist_ok=True)
    with zipfile.ZipFile(archive, 'w', compression=zipfile.ZIP_DEFLATED) as z:
        for name, data in sorted(files.items()):
            z.writestr(name, data)
print(archive)

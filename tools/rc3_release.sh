#!/usr/bin/env bash
# Package only the approved source tree and player documentation from this commit.
set -euo pipefail
test "$(git rev-parse HEAD:sdk2)" = "a106ea59615176ac9319b255a85be9147375dc61"
dest="$1"
mkdir "$dest"
git archive --format=zip --prefix=Morph-RC3/ -o "$dest/Morph-R31-RC3.zip" HEAD \
  README.md CONTRIBUTING.md LICENSE LICENSES sdk2 tools/pack_rc3_sources.py \
  docs/{RC3,R31,INSTALLATION,QUICK_REFERENCE,VALIDATION,PROVENANCE,PERFORMANCE-GRID}.md \
  docs/Morph-Quick-Reference.pdf docs/images/morph-logo.png docs/r31 \
  docs/source/{r31.cpp,r31-guide.json,guide_r31.py} docs/legacy/Morph-Quick-Reference.pdf \
  integration/sdk-2/README.md
git show HEAD:docs/Morph-Quick-Reference.pdf > "$dest/Morph-Quick-Reference.pdf"
git show HEAD:docs/RC3.md > "$dest/RC3.md"
cd "$dest"
unzip -q Morph-R31-RC3.zip
python3.12 -IB Morph-RC3/sdk2/build.py --check
python3.12 -IB Morph-RC3/sdk2/tests/build_recipe.py
python3.12 -IB - <<'PY'
from pathlib import Path
from zipfile import ZipFile
root=Path('Morph-RC3')
files=[p for p in root.rglob('*') if p.is_file()]
with ZipFile(root/'sdk2/rc3-sources.zip') as archive:
    assert not archive.testzip()
    files += [Path(name) for name in archive.namelist()]
for f in files:
    assert not {'.git','backups','transfers','private'} & set(f.parts), f
    assert f.suffix.lower() not in {'.ldr','.tfw','.oxy','.xy','.elf','.o','.pyc','.exe','.bin','.xymod'}, f
    assert f.name not in {'state.json','settings.json','verification.json','receipt.json'}, f
print('PASS | source and documentation archive checked')
PY
sha256sum Morph-R31-RC3.zip Morph-Quick-Reference.pdf > SHA256SUMS
sha256sum -c SHA256SUMS
